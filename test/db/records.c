/* Version 1 wire vectors. No database is opened by this test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db/record.h"
#include "front/front.h"

#define MUST(c) do { if (!(c)) { fprintf(stderr,"records:%d: %s\n",__LINE__,#c); exit(1); } } while (0)

/* Compare the S-box with the original schoolbook product and Knuth
   remainder on carries, high residues and a reproducible full-width sample. */
static void fifth(Fe x) {
  Fe y=x, square, fourth;
  fr_mul(&square,&x,&x);
  fr_mul(&fourth,&square,&square);
  fr_mul(&y,&fourth,&y);
  fr_pow5(&x);
  MUST(!memcmp(x.w,y.w,sizeof x.w));
}

static void fifths(void) {
  Fe x={{1}}, one={{1}};
  Fe minus={{0xf0000000u,0x43e1f593u,0x79b97091u,0x2833e848u,
             0x8181585du,0xb85045b6u,0xe131a029u,0x30644e72u}};
  Fe decrement=minus;
  for (int i=0; i<254; i++) {
    Fe below, above;
    fr_add(&below,&x,&decrement);
    fr_add(&above,&x,&one);
    fifth(x);
    fifth(below);
    fifth(above);
    fifth(minus);
    fr_add(&x,&x,&x);
    fr_add(&minus,&minus,&minus);
  }
  uint32_t seed=27346693u;
  unsigned samples=0;
  for (unsigned draws=0; draws<131072 && samples<65536; draws++) {
    for (int j=0; j<8; j++) {
      seed^=seed<<13;
      seed^=seed>>17;
      seed^=seed<<5;
      x.w[j]=seed;
    }
    x.w[7]&=0x3fffffffu;
    if (x.w[7]<0x30644e72u) {
      fifth(x);
      samples++;
    }
  }
  MUST(samples==65536);
  puts("records: 66552 fifth powers against plain field arithmetic");
}

static void vectors(Profile *p) {
  const char *lane[] = {
    "0bb61d24daca55eebcb1929a82650f328134334da98ea4f847f760054f4a3033",
    "303b6f7c86d043bfcbcc80214f26a30277a15d3f74ca654992defe7ff8d03570",
    "1ed25194542b12eef8617361c3ba7c52e660b145994427cc86296242cf766ec8"
  };
  Fe s[3];
  for (int i=0; i<3; i++) fr_from_u64(s+i,i);
  p2_perm(s,&p->params);
  for (int i=0; i<3; i++) {
    Hash h;
    char str[65];
    fr_to_be32(h.v,s+i);
    hash_hex(h,str);
    MUST(!strcmp(str,lane[i]));
  }
  unsigned char buf[64]={0};
  Hash a,b;
  for (int i=0; i<64; i++) {
    p2_hash(a.v,&p->params,buf,i);
    p2_hash(b.v,&p->params,buf,i+1);
    MUST(!hash_equal(a,b));
  }
  const unsigned char abc[]="abc";
  Hash c;
  p2_hash(a.v,&p->params,abc,0);
  p2_hash(b.v,&p->params,abc,3);
  p2_hash(c.v,&p->params,abc,4);
  MUST(!hash_equal(a,b) && !hash_equal(b,c));
  unsigned char kinds[]="purview\0\1\0";
  p2_hash(a.v,&p->params,kinds,10);
  kinds[9]=1;
  p2_hash(b.v,&p->params,kinds,10);
  kinds[9]=2;
  p2_hash(c.v,&p->params,kinds,10);
  MUST(!hash_equal(a,b) && !hash_equal(b,c) && !hash_equal(a,c));
}

static void checked(Kernel *k, const char *src) {
  TokenList tokens;
  k->decls=(DeclList){0};
  k->trace=NULL;
  k->done=0;
  MUST(lex_source(&k->arena,k->file,src,strlen(src),&tokens,&k->diag));
  MUST(parse_source(&k->arena,k->file,ORIGIN_PROGRAM,&tokens,&k->decls,&k->diag));
  program(k);
}

static void expect_hash(Hash h, const char *hex) {
  char actual[65];
  hash_hex(h,actual);
  if (strcmp(actual,hex)) fprintf(stderr,"expected %s, got %s\n",hex,actual);
  MUST(!strcmp(actual,hex));
}

