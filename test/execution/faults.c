/* White-box comparison. Rebuild the entire transcript after introducing
   a fault. No alternate acceptance mode in the verifier or public API. */
#include "test.h"
#include "vectors.h"
#include "cancun.h"
#include "../../src/execution/prove.c"

static XCImage image;
static uint8_t input[XC_SIZE];

typedef enum {
  CLEAN, CELL, DEGREE, OTHER_INPUT, OTHER_DIGEST, OTHER_OUTPUT,
  ZERO_QUOTIENT, SKIP_FOLD, NONCANONICAL, BAD_Q, BAD_PAD,
  BAD_FOLD_WORD, BAD_FINAL_WORD, CHANGED_COEFFICIENT
} Fault;

static int test_bytes(void *context,uint8_t *b,size_t n) {
  uint32_t *seed=context;
  while (n--) {
    *seed=*seed*1664525u+1013904223u;
    *b++=(uint8_t)(*seed>>24);
  }
  return 1;
}

/* Commit to a noncanonical representative of one component at every
   point, but use canonical values for the subsequent arithmetic. */
static void aliases(XExt *v,unsigned n,int add) {
  for (unsigned i=0;i<n;i++) {
    if (add) { REQUIRE(v[i].b<XP_P); v[i].b+=XP_P; }
    else { REQUIRE(v[i].b>=XP_P); v[i].b-=XP_P; }
  }
}

static void attempt(const XProgram *record,Fault fault,unsigned row,unsigned column) {
  XOpening w={.y=23};
  for (unsigned i=0;i<32;i++) w.nonce[i]=(uint8_t)i;
  XClaim claim=expected(0),other=claim;
  if (fault==OTHER_INPUT) claim.x=++claim.observed;
  if (fault==OTHER_DIGEST) claim.commitment[7]++;
  if (fault==OTHER_OUTPUT) claim.answer[9]++;
  uint8_t statement[XP_STATEMENT];
  REQUIRE(xp_statement(record,&claim,statement,sizeof statement));
  Prover *p=calloc(1,sizeof *p);
  REQUIRE(p);
  uint32_t seed=1+row*1000+column+fault;
  p->random_bytes=test_bytes;
  p->context=&seed;
  REQUIRE(xp_trace(&other,&w,&p->trace));
  if (fault==CELL) p->trace.row[row].v[column]^=1;
  xp_header(p->encoded,1);
  absorb(p,0,statement,sizeof statement);
  REQUIRE(extend(p));
  if (fault==DEGREE) {
    /* Add X^64 (X^128-1). This agrees on every trace point but
       needs degree 192. An unshifted test below 576 would miss it. */
    XBase x=31,step=xf_pow(31,(XP_P-1)/XP_N);
    for (unsigned i=0;i<XP_N;i++,x=xf_mul(x,step)) {
      XBase d=xf_sub(xf_pow(x,192),xf_pow(x,64));
      XBase *a=p->extended[i].v+X_LEFT;
      *a=xf_add(*a,d);
    }
  }
  if (fault==NONCANONICAL)
    for (unsigned i=0;i<XP_N;i++) p->extended[i].v[column]+=XP_P;
  REQUIRE(commit(p,0));
  if (fault==NONCANONICAL)
    for (unsigned i=0;i<XP_N;i++) p->extended[i].v[column]-=XP_P;
  XExt alpha,gamma;
  REQUIRE(challenge(p,0,&alpha));
  /* For a false statement give the prover a valid quotient under
     the omitted condition. Only the reader uses the true public data. */
  REQUIRE(compose(p,&other,alpha));
  if (fault==ZERO_QUOTIENT) memset(p->quotient,0,sizeof p->quotient);
  if (fault==BAD_Q || fault==BAD_PAD) {
    XExt *target=fault==BAD_Q?p->quotient:p->blind;
    for (unsigned i=0;i<XP_BOUND;i++) {
      REQUIRE(draw(p,&p->blind[i].a));
      REQUIRE(draw(p,&p->blind[i].b));
    }
    xp_evaluate(p->blind,XP_N,XP_G);
    aliases(target,XP_N,1);
    REQUIRE(commit(p,1));
    aliases(target,XP_N,0);
  } else REQUIRE(blind_quotient(p));
  REQUIRE(challenge(p,1,&gamma));
  mix(p,gamma);
  XBase offset=31;
  for (unsigned round=0;round<XP_ROUNDS;round++) {
    XExt beta;
    REQUIRE(challenge(p,round+2,&beta));
    if (fault!=SKIP_FOLD || row!=round)
      xp_fold(layer(p,round),layer(p,round+1),XP_N>>round,offset,beta);
    offset=xf_mul(offset,offset);
    if (round+1<XP_ROUNDS) {
      int alias=fault==BAD_FOLD_WORD && row==round+1;
      if (alias) aliases(layer(p,row),XP_N>>row,1);
      REQUIRE(commit(p,round+2));
      if (alias) aliases(layer(p,row),XP_N>>row,0);
    }
  }
  int low=xp_finish(layer(p,XP_ROUNDS),offset);
  REQUIRE(low==(fault!=CELL && fault!=DEGREE));
  /* Keep authenticated openings even for a truncated final polynomial. */
  if (fault==NONCANONICAL)
    for (unsigned i=0;i<XP_N;i++) p->extended[i].v[column]+=XP_P;
  if (fault==BAD_Q) aliases(p->quotient,XP_N,1);
  if (fault==BAD_PAD) aliases(p->blind,XP_N,1);
  if (fault==BAD_FOLD_WORD) aliases(layer(p,row),XP_N>>row,1);
  XExt *last=layer(p,XP_ROUNDS)+XP_FINAL-1;
  if (fault==BAD_FINAL_WORD) last->b+=XP_P;
  if (fault==CHANGED_COEFFICIENT) last->a=xf_add(last->a,1);
  REQUIRE(publish(p));
  int accepted=xp_verify(record,&claim,statement,sizeof statement,p->encoded,sizeof p->encoded);
  XCResult r;
  memcpy(input+XC_STMT,statement,XP_STATEMENT);
  memcpy(input+XC_PROOF,p->encoded,XP_PROOF);
  pv_keccak256(statement,XP_STATEMENT,input);
  REQUIRE(xc_run(&image,input,XC_SIZE,0,&r) && r.result==(unsigned)accepted);
  if (accepted!=(fault==CLEAN))
    fprintf(stderr,"fault=%u row=%u column=%u low=%d accepted=%d\n",
            (unsigned)fault,row,column,low,accepted);
  REQUIRE(accepted==(fault==CLEAN));
  free(p);
}

