#include "model.h"

/* A trail contains the divergent terminal too. MerkleDB has an absolute
   bit path, so a terminal hash equals that of its singleton tree. */
static void merkle_points(void) {
  V k[2]={{{0xa1,1},2},{{0xb1},1}},v[2]={{{0},0},{{1,2,3},3}};
  V query[6]={k[0],k[1],{{0xa1},1},{{0xb2},1},{{0},0},{{0xc0},1}};
  V in,out,w,h,child[2],data={{0},0};
  reference_root(MERKLE,k,v,2,&h);
  num(&data,2);
  for (int i=0;i<2;i++) {
    pair8(&data,k+i,v+i);
    reference_root(MERKLE,k+i,v+i,1,child+i);
  }
  for (int i=0;i<6;i++) {
    const V *q=query+i,*x=i<2?v+i:NULL;
    tagged8(&in,MERKLE); field8(&in,q); join(&in,&data);
    tagged8(&w,MERKLE); field8(&w,q); present(&w,x); boundary(&w,MERKLE,q,x);
    join(&w,&data); num(&w,i<4?2:1); field8(&w,&h);
    if (i<4) field8(&w,child+(i&1));
    num(&w,0);
    tagged8(&out,0); join(&out,&w); OK(GEN_POINT,in,out);
    trust(&in,MERKLE,&h); field8(&in,q);
    unsigned pos=in.n;
    join(&in,&w);
    tagged8(&out,0); octet(&out,MERKLE); present(&out,x); OK(READ_POINT,in,out);
    in.p[2]^=1; STATUS(READ_POINT,in,WRONG_HASH); in.p[2]^=1;
    in.p[pos]=ETH; STATUS(READ_POINT,in,WRONG_MODE); in.p[pos]=MERKLE;
    in.p[in.n-9]^=1; STATUS(READ_POINT,in,INVALID_PAGE); in.p[in.n-9]^=1;
    if (i==1) {
      /* Both the value and its optional digest are checked. */
      in.p[pos+1+9+9]^=1; STATUS(READ_POINT,in,INVALID_PAGE); in.p[pos+1+9+9]^=1;
      unsigned digest_at=pos+1+9+12+10+1;
      in.p[digest_at-1]^=1; BAD(READ_POINT,in); in.p[digest_at-1]^=1;
      in.p[digest_at]^=1; STATUS(READ_POINT,in,INVALID_PAGE); in.p[digest_at]^=1;
    }
    if (i==0) for (unsigned j=0;j<in.n;j++) {
      V p=in; p.n=j; BAD(READ_POINT,p);
    }
  }
  for (int m=ETH;m<=MERKLE;m++) {
    tagged8(&in,m); field8(&in,k); num(&in,0);
    STATUS(GEN_POINT,in,EMPTY_KEY);
  }
}
static void leaf(V *node,const V *key,const V *x) {
  /* RLP [HP(leaf,key), x]. These examples have either one slot byte
     below 128 or a 70 byte account. */
  node->n=0;
  if (x->n==1) octet(node,0xe3);
  else { CHECK(x->n==70); octet(node,0xf8); octet(node,106); }
  octet(node,0xa1); octet(node,0x20); join(node,key);
  if (x->n==70) { octet(node,0xb8); octet(node,70); }
  join(node,x);
}
static void ethereum_points(void) {
  V address={{0x77},32},missing={{0x76},32},slots[2]={{{1},32},{{3},32}};
  V code={{0x11},32},val={{6},1},k=address,a,in,out,n,s,h,root,full,top;
  V empty={{0},0},zero={{0x80},1},e0,e1,count={{0},0};
  hash8(ETH,&empty,&e0); hash8(ETH,&zero,&e1);
  join(&k,slots+1);
  leaf(&s,slots+1,&val); hash8(ETH,&s,&h);
  tagged8(&a,0xf8); octet(&a,68); octet(&a,1); octet(&a,0x80);
  octet(&a,160); join(&a,&h); octet(&a,160); join(&a,&code);
  leaf(&n,&address,&a); hash8(ETH,&n,&root);
  reference_root(ETH,&address,&a,1,&top);
  CHECK(top.n==32 && !memcmp(top.p,root.p,32));
  full.n=0; num(&full,2); pair8(&full,&address,&a); pair8(&full,&k,&val);
  for (int i=0;i<3;i++) {
    V *q=i==0?&address:i==1?&k:&missing,*x=i==0?&a:i==1?&val:NULL;
    tagged8(&in,ETH); field8(&in,q); join(&in,&full);
    tagged8(&out,0); octet(&out,ETH); field8(&out,q); present(&out,x);
    boundary(&out,ETH,q,x); join(&out,&full);
    num(&out,1); field8(&out,&n); num(&out,i==1); if (i==1) field8(&out,&s);
    OK(GEN_POINT,in,out);
    trust(&in,ETH,&root); field8(&in,q); raw8(&in,out.p+1,out.n-1);
    tagged8(&out,0); octet(&out,ETH); present(&out,x); OK(READ_POINT,in,out);
  }
  num(&count,3); join(&count,slots+1); join(&count,slots); join(&count,slots+1);
  for (unsigned i=0;i<3;i++) {
    V *q=i==2?&missing:&address;
    tagged8(&in,ETH); join(&in,q); join(&in,&count);
    if (i) join(&in,&full); else num(&in,0);
    tagged8(&out,0); join(&out,q);
    field8(&out,i==1?&(V){{1},1}:&empty); field8(&out,&empty);
    join(&out,i==1?&code:&e0); join(&out,i==1?&h:&e1);
    num(&out,i!=0); if (i) field8(&out,&n);
    num(&out,3);
    for (int j=0;j<3;j++) {
      join(&out,slots+(j!=1)); present(&out,i==1 && j!=1?&val:NULL);
      num(&out,i==1); if (i==1) field8(&out,&s);
    }
    OK(EXPORT_ETH,in,out);
    in.p[0]=MERKLE; STATUS(EXPORT_ETH,in,WRONG_MODE); in.p[0]=ETH;
    octet(&in,0); BAD(EXPORT_ETH,in);
  }
}
/* Two independent RLP constructions. When the branch consumes the
   final nibble the leaves are inline, and so is the branch. When it
   consumes nibble three all three references are digests. */
