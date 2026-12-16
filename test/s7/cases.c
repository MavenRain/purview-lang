/* Expectations are assembled from individual protocol fields, without
   the implementation's codecs, partitioner, tree or hash routines. */
#include "checks.h"

static void clear(V *x) { x->n=0; }
static void put(V *x,unsigned b) {
  CHECK(x->n<sizeof x->p && b<256);
  x->p[x->n++]=(uint8_t)b;
}
static void raw(V *x,const void *p,unsigned n) {
  CHECK(n<=sizeof x->p-x->n);
  if (n) memcpy(x->p+x->n,p,n);
  x->n+=n;
}
static void append(V *x,const V *y) { raw(x,y->p,y->n); }
static void u64(V *x,uint64_t n) {
  for (int i=7;i>=0;i--) put(x,(n>>(8*i))&255);
}
static void bytes(V *x,const void *p,unsigned n) { u64(x,n); raw(x,p,n); }
static void blob(V *x,const V *b) { bytes(x,b->p,b->n); }
static void hex(V *x,const char *s) {
  for (;*s;s+=2) {
    unsigned b;
    CHECK(s[1] && sscanf(s,"%2x",&b)==1);
    put(x,b);
  }
}
static void sha(V *x,const V *m) {
  uint8_t d[32]; reference_sha(m->p,m->n,d); raw(x,d,32);
}
static void kth(V *x,const V *m) {
  uint8_t d[32]; reference_keccak(m->p,m->n,d); raw(x,d,32);
}
static void start(V *x,unsigned h) { clear(x); put(x,h); }
static void rows(V *x,unsigned h,unsigned n) { start(x,h); u64(x,n); }
static void row(V *x,const char *key,const char *value) {
  bytes(x,key,strlen(key));
  bytes(x,value,strlen(value));
}
static void edit(V *x,const char *key,const char *value) {
  bytes(x,key,strlen(key));
  put(x,value!=NULL);
  if (value) bytes(x,value,strlen(value));
}
static void edge(V *x,const char *p) {
  put(x,p!=NULL);
  if (p) bytes(x,p,strlen(p));
}
static void region(V *x,const char *lo,const char *request,const char *covered) {
  edge(x,lo); edge(x,request); edge(x,covered);
}
static void no_edges(V *x) { region(x,NULL,NULL,NULL); }

