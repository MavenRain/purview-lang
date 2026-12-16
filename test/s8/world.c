#include "model.h"

/* Step ids start at 2, after the initial revision. Every expectation
   names the result, head identity, visible and completed sequences,
   worker and instance. No command implementation is shared here. */
enum { PROPOSE8, REBUILD8, PIN8, DROP8, COMMIT8, REBASE8, CLEAN8, ROOT8,
       REVISION8, VIEW8, DYNAMIC8, READ8, WRITE8, FAIL8, CLOSE8, OPEN8,
       CAPTURE8, RETURN8, REJECT8 };
enum { DONE, NOT_FOUND, NO_RIGHT, STALE, PENDING, REUSED, COMMITTED,
       INDEXED, DEFAULT, ARCHIVED, REGISTERED, NONE8, FOREIGN, FAULT,
       STOPPED, PARTIAL, MODE_ERROR, MALFORMED, BLOCKED };
static const V a={{'a'},1},ab={{'a','b'},2},red={{1},1},blue={{2},1};
static V in,out,red_hash,blue_hash;
static unsigned count,pos,instance,worker;
static void begin(unsigned m,unsigned keep,unsigned archive,unsigned capacity,int initial) {
  instance=12; worker=0;
  tagged8(&in,m); octet(&in,instance); octet(&in,keep);
  octet(&in,archive); octet(&in,capacity);
  num(&in,initial);
  if (initial) pair8(&in,&a,&red);
  if (initial==2) pair8(&in,&ab,&red);
  num(&in,0); pos=in.n-1; count=0;
  tagged8(&out,0); num(&out,0);
}
static void step(unsigned op,unsigned x,unsigned y,unsigned tag,unsigned id,
                 unsigned head,unsigned visible,unsigned written) {
  octet(&in,op); octet(&in,x); octet(&in,y);
  in.p[pos]=out.p[8]=(uint8_t)++count;
  octet(&out,tag);
  if (tag==BLOCKED) return;
  octet(&out,id); octet(&out,head); octet(&out,visible); octet(&out,written);
  octet(&out,worker); octet(&out,instance);
}
static void checked(void) {
  OK(WORLD_TRACE,in,out);
  octet(&in,0); BAD(WORLD_TRACE,in); in.n-=2; BAD(WORLD_TRACE,in);
}
static void patch(const V *key,const V *value) {
  num(&in,1); field8(&in,key); present(&in,value);
}
static void root8(const V *v) { octet(&out,v!=NULL); if (v) join(&out,v); }
static void one(const V *x) { num(&out,1); pair8(&out,&a,x); }
static void two(const V *x,const V *y) { num(&out,2); pair8(&out,&a,x); pair8(&out,&ab,y); }
static void reuse(void) {
  begin(MERKLE,1,0,3,1);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&a,&red);
  step(PROPOSE8,2,0,DONE,3,1,0,0); patch(&a,&blue);
  step(PROPOSE8,2,0,DONE,4,1,0,0); patch(&a,&red);
  step(PROPOSE8,2,0,DONE,5,1,0,0); patch(&a,&blue);
  step(PROPOSE8,0,0,DONE,6,1,0,0); num(&in,0);
  step(COMMIT8,12,4,STALE,0,1,0,0);
  step(REBASE8,12,5,PENDING,0,1,0,0);
  step(COMMIT8,12,2,REUSED,1,1,0,0);
  step(CLEAN8,9,0,DONE,0,1,0,0);
  step(COMMIT8,12,6,REUSED,1,1,0,0);
  step(COMMIT8,13,3,FOREIGN,0,1,0,0);
  step(COMMIT8,12,3,COMMITTED,13,13,1,0);
  step(CLEAN8,13,0,DONE,0,13,1,0);
  step(COMMIT8,12,3,NO_RIGHT,0,13,1,0);
  step(COMMIT8,12,4,NO_RIGHT,0,13,1,0);
  step(ROOT8,0,0,DONE,13,13,1,0); root8(&blue_hash);
  checked();
}
static void undo(void) {
  begin(MERKLE,2,0,4,1);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&a,&red);
  step(CAPTURE8,2,0,DONE,2,1,0,0); root8(&red_hash);
  step(PROPOSE8,0,0,DONE,4,1,0,0); patch(&a,&blue);
  step(CAPTURE8,4,0,DONE,4,1,0,0); root8(&blue_hash);
  step(COMMIT8,12,4,COMMITTED,6,6,1,0);
  step(PROPOSE8,0,0,DONE,7,6,1,0); patch(&a,&red);
  step(COMMIT8,12,7,COMMITTED,8,8,2,0);
  step(ROOT8,0,0,DONE,8,8,2,0); root8(&red_hash);
  step(COMMIT8,12,2,STALE,0,8,2,0);
  step(RETURN8,10,0,STALE,0,8,2,0);
  step(RETURN8,6,0,DONE,4,8,2,0); root8(&blue_hash);
  step(WRITE8,0,0,DONE,8,8,2,2);
  checked();
}
static void rebase_child(void) {
  begin(MERKLE,2,0,4,2);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&ab,&blue);
  step(PROPOSE8,2,0,DONE,3,1,0,0); patch(&a,&red);
  step(PROPOSE8,0,0,DONE,4,1,0,0); patch(&a,&blue);
  step(COMMIT8,12,4,COMMITTED,5,5,1,0);
  step(CLEAN8,5,0,DONE,0,5,1,0);
  step(REBASE8,12,2,COMMITTED,7,7,2,0);
  step(CLEAN8,7,0,DONE,0,7,2,0);
  step(REBASE8,12,3,PENDING,0,7,2,0);
  /* The verified red at a was unchanged by the page, so is lost. */
  step(READ8,0,16,DONE,7,7,2,0); two(&blue,&blue);
  step(READ8,0,1,PARTIAL,7,7,2,0); one(&blue);
  checked();
}
static void handles(void) {
  begin(MERKLE,1,0,3,1);
  step(REVISION8,0,0,INDEXED,1,1,0,0); join(&in,&red_hash);
  step(REBUILD8,2,0,DONE,3,1,0,0); patch(&ab,&blue);
  step(REBUILD8,3,0,DONE,4,1,0,0); patch(&a,&blue);
  step(READ8,3,2,NOT_FOUND,0,1,0,0);
  step(READ8,4,2,DONE,4,1,0,0); two(&blue,&blue);
  step(COMMIT8,12,4,NO_RIGHT,0,1,0,0);
  step(PROPOSE8,0,0,DONE,8,1,0,0); patch(&a,&blue);
  step(PIN8,8,0,DONE,9,1,0,0);
  step(REVISION8,0,0,INDEXED,1,1,0,0); join(&in,&red_hash);
  step(COMMIT8,12,8,COMMITTED,11,11,1,0);
  step(VIEW8,0,0,REGISTERED,8,11,1,0); join(&in,&blue_hash);
  step(REVISION8,0,0,INDEXED,11,11,1,0); join(&in,&blue_hash);
  step(CLEAN8,11,0,DONE,0,11,1,0);
  step(VIEW8,0,0,INDEXED,11,11,1,0); join(&in,&blue_hash);
  step(REVISION8,0,0,NOT_FOUND,0,11,1,0); join(&in,&red_hash);
  step(DYNAMIC8,0,0,NONE8,0,11,1,0); join(&in,&red_hash);
  /* Reconstruction used handle 2. The separately pinned 10 survives. */
  step(READ8,2,2,NOT_FOUND,0,11,1,0);
  step(REBUILD8,2,0,NOT_FOUND,0,11,1,0); patch(&a,&blue);
  step(READ8,10,2,DONE,10,11,1,0); one(&red);
  step(READ8,9,2,DONE,9,11,1,0); one(&blue);
  step(REBUILD8,9,0,NOT_FOUND,0,11,1,0); patch(&a,&red);
  step(DROP8,9,0,DONE,0,11,1,0);
  step(READ8,9,2,NOT_FOUND,0,11,1,0);
  checked();
}
static void failures(void) {
  begin(MERKLE,1,1,1,0);
  step(ROOT8,0,0,DONE,1,1,0,0); root8(NULL);
  step(REJECT8,0,0,MALFORMED,0,1,0,0); patch(&a,&red);
  step(VIEW8,0,0,REGISTERED,3,1,0,0); join(&in,&red_hash);
  step(COMMIT8,12,3,NO_RIGHT,0,1,0,0);
  step(PROPOSE8,0,0,DONE,6,1,0,0); patch(&a,&blue);
  step(COMMIT8,12,6,COMMITTED,7,7,1,0);
  step(CLEAN8,7,0,DONE,0,7,1,0);
  step(VIEW8,0,0,NOT_FOUND,0,7,1,0); join(&in,&red_hash);
  step(PROPOSE8,0,0,DONE,10,7,1,0); patch(&a,&red);
  step(COMMIT8,12,10,BLOCKED,0,0,0,0);
  checked();
  begin(MERKLE,1,1,2,1);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&a,NULL);
  step(COMMIT8,12,2,COMMITTED,3,3,1,0);
  step(PROPOSE8,0,0,DONE,4,3,1,0); patch(&a,&red);
  worker=1; step(FAIL8,0,0,DONE,0,3,1,0);
  step(COMMIT8,12,4,FAULT,0,3,1,0);
  step(COMMIT8,12,4,NO_RIGHT,0,3,1,0);
  step(CLOSE8,0,0,FAULT,0,3,1,0);
  step(OPEN8,MERKLE,13,FAULT,0,3,1,0);
  checked();
}
static void persistence(void) {
  begin(MERKLE,1,1,2,0);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&a,&red);
  step(COMMIT8,12,2,COMMITTED,3,3,1,0);
  step(WRITE8,0,0,DONE,3,3,1,1);
  step(PROPOSE8,0,0,DONE,5,3,1,1); patch(&a,&blue);
  step(COMMIT8,12,5,COMMITTED,6,6,2,1);
  step(REVISION8,0,0,ARCHIVED,3,6,2,1); join(&in,&red_hash);
  step(PROPOSE8,0,0,DONE,8,6,2,1); patch(&a,&red);
  worker=2; step(CLOSE8,0,0,DONE,6,6,2,2);
  step(ROOT8,0,0,STOPPED,0,6,2,2);
  step(OPEN8,ETH,13,MODE_ERROR,0,6,2,2);
  step(OPEN8,MERKLE,12,FOREIGN,0,6,2,2);
  worker=0; instance=13; step(OPEN8,MERKLE,13,DONE,13,13,2,2);
  step(ROOT8,0,0,DONE,13,13,2,2); root8(&blue_hash);
  /* Previous read, cleanup ticket, right and registry are gone.
     The archived contents still support a new handle. */
  step(READ8,7,1,NOT_FOUND,0,13,2,2);
  step(CLEAN8,6,0,NOT_FOUND,0,13,2,2);
  step(COMMIT8,12,8,FOREIGN,0,13,2,2);
  step(COMMIT8,13,8,NO_RIGHT,0,13,2,2);
  step(VIEW8,0,0,ARCHIVED,3,13,2,2); join(&in,&red_hash);
  step(READ8,19,1,DONE,19,13,2,2); one(&red);
  step(VIEW8,0,0,INDEXED,13,13,2,2); join(&in,&blue_hash);
  worker=2; step(CLOSE8,0,0,DONE,13,13,2,2);
  step(OPEN8,MERKLE,12,FOREIGN,0,13,2,2);
  worker=0; instance=14; step(OPEN8,MERKLE,14,DONE,24,24,2,2);
  step(ROOT8,0,0,DONE,24,24,2,2); root8(&blue_hash);
  step(READ8,19,1,NOT_FOUND,0,24,2,2);
  checked();
  for (unsigned op=REVISION8;op<=DYNAMIC8;op++) {
    begin(MERKLE,1,0,2,0);
    worker=2; step(CLOSE8,0,0,DONE,1,1,0,0);
    step(op,0,0,STOPPED,0,1,0,0); join(&in,&red_hash);
    BAD(WORLD_TRACE,in);
  }
}
static void batches(const V *empty_root) {
  begin(MERKLE,2,1,3,2);
  step(PROPOSE8,0,1,DONE,2,1,0,0);
  num(&in,3);
  field8(&in,&ab); present(&in,&red);
  field8(&in,&a); octet(&in,2);
  field8(&in,&a); present(&in,&blue);
  step(PIN8,2,0,DONE,3,1,0,0);
  step(READ8,3,2,DONE,3,1,0,0); one(&blue);
  step(DROP8,2,0,DONE,0,1,0,0);
  step(COMMIT8,12,2,NO_RIGHT,0,1,0,0);
  step(READ8,3,2,DONE,3,1,0,0); one(&blue);
  checked();
  V address={{33},32},account={{0xe3,1,128,160},36};
  begin(ETH,1,1,2,0);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&address,&account);
  step(COMMIT8,12,2,COMMITTED,3,3,1,0);
  step(REVISION8,0,0,DEFAULT,0,3,1,0); join(&in,empty_root);
  step(READ8,4,1,DONE,4,3,1,0); num(&out,0);
  step(REBUILD8,4,0,DONE,6,3,1,0); patch(&address,&account);
  step(READ8,4,2,NOT_FOUND,0,3,1,0);
  step(COMMIT8,12,6,NO_RIGHT,0,3,1,0);
  checked();
}
/* Each slot is valid over the intended parent. The current head is
   empty. Neither a consumed view nor a dropped proposal authorizes
   applying the child to that unrelated head. */