static void split_storage(int embedded) {
  V slots[5]={{{0},32},{{0},32},{{0},32},{{0x80},32},{{0},32}};
  V v[2]={{{1},1},{{2},1}},end[2],branch,extension,pointer,h,model;
  V address={{0x47},32},code={{0x99},32},account,top,root,full,query;
  V in,out,client,reply;
  const unsigned order[6]={1,2,0,3,1,4};
  for (unsigned i=0;i<3;i++) {
    if (embedded) slots[i].p[31]=(uint8_t)(i+1);
    else slots[i].p[1]=(uint8_t)(16*(i+1));
  }
  slots[4]=slots[0]; slots[4].p[31]=7;
  if (embedded) tagged8(&branch,0xd5);
  else { tagged8(&branch,0xf8); octet(&branch,81); }
  octet(&branch,0x80);
  for (int i=0;i<2;i++) {
    if (embedded) {
      tagged8(end+i,0xc2); octet(end+i,0x20); join(end+i,v+i);
      join(&branch,end+i);
    } else {
      tagged8(end+i,0xe1); octet(end+i,159); octet(end+i,0x30);
      raw8(end+i,slots[i].p+2,30); join(end+i,v+i);
      hash8(ETH,end+i,&pointer);
      octet(&branch,160); join(&branch,&pointer);
    }
  }
  for (unsigned i=3;i<=16;i++) octet(&branch,0x80);
  if (embedded) {
    tagged8(&extension,0xf7); octet(&extension,160); octet(&extension,0x10);
    for (unsigned i=0;i<31;i++) octet(&extension,0);
    join(&extension,&branch);
  } else {
    tagged8(&extension,0xe4); octet(&extension,0x82); octet(&extension,0);
    octet(&extension,0); hash8(ETH,&branch,&pointer);
    octet(&extension,160); join(&extension,&pointer);
  }
  hash8(ETH,&extension,&h); reference_root(ETH,slots,v,2,&model);
  CHECK(model.n==32 && !memcmp(h.p,model.p,32));
  tagged8(&account,0xf8); octet(&account,68); octet(&account,1); octet(&account,128);
  octet(&account,160); join(&account,&h); octet(&account,160); join(&account,&code);
  leaf(&top,&address,&account); hash8(ETH,&top,&root);
  full.n=0; num(&full,3); pair8(&full,&address,&account);
  for (unsigned i=0;i<2;i++) {
    query=address; join(&query,slots+i); pair8(&full,&query,v+i);
  }
  tagged8(&client,ETH); join(&client,&address); num(&client,6);
  tagged8(&reply,0); join(&reply,&address); field8(&reply,v); num(&reply,0);
  join(&reply,&code); join(&reply,&h); num(&reply,1); field8(&reply,&top); num(&reply,6);
  for (unsigned j=0;j<6;j++) {
    unsigned i=order[j],n=i==3?1:i==2 || (i==4 && embedded)?2:3;
    const V *x=i<2?v+i:NULL;
    V trail={{0},0};
    num(&trail,n); field8(&trail,&extension);
    if (n>=2) field8(&trail,&branch);
    if (n==3) field8(&trail,end+(i==1));
    join(&client,slots+i); join(&reply,slots+i); present(&reply,x); join(&reply,&trail);
    if (j==4) continue;
    query=address; join(&query,slots+i);
    tagged8(&in,ETH); field8(&in,&query); join(&in,&full);
    tagged8(&out,0); octet(&out,ETH); field8(&out,&query); present(&out,x);
    boundary(&out,ETH,&query,x); join(&out,&full);
    num(&out,1); field8(&out,&top); join(&out,&trail);
    OK(GEN_POINT,in,out);
    trust(&in,ETH,&root); field8(&in,&query); raw8(&in,out.p+1,out.n-1);
    tagged8(&out,0); octet(&out,ETH); present(&out,x);
    OK(READ_POINT,in,out);
    in.p[in.n-1]^=1; STATUS(READ_POINT,in,INVALID_PAGE);
  }
  join(&client,&full); OK(EXPORT_ETH,client,reply);
}
static void oversized_points(void) {
  V q={{0},4600},k={{1},1},v={{2},1},data={{0},0},h,in;
  memset(q.p,0x11,q.n);
  reference_root(MERKLE,&k,&v,1,&h);
  num(&data,1); pair8(&data,&k,&v);
  tagged8(&in,MERKLE); field8(&in,&q); join(&in,&data);
  STATUS(GEN_POINT,in,CAPACITY);
  trust(&in,MERKLE,&h); field8(&in,&q);
  octet(&in,MERKLE); field8(&in,&k); present(&in,NULL);
  boundary(&in,MERKLE,&k,NULL); join(&in,&data); num(&in,0); num(&in,0);
  STATUS(READ_POINT,in,INVALID_PAGE);

  V address={{0x77},32},empty={{0},0},zero={{0x80},1},e0,e1,acct,root;
  hash8(ETH,&empty,&e0); hash8(ETH,&zero,&e1);
  tagged8(&acct,0xf8); octet(&acct,68); octet(&acct,1); octet(&acct,0x80);
  octet(&acct,160); join(&acct,&e1); octet(&acct,160); join(&acct,&e0);
  reference_root(ETH,&address,&acct,1,&root);
  data.n=0; num(&data,1); pair8(&data,&address,&acct);
  memset(q.p,0x22,q.n);
  tagged8(&in,ETH); field8(&in,&q); join(&in,&data);
  STATUS(GEN_POINT,in,CAPACITY);
  trust(&in,ETH,&root); field8(&in,&q);
  octet(&in,ETH); field8(&in,&k); present(&in,NULL);
  boundary(&in,ETH,&k,NULL); join(&in,&data); num(&in,0); num(&in,0);
  STATUS(READ_POINT,in,INVALID_PAGE);

  /* Realistic 64-byte account-plus-slot query whose storage trail overflows
     scratch during point_image. */
  V slots[3]={{{0x10},32},{{0x20},32},{{0x30},32}},big={{0},2048},sk;
  memset(big.p,0x33,big.n);
  data.n=0; num(&data,4); pair8(&data,&address,&acct);
  for (unsigned i=0;i<3;i++) {
    sk=address; join(&sk,slots+i); pair8(&data,&sk,&big);
  }
  sk=address; join(&sk,slots);
  tagged8(&in,ETH); field8(&in,&sk); join(&in,&data);
  STATUS(GEN_POINT,in,CAPACITY);
  trust(&in,ETH,&root); field8(&in,&sk);
  octet(&in,ETH); field8(&in,&k); present(&in,NULL);
  boundary(&in,ETH,&k,NULL); join(&in,&data); num(&in,0); num(&in,0);
  STATUS(READ_POINT,in,INVALID_PAGE);
}
void point_cases(void) {
  merkle_points(); ethereum_points(); split_storage(0); split_storage(1);
  oversized_points();
}