/* Reconstruct the historical manifest independently from descriptor
   bytes. This fixture has no path through the store loader. */
static void historical(Kernel *k, Profile *old, Profile *now, const char *version, int last) {
  Buffer m={.k=k};
  put_bytes(&m,version,strlen(version)+1);
  old->params=now->params;
  for (int i=0; i<=last; i++) {
    Record a=now->prim[i];
    MUST(a.len>=52 && get_word(a.bytes+42,2)==(unsigned)i+1);
    put_bytes(&m,a.bytes+42,a.len-42);
    int n=i==GRAPH ? -1 : i==APP ? -2 : i==WIT ? -3 : 0;
    while (n>=0 && n<=5 && !node_valid(i,n,0,NULL)) n++;
    MUST(n<=5);
    put_word(&m,(unsigned char)n,1);
  }
  p2_hash(old->rules.v,&old->params,m.p,m.n);
  for (int i=0; i<=last; i++) {
    Record a=now->prim[i], *b=&old->prim[i];
    b->len=a.len;
    b->bytes=allocate(k,a.len);
    memcpy(b->bytes,a.bytes,a.len);
    memcpy(b->bytes+10,old->rules.v,32);
    p2_hash(b->hash.v,&old->params,b->bytes,b->len);
    MUST(!record_valid(now,b->bytes,b->len));
    MUST(!record_valid(old,a.bytes,a.len));
  }
}

