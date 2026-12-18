/* Validate and consume the same off-chain profile in the test EVM.
   The first calldata word must come from the trusted caller. */
static void framing(const uint8_t *pub) {
  uint8_t digest[32],header[XP_HEADER];
  op(E_VALUE); fail_if();
  op(E_SIZE); lit(XC_SIZE); op(E_EQ); must_true();
  copy_from(XC_STMT,0,XP_STATEMENT);
  hash_bytes(XP_STATEMENT); lit(0); op(E_LOAD); op(E_EQ); must_true();
  pv_keccak256(pub,550,digest);
  hash_bytes(550); word32(digest); op(E_EQ); must_true();
  lit(XC_STMT+550); op(E_LOAD); op(E_ZERO); fail_if();
  lit(XC_STMT+582); op(E_LOAD); op(E_ZERO); fail_if();
  lit(XC_STMT+663); op(E_LOAD); right(248); fail_if();
  lit(XC_STMT+664); op(E_LOAD); right(248); set(TEMP);
  get(TEMP); lit(1); op(E_LT); fail_if();
  get(TEMP); mul_by(8); inc(2);
  lit(XC_STMT+662); op(E_LOAD); right(248); op(E_EQ); must_true();
  lit(XC_STMT+665); op(E_LOAD); right(192);
  get(TEMP); op(E_ZERO); mult(); fail_if();
  xp_header(header,1);
  for (unsigned i=0;i<64;i+=32) {
    lit(XC_PROOF+i); op(E_LOAD); word32(header+i); op(E_EQ); must_true();
  }
  for (unsigned i=0;i<18;i++) {
    lit(XP_P); read32(FINAL+4*i); op(E_LT); must_true();
  }
}

static void coin_routine(void) {
  begin(a.coin,8,XC_TRANSCRIPT);
  unsigned found=label();
  Loop l=loop(ATTEMPT,64);
    prefix_magic(); get(DOMAIN); left(64); plus();
    get(ATTEMPT); left(32); inc(32); prefix_end();
    state_at16(); hash_bytes(48); set(HASH);
    get(HASH); right(224); mask(0x7fffffff); set(U);
    get(HASH); right(192); mask(0x7fffffff); set(V);
    lit(XP_P); get(U); op(E_LT);
    lit(XP_P); get(V); op(E_LT); mult(); get(V); mult();
    branch(found);
  end(l);
  jump(a.reject);
  mark(found);
  get(U); get(V); left(128); plus(); set(COIN);
  back(RETURN_COIN);
}

static void draw(unsigned i,unsigned dst) {
  assign(DOMAIN,1024+i);
  call(a.coin,RETURN_COIN);
  get(COIN); set(dst);
}
static void absorb(unsigned step,unsigned at,unsigned len) {
  unpack_hash(768+step,32+len);
  state_at16();
  copy_from(at,48,len);
  hash_bytes(48+len); set(TRANSCRIPT);
}
static void transcript(void) {
  a.group=XC_TRANSCRIPT;
  absorb(0,XC_STMT,XP_STATEMENT);
  absorb(1,XC_PROOF,96);
  draw(0,ALPHA);
  for (unsigned i=0;i<6;i++) {
    absorb(i+2,ROOTS+32*(i+1),32);
    if (!i) draw(1,GAMMA);
    draw(i+2,BETA+i);
  }
  absorb(8,FINAL,72);
  a.group=XC_FIELD;
  table(ALPHAS,XP_CONSTRAINTS,ALPHA);
  table(GAMMAS,XP_WIDTH,GAMMA);
  get(POWER); set(SHIFT);
}

/* All 16 openings per query call the same code. Tree, level and
   length are determined by the call sites. Index is reduced there. */
static void path_routine(void) {
  unsigned calls=16*XP_QUERIES;
  begin(a.path,calls,XC_PATH);
  prefix_magic(); get(TREE); inc(256); left(64); plus();
  get(INDEX); left(32); get(LEAF_LEN); plus(); prefix_end();
  get(LEAF_LEN); get(POSITION); lit(16);
  instruction(E_COPY,3,0,3+3*61);
  get(LEAF_LEN); inc(16); lit(0);
  instruction(E_HASH,2,1,30+6*62); set(HASH);

  get(POSITION); inc(32); set(SCANNED);
  get(POSITION); get(LEAF_LEN); plus(); set(POSITION);
  unsigned scan=label(),small=label(),checked=label();
  /* Check every word. Only the fixed trace payload is 480 words.
     Its 60 blocks of eight can share a calldata offset. */
  get(TREE); branch(small);
  a.weight=4*XP_QUERIES;
  get(SCANNED);
  Loop blocks=loop(I,XP_WIDTH/8);
    for (unsigned i=0;i<8;i++) {
      lit(XP_P); op(E_DUP+1); inc(4*i); load32(); op(E_LT); must_true();
    }
    inc(32);
  end(blocks);
  op(E_POP);
  jump(checked);
  a.weight=12*XP_QUERIES;
  mark(small);
  a.weight=XP_QUERIES*(2*4+10*2);
  mark(scan);
  lit(XP_P); get(SCANNED); load32(); op(E_LT); must_true();
  bump(SCANNED,4);
  get(POSITION); get(SCANNED); op(E_LT); branch(scan);
  a.weight=calls;
  mark(checked);

  get(LEVEL); get(INDEX); plus(); set(HEAP);
  unsigned parent=label();
  a.weight=XP_QUERIES*(6*11+2*(10+9+8+7+6));
  mark(parent);
  prefix_magic(); get(TREE); inc(512); left(64); plus();
  get(HEAP); right(1); left(32); inc(64); prefix_end();
  get(HASH); get(HEAP); mask(1); left(5); inc(16); op(E_STORE);
  get(POSITION); op(E_LOAD); get(HEAP); mask(1); op(E_ZERO); left(5); inc(16); op(E_STORE);
  hash_bytes(80); set(HASH);
  bump(POSITION,32);
  get(HEAP); right(1); op(E_DUP); set(HEAP); lit(1); op(E_LT); branch(parent);
  a.weight=calls;
  get(TREE); left(5); inc(ROOTS); op(E_LOAD); get(HASH); op(E_EQ); must_true();
  back(RETURN_PATH);
}

static void path(unsigned tree,unsigned offset,int step) {
  unsigned leaves=tree<2?2048:2048u>>(tree-1);
  assign(TREE,tree); assign(LEVEL,leaves);
  assign(LEAF_LEN,tree==0?1952:tree==1?48:40);
  get(J); inc(offset);
  if (step) { inc(16); mask(2047); }
  set(INDEX);
  call(a.path,RETURN_PATH);
}

static void first_pairs(void) {
  get(POSITION); inc(32); set(PAIR_AT);
  path(0,0,0); path(0,0,1); path(0,1024,0); path(0,1024,1);
  path(1,0,0); path(1,1024,0);
}
