/* Shared accumulator order is the literal constraint order in air.c.
   Row fields come from the authenticated calldata, never an EVM trace
   reconstructed from private input. */
enum { NEXT_ROW=XP_ROW_PATH/4 };

static void current(unsigned col) { get(ROW); inc(4*col); load32(); }
static void indexed(unsigned col,unsigned reg,unsigned stride) {
  get(reg); mul_by(4*stride); inc(4*col); get(ROW); plus();
}
static void field(unsigned col) { indexed(col,I,1); load32(); }
static void half_field(unsigned col) { indexed(col,T,1); load32(); }
static void schedule_word(unsigned col) {
  indexed(col,I,2); get(T); left(2); plus(); load32();
}
static void pack_bits(unsigned width) {
  set(PACK_AT); assign(COUNT,width);
  a.packs+=a.weight;
  a.pack_bits+=a.weight*width;
  call(a.pack,RETURN_PACK);
  get(PACKED);
}
static void pack_routine(void) {
  begin(a.pack,a.packs,XC_AIR);
  assign(PACKED,0); assign(DIGIT,0);
  a.weight=a.pack_bits;
  unsigned more=label();
  mark(more);
  get(PACK_AT); load32(); get(DIGIT); op(XC_SHL); get(PACKED); plus(); set(PACKED);
  bump(PACK_AT,4); bump(DIGIT,1);
  get(DIGIT); get(COUNT); op(E_GT); branch(more);
  a.weight=a.packs;
  get(PACKED); reduce(); set(PACKED);
  back(RETURN_PACK);
}
static void limb_bits(unsigned col) {
  indexed(col,T,16); pack_bits(16);
}
static void state_bits(unsigned col) {
  indexed(col,I,32); get(T); left(6); plus(); pack_bits(16);
}

static void start_sum(unsigned table_start) {
  assign(PTR,table_start);
  assign(ACC,0);
}
static void term(void) {
  get(PTR); op(E_READ); unpack(); mult(); get(ACC); plus(); set(ACC);
  bump(PTR,8);
}
static void finish_sum(unsigned end_at) {
  get(PTR); lit(end_at); op(E_EQ); must_true();
  get(ACC); normalize();
}

/* Each residual is reduced before multiplying by a packed coefficient. */
static void selected(unsigned selector) {
  get(selector); fmul(); term();
}
static void unchanged(unsigned active) {
  /* Before, after, replacement on the stack. */
  set(W0); set(W1); set(OLD);
  get(W1); get(OLD); fsub(); get(EDGE); fmul();
  get(W0); get(OLD); fsub(); get(active); fmul();
  fsub(); term();
}
/* Four or eight adjacent terms with row address, coefficient address
   and unreduced accumulator on the stack. Preserve the exact residual
   order. The scalar is canonical or the reduced product t(t+p-1). */
static void dot(unsigned at,unsigned count,int bit) {
  unsigned stride=count%8?4:8;
  REQUIRE(count && count%stride==0);
  get(ROW); inc(at*4); get(PTR); get(ACC);
  Loop l=loop(I,count/stride);
    for (unsigned i=0;i<stride;i++) {
      op(E_DUP+2); inc(4*i); load32();
      if (bit) { op(E_DUP); inc(XP_P-1); fmul(); }
      op(E_DUP+2); inc(8*i); op(E_READ); unpack(); mult(); plus();
    }
    op(E_SWAP); inc(8*stride); op(E_SWAP);
    op(E_SWAP+1); inc(4*stride); op(E_SWAP+1);
  end(l);
  set(ACC); set(PTR); op(E_POP);
}
static void bit_range(unsigned at,unsigned count) {
  dot(at,count,1);
}

static void gather(unsigned reg,unsigned n,unsigned cmp) {
  get(SELECT_INDEX); lit(n); op(cmp); get(SELECTOR); mult(); get(reg); fadd(); set(reg);
}
/* At u = x / omega^i the ith selector is
   (1+u)(1+u^2)...(1+u^64)/128. Leave the running pair on stack.
   For one fixed point also save u^128-1 = x^128-1. */
