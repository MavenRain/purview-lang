#include "test.h"
#include "bytes/internal.h"

/* Public, repeatable vector coins. These are deliberately predictable. */
typedef struct {
  unsigned seed,blocks,at,stop;
  uint8_t bytes[32];
} Coins;

static int coins(void *data,uint8_t *p,size_t n) {
  Coins *c=data;
  while (n--) {
    if (!c->at) {
      if (c->blocks==c->stop) return 0;
      uint8_t msg[24]="pv11test";
      integer(msg+8,c->seed);
      integer(msg+16,c->blocks++);
      pv_keccak256(msg,sizeof msg,c->bytes);
    }
    *p++=c->bytes[c->at++];
    c->at%=32;
  }
  return 1;
}

static int reject_all(void *data,uint8_t *p,size_t n) {
  size_t *count=data;
  *count+=n;
  REQUIRE(*count<=4096);
  memset(p,255,n);
  return 1;
}

static uint8_t pub[XP_STATEMENT],proof[XP_PROOF],other[XP_PROOF];
static unsigned refused;

static void refuse(const XProgram *p,const XClaim *c) {
  REQUIRE(!xp_verify(p,c,pub,sizeof pub,proof,sizeof proof));
  refused++;
}

static void change(const XProgram *p,const XClaim *c,size_t pos) {
  REQUIRE(pos<sizeof proof);
  proof[pos]^=1;
  refuse(p,c);
  proof[pos]^=1;
}

static void noncanonical(const XProgram *p,const XClaim *c,unsigned pos) {
  REQUIRE(pos+4<=XP_PROOF);
  uint32_t v=xp_read32(proof+pos);
  REQUIRE(v<XP_P);
  xp_store32(proof+pos,v+XP_P);
  refuse(p,c);
  xp_store32(proof+pos,v);
}

static void malformed(const XProgram *p,const XClaim *c) {
  REQUIRE(!xp_verify(p,c,NULL,sizeof pub,proof,sizeof proof));
  REQUIRE(!xp_verify(p,c,pub,sizeof pub,NULL,sizeof proof));
  REQUIRE(!xp_verify(NULL,c,pub,sizeof pub,proof,sizeof proof));
  REQUIRE(!xp_verify(p,NULL,pub,sizeof pub,proof,sizeof proof));
  REQUIRE(!xp_verify(p,c,pub,0,proof,sizeof proof));
  REQUIRE(!xp_verify(p,c,pub,sizeof pub-1,proof,sizeof proof));
  REQUIRE(!xp_verify(p,c,pub,sizeof pub+1,proof,sizeof proof));
  REQUIRE(!xp_verify(p,c,pub,SIZE_MAX,proof,sizeof proof));
  const size_t lengths[]={0,1,63,64,96,128,288,359,360,XP_PROOF-1,XP_PROOF+1,SIZE_MAX};
  for (unsigned i=0;i<sizeof lengths/sizeof *lengths;i++)
    REQUIRE(!xp_verify(p,c,pub,sizeof pub,proof,lengths[i]));
  for (unsigned i=0;i<sizeof pub;i++) {
    pub[i]^=1;
    refuse(p,c);
    pub[i]^=1;
  }
  /* Re-encode the changed claim too. Comparing to expected bytes alone
     cannot detect a stale proof for these self-consistent frames. */
  XClaim b;
#define REPLAY(change) do { b=*c; change; \
  REQUIRE(xp_statement(p,&b,pub,sizeof pub)); refuse(p,&b); \
} while (0)
  REPLAY(b.request[7]++);
  REPLAY(b.observed_at++; b.epoch++);
  REPLAY(b.authority[2]++; b.observer[2]++);
  REPLAY(b.x++; b.observed++);
  REPLAY(b.commitment[31]^=1);
  REPLAY(b.answer[8]^=1);
  REPLAY(b.written=2; memset(b.answer,0,10));