static void unavailable(const V *empty_root) {
  V address={{33},32},account={{0xe3,1,128,160},36},slot={{33},64};
  begin(ETH,1,0,2,0);
  step(REVISION8,0,0,INDEXED,1,1,0,0); join(&in,empty_root);
  step(REBUILD8,2,0,DONE,3,1,0,0); patch(&address,&account);
  step(REBUILD8,3,0,DONE,4,1,0,0); num(&in,0);
  step(REBUILD8,3,1,NOT_FOUND,0,1,0,0); patch(&slot,&red);
  step(PROPOSE8,0,0,DONE,6,1,0,0); patch(&address,&account);
  step(DROP8,6,0,DONE,0,1,0,0);
  step(PROPOSE8,6,0,NO_RIGHT,0,1,0,0); patch(&slot,&blue);
  step(REBUILD8,4,0,DONE,9,1,0,0); patch(&slot,&red);
  step(ROOT8,0,0,DONE,1,1,0,0); root8(empty_root);
  checked();
  begin(ETH,1,0,2,0);
  step(PROPOSE8,0,0,DONE,2,1,0,0); patch(&address,&account);
  step(DROP8,2,0,DONE,0,1,0,0);
  step(PROPOSE8,2,0,NO_RIGHT,0,1,0,0); patch(&a,&blue);
  BAD(WORLD_TRACE,in);
}
static void large_base(unsigned last,V *storage) {
  V address={{33},32},account={{0xe3,1,128,160},36};
  V slot={{33},64},value={{1},2048};
  V keys[4]={0},values[4];
  begin(ETH,1,0,1,0);
  in.n-=8;
  in.p[in.n-1]=5;
  pair8(&in,&address,&account);
  for (unsigned i=1;i<=4;i++) {
    slot.p[63]=(uint8_t)i;
    if (i==4) value.n=last;
    pair8(&in,&slot,&value);
    keys[i-1].n=32;
    keys[i-1].p[31]=(uint8_t)i;
    values[i-1]=value;
  }
  if (storage) reference_root(ETH,keys,values,4,storage);
  num(&in,0); pos=in.n-1;
}
/* A partial read includes the account with its published storage
   root. The four slot payloads themselves are after the cut. */
