/* Assembler private to cancun-build.c. Every emitted instruction has
   a known stack effect and a visit cap. Loops multiply caps. All arms
   are charged, including fail exits and bounded rejection sampling. */
enum {
  TRANSCRIPT=64,ALPHA,GAMMA,SHIFT,BETA,BETA_END=BETA+5,
  ATTEMPT,DOMAIN,COIN,RETURN_COIN,
  PTR,POWER,BASE,EXPONENT,OUTPUT,POW_ITER,RETURN_POW,
  POSITION,TREE,INDEX,LEVEL,LEAF_LEN,HEAP,HASH,SCANNED,RETURN_PATH,
  QUERY,J,POINT,PAIR_AT,SIDE,ROW_BASE,ROW,VALUES,
  X,Z,COEFF,ACC,LOW,Q,B,FOLDED,LO,HI,ODD,ROUND,HALF,WHICH,
  SELECTOR,SELECT_INDEX,SELECT_POWER,FACTOR,
  S0,S64,S65,S66,S127,ACTIVE,EXPAND,HALTED,EDGE,K0,K1,
  U,V,I,T,PACK_AT,DIGIT,LAST,COUNT,PACKED,RETURN_PACK,
  SIG0,SIG1,SMALL0,SMALL1,CHOOSE,MAJORITY,
  W0,W1,R0,R1,C0,C1,TEMP,NEXT,OLD,NEW_A,NEW_E,END_REG
};
enum {
  CONSTANTS=6400,INITIAL=CONSTANTS+256,BLOCK=INITIAL+32,
  ALPHAS=7552,GAMMAS=ALPHAS+8*XP_CONSTRAINTS,
  ROOTS=XC_PROOF+XP_HEADER,FINAL=ROOTS+224,FIRST=XC_PROOF+XP_PREFIX
};

typedef struct { unsigned target,at; } Fix;
typedef struct { unsigned reg,label,count,start,height; } Loop;
typedef struct {
  XCImage *img;
  unsigned weight,group,height,labels,fixups,extra,packs,pack_bits;
  unsigned where[512];
  Fix patch[1024];
  unsigned reject,path,coin,power,pack;
} Assembly;
static Assembly a;

static void raw(unsigned x) {
  REQUIRE(a.img->length<EVM_CODE && x<256);
  a.img->code[a.img->length++]=(uint8_t)x;
}

static void instruction(unsigned op,unsigned taken,unsigned put,unsigned cost) {
  XCImage *m=a.img;
  REQUIRE(a.height>=taken && a.weight && a.weight<=100000000 && m->length<EVM_CODE);
  a.height=a.height-taken+put;
  if (a.height>m->peak) m->peak=a.height;
  REQUIRE(m->peak<=EVM_WORDS);
  m->visits[m->length]=a.weight;
  m->steps+=a.weight;
  m->parts[a.group]+=(uint64_t)cost*a.weight;
  raw(op);
}

static void op(unsigned x) {
  if (x>=E_DUP && x<E_SWAP) {
    unsigned n=x-E_DUP+1;
    instruction(x,n,n+1,3);
  } else if (x>=E_SWAP && x<E_SWAP+16) {
    unsigned n=x-E_SWAP+2;
    instruction(x,n,n,3);
  } else switch (x) {
    case E_VALUE: case E_SIZE: instruction(x,0,1,2); break;
    case E_ADD: case E_SUB: case E_LT: case E_GT: case E_EQ: case E_SHR: case XC_SHL: case XC_AND:
      instruction(x,2,1,3); break;
    case E_MUL: case E_MOD: instruction(x,2,1,5); break;
    case E_READ: case E_LOAD: case E_ZERO: instruction(x,1,1,3); break;
    case E_POP: instruction(x,1,0,2); break;
    case E_STORE: instruction(x,2,0,3); break;
    case E_LABEL: instruction(x,0,0,1); break;
    case E_BRANCH: instruction(x,2,0,10); break;
    case XC_JUMP: instruction(x,1,0,8); break;
    case E_RETURN: instruction(x,2,0,0); break;
    default: REQUIRE(0);
  }
}

static void lit(uint32_t v) {
  unsigned size=!v?0:v<=255?1:v<=65535?2:v<=0xffffff?3:4;
  instruction(E_PUSH+size,0,1,size?3:2);
  while (size) raw((v>>(8*(--size)))&255);
}

static void word32(const uint8_t *p) {
  instruction(E_PUSH+32,0,1,3);
  for (unsigned i=0;i<32;i++) raw(p[i]);
}

static unsigned label(void) {
  REQUIRE(a.labels<511);
  return ++a.labels;
}
static void mark(unsigned id) {
  REQUIRE(id && id<=a.labels && !a.where[id]);
  a.where[id]=a.img->length;
  op(E_LABEL);
}
static void pointer(unsigned id) {
  REQUIRE(a.fixups<1024);
  instruction(E_PUSH+2,0,1,3);
  a.patch[a.fixups++]=(Fix){id,a.img->length};
  raw(0); raw(0);
}
static void jump(unsigned id) { pointer(id); op(XC_JUMP); }
static void branch(unsigned id) { pointer(id); op(E_BRANCH); }
static void fail_if(void) { branch(a.reject); }
static void must_true(void) { op(E_ZERO); fail_if(); }