static void golden(Kernel *k, Profile *p, int stage) {
  checked(k,"def price := 19");
  Catalog c={k,p,NULL,0};
  Record t=type_record(&c,k->defs[0].value.ty);
  Record d=definition_record(&c,0,t.hash);
  Record nat=p->prim[NAT];
  if (stage==3) {
    expect_hash(p->rules,"0aa0db2b6ac772b9b8ae57140064d2231111bdd512b23d28e2e5516338b936a5");
    expect_hash(nat.hash,"109532e9693ec24becd34ea80c0d32a63eca3b7067e6cab37925f651abb8e24f");
    expect_hash(p->prim[NUM].hash,"1ec0f25da87010079e6af6044d38303d81a5013ec0b7751b4d2e05629fc1ef4a");
    expect_hash(t.hash,"03d63f1471b55c8926742f45f3b943fc4df9c768d14d287f0a79d7314f1b2060");
    expect_hash(d.hash,"100a54949ecd6f7dada2152c00b381522d94638bc889cf6ba3003d2dab57cf13");
  } else if (stage==4) {
    expect_hash(p->rules,"185aaafd9baedec84c358f392ff0359c9f5d9fc9bf52403ee78f168b4e39fec0");
    expect_hash(nat.hash,"0f5a2c2ebd4a6755ba0877ee02021734b2375a72d2bab7ae6359d2ec3cecfc5a");
    expect_hash(p->prim[NUM].hash,"1902e0f00e2d801c76c185a44c83bc5f698a4126e1d84135d9a6a072f23f83ab");
    expect_hash(t.hash,"1fe5715a2e36ff9f1346b79aea45c08d0112947163addfadc78710a4cbf9256e");
    expect_hash(d.hash,"2cfd1c2550522c67305b639a97f8987d492a660e144bd3a75dbc816d462c39dd");
    expect_hash(p->prim[CASE_IND].hash,"1760b9fb4d7cbbd449bd0d0d46a86446b92e4bb8908c88076af440c7a7f0cff5");
  } else if (stage==5) {
    expect_hash(p->rules,"1e5f33ea8eaf2101036b9e86d419be85de67e3dad1a1a4687b741c7da84a0928");
    expect_hash(nat.hash,"0a5aaa755d0d2c1abc4bfcc63fbc41d172f7c78fd0c309ca6567ca1268ba0a37");
    expect_hash(p->prim[NUM].hash,"22cc2cd0edf97785ee3a5535081a4df973a5048914bc92c548fc0701f65dd858");
    expect_hash(t.hash,"1a45308a42f022e64f8f0d386ec288997c59900ff2708c3d9fd0c818c0aebe31");
    expect_hash(d.hash,"0229427bfa4bd51900e761c5454dc55d73e3d5bd62d30c6bc731eef196889a63");
    expect_hash(p->prim[CASE_IND].hash,"20cf2459ff2f0a9f378368d56f6f1d68af33ba4c8ca68500cee4ad5151f93bea");
  } else if (stage==7) {
    expect_hash(p->rules,"2bafe3588760b923c4c49903292ada68cb384605628a025fbac981b958c590a8");
    expect_hash(nat.hash,"00ac14292cd9550f14c64f68f2855854d973a120b18683776a4501f3556ba634");
    expect_hash(p->prim[NUM].hash,"2ec04e7ea0f32d4a5dbad51d0e5c20ccd29f35dd67a69d412cb3c6214f12614a");
    expect_hash(t.hash,"2b9693125efd95b439a72afd466c55a45a14746931f04f2e8910091925b1d41f");
    expect_hash(d.hash,"1f6c583fae326c6eb73a6442f802d5bc9005651ea448e36e989bdbe0b18975ee");
    expect_hash(p->prim[BYTE_RUN].hash,"1b4a999e54b9e902b6edcd0e0df070165d41acc00bb295d33d23951ad4ee40aa");
  } else {
    MUST(stage==8);
    expect_hash(p->rules,"2db125f81d1cdc3313ff135c7b89780c31598c732e1c640de565a7080a518a00");
    expect_hash(nat.hash,"20d26593fd53431fe1bc37d5f618920b26e4f3084a64edcf6073404605067c3b");
    expect_hash(p->prim[NUM].hash,"1c03ed621534d385ddb6f5cc43c0f09a8e792b6e895454ab41d2d1079930c65e");
    expect_hash(t.hash,"19de96352ec3b06ac6add33e294571709de7ca198998fad79e76a10f3a7ed64b");
    expect_hash(d.hash,"0230516917717d9efd7d80be8b2766a4eb98cf5c229acfa80db09717796f27b7");
    expect_hash(p->prim[BYTE_RUN].hash,"3041a22347cb2c74dfa39a2cb46e4b6724bb459fb25a847228437ffb6fa769e1");
    expect_hash(p->prim[PAGE_RUN].hash,"2ee64515fe710784a5b6bb64dad8a9f630242ecfe9873a3f3c6f01d60bdb1ca0");
  }
  /* No serializer on the expected side. Fixed tags 19 and 20 are Nat
     and the word literal. Only the checked descriptor digests vary. */
  unsigned char desc[61]="purview\0\1\0";
  memcpy(desc+10,p->rules.v,32);
  desc[43]=19;
  desc[51]=9;
  memcpy(desc+52,"Nat:Type0",9);
  MUST(nat.len==sizeof desc && !memcmp(desc,nat.bytes,sizeof desc));
  unsigned char ty[84]="purview\0\1\1";
  memcpy(ty+10,p->rules.v,32);
  ty[49]=34;
  ty[51]=19;
  memcpy(ty+52,nat.hash.v,32);
  MUST(t.len==sizeof ty && !memcmp(ty,t.bytes,sizeof ty));
  unsigned char def[182]="purview\0\1\2";
  memcpy(def+10,p->rules.v,32);
  memcpy(def+42,t.hash.v,32);
  def[81]=42;
  def[83]=20;
  memcpy(def+84,p->prim[NUM].hash.v,32);
  def[123]=19;
  def[131]=1;
  def[139]=42;
  def[149]=19;
  memcpy(def+150,nat.hash.v,32);
  MUST(d.len==sizeof def && !memcmp(def,d.bytes,sizeof def));
  Hash h;
  p2_hash(h.v,&p->params,def,sizeof def);
  MUST(hash_equal(h,d.hash));
  MUST(record_valid(p,desc,sizeof desc) && record_valid(p,ty,sizeof ty));
  MUST(record_valid(p,def,sizeof def));
  for (size_t i=0; i<sizeof def; i++) MUST(!record_valid(p,def,i));
  unsigned char bad[sizeof def+1]={0};
  memcpy(bad,def,sizeof def);
  MUST(!record_valid(p,bad,sizeof bad));
  size_t corrupt[]={0,7,8,9,10,42,74,82,84,124,132,140,148,150};
  for (size_t i=0; i<sizeof corrupt/sizeof *corrupt; i++) {
    memcpy(bad,def,sizeof def);
    bad[corrupt[i]]=255;
    MUST(!record_valid(p,bad,sizeof def));
  }
  MUST(!record_valid(p,def,SIZE_MAX));
  desc[52]='n';
  MUST(!record_valid(p,desc,sizeof desc));
}