void scan_trace(V *request,V *reply) {
  V address={{33},32},account={{0xf8,68,1,128,160},5},code={{160},33},h;
  large_base(1431,&h);
  join(&account,&h); join(&account,&code);
  for (unsigned i=0;i<64;i++) {
    step(READ8,0,1,PARTIAL,1,1,0,0);
    num(&out,1); pair8(&out,&address,&account);
  }
  *request=in;
  *reply=out;
}
/* The largest input and command count can occur together. Every proposal
   retains the four slot payloads, so this also exercises shared data. */
static void full_trace(void) {
  large_base(919,NULL);
  for (unsigned i=0;i<64;i++) {
    step(PROPOSE8,0,0,DONE,i+2,1,0,0);
    num(&in,0);
  }
  CHECK(in.n==8192);
  OK(WORLD_TRACE,in,out);
  in.p[pos]=65;
  BAD(WORLD_TRACE,in);
}
void world_cases(void) {
  full_trace();
  V zero={{128},1},e;
  reference_root(MERKLE,&a,&red,1,&red_hash);
  reference_root(MERKLE,&a,&blue,1,&blue_hash);
  reuse(); undo(); rebase_child(); handles(); failures(); persistence();
  hash8(ETH,&zero,&e);
  batches(&e);
  unavailable(&e);
  begin(ETH,1,0,2,0);
  step(REVISION8,0,0,INDEXED,1,1,0,0); join(&in,&e);
  step(ROOT8,0,0,DONE,1,1,0,0); root8(&e);
  checked();
}

