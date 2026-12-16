#include "model.h"

static const V a={{'a'},1},ab={{'a','b'},2},b={{'b'},1},c={{'c'},1};
static const V red={{'r'},1},blue={{'b'},1},blank={{0},0};
static void receiver(V *v) {
  num(v,4); pair8(v,&a,&red); pair8(v,&ab,&red);
  pair8(v,&b,&red); pair8(v,&c,&red);
}
static void target(V *v) { num(v,2); pair8(v,&ab,&blue); pair8(v,&c,&blue); }
static void page(V *w) {
  tagged8(w,MERKLE); present(w,&ab); num(w,1); pair8(w,&ab,&blue);
  boundary(w,MERKLE,&a,NULL); boundary(w,MERKLE,&ab,&blue);
  num(w,1); pair8(w,&c,&blue); num(w,0);
}
static void covered(V *v,const V *lo,const V *hi) {
  tagged8(v,0); octet(v,MERKLE); present(v,lo); present(v,hi);
}
static void interval_cases(void) {
  V in,out,w,h,keys[2]={ab,c},values[2]={blue,blue};
  reference_root(MERKLE,keys,values,2,&h);
  tagged8(&in,MERKLE); query8(&in,&a,&c,1); target(&in);
  page(&w); tagged8(&out,0); join(&out,&w); OK(GEN_RANGE,in,out);
  trust(&in,MERKLE,&h); query8(&in,&a,&c,1); receiver(&in);
  unsigned pos=in.n;
  join(&in,&w);
  covered(&out,&a,&ab); num(&out,1); pair8(&out,&ab,&blue);
  num(&out,3); pair8(&out,&ab,&blue); pair8(&out,&b,&red); pair8(&out,&c,&red);
  next8(&out,&ab,&c); OK(READ_RANGE,in,out);
  for (unsigned i=0;i<in.n;i++) {
    V prefix=in; prefix.n=i; BAD(READ_RANGE,prefix);
  }
  octet(&in,0); BAD(READ_RANGE,in); in.n--;
  in.p[2]^=1; STATUS(READ_RANGE,in,WRONG_HASH); in.p[2]^=1;
  in.p[pos]=ETH; STATUS(READ_RANGE,in,WRONG_MODE); in.p[pos]=MERKLE;
  in.p[pos+1+11+8+10+8]^=1;
  STATUS(READ_RANGE,in,INVALID_PAGE);
  in.p[pos+1+11+8+10+8]^=1;
  /* A bounded left edge is mandatory even when it proves absence. */
  in.n=pos; octet(&in,MERKLE); present(&in,&ab); num(&in,1); pair8(&in,&ab,&blue);
  octet(&in,0); boundary(&in,MERKLE,&ab,&blue);
  num(&in,1); pair8(&in,&c,&blue); num(&in,0);
  STATUS(READ_RANGE,in,INVALID_PAGE);
  /* The old page cannot certify the larger interval. */
  in.n=pos; octet(&in,MERKLE); present(&in,&c); num(&in,1); pair8(&in,&ab,&blue);
  boundary(&in,MERKLE,&a,NULL); boundary(&in,MERKLE,&c,NULL);
  num(&in,0); num(&in,0); STATUS(READ_RANGE,in,WRONG_HASH);
  trust(&in,MERKLE,&h); query8(&in,&a,&c,0); receiver(&in); join(&in,&w);
  STATUS(READ_RANGE,in,INVALID_PAGE);
  tagged8(&in,MERKLE); query8(&in,&c,&a,-1); target(&in);
  STATUS(GEN_RANGE,in,INVALID_PAGE);
  tagged8(&in,MERKLE); query8(&in,NULL,NULL,-1); num(&in,0);
  STATUS(GEN_RANGE,in,EMPTY_RANGE);
  /* No item, two absent endpoints, a real nonempty exterior. */
  tagged8(&in,MERKLE); query8(&in,&b,&b,1); target(&in);
  tagged8(&w,MERKLE); present(&w,&b); num(&w,0);
  boundary(&w,MERKLE,&b,NULL); boundary(&w,MERKLE,&b,NULL);
  target(&w); num(&w,0); tagged8(&out,0); join(&out,&w); OK(GEN_RANGE,in,out);
  trust(&in,MERKLE,&h); query8(&in,&b,&b,1); receiver(&in); join(&in,&w);
  covered(&out,&b,&b); num(&out,0); num(&out,3);
  pair8(&out,&a,&red); pair8(&out,&ab,&red); pair8(&out,&c,&red);
  next8(&out,NULL,NULL); OK(READ_RANGE,in,out);
  /* The optional MerkleDB empty root is explicit. */
  trust(&in,MERKLE,NULL); query8(&in,&b,&b,1); receiver(&in);
  octet(&in,MERKLE); present(&in,&b); num(&in,0);
  boundary(&in,MERKLE,&b,NULL); boundary(&in,MERKLE,&b,NULL);
  num(&in,0); num(&in,0); OK(READ_RANGE,in,out);
}
static void changes(void) {
  V in,out,w,h;
  reference_root(MERKLE,&c,&blue,1,&h);
  tagged8(&in,MERKLE); query8(&in,NULL,NULL,1);
  unsigned pos=in.n;
  octet(&in,0); octet(&in,0); STATUS(GEN_CHANGES,in,NO_END);
  in.n=pos; octet(&in,1); num(&in,0); octet(&in,0); STATUS(GEN_CHANGES,in,NO_START);
  in.n=pos; octet(&in,1); num(&in,1); pair8(&in,&c,&blue);
  octet(&in,1); num(&in,2); pair8(&in,&a,&red); pair8(&in,&c,&red);
  tagged8(&w,MERKLE); present(&w,&a); num(&w,1); field8(&w,&a); octet(&w,0);
  octet(&w,0); boundary(&w,MERKLE,&a,NULL);
  num(&w,1); pair8(&w,&c,&blue); num(&w,0);
  tagged8(&out,0); join(&out,&w); OK(GEN_CHANGES,in,out);
  trust(&in,MERKLE,&h); query8(&in,NULL,NULL,1); pos=in.n; join(&in,&w);
  covered(&out,NULL,&a); OK(CHECK_SHAPE8,in,out);
  in.n=pos; receiver(&in); pos=in.n; join(&in,&w);
  num(&out,1); field8(&out,&a); octet(&out,0);
  num(&out,3); pair8(&out,&ab,&red); pair8(&out,&b,&red); pair8(&out,&c,&red);
  next8(&out,&a,NULL); OK(READ_CHANGES,in,out);
  /* The change codec accepts just one-bit delete/put tags. */
  in.p[pos+1+10+8+9]=2; BAD(READ_CHANGES,in);
  trust(&in,MERKLE,&h); query8(&in,NULL,NULL,-1);
  pos=in.n;
  tagged8(&w,MERKLE); octet(&w,0); num(&w,0); octet(&w,0); octet(&w,0);
  num(&w,0); num(&w,0); join(&in,&w);
  covered(&out,NULL,NULL); OK(CHECK_SHAPE8,in,out);
  /* No boundary authenticates the whole candidate, even for zero edits. */
  in.n=pos; receiver(&in); join(&in,&w); STATUS(READ_CHANGES,in,WRONG_HASH);
  in.n=pos; num(&in,1); pair8(&in,&c,&blue); join(&in,&w);
  num(&out,0); num(&out,1); pair8(&out,&c,&blue); next8(&out,NULL,NULL);
  OK(READ_CHANGES,in,out);
  /* A redundant point put is legal. No witness of minimality is needed. */
  in.n=pos; num(&in,1); pair8(&in,&c,&blue);
  octet(&in,MERKLE); octet(&in,0); num(&in,1); field8(&in,&c); present(&in,&blue);
  octet(&in,0); octet(&in,0); num(&in,0); num(&in,0);
  covered(&out,NULL,NULL); num(&out,1); field8(&out,&c); present(&out,&blue);
  num(&out,1); pair8(&out,&c,&blue); next8(&out,NULL,NULL); OK(READ_CHANGES,in,out);
  in.n=pos; num(&in,1); pair8(&in,&c,&red);
  octet(&in,MERKLE); octet(&in,0); num(&in,0); octet(&in,0); octet(&in,0);
  num(&in,1); pair8(&in,&c,&blue); num(&in,0); STATUS(READ_CHANGES,in,INVALID_PAGE);
}
static void malformed(void) {
  V in,h;
  reference_root(MERKLE,&a,&blank,1,&h);
  for (int change=0;change<=1;change++) for (int i=0;i<3;i++) {
    trust(&in,MERKLE,&h); query8(&in,&a,&b,3); num(&in,0);
    octet(&in,MERKLE); present(&in,&b); num(&in,2);
    field8(&in,i==1?&b:&a); if (change) octet(&in,1); field8(&in,&blank);
    field8(&in,i==2?&c:&a); if (change) octet(&in,1); field8(&in,&blank);
    boundary(&in,MERKLE,&a,&blank); boundary(&in,MERKLE,&b,NULL);
    num(&in,0); num(&in,0);
    unsigned op=change?READ_CHANGES:READ_RANGE;
    if (i==2) STATUS(op,in,INVALID_PAGE); else BAD(op,in);
  }
}
static void long_cursor(void) {
  V in,out,w,h,k={{0},1024},keys[2],vals[2]={blank,blue};
  memset(k.p,'a',k.n); keys[0]=k; keys[1]=c;
  reference_root(MERKLE,keys,vals,2,&h);
  trust(&in,MERKLE,&h); query8(&in,NULL,&c,1); num(&in,0);
  tagged8(&w,MERKLE); present(&w,&k); num(&w,1); pair8(&w,&k,&blank);
  octet(&w,0); boundary(&w,MERKLE,&k,&blank);
  num(&w,1); pair8(&w,&c,&blue); num(&w,0); join(&in,&w);
  covered(&out,NULL,&k); num(&out,1); pair8(&out,&k,&blank);
  num(&out,1); pair8(&out,&k,&blank); next8(&out,&k,&c);
  OK(READ_RANGE,in,out);
  octet(&k,0);
  tagged8(&in,MERKLE); query8(&in,&k,&c,2); num(&in,1); pair8(&in,&c,&blue);
  tagged8(&out,0); octet(&out,MERKLE); present(&out,&c);
  num(&out,1); pair8(&out,&c,&blue);
  boundary(&out,MERKLE,&k,NULL); boundary(&out,MERKLE,&c,&blue);
  num(&out,0); num(&out,0); OK(GEN_RANGE,in,out);
}
/* The six decisions in boundaryDecisions. The empty key is a bound,
   an empty value is present and a delete claims absence. */