static void hashes(void) {
  V in={0},a={0},b={0};
  hex(&a,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  hex(&b,"c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470");
  OK(SHA,in,a); OK(KECCAK,in,b);
  start(&in,128); clear(&b);
  hex(&b,"56e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421");
  OK(KECCAK,in,b); clear(&in);
  raw(&in,"abc",3); clear(&a); clear(&b);
  hex(&a,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  hex(&b,"4e03657aea45a94fc7d47ba826c8d667c0d1e6e33a64a036ec44f58fa12d6c45");
  OK(SHA,in,a); OK(KECCAK,in,b);
  in.n=DATA_MAX; memset(in.p,0,in.n); clear(&a); clear(&b);
  hex(&a,"9f1dcbc35c350d6027f98be0f5c8b43b42ca52b7604459c0c42be3aa88913d47");
  hex(&b,"18c0afa1b8c5fd0b8963bfa3bf15b4e2c18ded2e129bca2783ddd2d9921832b3");
  OK(SHA,in,a); OK(KECCAK,in,b);
  /* Independent NIST and Keccak-256 vectors across padding and block boundaries. */
  clear(&in); raw(&in,"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq",56);
  clear(&a); clear(&b);
  hex(&a,"248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  hex(&b,"45d3b367a6904e6e8d502ee04999a7c27647f91fa845d456525fd352ae3d7371");
  OK(SHA,in,a); OK(KECCAK,in,b);
  clear(&in); raw(&in,"abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu",112);
  clear(&a); clear(&b);
  hex(&a,"cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1");
  hex(&b,"f519747ed599024f3882238e5ab43960132572b7345fbeb9a90769dafd21ad67");
  OK(SHA,in,a); OK(KECCAK,in,b);
  static const struct { unsigned len; const char *sha, *keccak; } rep[]={
    {55,"9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318",
        "bb17c0a497f956eb60406de77632af5a598833dac1d41a5f171943dc6aaa519a"},
    {64,"ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb",
        "1036d73cc8350b0635393d79759b10488165e792073f84d4462e22edec243b92"},
    {135,"dfa58dfd72f3c7080d0249a7758fd3636872f63fa24b18473ed36f031e248347",
         "34367dc248bbd832f4e3e69dfaac2f92638bd0bbd18f2912ba4ef454919cf446"},
    {136,"6f0e44b9ce4ea61d52a3479c10f60ef916937f799f11964b7f1c7771063905c4",
         "a6c4d403279fe3e0af03729caada8374b5ca54d8065329a3ebcaeb4b60aa386e"},
    {271,"dcc28b75581791a1043f5dd56412bf050234cd7cdf3c9ffffcf971122e043c76",
         "132f47effd6c8b1b299efa53fe68aece77ec8ae4eb2e294f668eec94f76001e1"}
  };
  for (unsigned i=0;i<sizeof rep/sizeof *rep;i++) {
    in.n=rep[i].len; memset(in.p,'a',in.n); clear(&a); clear(&b);
    hex(&a,rep[i].sha); hex(&b,rep[i].keccak);
    OK(SHA,in,a); OK(KECCAK,in,b);
  }
#ifndef REFERENCE_ONLY
  for (unsigned i=0;i<DATA_MAX;i++) in.p[i]=(13*i+7*i*i+211)&255;
  static const unsigned sizes[]={0,1,2,3,30,31,32,33,54,55,56,57,63,64,65,111,119,120,
    127,128,129,134,135,136,137,191,192,193,255,256,270,271,272,273,407,408,409,
    511,512,513,1023,1024,1025,2047,2048,4095,4096,8159,8160,8161,8191,8192};
  for (unsigned i=0;i<sizeof sizes/sizeof *sizes;i++) {
    in.n=sizes[i]; clear(&a); clear(&b);
    sha(&a,&in); kth(&b,&in);
    OK(SHA,in,a); OK(KECCAK,in,b);
  }
#endif
}

static void merkle(void) {
  V in,out,m,x={0},y={0},branch;
  uint8_t data[2049];
  for (unsigned i=0;i<sizeof data;i++) data[i]=(i*11+127)&255;
  rows(&in,MERKLE,0); start(&out,MERKLE); put(&out,0); OK(ROOT,in,out);
  for (unsigned n=0;n<=VALUE_MAX;n+= n<34 ? 1 : VALUE_MAX-n) {
    rows(&in,MERKLE,1); bytes(&in,NULL,0); bytes(&in,data,n);
    start(&m,0); put(&m,1); put(&m,n<32?n:32);
    if (n<32) raw(&m,data,n);
    else { clear(&x); raw(&x,data,n); sha(&m,&x); }
    put(&m,0); start(&out,MERKLE); put(&out,1); sha(&out,&m);
    OK(ROOT,in,out); OK(CANONICAL,in,in); OK(FORGET,in,in); OK(PUBLISH,in,in);
    if (n==VALUE_MAX) break;
  }
  rows(&in,MERKLE,1); bytes(&in,NULL,0); bytes(&in,data,VALUE_MAX+1); BAD(ROOT,in);

  /* Proper prefix has the empty value. The value-less shared child
     ends at nibble 61a, so its packed key is 61a0, bit length 12. */
  rows(&in,MERKLE,3); row(&in,"a",""); row(&in,"a\xa2","p"); row(&in,"a\xaf","q");
  start(&m,0); hex(&m,"0101701061a2"); clear(&x); sha(&x,&m);
  start(&m,0); hex(&m,"0101711061af"); clear(&y); sha(&y,&m);
  start(&branch,2); put(&branch,2); append(&branch,&x); put(&branch,15); append(&branch,&y);
  hex(&branch,"000c61a0");
  start(&m,1); put(&m,10); sha(&m,&branch); hex(&m,"01000861");
  start(&out,MERKLE); put(&out,1); sha(&out,&m);
  OK(ROOT,in,out);
  rows(&in,MERKLE,2); row(&in,"a",""); row(&in,"a\xa2","p");
  u64(&in,1); put(&in,0); u64(&in,4); hex(&in,"61af"); append(&in,&y);
  OK(EXTERIOR,in,out);
  in.n--; BAD(EXTERIOR,in);

  /* Each leaf uses the entire key. The length is unsigned LEB128. */
  const unsigned lens[]={1,15,16,17,255,256,1023,1024};
  for (unsigned i=0;i<sizeof lens/sizeof *lens;i++) {
    unsigned n=lens[i],bits=n*8;
    rows(&in,MERKLE,1); bytes(&in,data,n); bytes(&in,NULL,0);
    start(&m,0); hex(&m,"0100");
    if (bits<128) put(&m,bits);
    else { put(&m,128+(bits&127)); put(&m,bits>>7); }
    raw(&m,data,n); start(&out,MERKLE); put(&out,1); sha(&out,&m);
    OK(ROOT,in,out);
  }
  rows(&in,MERKLE,1); bytes(&in,data,1025); bytes(&in,NULL,0); BAD(ROOT,in);
  rows(&in,MERKLE,0); bytes(&in,data,1025);
  start(&out,0); OK(LOOKUP,in,out); BAD(PREFIX,in);
  rows(&in,MERKLE,0); bytes(&in,data,1024);
  rows(&out,MERKLE,0); OK(PREFIX,in,out);
  rows(&in,MERKLE,1); row(&in,"a",""); bytes(&in,"a",1);
  start(&out,1); u64(&out,0); OK(LOOKUP,in,out);
  in.p[in.n-1]='b'; start(&out,0); OK(LOOKUP,in,out);
}

static void four_red(V *in) {
  u64(in,4);
  row(in,"a","red"); row(in,"ab","red"); row(in,"b","red"); row(in,"c","red");
}
static void range_cases(void) {
  V in,out;
  start(&in,MERKLE); region(&in,"a","c","ab"); four_red(&in);
  u64(&in,1); row(&in,"ab","blue");
  rows(&out,MERKLE,3); row(&out,"ab","blue"); row(&out,"b","red"); row(&out,"c","red");
  OK(REPLACE,in,out);
  start(&in,MERKLE); region(&in,"a","c","ab"); four_red(&in);
  u64(&in,1); edit(&in,"ab","blue");
  rows(&out,MERKLE,4); row(&out,"a","red"); row(&out,"ab","blue");
  row(&out,"b","red"); row(&out,"c","red");
  OK(APPLY,in,out); OK(LOGICAL,in,out);
  start(&in,MERKLE); region(&in,"a","c","c"); four_red(&in);
  u64(&in,1); row(&in,"ab","blue");
  rows(&out,MERKLE,1); row(&out,"ab","blue"); OK(REPLACE,in,out);
  start(&in,MERKLE); region(&in,"b","c","c");
  u64(&in,3); row(&in,"ab","blue"); row(&in,"b","red"); row(&in,"c","red");
  u64(&in,1); row(&in,"c","blue");
  rows(&out,MERKLE,2); row(&out,"ab","blue"); row(&out,"c","blue"); OK(REPLACE,in,out);

  start(&in,MERKLE); no_edges(&in); four_red(&in); u64(&in,0);
  rows(&out,MERKLE,0); OK(REPLACE,in,out);
  start(&out,MERKLE); four_red(&out); OK(APPLY,in,out);
  start(&in,MERKLE); region(&in,"a","c","ab"); four_red(&in);
  u64(&in,2); row(&in,"ab","blue"); row(&in,"c","blue");
  rows(&out,MERKLE,2); edit(&out,"a",NULL); edit(&out,"ab","blue"); OK(MASK,in,out);
  BAD(REPLACE,in);

  start(&in,MERKLE); region(&in,"b","a","b");
  u64(&in,0); u64(&in,0); BAD(REPLACE,in);
  start(&in,MERKLE); region(&in,"b","c","a");
  u64(&in,0); u64(&in,0); BAD(APPLY,in);
  start(&in,MERKLE); region(&in,"a","b",NULL);
  u64(&in,0); u64(&in,0); BAD(MASK,in);
  start(&in,MERKLE); region(&in,NULL,"a","b");
  u64(&in,0); u64(&in,0); BAD(REPLACE,in);
  start(&in,MERKLE); region(&in,"ab",NULL,NULL);
  u64(&in,0); u64(&in,1); edit(&in,"a",NULL); BAD(APPLY,in);
  start(&in,MERKLE); no_edges(&in);
  u64(&in,0); u64(&in,1); edit(&in,"a",NULL); in.p[in.n-1]=2; BAD(APPLY,in);
  start(&in,MERKLE); no_edges(&in);
  u64(&in,0); u64(&in,2); row(&in,"b",""); row(&in,"a",""); BAD(REPLACE,in);
  in.p[in.n-9]='b'; BAD(REPLACE,in);

  /* Deleting prefix a in the base cannot remove a new key under a.
     The target also puts red at b again. Rebase inherits blue at b. */
  rows(&in,MERKLE,2); row(&in,"a","red"); row(&in,"b","red");
  u64(&in,1); row(&in,"b","red");
  rows(&out,MERKLE,1); edit(&out,"a",NULL);
  OK(DELTA,in,out); OK(CHANGES,in,out);
  u64(&in,3); row(&in,"a","blue"); row(&in,"ab","blue"); row(&in,"b","blue");
  rows(&out,MERKLE,2); row(&out,"ab","blue"); row(&out,"b","blue"); OK(REBASE,in,out);
  start(&in,MERKLE); no_edges(&in);
  u64(&in,3); row(&in,"a","blue"); row(&in,"ab","blue"); row(&in,"b","blue");
  u64(&in,2); edit(&in,"a",NULL); edit(&in,"b","red");
  rows(&out,MERKLE,2); row(&out,"ab","blue"); row(&out,"b","red"); OK(APPLY,in,out);

  start(&in,MERKLE); four_red(&in); bytes(&in,"a",1);
  rows(&out,MERKLE,2); row(&out,"b","red"); row(&out,"c","red"); OK(PREFIX,in,out);
  start(&in,MERKLE); four_red(&in); bytes(&in,"",0);
  rows(&out,MERKLE,0); OK(PREFIX,in,out);
}

static void malformed(void) {
  static uint8_t long_key[1025];
  V in,copy,out;
  for (unsigned op=FORGET;op<OPERATIONS;op++) {
    clear(&in); BAD(op,in);
    start(&in,2); u64(&in,0); BAD(op,in);
    start(&in,MERKLE); u64(&in,UINT64_MAX); BAD(op,in);
  }
  rows(&in,MERKLE,1); u64(&in,UINT64_MAX); BAD(CANONICAL,in);
  rows(&in,MERKLE,1); bytes(&in,"",0); u64(&in,UINT64_MAX); BAD(ROOT,in);
  rows(&in,MERKLE,ROW_MAX);
  for (unsigned i=0;i<ROW_MAX;i++) {
    uint8_t k=i<<4;
    bytes(&in,&k,1); bytes(&in,&k,1);
  }
  OK(CANONICAL,in,in);
  in.p[8]++; row(&in,"\xff",""); BAD(FORGET,in);
  rows(&in,MERKLE,2); row(&in,"",""); row(&in,"","");
  BAD(ROOT,in);
  rows(&in,MERKLE,2); row(&in,"ab",""); row(&in,"a","");
  BAD(ROOT,in);
  rows(&in,MERKLE,1); row(&in,"ab","blue");
  copy=in;
  for (unsigned n=0;n<copy.n;n++) { in.n=n; BAD(ROOT,in); }
  in=copy; put(&in,0); BAD(ROOT,in);
  start(&in,MERKLE); put(&in,0); put(&in,1); bytes(&in,long_key,1025);
  put(&in,1); bytes(&in,long_key,1025); u64(&in,0); u64(&in,0);
  rows(&out,MERKLE,0); OK(REPLACE,in,out);
  in.p[1]=2; BAD(REPLACE,in);
}

static const uint8_t addr[32]={0xb4,0x19}, code[32]={0xce};
static uint8_t akey[64],bkey[64];
static void account(V *x,unsigned nonce,const V *root) {
  if (root) {
    CHECK(root->n==32);
    start(x,0xf8); put(x,68);
  } else start(x,0xe3);
  put(x,nonce?nonce:0x80); put(x,0x80);
  if (root) { put(x,0xa0); append(x,root); }
  put(x,0xa0); raw(x,code,32);
}
static void user(V *x,unsigned nonce,const V *root,int patch) {
  V payload;
  bytes(x,addr,32);
  if (patch) put(x,1);
  account(&payload,nonce,root);
  blob(x,&payload);
}
static void slot(V *x,const uint8_t *key,unsigned v,int patch) {
  bytes(x,key,64); if (patch) put(x,1);
  u64(x,1); put(x,v);
}
static void slot_digest(V *d,const uint8_t *key,unsigned v) {
  V enc;
  /* One leaf with all 64 nibbles, including the first storage nibble. */
  start(&enc,0xe3); put(&enc,0xa1); put(&enc,0x20);
  raw(&enc,key+32,32); put(&enc,v); clear(d); kth(d,&enc);
}
static void global(V *d,unsigned nonce,const V *storage) {
  V ac,m;
  account(&ac,nonce,storage);
  CHECK(ac.n==70);
  start(&m,0xf8); put(&m,106); put(&m,0xa1); put(&m,0x20); raw(&m,addr,32);
  put(&m,0xb8); put(&m,70); append(&m,&ac);
  start(d,ETH); put(d,1); kth(d,&m);
}
static void eth(void) {
  V in,out,empty={0},supplied={0},red,blue,prep;
  hex(&empty,"56e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421");
  raw(&supplied,code,32);
  memcpy(akey,addr,32); akey[32]=0xab;
  memcpy(bkey,akey,64); bkey[63]=1;
  slot_digest(&red,akey,1); slot_digest(&blue,akey,2);
  CHECK(memcmp(red.p,blue.p,32));
  rows(&in,ETH,0); start(&out,ETH); put(&out,1); append(&out,&empty); OK(ROOT,in,out);
  rows(&in,ETH,1); user(&in,0,&supplied,0);
  rows(&prep,ETH,1); user(&prep,0,NULL,0);
  rows(&out,ETH,1); user(&out,0,&empty,0);
  OK(FORGET,in,prep); OK(CANONICAL,in,out); OK(PUBLISH,prep,out);
  OK(CANONICAL,out,out); OK(FORGET,out,prep); BAD(PUBLISH,in); BAD(FORGET,prep);
  global(&out,0,&empty); OK(ROOT,in,out);
  rows(&in,ETH,2); user(&in,1,&supplied,0); slot(&in,akey,1,0);
  rows(&out,ETH,2); user(&out,1,&red,0); slot(&out,akey,1,0);
  OK(CANONICAL,in,out); OK(CANONICAL,out,out);
  rows(&prep,ETH,2); user(&prep,1,NULL,0); slot(&prep,akey,1,0);
  OK(FORGET,in,prep); OK(PUBLISH,prep,out); OK(FORGET,out,prep);
  global(&out,1,&red); OK(ROOT,in,out);
  bytes(&in,addr,32);
  account(&prep,1,&red); start(&out,1); blob(&out,&prep); OK(LOOKUP,in,out);
  rows(&out,ETH,0); OK(PREFIX,in,out);

  rows(&in,ETH,1); slot(&in,akey,1,0);
  OK(CANONICAL,in,in); OK(FORGET,in,in); BAD(ROOT,in);
  bytes(&in,addr,32); start(&out,0); OK(LOOKUP,in,out);

  /* A supplied root change alone disappears from both differences. */
  rows(&in,ETH,2); user(&in,1,&red,0); slot(&in,akey,1,0);
  u64(&in,2); user(&in,1,&supplied,0); slot(&in,akey,1,0);
  rows(&out,ETH,0); OK(DELTA,in,out); OK(CHANGES,in,out);
  in.p[in.n-1]=2;
  rows(&out,ETH,1); slot(&out,akey,2,1); OK(DELTA,in,out);
  rows(&out,ETH,2); user(&out,1,&blue,1); slot(&out,akey,2,1); OK(CHANGES,in,out);
  u64(&in,2); user(&in,5,&supplied,0); slot(&in,akey,3,0);
  rows(&out,ETH,2); user(&out,5,NULL,0); slot(&out,akey,2,0); OK(REBASE,in,out);
  rows(&prep,ETH,2); user(&prep,5,&blue,0); slot(&prep,akey,2,0); OK(PUBLISH,out,prep);

  /* Account-only replacement leaves a local slot intact. */
  start(&in,ETH); put(&in,1); bytes(&in,addr,32);
  put(&in,0); put(&in,1); bytes(&in,addr,32);
  u64(&in,2); user(&in,7,&blue,0); slot(&in,akey,2,0);
  u64(&in,1); user(&in,5,&red,0); OK(REPLACE,in,out);
  start(&in,ETH); no_edges(&in);
  u64(&in,2); user(&in,7,&red,0); slot(&in,akey,2,0);
  u64(&in,1); user(&in,5,&supplied,1); OK(APPLY,in,out);
  start(&in,ETH); no_edges(&in);
  u64(&in,1); user(&in,5,&red,0);
  u64(&in,1); slot(&in,akey,2,1); OK(LOGICAL,in,out);

  rows(&in,ETH,1); user(&in,1,&red,0);
  u64(&in,1); user(&in,2,&red,0);
  rows(&out,ETH,1); user(&out,2,NULL,1); OK(DELTA,in,out);
  u64(&in,1); user(&in,9,&red,0);
  rows(&out,ETH,1); user(&out,2,NULL,0); OK(REBASE,in,out);
}

static void eth_rejections(void) {
  V root={0},acct,in,out;
  raw(&root,code,32);
  account(&acct,0,&root);
  uint8_t key[1025]={0};
  static const unsigned sizes[]={0,1,31,33,63,65,1024,1025};
  for (unsigned i=0;i<sizeof sizes/sizeof *sizes;i++) {
    rows(&in,ETH,1); bytes(&in,key,sizes[i]); blob(&in,&acct); BAD(ROOT,in);
    rows(&in,ETH,0); bytes(&in,key,sizes[i]);
    start(&out,0); OK(LOOKUP,in,out);
  }
  rows(&in,ETH,1); bytes(&in,key,64); u64(&in,0); BAD(CANONICAL,in);
  rows(&in,ETH,1); bytes(&in,key,32); u64(&in,0); BAD(CANONICAL,in);
  /* List length, minimal scalar encodings and both digest fields. */
  static const unsigned bad[][2]={
    {0,0xb8},{0,0xf9},{1,67},{1,69},{2,0},{3,0},{2,0xc0},{3,0x81},
    {4,0x9f},{4,0xa1},{37,0x9f},{37,0xa1}
  };
  for (unsigned i=0;i<sizeof bad/sizeof *bad;i++) {
    account(&acct,0,&root); acct.p[bad[i][0]]=bad[i][1];
    rows(&in,ETH,1); bytes(&in,addr,32); blob(&in,&acct);
    BAD(FORGET,in); BAD(ROOT,in);
  }
  account(&acct,0,&root);
  for (unsigned n=1;n<acct.n;n++) {
    rows(&in,ETH,1); bytes(&in,addr,32); bytes(&in,acct.p,n);
    BAD(CANONICAL,in);
  }
  put(&acct,0);
  rows(&in,ETH,1); bytes(&in,addr,32); blob(&in,&acct); BAD(FORGET,in);
  acct.p[1]++;
  rows(&in,ETH,1); bytes(&in,addr,32); blob(&in,&acct);
  BAD(PUBLISH,in); BAD(FORGET,in);
  for (unsigned i=0;i<=5;i++) {
    unsigned p=i==1?9:i==3?1:8,q=i==2?33:32;
    start(&acct,0xf8); put(&acct,68+p+q);
    put(&acct,0x80+p);
    for (unsigned j=0;j<p;j++) put(&acct,i==3?1:i==4 && j==0?0:0xff);
    put(&acct,0x80+q);
    for (unsigned j=0;j<q;j++) put(&acct,i==5 && j==0?0:0xff);
    put(&acct,0xa0); raw(&acct,code,32); put(&acct,0xa0); raw(&acct,addr,32);
    rows(&in,ETH,1); bytes(&in,addr,32); blob(&in,&acct);
    if (i) BAD(FORGET,in);
    else {
      start(&out,ETH); u64(&out,1); bytes(&out,addr,32);
      V logical;
      start(&logical,0xf8); put(&logical,75);
      raw(&logical,acct.p+2,42); raw(&logical,acct.p+77,33);
      blob(&out,&logical); OK(FORGET,in,out);
    }
  }
}

static void outside(V *in,int scoped,unsigned depth,const uint8_t *p,const V *hash) {
  put(in,scoped);
  if (scoped) raw(in,addr,32);
  u64(in,depth);
  raw(in,p,(depth+1)/2); append(in,hash);
}
static void boundaries(void) {
  /* Two leaves with no remaining nibbles. The complete first RLP
     occupies 31 bytes. The second occupies exactly 32. */
  V left,right,branch,ext,d={0},full={0},lone,root={0},in,out;
  start(&left,0xde); put(&left,0x20); put(&left,0x9c); raw(&left,code,28);
  start(&right,0xdf); put(&right,0x20); put(&right,0x9d); raw(&right,code,29);
  CHECK(left.n==31 && right.n==32);
  kth(&d,&right);
  start(&branch,0xf8); put(&branch,79);
  append(&branch,&left); put(&branch,0xa0); append(&branch,&d);
  for (unsigned i=0;i<15;i++) put(&branch,0x80);
  start(&ext,0xf8); put(&ext,66); put(&ext,0xa0); hex(&ext,"1ab0");
  raw(&ext,code+1,30);
  put(&ext,0xa0); kth(&ext,&branch); kth(&full,&ext);
  clear(&in); u64(&in,2);
  bytes(&in,akey+32,32); bytes(&in,code,28);
  bytes(&in,bkey+32,32); bytes(&in,code,29); u64(&in,0);
  OK(STORAGE,in,full);
  clear(&in); u64(&in,1); bytes(&in,akey+32,32); bytes(&in,code,28); u64(&in,1);
  outside(&in,0,64,bkey+32,&d); OK(STORAGE,in,full);
  in.p[in.n-33]=0; BAD(STORAGE,in);
  /* A commitment inside a compressed path cannot act as the child
     reference at the earlier divergence point. */
  clear(&in); u64(&in,1); bytes(&in,akey+32,32); bytes(&in,code,28); u64(&in,1);
  uint8_t other[32]={0xb0}; outside(&in,0,64,other,&d); BAD(STORAGE,in);
  clear(&in); u64(&in,1); bytes(&in,akey+32,32); bytes(&in,code,28); u64(&in,1);
  other[0]=0xb1; outside(&in,0,1,other,&d); BAD(STORAGE,in);

  raw(&root,addr,32);
  rows(&in,ETH,3); user(&in,1,&root,0);
  bytes(&in,akey,64); bytes(&in,code,28); bytes(&in,bkey,64); bytes(&in,code,29);
  global(&out,1,&full); OK(ROOT,in,out);
  rows(&in,ETH,2); user(&in,1,&root,0);
  bytes(&in,akey,64); bytes(&in,code,28);
  start(&left,0xf8); put(&left,63); put(&left,0xa1); put(&left,0x20);
  raw(&left,akey+32,32); put(&left,0x9c); raw(&left,code,28);
  clear(&lone); kth(&lone,&left);
  V partial;
  global(&partial,1,&lone); CHECK(memcmp(partial.p,out.p,out.n));
  OK(ROOT,in,partial);
  u64(&in,1); outside(&in,1,64,bkey+32,&d); OK(EXTERIOR,in,out);
  in.p[in.n-104]^=1;
  BAD(EXTERIOR,in);
}

static uint32_t state=0x2db73619;
static void fill(V *v,unsigned n) {
  clear(v);
  while (n--) {
    state=1664525u*state+1013904223;
    put(v,state>>24);
  }
}
static void radix(void) {
  /* Build every width from a singleton to all 16 children. Vary the
     shared nibble count, including compressed extension above an
     embedded branch and the two long forms of the RLP size. */
  static V k[ROW_MAX],v[ROW_MAX];
  static const unsigned lens[]={1,2,27,28,29,30,31,32,33,54,55,56,57,255,256,269};
  V in,out,d,copy;
  for (unsigned pass=0;pass<8;pass++) {
    unsigned depth=(unsigned[]){0,1,2,3,54,61,62,63}[pass];
    for (unsigned i=0;i<ROW_MAX;i++) {
      fill(k+i,32);
      memset(k[i].p,0xbd,depth/2);
      k[i].p[depth/2]=(uint8_t)((depth&1)?0xc0+i:i*16+4);
      fill(v+i,pass==6?1:lens[(i+pass)%ROW_MAX]);
    }
    for (unsigned n=1;n<=ROW_MAX;n++) {
      clear(&in); u64(&in,n);
      for (unsigned i=0;i<n;i++) { blob(&in,k+i); blob(&in,v+i); }
      u64(&in,0);
      reference_root(ETH,k,v,n,&d);
      OK(STORAGE,in,d);
      rows(&in,MERKLE,n);
      for (unsigned i=0;i<n;i++) { blob(&in,k+i); blob(&in,v+i); }
      reference_root(MERKLE,k,v,n,&d);
      start(&out,MERKLE); put(&out,1); append(&out,&d);
      OK(ROOT,in,out);
    }
  }
  /* Multiple levels with internal values. The first key is empty.
     The final key is exactly 1024 bytes. */
  rows(&in,MERKLE,ROW_MAX);
  for (unsigned i=0;i<ROW_MAX;i++) {
    unsigned n=i==ROW_MAX-1?1024:i*17;
    k[i].n=n; memset(k[i].p,0xf8,n);
    fill(v+i,i*3);
    blob(&in,k+i); blob(&in,v+i);
  }
  reference_root(MERKLE,k,v,ROW_MAX,&d);
  start(&out,MERKLE); put(&out,1); append(&out,&d);
  OK(ROOT,in,out);
  copy=in;
  put(&copy,0); BAD(ROOT,copy);

  /* Hash independent storage sets for four different accounts.
     Supply the same wrong root to all four. */
  static V sk[3],val[3];
  V supplied,ac,published,partial;
  fill(&supplied,32);
  for (unsigned count=1;count<=4;count++) {
    rows(&in,ETH,4*count); rows(&published,ETH,4*count);
    for (unsigned i=0;i<count;i++) {
      fill(k+i,32); k[i].p[0]=(uint8_t)i;
      for (unsigned j=0;j<3;j++) {
        fill(sk+j,32); sk[j].p[0]=(uint8_t)(31*j+3);
        fill(val+j,lens[(i*3+j+count)%ROW_MAX]);
      }
      reference_root(ETH,sk,val,3,&partial);
      account(&ac,i,&supplied); account(v+i,i,&partial);
      blob(&in,k+i); blob(&in,&ac); blob(&published,k+i); blob(&published,v+i);
      for (unsigned j=0;j<3;j++) {
        V key=k[i]; append(&key,sk+j);
        blob(&in,&key); blob(&in,val+j);
        blob(&published,&key); blob(&published,val+j);
      }
    }
    reference_root(ETH,k,v,count,&d);
    start(&out,ETH); put(&out,1); append(&out,&d);
    OK(CANONICAL,in,published);
    OK(CANONICAL,published,published);
    OK(ROOT,in,out); OK(ROOT,published,out);
  }
}

/* Drive several independent bounds to equality at once. The full
   32-key maps below exist only in the test oracle and in replies. */
static void capacity(void) {
  static V k[2*ROW_MAX],v[2*ROW_MAX];
  V in,out,d,m;
  rows(&in,MERKLE,0);
  rows(&out,MERKLE,32);
  for (unsigned i=0;i<32;i++) {
    if (i%16==0) u64(&in,16);
    start(k+i,i);
    fill(v+i,i==31?245:238);
    blob(&in,k+i); blob(&in,v+i);
    blob(&out,k+i); blob(&out,v+i);
  }
  CHECK(in.n==DATA_MAX && out.n==DATA_MAX-16);
  OK(REBASE,in,out);
  BAD(FORGET,out);

  /* A perfect binary tree with 31 branches and 32 leaves. Supply the
     even leaves and one opaque child for every odd leaf. */
  rows(&in,MERKLE,16);
  for (unsigned i=0;i<32;i++) {
    start(k+i,16*(i/16)+(i/8)%2);
    put(k+i,16*((i/4)%2)+(i/2)%2); put(k+i,16*(i%2));
    if (i%2==0) { blob(&in,k+i); blob(&in,v+i); }
  }
  unsigned ext=in.n+7;
  u64(&in,16);
  for (unsigned i=1;i<32;i+=2) {
    reference_root(MERKLE,k+i,v+i,1,&d);
    outside(&in,0,5,k[i].p,&d);
  }
  reference_pair(MERKLE,k,v,&d);
  start(&out,MERKLE); put(&out,1); append(&out,&d);
  OK(EXTERIOR,in,out);
  static const uint8_t extra[3]={0x20,0,0};
  in.p[ext]++;
  outside(&in,0,5,extra,&d);
  BAD(EXTERIOR,in);

  /* Restoring twelve roots grows a full input by 408 bytes. */
  rows(&in,ETH,16);
  rows(&out,ETH,16);
  for (unsigned i=0;i<4;i++) {
    fill(k+i,32); k[i].p[0]=(uint8_t)i;
    fill(v+i,i==3?711:VALUE_MAX);
  }
  reference_root(ETH,k,v,4,&d);
  start(&m,128);
  V empty={0},ac;
  kth(&empty,&m);
  uint8_t key[64]={0};
  for (unsigned i=0;i<12;i++) {
    key[0]=(uint8_t)i;
    account(&ac,i,NULL); bytes(&in,key,32); blob(&in,&ac);
    account(&ac,i,i==11?&d:&empty); bytes(&out,key,32); blob(&out,&ac);
  }
  for (unsigned i=0;i<4;i++) {
    memcpy(key+32,k[i].p,32);
    bytes(&in,key,64); blob(&in,v+i);
    bytes(&out,key,64); blob(&out,v+i);
  }
  CHECK(in.n==DATA_MAX && out.n==DATA_MAX+408);
  OK(PUBLISH,in,out);
}

void data_cases(void) {
  hashes();
  merkle();
  range_cases();
  malformed();
  eth();
  eth_rejections();
  boundaries();
  radix();
  capacity();
}

/* Build all reference images before calling the implementation. The
   two accounts have nonce 0 and 128. Their balances are both one. */
enum { ALL=3, LOG=0, INPUT=1, PUB=2 };
static V eth_key[2],image[9][3],content[3],zero_root;
static unsigned account_id(unsigned m) { return m%3; }
static unsigned slot_id(unsigned m) { return m/3; }
static void eth_images(void) {
  V slot_key,rlp;
  fill(eth_key,32); fill(&slot_key,32);
  eth_key[1]=eth_key[0]; append(&eth_key[1],&slot_key);
  start(&rlp,128); clear(&zero_root); kth(&zero_root,&rlp);
  start(&content[1],1); start(&content[2],129); put(&content[2],128);
  V roots[3];
  roots[0]=zero_root;
  for (unsigned i=1;i<=2;i++) reference_root(ETH,&slot_key,&content[i],1,roots+i);
  for (unsigned m=0;m<9;m++) {
    if (!account_id(m)) continue;
    V stale;
    fill(&stale,32);
    for (unsigned p=LOG;p<=PUB;p++) {
      V *v=&image[m][p];
      unsigned extra=account_id(m)==2;
      if (p==LOG) start(v,227+extra);
      else { start(v,248); put(v,68+extra); }
      if (extra) put(v,129);
      put(v,128); put(v,1);
      if (p!=LOG) { put(v,160); append(v,p==PUB?roots+slot_id(m):&stale); }
      put(v,160); raw(v,code,32);
    }
  }
}
static void eth_root(V *out,unsigned b) {
  V root;
  if (account_id(b)) reference_root(ETH,eth_key,&image[b][PUB],1,&root);
  else root=zero_root;
  start(out,ETH); put(out,1); append(out,&root);
}
static void eth_span(V *x,unsigned span) {
  start(x,ETH);
  put(x,1); blob(x,eth_key+(span==2));
  put(x,1); blob(x,eth_key+1);
  put(x,1); blob(x,eth_key+(span!=1));
}
static void eth_rows(V *x,unsigned m,unsigned mask,unsigned p,int edits) {
  const V *values[]={&image[m][p],content+slot_id(m)};
  unsigned pos=x->n+7;
  u64(x,0);
  for (unsigned k=0;k<2;k++) {
    const V *v=values[k];
    if (!(mask>>k&1) || (!edits && !v->n)) continue;
    x->p[pos]++;
    blob(x,eth_key+k);
    if (edits) put(x,v->n!=0);
    if (v->n) blob(x,v);
  }
}
static unsigned eth_changed(unsigned b,unsigned t,unsigned p) {
  const V *x=&image[b][p],*y=&image[t][p];
  unsigned changed=x->n!=y->n || memcmp(x->p,y->p,x->n);
  return changed+2*(slot_id(b)!=slot_id(t));
}
static unsigned eth_choose(unsigned mask,unsigned t,unsigned c) {
  return account_id(mask&1?t:c)+3*slot_id(mask&2?t:c);
}

/* A product of three account cells and three slot cells. Slot-only
   states have a logical interpretation but no complete state root. */
void ethereum_cases(void) {
  V in,out;
  eth_images();
  for (unsigned b=0;b<9;b++) {
    start(&in,ETH); eth_rows(&in,b,ALL,INPUT,0);
    start(&out,ETH); eth_rows(&out,b,ALL,LOG,0); OK(FORGET,in,out);
    start(&out,ETH); eth_rows(&out,b,ALL,PUB,0); OK(CANONICAL,in,out);
    if (!account_id(b) && slot_id(b)) BAD(ROOT,in);
    else { eth_root(&out,b); OK(ROOT,in,out); }
    start(&in,ETH); eth_rows(&in,b,ALL,LOG,0);
    start(&out,ETH); eth_rows(&out,b,ALL,PUB,0); OK(PUBLISH,in,out);
    for (unsigned t=0;t<9;t++) {
      unsigned edits=eth_changed(b,t,LOG);
      unsigned published=eth_changed(b,t,PUB);
      start(&in,ETH); eth_rows(&in,b,ALL,INPUT,0); eth_rows(&in,t,ALL,INPUT,0);
      start(&out,ETH); eth_rows(&out,t,edits,LOG,1); OK(DELTA,in,out);
      start(&out,ETH); eth_rows(&out,t,published,PUB,1); OK(CHANGES,in,out);
      unsigned base=in.n;
      for (unsigned c=0;c<9;c++) {
        in.n=base; eth_rows(&in,c,ALL,INPUT,0);
        start(&out,ETH); eth_rows(&out,eth_choose(edits,t,c),ALL,LOG,0);
        OK(REBASE,in,out);
      }
      for (unsigned span=1;span<=ALL;span++) {
        eth_span(&in,span); eth_rows(&in,b,ALL,INPUT,0); eth_rows(&in,t,ALL,INPUT,0);
        start(&out,ETH); eth_rows(&out,t,edits&span,LOG,1); OK(MASK,in,out);
        for (unsigned c=0;c<9;c++) {
          if (eth_changed(c,b,LOG)&span) continue;
          eth_span(&in,span); eth_rows(&in,c,ALL,INPUT,0);
          unsigned n=in.n;
          start(&out,ETH); eth_rows(&out,eth_choose(span,t,c),ALL,LOG,0);
          eth_rows(&in,t,span,PUB,0); OK(REPLACE,in,out);
          in.n=n; eth_rows(&in,t,edits&span,LOG,1); OK(LOGICAL,in,out);
          in.n=n; eth_rows(&in,t,published&span,PUB,1); OK(APPLY,in,out);
        }
      }
    }
  }
}
