/* Independent meter for the study bytecode. Only interpret the image
   just assembled in this test, with no account state or external calls. */
#include "test.h"
#include "cancun.h"
#include "bytes/internal.h"

typedef struct { uint32_t v[8]; } U256;
typedef struct {
  uint8_t memory[EVM_MEMORY];
  U256 stack[EVM_WORDS];
  unsigned visits[EVM_CODE],height;
} Meter;

static U256 u32(unsigned n) { return (U256){{n}}; }

static unsigned index32(U256 w) {
  for (unsigned i=1;i<8;i++) REQUIRE(!w.v[i]);
  return w.v[0];
}

static U256 read_be(const uint8_t *p,unsigned n) {
  U256 a={{0}};
  for (unsigned i=0;i<n;i++) a.v[i/4]|=(uint32_t)p[n-1-i]<<((i%4)*8);
  return a;
}

static void store_be(uint8_t *p,U256 x) {
  for (unsigned i=0;i<8;i++) xp_store32(p+28-4*i,x.v[i]);
}

static U256 binary(unsigned op,U256 x,U256 y) {
  U256 z={{0}};
  if (op==XC_SHL || op==E_SHR) {
    unsigned shift=index32(x);
    if (shift>=256) return z;
    unsigned k=shift/32,r=shift%32;
    for (unsigned i=0;i<8-k;i++) {
      if (op==XC_SHL) {
        z.v[i+k]|=y.v[i]<<r;
        if (r && i+k<7) z.v[i+k+1]|=y.v[i]>>(32-r);
      } else {
        z.v[i]|=y.v[i+k]>>r;
        if (r && i) z.v[i-1]|=y.v[i+k]<<(32-r);
      }
    }
    return z;
  }
  if (op==E_MOD) {
    /* All moduli in this study are positive and fit a limb. */
    unsigned m=index32(y);
    REQUIRE(m);
    uint64_t rem=0;
    for (unsigned i=8;i--;) rem=((rem<<32)|x.v[i])%m;
    return u32((unsigned)rem);
  }
  if (op==E_MUL) {
    for (unsigned i=0;i<8;i++) if (x.v[i]) {
      uint64_t carry=0;
      for (unsigned j=0;j<8-i;j++) {
        uint64_t t=(uint64_t)x.v[i]*y.v[j]+carry+z.v[i+j];
        z.v[i+j]=(uint32_t)t;
        carry=t>>32;
      }
    }
    return z;
  }
  if (op==E_EQ || op==E_LT || op==E_GT) {
    for (unsigned i=8;i--;) if (x.v[i]!=y.v[i])
      return u32(x.v[i]<y.v[i]?op==E_LT:op==E_GT);
    return u32(op==E_EQ);
  }
  REQUIRE(op==E_ADD || op==E_SUB || op==XC_AND);
  uint64_t carry=op==E_SUB;
  for (unsigned i=0;i<8;i++) {
    uint64_t t=carry+x.v[i]+(op==E_SUB?~y.v[i]:y.v[i]);
    z.v[i]=op==XC_AND?x.v[i]&y.v[i]:(uint32_t)t;
    carry=t>>32;
  }
  return z;
}

static uint8_t *span(Meter *m,XCResult *r,unsigned start,unsigned n) {
  REQUIRE(n && start<=EVM_MEMORY && n<=EVM_MEMORY-start);
  if (r->high<start+n) r->high=start+n;
  return m->memory+start;
}

static U256 pop(Meter *m) {
  REQUIRE(m->height);
  return m->stack[--m->height];
}

static void push_word(Meter *m,XCResult *r,U256 x) {
  REQUIRE(m->height<EVM_WORDS);
  m->stack[m->height++]=x;
  if (r->peak<m->height) r->peak=m->height;
}

