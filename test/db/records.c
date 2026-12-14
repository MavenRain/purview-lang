/* Version 1 wire vectors. No database is opened by this test. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db/record.h"
#include "front/front.h"

#define MUST(c) do { if (!(c)) { fprintf(stderr,"records:%d: %s\n",__LINE__,#c); exit(1); } } while (0)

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
static void historical(Kernel *k, Profile *old, Profile *now) {
  const char version[]="purview/rules/1/s2-v1/transparent-all/d6/i32/u01/word64";
  Buffer m={.k=k};
  put_bytes(&m,version,sizeof version);
  old->params=now->params;
  for (int i=0; i<=LIST_IND; i++) {
    Record a=now->prim[i];
    MUST(a.len>=52 && get_word(a.bytes+42,2)==(unsigned)i+1);
    put_bytes(&m,a.bytes+42,a.len-42);
    int n=i==GRAPH ? -1 : i==APP ? -2 : i==WIT ? -3 : 0;
    while (n>=0 && n<=5 && !node_valid(i,n,0,NULL)) n++;
    MUST(n<=5);
    put_word(&m,(unsigned char)n,1);
  }
  p2_hash(old->rules.v,&old->params,m.p,m.n);
  for (int i=0; i<=LIST_IND; i++) {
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

static void golden(Kernel *k, Profile *p, int legacy) {
  checked(k,"def price := 19");
  Catalog c={k,p,NULL,0};
  Record t=type_record(&c,k->defs[0].value.ty);
  Record d=definition_record(&c,0,t.hash);
  Record nat=p->prim[NAT];
  if (legacy) {
    expect_hash(p->rules,"0aa0db2b6ac772b9b8ae57140064d2231111bdd512b23d28e2e5516338b936a5");
    expect_hash(nat.hash,"109532e9693ec24becd34ea80c0d32a63eca3b7067e6cab37925f651abb8e24f");
    expect_hash(p->prim[NUM].hash,"1ec0f25da87010079e6af6044d38303d81a5013ec0b7751b4d2e05629fc1ef4a");
    expect_hash(t.hash,"03d63f1471b55c8926742f45f3b943fc4df9c768d14d287f0a79d7314f1b2060");
    expect_hash(d.hash,"100a54949ecd6f7dada2152c00b381522d94638bc889cf6ba3003d2dab57cf13");
  } else {
    expect_hash(p->rules,"185aaafd9baedec84c358f392ff0359c9f5d9fc9bf52403ee78f168b4e39fec0");
    expect_hash(nat.hash,"0f5a2c2ebd4a6755ba0877ee02021734b2375a72d2bab7ae6359d2ec3cecfc5a");
    expect_hash(p->prim[NUM].hash,"1902e0f00e2d801c76c185a44c83bc5f698a4126e1d84135d9a6a072f23f83ab");
    expect_hash(t.hash,"1fe5715a2e36ff9f1346b79aea45c08d0112947163addfadc78710a4cbf9256e");
    expect_hash(d.hash,"2cfd1c2550522c67305b639a97f8987d492a660e144bd3a75dbc816d462c39dd");
    expect_hash(p->prim[CASE_IND].hash,"1760b9fb4d7cbbd449bd0d0d46a86446b92e4bb8908c88076af440c7a7f0cff5");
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
  Profile old={0};
  historical(k,&old,&p);
  golden(k,&old,1);
  golden(k,&p,0);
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
  puts("records: 3 permutation lanes, 66 lengths, 3 wire vectors per profile (S3 and S4), malformed frames, scopes and alpha invariance passed");
}

int main(void) {
  Kernel k={0};
  k.file="record.lang";
  k.fuel=4000000;
  arena_init(&k.arena,(size_t)256<<20);
  run(&k);
  arena_release(&k.arena);
  return 0;
}