static void plus(void) { op(E_ADD); }
static void mult(void) { op(E_MUL); }
static void inc(unsigned n) { if (n) { lit(n); plus(); } }
static void left(unsigned n) { lit(n); op(XC_SHL); }
static void right(unsigned n) { lit(n); op(E_SHR); }
static void mask(unsigned n) { lit(n); op(XC_AND); }
static void get(unsigned reg) { lit(32*reg); op(E_READ); }
static void set(unsigned reg) { lit(32*reg); op(E_STORE); }
static void assign(unsigned reg,unsigned n) { lit(n); set(reg); }
static void bump(unsigned reg,unsigned n) { get(reg); inc(n); set(reg); }
static void mul_by(unsigned n) { lit(n); mult(); }
static void load32(void) { op(E_LOAD); right(224); }
static void read32(unsigned at) { lit(at); load32(); }
static void mod_by(unsigned m) { lit(m); op(E_SWAP); op(E_MOD); }
static void reduce(void) { mod_by(XP_P); }
static void fmul(void) { mult(); reduce(); }
static void fadd(void) { plus(); reduce(); }
static void fsub(void) { op(E_SWAP); inc(XP_P); op(E_SUB); reduce(); }

static Loop loop(unsigned reg,unsigned count) {
  Loop l={reg,label(),count,a.weight,a.height};
  assign(reg,0);
  a.weight*=count;
  mark(l.label);
  return l;
}
static void end(Loop l) {
  REQUIRE(a.height==l.height);
  get(l.reg); inc(1); op(E_DUP); set(l.reg);
  lit(l.count); op(E_GT); branch(l.label);
  a.weight=l.start;
}

static void call(unsigned id,unsigned ret) {
  if (a.height>a.extra) a.extra=a.height;
  unsigned here=label();
  pointer(here); set(ret); jump(id); mark(here);
}
static void back(unsigned ret) { get(ret); op(XC_JUMP); }
static void begin(unsigned id,unsigned times,unsigned group) {
  REQUIRE(!a.height);
  a.group=group;
  a.weight=times;
  mark(id);
}

/* Packed extension a + b 2^128. In the product, 2^256 bd drops out
   exactly. The other terms fit in their halves. Put 31 bd back before
   reducing each component. All multiplications here are unsigned. */
static void normalize(void) {
  op(E_DUP); left(128); right(128); reduce();
  op(E_SWAP); right(128); reduce(); left(128); plus();
}
static void extension_product(void) {
  op(E_DUP+1); op(E_DUP+1); mult();
  op(E_SWAP+1); right(128); op(E_SWAP); right(128); mult();
  mul_by(31); plus(); normalize();
}

static void unpack(void) {
  op(E_DUP); right(224);
  op(E_SWAP); right(192); mask(0xffffffff); left(128); plus();
}

static void table(unsigned base,unsigned size,unsigned ratio) {
  assign(POWER,1);
  Loop l=loop(I,size);
    get(POWER); op(E_DUP); left(224); op(E_SWAP); right(128); left(192); plus();
    get(I); left(3); inc(base); op(E_STORE);
    get(POWER); get(ratio); extension_product(); set(POWER);
  end(l);
}

/* The base exponent has at most 31 bits. */
static void power_routine(void) {
  begin(a.power,XP_QUERIES*(1+XP_ROUNDS),XC_FIELD);
  assign(OUTPUT,1);
  Loop l=loop(POW_ITER,31);
    get(EXPONENT); mask(1);
    get(BASE); lit(1); fsub(); fmul(); inc(1);
    get(OUTPUT); fmul(); set(OUTPUT);
    get(BASE); op(E_DUP); fmul(); set(BASE);
    get(EXPONENT); right(1); set(EXPONENT);
  end(l);
  back(RETURN_POW);
}

static void hash_bytes(unsigned length) {
  lit(length); lit(0);
  instruction(E_HASH,2,1,30+6*((length+31)/32));
}
static void copy_from(unsigned start,unsigned dest,unsigned n) {
  lit(n); lit(start); lit(dest);
  instruction(E_COPY,3,0,3+3*((n+31)/32));
}
static void prefix_magic(void) {
  lit(0x50563131); left(96);
}
static void prefix_end(void) {
  plus(); left(128); lit(0); op(E_STORE);
}
static void unpack_hash(unsigned kind,unsigned n) {
  prefix_magic(); lit(kind); left(64); plus(); lit(n); prefix_end();
}
static void state_at16(void) {
  get(TRANSCRIPT); lit(16); op(E_STORE);
}