static Hash roundtrip(Kernel *k, Profile *p, const char *src) {
  checked(k,src);
  Hash names[32];
  MUST(k->done && k->done<=32);
  for (size_t i=0; i<k->done; i++) {
    Catalog c={k,p,names,i};
    Record t=type_record(&c,k->defs[i].value.ty);
    Record d=definition_record(&c,i,t.hash);
    MUST(record_valid(p,t.bytes,t.len) && record_valid(p,d.bytes,d.len));
    names[i]=d.hash;
  }
  return names[k->done-1];
}

/* Each proper application in the spine must contribute its result,
   even when elaboration consumes several arguments at once. */
static void annotations(Kernel *k, Profile *p) {
  checked(k,"def f := fun (a b : Nat) => pair a b\ndef r := f 3 5");
  Hash names[2];
  Catalog c={k,p,names,0};
  for (int i=0; i<2; i++) {
    Record t=type_record(&c,k->defs[i].value.ty);
    Record d=definition_record(&c,i,t.hash);
    names[i]=d.hash;
    c.count++;
    size_t at=82+(size_t)get_word(d.bytes+74,8);
    MUST(at+8<d.len);
    int count=(int)get_word(d.bytes+at,8);
    MUST(count==(i ? 5 : 7));
    int tree[]={PI,UNIV,PI,UNIV,PROD,NAT,NAT};
    int spine[]={PROD,PI,PI,NAT,NAT};
    at+=8;
    for (int j=0; j<count; j++) {
      MUST(at+18<=d.len);
      size_t width=(size_t)get_word(d.bytes+at,8);
      size_t vars=(size_t)get_word(d.bytes+at+8,8);
      MUST(at+18+2*vars<=d.len);
      MUST(get_word(d.bytes+at+16+2*vars,2)==(unsigned)(i ? spine[j] : tree[j])+1);
      at+=8+width;
    }
    MUST(at==d.len);
  }
  roundtrip(k,p,(const char *)domain_source);
  printf("prelude: %zu checked definitions, %zu bytes of arena\n",k->done,k->arena.used_bytes);
}

static void binder_sorts(Kernel *k, Profile *p) {
  Catalog c={k,p,NULL,0};
  for (int sort=VAR; sort<=DVAR; sort++) {
    N *dom=sort==VAR ? node(k,NAT,0) :
           sort==PVAR ? node(k,INTERVAL,0) : literal(k,SHAPE,2);
    N *pi=arrow(k,dom,node(k,NAT,0));
    MUST(pi->a[1]->tag==sort);
    Record t=type_record(&c,pi);
    size_t pos=sort==DVAR ? 126 : 118;
    MUST(t.len==pos+2+34 && get_word(t.bytes+pos,2)==(unsigned)sort+1);
    unsigned char changed[164];
    memcpy(changed,t.bytes,t.len);
    for (int other=VAR; other<=DVAR; other++) {
      set_word(changed+pos,(unsigned)other+1,2);
      MUST(record_valid(p,changed,t.len)==(sort==other));
    }
  }
}