int xc_run(const XCImage *image,const uint8_t *data,unsigned n,unsigned value,XCResult *r) {
  if (!image || !image->length || image->length>EVM_CODE || !data || n>XC_SIZE+1 || !r) return 0;
  Meter meter={0},*m=&meter;
  const uint8_t *code=image->code;
  unsigned pc=0;
  *r=(XCResult){0};
  while (pc<image->length && r->steps<image->steps) {
    r->pc=pc;
    if (++m->visits[pc]>image->visits[pc]) {
      fprintf(stderr,"visit bound exceeded at pc=%u visits=%u\n",pc,m->visits[pc]);
      return 0;
    }
    unsigned op=code[pc++],fee=3;
    r->steps++;
    if (op>=E_PUSH && op<=E_PUSH+32) {
      unsigned width=op-E_PUSH;
      REQUIRE(pc+width<=image->length);
      push_word(m,r,read_be(code+pc,width));
      pc+=width;
      if (!width) fee=2;
    } else if (op>=E_DUP && op<E_SWAP) {
      unsigned at=op-E_DUP+1;
      REQUIRE(m->height>=at);
      push_word(m,r,m->stack[m->height-at]);
    } else if (op>=E_SWAP && op<E_SWAP+16) {
      unsigned at=op-E_SWAP+1;
      REQUIRE(m->height>at);
      U256 t=m->stack[m->height-1];
      m->stack[m->height-1]=m->stack[m->height-1-at];
      m->stack[m->height-1-at]=t;
    } else switch (op) {
    case E_ZERO: push_word(m,r,binary(E_EQ,pop(m),u32(0))); break;
    case E_ADD: case E_SUB: case E_MUL: case E_MOD: case E_EQ: case E_GT:
    case E_LT: case E_SHR: case XC_SHL: case XC_AND: {
      U256 a=pop(m),b=pop(m);
      if (op==E_MUL || op==E_MOD) fee=5;
      push_word(m,r,binary(op,a,b));
      break;
    }
    case E_VALUE: fee=2; push_word(m,r,u32(value)); break;
    case E_SIZE: fee=2; push_word(m,r,u32(n)); break;
    case E_POP: fee=2; pop(m); break;
    case E_LOAD: {
      unsigned at=index32(pop(m));
      uint8_t buf[32]={0};
      if (at<n) memcpy(buf,data+at,n-at<32?n-at:32);
      push_word(m,r,read_be(buf,32));
      break;
    }
    case E_READ: {
      unsigned at=index32(pop(m));
      push_word(m,r,read_be(span(m,r,at,32),32));
      break;
    }
    case E_STORE: {
      unsigned at=index32(pop(m));
      store_be(span(m,r,at,32),pop(m));
      break;
    }
    case E_COPY: case XC_CODECOPY: {
      unsigned at=index32(pop(m)),from=index32(pop(m)),len=index32(pop(m));
      unsigned cap=op==E_COPY?n:image->length;
      REQUIRE(from<=cap && len<=cap-from);
      memcpy(span(m,r,at,len),(op==E_COPY?data:code)+from,len);
      fee=3+3*((len+31)/32);
      break;
    }
    case E_HASH: {
      unsigned at=index32(pop(m)),len=index32(pop(m));
      uint8_t hash[32];
      pv_keccak256(span(m,r,at,len),len,hash);
      push_word(m,r,read_be(hash,32));
      fee=30+6*((len+31)/32);
      break;
    }
    case E_LABEL: fee=1; break;
    case XC_JUMP: case E_BRANCH: {
      fee=op==XC_JUMP?8:10;
      unsigned target=index32(pop(m));
      REQUIRE(target<image->length && code[target]==E_LABEL && image->visits[target]);
      if (op==XC_JUMP || index32(binary(E_EQ,pop(m),u32(0)))==0) pc=target;
      break;
    }
    case E_RETURN: {
      unsigned at=index32(pop(m)),len=index32(pop(m));
      REQUIRE(len==1);
      r->result=*span(m,r,at,1);
      uint64_t expansion;
      REQUIRE(evm_memory(0,r->high,&expansion));
      r->gas+=expansion;
      return r->gas<=image->gas && r->peak<=image->peak && r->high<=image->memory;
    }
    default: return 0;
    }
    r->gas+=fee;
  }
  return 0;
}
