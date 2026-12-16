#include "model.h"

static void acct(V *a,unsigned nonce,const V *h) {
  V code={{9},32};
  if (h) { tagged8(a,0xf8); octet(a,68); }
  else tagged8(a,0xe3);
  octet(a,nonce); octet(a,128);
  if (h) { octet(a,160); join(a,h); }
  octet(a,160); join(a,&code);
}
static void cover(V *v,const V *lo,const V *hi) {
  tagged8(v,0); octet(v,ETH); present(v,lo); present(v,hi);
}
static void two(V *v,const V *k,const V *a,const V *key,const V *x) {
  num(v,2); pair8(v,k,a); pair8(v,key,x);
}
static void entry(V *w,int change,const V *key,const V *x) {
  field8(w,key);
  if (change) octet(w,1);
  field8(w,x);
}
static void account_page(void) {
  V address={{0xaa},32},s={{0x52},32},key=address,red={{3},1},blue={{1},1};
  V old,a,l,h,root,in,w,out,bad;
  join(&key,&s);
  reference_root(ETH,&s,&red,1,&h); acct(&old,2,&h); acct(&bad,1,&h);
  reference_root(ETH,&s,&blue,1,&h); acct(&a,1,&h); acct(&l,1,NULL);
  reference_root(ETH,&address,&a,1,&root);
  for (int change=0;change<=1;change++) {
    tagged8(&w,ETH); present(&w,&address); num(&w,1); entry(&w,change,&address,&a);
    boundary(&w,ETH,&address,&a); boundary(&w,ETH,&address,&a);
    num(&w,1); pair8(&w,&key,&blue); num(&w,0);
    /* A slot-only edit changes the published account too. */
    tagged8(&in,ETH); query8(&in,&address,&address,1);
    if (change) octet(&in,1);
    two(&in,&address,&bad,&key,&blue);
    if (change) { octet(&in,1); two(&in,&address,&bad,&key,&red); }
    tagged8(&out,0); join(&out,&w);
    OK(change?GEN_CHANGES:GEN_RANGE,in,out);
    trust(&in,ETH,&root); query8(&in,&address,&address,1);
    two(&in,&address,&old,&key,&red);
    join(&in,&w);
    cover(&out,&address,&address); num(&out,1); entry(&out,change,&address,&a);
    two(&out,&address,&l,&key,&red); next8(&out,NULL,NULL);
    OK(change?READ_CHANGES:READ_RANGE,in,out);
    /* Computing with the retained red slot instead gives another root. */
    in.p[in.n-9]=3; STATUS(change?READ_CHANGES:READ_RANGE,in,WRONG_HASH);
    /* Logical changes ignore a stale derived field. Listed bytes in a
       range are actual published bytes, even away from the endpoints. */
    trust(&in,ETH,&root); query8(&in,NULL,NULL,2); num(&in,0);
    octet(&in,ETH); octet(&in,0); num(&in,2); entry(&in,change,&address,&bad);
    entry(&in,change,&key,&blue); octet(&in,0); octet(&in,0); num(&in,0); num(&in,0);
    if (!change) { STATUS(READ_RANGE,in,INVALID_PAGE); continue; }
    cover(&out,NULL,NULL); num(&out,2); entry(&out,1,&address,&bad);
    entry(&out,1,&key,&blue); two(&out,&address,&l,&key,&blue); next8(&out,NULL,NULL);
    OK(READ_CHANGES,in,out);
  }
}
static void exterior_slot(void) {
  V adr={{9},32},s[2]={{{0x10},32},{{0x20},32}},k=adr,x=adr;
  V v[2]={{{1},1},{{9},1}},local={{5},1},a,l,root,storage,w,in,out,leaf,ref;
  join(&k,s); join(&x,s+1);
  reference_root(ETH,s,v,2,&storage); acct(&a,1,&storage); acct(&l,1,NULL);
  reference_root(ETH,&adr,&a,1,&root);
  /* Child two starts one nibble below a branch. HP for the odd terminal
     suffix includes that suffix's first nibble in the flag byte. */
  tagged8(&leaf,0xe2); octet(&leaf,160); octet(&leaf,0x30);
  raw8(&leaf,s[1].p+1,31); join(&leaf,v+1); hash8(ETH,&leaf,&ref);
  for (int change=0;change<=1;change++) {
    unsigned op=change?READ_CHANGES:READ_RANGE;
    trust(&in,ETH,&root); query8(&in,&k,&k,1);
    two(&in,&adr,&a,&x,&local);
    tagged8(&w,ETH); present(&w,&k); num(&w,1); entry(&w,change,&k,v);
    boundary(&w,ETH,&k,v); boundary(&w,ETH,&k,v);
    num(&w,1); pair8(&w,&adr,&a); num(&w,1); octet(&w,1); join(&w,&adr);
    num(&w,1); octet(&w,0x20); join(&w,&ref); join(&in,&w);
    cover(&out,&k,&k); num(&out,1); entry(&out,change,&k,v);
    num(&out,3); pair8(&out,&adr,&l); pair8(&out,&k,v); pair8(&out,&x,&local);
    next8(&out,NULL,NULL); OK(op,in,out);
    in.p[in.n-1]^=1; STATUS(op,in,WRONG_HASH); in.p[in.n-1]^=1;
    in.p[in.n-33]=0x10; STATUS(op,in,INVALID_PAGE);
    in.p[in.n-33]=0x21; BAD(op,in);
  }
}
static void hidden_gap(void) {
  V keys[2]={{{0x12},1},{{0x2f},1}},v[2]={{{2},1},{{3},1}},end={{0x20},1};
  V h,opaque,in,out,w;
  reference_root(MERKLE,keys,v,2,&h); reference_root(MERKLE,keys+1,v+1,1,&opaque);
  for (int gap=0;gap<=1;gap++) {
    V *hi=gap?&end:keys;
    trust(&in,MERKLE,&h); query8(&in,keys,hi,1); num(&in,0);
    tagged8(&w,MERKLE); present(&w,hi); num(&w,1); pair8(&w,keys,v);
    boundary(&w,MERKLE,keys,v); boundary(&w,MERKLE,hi,gap?NULL:v);
    num(&w,0); num(&w,1); octet(&w,0); num(&w,1); octet(&w,0x20);
    join(&w,&opaque); join(&in,&w);
    if (gap) { STATUS(READ_RANGE,in,INVALID_PAGE); continue; }
    tagged8(&out,0); octet(&out,MERKLE); present(&out,keys); present(&out,hi);
    num(&out,1); pair8(&out,keys,v); num(&out,1); pair8(&out,keys,v);
    next8(&out,NULL,NULL); OK(READ_RANGE,in,out);
  }
}
/* Five complete maps sharing one address and slot. The published
   account can change even if its logical coordinates do not. */