static void same_edge(void) {
  static const V one={{1},1};
  const V *const puts[6]={NULL,NULL,&blank,&one,NULL,&blank};
  const V *const left[6]={NULL,&blank,NULL,&blank,NULL,&blank};
  const V *const right[6]={&blank,&blank,NULL,&blank,NULL,&blank};
  V in,out,h;
  reference_root(MERKLE,&blank,&blank,1,&h);
  covered(&out,&blank,&blank);
  for (unsigned i=0;i<6;i++) {
    trust(&in,MERKLE,i==4?NULL:&h);
    query8(&in,&blank,&blank,-1);
    octet(&in,MERKLE); present(&in,&blank); num(&in,i!=0);
    if (i) { field8(&in,&blank); present(&in,puts[i]); }
    boundary(&in,MERKLE,&blank,left[i]);
    boundary(&in,MERKLE,&blank,right[i]);
    num(&in,0); num(&in,0);
    if (i<4) STATUS(CHECK_SHAPE8,in,INVALID_PAGE);
    else OK(CHECK_SHAPE8,in,out);
  }
}
void page_cases(void) {
  interval_cases(); changes(); malformed(); long_cursor();
  same_edge();
}

/* The certified upper occurs twice, in the interval and in the
   boundary. These are query bounds. Neither is a proposed write. */
void output_edges(void) {
  V low={{0},0},high={{255},4580},in,out;
  for (unsigned mode=ETH;mode<=MERKLE;mode++)
    for (unsigned change=0;change<=1;change++)
      for (low.n=0;low.n<=2;low.n++) {
        unsigned op=change?GEN_CHANGES:GEN_RANGE;
        tagged8(&in,mode); query8(&in,&low,&high,-1);
        if (change) octet(&in,1);
        num(&in,0);
        if (change) { octet(&in,1); num(&in,0); }
        tagged8(&out,YES_PAGE); octet(&out,mode); present(&out,&high);
        num(&out,0);
        boundary(&out,mode,&low,NULL); boundary(&out,mode,&high,NULL);
        num(&out,0); num(&out,0);
        CHECK(out.n==9215+low.n);
        if (out.n<=9216) OK(op,in,out);
        else STATUS(op,in,CAPACITY);
      }
}