static void geometric(int save_z) {
  op(E_DUP); inc(1);
  for (unsigned i=0;i<6;i++) {
    op(E_SWAP); op(E_DUP); fmul();
    op(E_DUP); inc(1); op(E_SWAP); op(E_SWAP+1); fmul();
  }
  op(E_SWAP);
  if (save_z) { op(E_DUP); fmul(); lit(1); fsub(); set(Z); }
  else op(E_POP);
  lit(XP_P-(XP_P-1)/128); fmul();
}

static void selectors(void) {
  for (unsigned i=S0;i<=K1;i++) assign(i,0);
  get(X); set(SELECT_POWER);
  Loop l=loop(SELECT_INDEX,64);
    get(SELECT_POWER); geometric(0); set(SELECTOR);
    gather(S0,0,E_EQ);
    get(ACTIVE); get(SELECTOR); fadd(); set(ACTIVE);
    gather(EXPAND,48,E_GT);
    get(SELECT_INDEX); left(2); inc(CONSTANTS); op(E_READ); right(224); set(TEMP);
    for (unsigned j=0;j<2;j++) {
      get(TEMP); if (j) right(16); else mask(65535);
      get(SELECTOR); mult(); get(K0+j); fadd(); set(K0+j);
    }
    get(SELECT_POWER); lit(xf_pow(31,(XP_P-1)-(XP_P-1)/128)); fmul(); set(SELECT_POWER);
  end(l);
  /* Only four more individual rows are needed. On every point the
     sum of the 128 selectors is one, so the halt sum is a complement. */
  const unsigned positions[]={64,65,66,127};
  for (unsigned i=0;i<4;i++) {
    uint32_t exponent=(XP_P-1)-((XP_P-1)/128)*positions[i];
    get(X); lit(xf_pow(31,exponent)); fmul(); geometric(!i); set(S64+i);
  }
  lit(1); get(ACTIVE); get(S64); plus(); get(S65); plus(); get(S66); fadd(); fsub();
  set(HALTED);
  lit(1); get(S127); fsub(); set(EDGE);
  get(Z); op(E_ZERO); fail_if();
}
static void extract_half(void) {
  get(T); left(4); op(E_SHR); mask(65535);
}
static void shift_words(void) {
  half_field(X_WORD+2); limb_bits(X_BITS); fsub(); term();
  half_field(X_WORD+28); limb_bits(X_BITS+32); fsub(); term();
  Loop l=loop(I,16);
    unsigned skip=label(),shift=label(),use_hi=label(),use_lo=label(),emit_word=label();
    lit(2); get(I); op(E_LT); lit(9); get(I); op(E_GT); plus(); op(E_ZERO); branch(skip);
    get(I); lit(10); op(E_EQ); branch(use_hi);
    get(I); lit(11); op(E_EQ); branch(use_lo);
    get(I); left(2); inc(BLOCK); op(E_READ); right(224); extract_half(); set(TEMP);
    jump(emit_word);
    mark(use_hi); half_field(X_RIGHT+2); set(TEMP); jump(emit_word);
    mark(use_lo); half_field(X_RIGHT); set(TEMP);
    mark(emit_word);
    schedule_word(X_WORD); get(TEMP); fsub(); selected(S0);
    mark(skip);
    get(I); lit(15); op(E_EQ); branch(shift);
    schedule_word(X_WORD); schedule_word(NEXT_ROW+X_WORD);
    schedule_word(X_WORD+2); unchanged(ACTIVE);
    mark(shift);
  end(l);
}

static void rotate_bit(unsigned col,unsigned offset,int shift) {
  get(LAST); inc(offset);
  if (shift) { op(E_DUP); lit(32); op(E_GT); op(E_SWAP); }
  mask(31); left(2); inc(4*col); get(ROW); plus(); load32();
  if (shift) mult();
}
static void xor_bits(void) {
  op(E_DUP+1); op(E_DUP+1); fmul(); left(1); reduce();
  op(E_SWAP+1); plus(); op(E_SWAP); fsub();
}
static void weighted_bit(unsigned reg) {
  get(I); op(XC_SHL); get(reg); fadd(); set(reg);
}
static void sigma_bits(unsigned reg,unsigned col,unsigned m,unsigned n,unsigned k,int shift) {
  rotate_bit(col,m,0); rotate_bit(col,n,0); xor_bits();
  rotate_bit(col,k,shift); xor_bits(); weighted_bit(reg);
}