static void cell_records(Kernel *k, Profile *p, Profile *previous) {
  static const struct {
    int tag, arity;
    size_t length;
    const char *primitive, *value;
  } expected[]={
    {FREE_TREE,3,766,"121e08c695a3be61d607f8058f839729918c51cb217d7278b18bcc2121c4fe61",
                    "093c8b86f907dd470383bee1118bd6ee2c3e30c1d51d5f8bf976d5fd47112102"},
    {LEAF,2,738,"11301013d85d3f3778948408663953632b222baaad4db28ad98a5eb7928fa91c",
                "069f9f6ef01768e235aec0d7516afdc739e92393fa24ea23058d8a1d638acac9"},
    {FORK,3,1734,"1c5b73e5062c855771265a11c11360cba9d89ee4625411b43df8e26853a1b0c7",
                 "0d65a0362f40a9c5adcf2a18446e16c239dde014fd64b6d7deb094632c236388"},
    {FREE_IND,5,13198,"2a940dfec0e01b52a1b5faf4b295d8df840ac769a2c99cd3b119b46e8143c11a",
                     "1f5d9692cbbfa4d64566c4437679a9492e26aab704fa14377f84e9bc126f1915"}
  };
  checked(k,"def T := Free Flag (fun b => Unit) Nat\ndef l := leaf T 19\n"
    "def r := fork T flagNo (fun u => l)\n"
    "def z := freeInd T (fun t => Nat) (fun n => n) (fun b f ih => ih unit) r");
  Hash names[4];
  MUST(k->done==4 && CASE_IND==89);
  for (size_t i=0; i<4; i++) {
    int tag=expected[i].tag, n=expected[i].arity;
    MUST((size_t)tag==90+i && node_valid(tag,n,0,NULL));
    MUST(!node_valid(tag,n-1,0,NULL) && !node_valid(tag,n+1,0,NULL));
    MUST(!node_valid(tag,n,1,NULL));
    Record prim=p->prim[tag];
    expect_hash(prim.hash,expected[i].primitive);
    Catalog c={k,p,names,i};
    Record t=type_record(&c,k->defs[i].value.ty);
    Record d=definition_record(&c,i,t.hash);
    names[i]=d.hash;
    MUST(d.len==expected[i].length && get_word(d.bytes+82,2)==91+i);
    MUST(!memcmp(d.bytes+84,prim.hash.v,32));
    expect_hash(d.hash,expected[i].value);
    MUST(record_valid(p,d.bytes,d.len) && !record_valid(previous,d.bytes,d.len));
    MUST(!record_valid(p,d.bytes,d.len-1));
    d.bytes[84]^=1;
    MUST(!record_valid(p,d.bytes,d.len));
    d.bytes[84]^=1;
    set_word(d.bytes+74,get_word(d.bytes+74,8)-1,8);
    MUST(!record_valid(p,d.bytes,d.len));
  }
  Hash alpha=roundtrip(k,p,"def U := Free Flag (fun c => Unit) Nat\ndef base := leaf U 19\n"
    "def tip := fork U flagNo (fun x => base)\n"
    "def end := freeInd U (fun e => Nat) (fun x => x) (fun c k recs => recs unit) tip");
  MUST(hash_equal(alpha,names[3]));
  Hash changed=roundtrip(k,p,"def U := Free Flag (fun c => Unit) Nat\ndef base := leaf U 19\n"
    "def tip := fork U flagNo (fun x => base)\n"
    "def end := freeInd U (fun e => Nat) (fun x => 19) (fun c k recs => recs unit) tip");
  MUST(!hash_equal(changed,names[3]));
  Hash simple=roundtrip(k,p,"def T := Free Flag (fun b => Unit) Nat\ndef x := leaf T 19");
  Hash alias=roundtrip(k,p,"def T := Free Flag (fun b => Unit) Nat\ndef U := T\ndef x := leaf U 19");
  MUST(!hash_equal(simple,alias));
}