int main(int argc,char **argv) {
  if (argc!=2) return 2;
  XProgram record;
  FILE *f=fopen(argv[1],"rb");
  REQUIRE(f && !fseek(f,64,SEEK_SET));
  REQUIRE(fread(record.bytes,1,XP_PROGRAM,f)==XP_PROGRAM && !fclose(f));
  REQUIRE(xc_build(&image,&record));
  attempt(&record,CLEAN,0,0);
  const unsigned cells[][2]={
    {0,X_REG0},{3,X_RIGHT},{12,X_BITS},{45,X_SHA+1},{64,X_FEED},
    {65,X_A},{66,X_OP},{66,X_REG1},{67,X_CARRY},{67,X_HALT},
    {85,X_PAYLOAD},{126,X_LENGTH}
  };
  for (unsigned i=0;i<sizeof cells/sizeof *cells;i++)
    attempt(&record,CELL,cells[i][0],cells[i][1]);
  attempt(&record,DEGREE,0,0);
  attempt(&record,OTHER_INPUT,0,0);
  attempt(&record,OTHER_DIGEST,0,0);
  attempt(&record,OTHER_OUTPUT,0,0);
  attempt(&record,ZERO_QUOTIENT,0,0);
  for (unsigned i=0;i<XP_ROUNDS;i++) attempt(&record,SKIP_FOLD,i,0);
  attempt(&record,NONCANONICAL,0,X_LEFT);
  attempt(&record,BAD_Q,0,0);
  attempt(&record,BAD_PAD,0,0);
  for (unsigned i=1;i<XP_ROUNDS;i++) attempt(&record,BAD_FOLD_WORD,i,0);
  attempt(&record,BAD_FINAL_WORD,0,0);
  attempt(&record,CHANGED_COEFFICIENT,0,0);
  puts("execution: C and Cancun accepted 1 rebuild, refused 33 rebuilt counterexamples");
  return 0;
}