static void rounds(void) {
  for (unsigned i=SIG0;i<=MAJORITY;i++) assign(i,0);
  Loop l=loop(I,16);
    get(T); left(4); get(I); plus(); set(LAST);
    sigma_bits(SMALL0,X_BITS,7,18,3,1);
    sigma_bits(SMALL1,X_BITS+32,17,19,10,1);
    sigma_bits(SIG0,X_STATE,2,13,22,0);
    sigma_bits(SIG1,X_STATE+128,6,11,25,0);
    rotate_bit(X_STATE+192,0,0);
    rotate_bit(X_STATE+160,0,0); op(E_DUP+1); fsub();
    rotate_bit(X_STATE+128,0,0); fmul(); fadd(); weighted_bit(CHOOSE);
    rotate_bit(X_STATE,0,0); rotate_bit(X_STATE+32,0,0);
    op(E_DUP+1); op(E_DUP+1); fmul(); op(E_SWAP+1);
    xor_bits(); rotate_bit(X_STATE+64,0,0); fmul(); fadd(); weighted_bit(MAJORITY);
  end(l);
}

static void carry(unsigned col,unsigned width) {
  get(ROW); inc(4*col); pack_bits(width); get(T); mult(); fadd();
  indexed(col,T,width); pack_bits(width); left(16); reduce(); fsub();
}
static void advance(void) {
  half_field(X_WORD); half_field(X_WORD+18); plus();
  get(SMALL0); plus(); get(SMALL1); fadd();
  carry(X_SHA+12,2); get(EXPAND); fmul(); set(TEMP);
  half_field(NEXT_ROW+X_WORD+30); half_field(X_WORD+30); fsub(); get(EDGE); fmul();
  half_field(X_WORD+30); get(ACTIVE); fmul(); fadd(); get(TEMP); fsub(); term();
  limb_bits(X_STATE+224); get(T); inc(K0); left(5); op(E_READ); plus();
  half_field(X_WORD); plus(); get(SIG1); plus(); get(CHOOSE); fadd(); set(TEMP);
  get(TEMP); get(SIG0); plus(); get(MAJORITY); fadd(); carry(X_SHA,3); set(NEW_A);
  get(TEMP); limb_bits(X_STATE+96); fadd(); carry(X_SHA+6,3); set(NEW_E);
}

static void hash_state(void) {
  Loop l=loop(I,8);
    state_bits(X_STATE); set(R0);
    get(I); left(2); inc(INITIAL); op(E_READ); right(224); extract_half(); set(R1);
    unsigned first=label(),fourth=label(),ready=label();
    get(I); op(E_ZERO); branch(first);
    get(I); lit(4); op(E_EQ); branch(fourth);
    indexed(X_STATE,I,32); lit(128); op(E_SWAP); op(E_SUB);
    get(T); left(6); plus(); pack_bits(16); set(NEXT); jump(ready);
    mark(first); get(NEW_A); set(NEXT); jump(ready);
    mark(fourth); get(NEW_E); set(NEXT);
    mark(ready);
    get(R0); get(R1); fsub(); selected(S0);
    get(R0); state_bits(NEXT_ROW+X_STATE); get(NEXT); unchanged(ACTIVE);
    get(R0); get(R1); plus(); indexed(X_FEED,I,2); load32(); get(T); mult(); fadd();
    schedule_word(X_FEED); left(16); reduce(); fsub();
    get(I); left(2); inc(XC_STMT+630); load32(); extract_half(); fsub(); selected(S64);
  end(l);
}

static void sha_constraints(void) {
  bit_range(X_STATE,256);
  bit_range(X_BITS,96);
  Loop l=loop(I,16);
    lit(1); get(ACTIVE); get(EXPAND); fsub();
    get(I); lit(12); op(E_GT); mult(); get(EXPAND); fadd(); fsub();
    field(X_SHA); fmul(); term();
    lit(1); get(S64); fsub(); field(X_FEED); fmul(); term();
  end(l);
  Loop t=loop(T,2);
    shift_words();
    rounds();
    advance();
    hash_state();
  end(t);
}