static void byte_records(Kernel *k,Profile *p,Profile *old,int stage,int pages) {
  int tag=pages?PAGE_RUN:BYTE_RUN;
  unsigned code=pages?96:95;
  MUST(BYTE_RUN==94 && PAGE_RUN==95 && node_valid(tag,2,0,NULL));
  MUST(!node_valid(tag,1,0,NULL) && !node_valid(tag,3,0,NULL));
  MUST(!node_valid(tag,2,1,NULL));
  MUST(p->prim[tag].len==(pages?347:271));
  checked(k,pages?"def digest := pageRun 0 nil":"def digest := byteRun 0 nil");
  Catalog c={k,p,NULL,0};
  Record t=type_record(&c,k->defs[0].value.ty);
  Record d=definition_record(&c,0,t.hash);
  /* Fix both child positions and all three inferred judgments. No
     serializer or reader contributes to the expected field layout. */
  unsigned char ty[194]="purview\0\1\1",def[578]="purview\0\1\2";
  memcpy(ty+10,p->rules.v,32);
  ty[49]=144;
  ty[51]=27;  memcpy(ty+52,p->prim[OPTION].hash.v,32);
  ty[85]=86;  memcpy(ty+86,p->prim[LIST].hash.v,32);
  ty[119]=41; memcpy(ty+120,p->prim[FIN].hash.v,32);
  ty[153]=20; memcpy(ty+154,p->prim[NUM].hash.v,32);
  ty[192]=1; /* 256 */
  MUST(t.len==sizeof ty && !memcmp(t.bytes,ty,sizeof ty));
  memcpy(def+10,p->rules.v,32);
  memcpy(def+42,t.hash.v,32);
  def[81]=110;
  def[83]=(unsigned char)code; memcpy(def+84,p->prim[tag].hash.v,32);
  def[117]=42; memcpy(def+118,p->prim[FIN_LIT].hash.v,32);
  def[159]=87; memcpy(def+160,p->prim[NIL].hash.v,32);
  def[199]=3;
  def[207]=152; memcpy(def+216,ty+50,144);
  def[367]=84;  memcpy(def+376,ty+118,76);
  def[450]=0; def[451]=pages?11:17;
  def[459]=118; memcpy(def+468,ty+84,110);
  MUST(d.len==sizeof def && !memcmp(d.bytes,def,sizeof def));
  if (stage==7) {
    MUST(!pages);
    expect_hash(t.hash,"07a726f19aee2b13f4384ba95ad1a51b9bd40f17b259bd03bf60ea8e6569eedc");
    expect_hash(d.hash,"297574b710c8cae12932cf6fede6d46f0feb19c7deedc75109a74111808ea191");
  } else {
    MUST(stage==8);
    expect_hash(t.hash,"1f38deb2e01fcc6cd2cb6767e62d8f0e1ba9986d2f069f970d11b936e46d1055");
    expect_hash(d.hash,pages?"0d823da0513ff1b2d1444ce88876ea47aa0f92f3a0d3395dc97ebc78b4f3b313":
                             "022f4bf6f149b0925961f607ddc39c3dcda3291004bce6d88891ee0d41e2f25d");
  }
  for (size_t i=0;i<sizeof def;i++) MUST(!record_valid(p,def,i));
  for (size_t i=0;i<sizeof ty;i++) MUST(!record_valid(p,ty,i));
  MUST(get_word(d.bytes+82,2)==code && !memcmp(d.bytes+84,p->prim[tag].hash.v,32));
  def[83]=(unsigned char)(pages?95:96);
  MUST(!record_valid(p,def,sizeof def));
  MUST(record_valid(p,d.bytes,d.len) && !record_valid(old,d.bytes,d.len));
  MUST(!record_valid(p,d.bytes,d.len-1));
  d.bytes[84]^=1;
  MUST(!record_valid(p,d.bytes,d.len));
  d.bytes[84]^=1;
  set_word(d.bytes+74,get_word(d.bytes+74,8)-1,8);
  MUST(!record_valid(p,d.bytes,d.len));
  Hash a=roundtrip(k,p,pages?"def x := pageRun 0 nil":"def x := byteRun 0 nil");
  Hash b=roundtrip(k,p,pages?"def y := pageRun 1 nil":"def y := byteRun 1 nil");
  Hash z=roundtrip(k,p,pages?"def z := pageRun 0 (cons 0 nil)":"def z := byteRun 0 (cons 0 nil)");
  MUST(hash_equal(d.hash,a) && !hash_equal(a,b) && !hash_equal(a,z));
}

