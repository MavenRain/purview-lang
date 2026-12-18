/* The current point is the left member of each antipodal pair. At
   the next level, normalize its sign according to the old index. */
static void query_index(void) {
  prefix_magic(); get(QUERY); inc(1280); left(64); plus(); lit(32); prefix_end();
  state_at16(); hash_bytes(48); right(224); mask(1023); set(J);
  assign(BASE,xf_pow(XP_G,(XP_P-1)/XP_N));
  get(J); set(EXPONENT); call(a.power,RETURN_POW);
  get(OUTPUT); lit(XP_G); fmul(); set(POINT);
}

static void fold_pair(int first) {
  get(POINT); set(BASE); assign(EXPONENT,XP_P-2);
  call(a.power,RETURN_POW);
  if (first) get(BETA);
  else { get(ROUND); inc(BETA+1); left(5); op(E_READ); }
  get(OUTPUT); mult(); normalize(); set(ODD);
  get(LO); lit(XP_P); left(128); inc(XP_P); plus(); get(HI); op(E_SWAP); op(E_SUB);
  get(ODD); extension_product();
  get(LO); get(HI); plus(); plus(); mul_by((XP_P+1)/2); normalize(); set(FOLDED);
  get(POINT); op(E_DUP); fmul(); set(POINT);
}

static void folds(void) {
  a.group=XC_FRI;
  fold_pair(1);
  Loop r=loop(ROUND,5);
    lit(512); get(ROUND); op(E_SHR); set(HALF);
    get(HALF); get(J); op(E_LT); op(E_ZERO); set(WHICH);
    get(HALF); get(J); op(E_MOD); set(J);
    get(POINT); get(WHICH); lit(XP_P-2); mult(); inc(1); fmul(); set(POINT);
    get(ROUND); inc(2); set(TREE);
    get(HALF); left(1); set(LEVEL);
    assign(LEAF_LEN,40);
    for (unsigned side=0;side<2;side++) {
      get(POSITION); inc(32); op(E_LOAD); unpack(); set(side?HI:LO);
      get(J);
      if (side) { get(HALF); plus(); }
      set(INDEX); call(a.path,RETURN_PATH);
    }
    get(WHICH); inc(LO); left(5); op(E_READ);
    get(FOLDED); op(E_EQ); must_true();
    fold_pair(0);
  end(r);
  assign(TEMP,0);
  Loop l=loop(I,9);
    get(TEMP); get(POINT); mult();
    get(I); left(3); lit(FINAL+64); op(E_SUB); op(E_LOAD); unpack();
    plus(); normalize(); set(TEMP);
  end(l);
  get(TEMP); get(FOLDED); op(E_EQ); must_true();
}