#undef REPLAY
  REQUIRE(xp_statement(p,c,pub,sizeof pub));
  for (unsigned i=0;i<64;i++) change(p,c,i);
  xp_store32(proof+40,0);
  refuse(p,c);
  xp_store32(proof+40,12);
  /* All roots, order, both limbs of every final coefficient. */
  for (unsigned i=0;i<7;i++) change(p,c,64+32*i);
  memcpy(other,proof,sizeof proof);
  memcpy(proof+128,other+160,32);
  memcpy(proof+160,other+128,32);
  refuse(p,c);
  memcpy(proof,other,sizeof proof);
  for (unsigned i=288;i<360;i+=4) {
    change(p,c,i+3);
    noncanonical(p,c,i);
  }
  /* Each packet carries four trace leaves, two (Q,B) leaves and
     five pairs of folded values. Check each leaf and path position. */
  unsigned pos=360;
  for (unsigned j=0;j<12;j++) {
    for (unsigned k=0;k<16;k++) {
      unsigned words=k<4?480:k<6?4:2;
      unsigned depth=k<6?11:10-(k-6)/2;
      change(p,c,pos+31);
      pos+=32;
      if (!j) for (unsigned a=0;a<words;a+=words>4?words-1:1) noncanonical(p,c,pos+4*a);
      change(p,c,pos+4*words-1);
      pos+=4*words;
      for (unsigned h=0;h<depth;h++,pos+=32)
        if (!j || h==j%depth) change(p,c,pos);
    }
    REQUIRE(pos==360+12976*(j+1));
  }
  REQUIRE(pos==sizeof proof);
  memcpy(other,proof,sizeof proof);
  memcpy(proof+360,other+360+12976,12976);
  refuse(p,c);
  memcpy(proof,other,sizeof proof);
  REQUIRE(xp_verify(p,c,pub,sizeof pub,proof,sizeof proof));
}

static unsigned produce(const XProgram *p,XClaim *c,XOpening *w,unsigned seed,uint8_t *to) {
  Coins rng={.seed=seed,.stop=UINT32_MAX};
  REQUIRE(xp_statement(p,c,pub,sizeof pub));
  REQUIRE(xp_prove(p,c,w,coins,&rng,to,XP_PROOF));
  REQUIRE(xp_verify(p,c,pub,sizeof pub,to,XP_PROOF));
  return rng.blocks;
}

void write_vectors(const XProgram *program) {
  for (unsigned i=0;i<2;i++) {
    XClaim c;
    XOpening w;
    example(&c,&w,i?UINT64_MAX:19,i?1:23);
    produce(program,&c,&w,i?21:7,proof);
    REQUIRE(fwrite(pub,1,sizeof pub,stdout)==sizeof pub);
    REQUIRE(fwrite(proof,1,sizeof proof,stdout)==sizeof proof);
  }
  REQUIRE(!fflush(stdout));
}

void test_proof(const XProgram *program) {
  XClaim c;
  XOpening w;
  example(&c,&w,19,23);
  unsigned blocks=produce(program,&c,&w,7,proof);
  REQUIRE(blocks>1000 && blocks==produce(program,&c,&w,7,other));
  REQUIRE(!memcmp(proof,other,sizeof proof));
  produce(program,&c,&w,8,other);
  REQUIRE(memcmp(proof+64,other+64,32));
  malformed(program,&c);
  memset(other,0x5a,sizeof other);
  size_t count=0;
  REQUIRE(!xp_prove(program,&c,&w,NULL,NULL,other,sizeof other));
  REQUIRE(!xp_prove(program,&c,&w,reject_all,&count,other,sizeof other));
  REQUIRE(count==64*4);
  Coins early={.seed=7,.stop=0},late={.seed=7,.stop=blocks-1};
  REQUIRE(!xp_prove(program,&c,&w,coins,&early,other,sizeof other));
  REQUIRE(!xp_prove(program,&c,&w,coins,&late,other,sizeof other));
  Coins fresh={.seed=7,.stop=UINT32_MAX};
  REQUIRE(!xp_prove(program,&c,&w,coins,&fresh,other,sizeof other-1));
  REQUIRE(!xp_prove(program,&c,&w,coins,&fresh,other,SIZE_MAX));
  REQUIRE(!fresh.blocks);
  Coins unused={.seed=7,.stop=UINT32_MAX};
  w.y++;
  REQUIRE(!xp_prove(program,&c,&w,coins,&unused,other,sizeof other));
  w.y--;
  c.answer[9]^=1;
  REQUIRE(!xp_prove(program,&c,&w,coins,&unused,other,sizeof other));
  REQUIRE(!unused.blocks);
  for (unsigned i=0;i<sizeof other;i++) REQUIRE(other[i]==0x5a);
  const uint64_t v[][2]={
    {0,0},{UINT64_MAX-1,1},{UINT64_MAX,1},{UINT64_MAX,UINT64_MAX},
    {0xffffffffULL,1},{0xffffffffffffULL,0x10002}
  };
  for (unsigned i=0;i<sizeof v/sizeof *v;i++) {
    example(&c,&w,v[i][0],v[i][1]);
    produce(program,&c,&w,19+i,other);
  }
  printf("execution: 9 verified proofs, %u mutations refused, fixed %u bytes\n",refused,XP_PROOF);
}