static void run(Kernel *k) {
  jmp_buf f;
  k->abort=&f;
  if (setjmp(f)) { diag_print(&k->diag,stderr); exit(1); }
  Profile p;
  init_profile(k,&p);
  vectors(&p);
  MUST(CASE_IND==LIST_IND+1 && node_valid(CASE_IND,5,0,NULL));
  MUST(!node_valid(CASE_IND,4,0,NULL));
  MUST(!node_valid(CASE_IND,5,1,NULL));
  Profile older={0}, old={0}, cells={0}, bytes={0};
  historical(k,&older,&p,"purview/rules/1/s2-v1/transparent-all/d6/i32/u01/word64",LIST_IND);
  historical(k,&old,&p,"purview/rules/1/s4-v2/transparent-all/d6/i32/u01/word64",CASE_IND);
  historical(k,&cells,&p,"purview/rules/1/s5-v4/transparent-all/d6/i32/u01/word64",FREE_IND);
  historical(k,&bytes,&p,"purview/rules/1/s7-v5/transparent-all/d6/i32/u01/word64",BYTE_RUN);
  golden(k,&older,3);
  golden(k,&old,4);
  golden(k,&cells,5);
  cell_records(k,&cells,&old);
  golden(k,&bytes,7);
  byte_records(k,&bytes,&cells,7,0);
  golden(k,&p,8);
  byte_records(k,&p,&bytes,8,0);
  byte_records(k,&p,&bytes,8,1);
  binder_sorts(k,&p);
  annotations(k,&p);
  Hash a=roundtrip(k,&p,"def x := 19\ndef a := fun (i : I) (d : D 2) (y : Nat) => pair x y");
  Hash b=roundtrip(k,&p,"-- comment\ndef q := 19\n\n def t := fun (j : I) (v : D 2) (x : Nat) => pair q x");
  Hash c=roundtrip(k,&p,"def x := natAdd 10 9 fits\ndef a := fun (i : I) (d : D 2) (y : Nat) => pair x y");
  MUST(hash_equal(a,b) && !hash_equal(a,c));
  a=roundtrip(k,&p,"def x := fun (b : Flag) => caseInd Flag (fun t => Nat) 2 7 b");
  b=roundtrip(k,&p,"def y := fun (f : Flag) => caseInd Flag (fun z => Nat) 2 7 f");
  c=roundtrip(k,&p,"def x := fun (b : Flag) => caseInd Flag (fun t => Nat) 2 8 b");
  MUST(hash_equal(a,b) && !hash_equal(a,c));
  a=roundtrip(k,&p,"def x := fun (a b : Nat) => a");
  b=roundtrip(k,&p,"def x := fun (a b : Nat) => b");
  MUST(!hash_equal(a,b));
  /* A checked lambda uses its expected domain in the elaborated body.
     Preserve the explicit type expression that conversion discharged. */
  a=roundtrip(k,&p,"def A := Nat\ndef ident : Nat -> Nat := fun (x : A) => x");
  b=roundtrip(k,&p,"def A := Nat\ndef ident : Nat -> Nat := fun (x : Nat) => x");
  c=roundtrip(k,&p,"def U := Type 0\ndef A : U := Nat\ndef ident : Nat -> Nat := fun (x : A) => x");
  MUST(!hash_equal(a,b) && !hash_equal(a,c) && !hash_equal(b,c));
  a=roundtrip(k,&p,"def A := Nat\ndef B := A\ndef ident : Nat -> Nat := fun (x : A) => x");
  b=roundtrip(k,&p,"def A := Nat\ndef B := A\ndef ident : Nat -> Nat := fun (x : B) => x");
  MUST(!hash_equal(a,b));
  a=roundtrip(k,&p,"def Q := Coeq Nat Nat (fun x => x) (fun x => x)\ndef q := classOf Q 4");
  b=roundtrip(k,&p,"def Q := Coeq Nat Nat (fun x => x) (fun x => x)\ndef P := Q\ndef q := classOf P 4");
  MUST(!hash_equal(a,b));
  a=roundtrip(k,&p,"def x := fun (i : I) => hcomp Nat (on (at0 i) (fun j => 0) emptySys) 0");
  b=roundtrip(k,&p,"def x := fun (d : D 1) => hcomp Nat (on (d0 d 0) (fun j => 0) emptySys) 0");
  MUST(!hash_equal(a,b));
  roundtrip(k,&p,"def f := fun (d : D 2) => 1\ndef q := fun (e : D 3) => f (dmap e mxx)");
  puts("records: 3 permutation lanes, 66 lengths, 3 wire vectors per profile (S3, S4, S5, S7, S8), 4 cell records, byte and page calls, malformed frames, scopes and alpha invariance passed");
}

int main(void) {
  fifths();
  Kernel k={0};
  k.file="record.lang";
  k.fuel=4000000;
  arena_init(&k.arena,(size_t)256<<20);
  run(&k);
  arena_release(&k.arena);
  return 0;
}