enum { MAPS=5 };
typedef struct {
  V address,key,byte[3],published[MAPS],logical[MAPS],root[MAPS];
} Family;
static const unsigned nonce[MAPS]={0,1,1,1,2},slot[MAPS]={0,0,1,2,2};
static void states(Family *u) {
  V k={{3},32},empty={{128},1},h;
  memset(u,0,sizeof *u);
  u->address.n=32; u->address.p[0]=0x51;
  u->key=u->address; join(&u->key,&k);
  tagged8(u->byte+1,17); tagged8(u->byte+2,18);
  hash8(ETH,&empty,u->root);
  for (unsigned t=1;t<MAPS;t++) {
    if (slot[t]) reference_root(ETH,&k,u->byte+slot[t],1,&h);
    else h=u->root[0];
    acct(u->published+t,nonce[t],&h); acct(u->logical+t,nonce[t],NULL);
    reference_root(ETH,&u->address,u->published+t,1,u->root+t);
  }
}
static const V *cellAt(const Family *u,unsigned t,int which) {
  if (which==1) return t?u->published+t:NULL;
  return slot[t]?u->byte+slot[t]:NULL;
}
static void slice8(V *v,const Family *u,unsigned t,int mask) {
  const V *a=cellAt(u,t,1),*x=cellAt(u,t,2);
  int l=(mask&1) && a,r=(mask&2) && x;
  num(v,l+r);
  if (l) pair8(v,&u->address,a);
  if (r) pair8(v,&u->key,x);
}
static void product8(const Family *u,unsigned b,unsigned t,int mask,int change) {
  V in,w,out,items={{0},0};
  const V *lo=mask==2?&u->key:&u->address,*hi=mask==1?&u->address:&u->key;
  int putAccount=(mask&1) && b!=t,putSlot=(mask&2) && slot[b]!=slot[t];
  if (change) {
    num(&items,putAccount+putSlot);
    if (putAccount) { field8(&items,&u->address); present(&items,cellAt(u,t,1)); }
    if (putSlot) { field8(&items,&u->key); present(&items,cellAt(u,t,2)); }
  } else slice8(&items,u,t,mask);
  tagged8(&w,ETH); present(&w,hi); join(&w,&items);
  boundary(&w,ETH,lo,cellAt(u,t,mask==2?2:1));
  boundary(&w,ETH,hi,cellAt(u,t,mask==1?1:2));
  slice8(&w,u,t,3-mask); num(&w,0);
  if (change || b==0) {
    tagged8(&in,ETH); query8(&in,lo,hi,-1);
    if (change) octet(&in,1);
    slice8(&in,u,t,3);
    if (change) { octet(&in,1); slice8(&in,u,b,3); }
    tagged8(&out,0); join(&out,&w); OK(change?GEN_CHANGES:GEN_RANGE,in,out);
  }
  if (change) {
    trust(&in,ETH,u->root+t); query8(&in,lo,hi,-1); join(&in,&w);
    cover(&out,lo,hi); OK(CHECK_SHAPE8,in,out);
  }
  for (unsigned r=change?0:b;r<(change?MAPS:b+1);r++) {
    trust(&in,ETH,u->root+t); query8(&in,lo,hi,-1);
    slice8(&in,u,r,3); join(&in,&w);
    /* Compute each coordinate independently, including deletes. An
       uncovered coordinate survives locally but comes from t in the fork. */
    unsigned a=(change?putAccount:mask&1)?t:r;
    unsigned x=slot[(change?putSlot:mask&2)?t:r];
    unsigned authA=mask&1?a:t,authX=mask&2?x:slot[t];
    if (!authA && authX) { CHECK(change); STATUS(READ_CHANGES,in,INVALID_PAGE); continue; }
    if (nonce[authA]!=nonce[t] || authX!=slot[t]) {
      CHECK(change); STATUS(READ_CHANGES,in,WRONG_HASH); continue;
    }
    cover(&out,lo,hi); join(&out,&items); num(&out,(a!=0)+(x!=0));
    if (a) pair8(&out,&u->address,u->logical+a);
    if (x) pair8(&out,&u->key,u->byte+x);
    next8(&out,NULL,NULL);
    OK(change?READ_CHANGES:READ_RANGE,in,out);
  }
}
void storage_cases(void) {
  Family u;
  account_page(); exterior_slot(); hidden_gap();
  states(&u);
  for (unsigned t=0;t<MAPS;t++) for (unsigned b=0;b<MAPS;b++)
    for (int mask=1;mask<=3;mask++) for (int change=0;change<2;change++)
      product8(&u,b,t,mask,change);
}