/* Enumerate every ordered triple of base, proposed and competing
   maps. The two policies see the same head. Count page agreement
   only for rebasing calls with a complete resulting map. */
typedef struct {
  unsigned calls,stale,reused,stable,lost,orphan;
} Counts;
static Counts triples(unsigned mode);
void world_products(void) {
  Counts m=triples(MERKLE),e=triples(ETH);
  CHECK(m.calls==1458 && m.stale==648 && m.reused==225);
  CHECK(m.stable==441 && m.lost==288 && m.orphan==0);
  CHECK(e.calls==686 && e.stale==294 && e.reused==123);
  CHECK(e.stable==209 && e.lost==118 && e.orphan==16);
}

/* Two independent cells per map. 0 denotes absence, 1 and 2 are
   distinct values. The Ethereum first cell is the logical account,
   with no storage root. Derive it separately for every observation. */
typedef struct { V logical,edits,rows,root; } Image;
static int orphan(unsigned mode,unsigned code) {
  return mode==ETH && code/3==0 && code%3!=0;
}
static void image8(unsigned mode,unsigned code,Image *m) {
  const V address={{33},32},suffix={{82},32},empty={{128},1};
  V slot=address,account={{0xe3,0,128,160},36};
  const V *value[3]={NULL,&red,&blue};
  unsigned first=code/3,last=code%3;
  V k[2],v[2];
  unsigned n=0;
  join(&slot,&suffix);
  account.p[1]=(uint8_t)first;
  const V *keys[2]={mode==MERKLE?&a:&address,mode==MERKLE?&ab:&slot};
  const V *cells[2]={mode==ETH && first?&account:value[first],value[last]};
  m->logical.n=m->edits.n=m->rows.n=m->root.n=0;
  num(&m->edits,2);
  for (unsigned i=0;i<2;i++) {
    field8(&m->edits,keys[i]); present(&m->edits,cells[i]);
    if (cells[i]) { k[n]=*keys[i]; v[n]=*cells[i]; n++; }
  }
  num(&m->logical,n);
  for (unsigned i=0;i<n;i++) pair8(&m->logical,&k[i],&v[i]);
  if (mode==ETH && first) {
    V storage,code_hash={{160},33};
    if (last) reference_root(ETH,&suffix,value[last],1,&storage);
    else hash8(ETH,&empty,&storage);
    tagged8(v,0xf8); octet(v,68); octet(v,first); octet(v,128);
    octet(v,160); join(v,&storage); join(v,&code_hash);
  }
  if (n) reference_root(mode,k,v,mode==ETH?1:n,&m->root);
  else if (mode==ETH) hash8(ETH,&empty,&m->root);
  num(&m->rows,n);
  for (unsigned i=0;i<n;i++) pair8(&m->rows,&k[i],&v[i]);
}
static void compete(unsigned mode,const Image *maps,unsigned b,unsigned t,
                    unsigned d,int rebase,Counts *c) {
  instance=12; worker=count=0;
  tagged8(&in,mode); octet(&in,instance); octet(&in,1);
  octet(&in,0); octet(&in,2); join(&in,&maps[b].logical);
  num(&in,0); pos=in.n-1;
  tagged8(&out,0); num(&out,0);
  step(PROPOSE8,0,0,DONE,2,1,0,0); join(&in,&maps[t].edits);
  step(PIN8,2,0,DONE,3,1,0,0);
  step(PROPOSE8,0,0,DONE,4,1,0,0); join(&in,&maps[d].edits);
  unsigned head=d==b?1:5,visible=d!=b;
  step(COMMIT8,12,4,d==b?REUSED:COMMITTED,head,head,visible,0);
  step(CLEAN8,5,0,DONE,0,head,visible,0);
  c->calls++;
  unsigned result=d;
  if (!rebase && d!=b) {
    c->stale++;
    step(COMMIT8,12,2,STALE,0,head,visible,0);
  } else {
    /* A repeated put or delete makes no effective change. A new
       head supplies precisely the unchanged components. */
    unsigned x=b/3==t/3?d/3:t/3,y=b%3==t%3?d%3:t%3;
    result=rebase?3*x+y:t;
    int reuse=result==d;
    if (!reuse) { head=7; visible++; }
    step(rebase?REBASE8:COMMIT8,12,2,reuse?REUSED:COMMITTED,head,head,visible,0);
    if (orphan(mode,result)) {
      c->orphan++;
      STATUS(WORLD_TRACE,in,INVALID_PAGE);
      return;
    }
    if (rebase) {
      int stable=(b/3!=t/3 || d/3==t/3) && (b%3!=t%3 || d%3==t%3);
      CHECK((result==t)==stable);
      if (stable) c->stable++; else c->lost++;
      if (reuse) c->reused++;
    }
    step(CLEAN8,7,0,DONE,0,head,visible,0);
  }
  step(COMMIT8,12,2,NO_RIGHT,0,head,visible,0);
  step(ROOT8,0,0,DONE,head,head,visible,0);
  root8(maps[result].root.n?&maps[result].root:NULL);
  step(READ8,0,2,DONE,head,head,visible,0); join(&out,&maps[result].rows);
  step(READ8,3,2,DONE,3,head,visible,0); join(&out,&maps[t].rows);
  OK(WORLD_TRACE,in,out);
}
static Counts triples(unsigned mode) {
  static Image maps[9];
  Counts c={0};
  for (unsigned i=0;i<9;i++) if (!orphan(mode,i)) image8(mode,i,maps+i);
  for (unsigned b=0;b<9;b++) if (!orphan(mode,b))
    for (unsigned t=0;t<9;t++) if (!orphan(mode,t))
      for (unsigned d=0;d<9;d++) if (!orphan(mode,d)) {
        compete(mode,maps,b,t,d,0,&c);
        compete(mode,maps,b,t,d,1,&c);
      }
  return c;
}