static void machine_constraints(void) {
  current(X_PC); get(S65); get(S66); left(1); plus(); get(HALTED); mul_by(3); fadd();
  fsub(); term();
  current(X_OP); get(S66); mul_by(14); reduce(); fsub(); term();
  current(X_A); get(S65); fsub(); term();
  current(X_B); get(S66); fsub(); term();
  current(X_HALT); get(HALTED); fsub(); term();
  current(X_STATUS); term();
  bit_range(X_SUM,68);
  Loop t=loop(T,4);
    half_field(X_LEFT);
    lit(XC_STMT+622); op(E_LOAD); right(192); extract_half(); fsub(); selected(S0);
    half_field(NEXT_ROW+X_LEFT); half_field(X_LEFT); fsub(); selected(EDGE);
    half_field(NEXT_ROW+X_RIGHT); half_field(X_RIGHT); fsub(); selected(EDGE);
    half_field(X_REG0); selected(S0);
    half_field(X_REG1); selected(S0);
    half_field(X_REG0); half_field(NEXT_ROW+X_REG0); half_field(X_LEFT); unchanged(S64);
    half_field(X_REG1); half_field(NEXT_ROW+X_REG1); half_field(X_RIGHT); unchanged(S65);
    limb_bits(X_SUM); set(R0); limb_bits(NEXT_ROW+X_SUM); set(R1);
    half_field(X_CARRY); set(C0); half_field(NEXT_ROW+X_CARRY); set(C1);
    get(R0); selected(S0); get(C0); selected(S0);
    get(R0); get(R1); half_field(X_REG0); half_field(X_REG1); plus();
    half_field(NEXT_ROW+X_CARRY-1);
    get(T); op(E_ZERO); op(E_ZERO); mult(); fadd();
    get(C1); left(16); reduce(); fsub(); unchanged(S66);
    get(EDGE); get(S66); fsub(); get(C1); get(C0); fsub(); fmul(); term();
    half_field(X_PAYLOAD); current(X_SOME); get(R0); fmul(); fsub(); term();
    half_field(X_PAYLOAD);
    lit(XC_STMT+665); op(E_LOAD); right(192); extract_half(); fsub(); selected(S127);
  end(t);
  current(X_SOME); get(HALTED); lit(1); current(X_CARRY+3); fsub(); fmul(); fsub(); term();
  current(X_LENGTH); get(HALTED); left(1); current(X_SOME); left(3); fadd(); fsub(); term();
  current(X_LENGTH); lit(XC_STMT+662); op(E_LOAD); right(248); fsub(); selected(S127);
  current(X_SOME); lit(XC_STMT+664); op(E_LOAD); right(248); fsub(); selected(S127);
  current(X_STATUS); lit(XC_STMT+663); op(E_LOAD); right(248); fsub(); selected(S127);
}

static void composition(void) {
  a.group=XC_AIR;
  Loop d=loop(SIDE,2);
    get(PAIR_AT); get(SIDE); mul_by(2*XP_ROW_PATH); plus(); set(ROW);
    get(PAIR_AT); inc(4*XP_ROW_PATH); get(SIDE); mul_by(XP_PAIR_PATH); plus(); set(VALUES);
    get(POINT); get(SIDE); mul_by(XP_P-2); inc(1); fmul(); set(X);
    selectors();
    start_sum(ALPHAS);
    sha_constraints();
    machine_constraints();
    finish_sum(GAMMAS);
    get(VALUES); op(E_LOAD); unpack(); op(E_DUP); set(Q);
    get(Z); mult(); normalize(); op(E_EQ); must_true();
    get(VALUES); inc(8); op(E_LOAD); unpack(); set(B);
    start_sum(GAMMAS);
    dot(0,XP_WIDTH,0);
    finish_sum(GAMMAS+8*XP_WIDTH);
    get(Z); inc(1); op(E_DUP); op(E_DUP); fmul(); fmul();
    get(SHIFT); mult(); inc(1); normalize(); extension_product();
    get(GAMMA); extension_product(); get(Q); plus();
    get(GAMMA); extension_product(); get(B); plus(); normalize();
    get(SIDE); inc(LO); left(5); op(E_STORE);
  end(d);
}
