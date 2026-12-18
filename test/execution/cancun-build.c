/* A local cost study for one pinned relation. This translation has no
   interface to the checked target emitter or to a transaction sender. */
#include "test.h"
#include "vectors.h"
#include "cancun.h"
#include "execution/field.h"
#include "bytes/internal.h"
#include "cancun-emit.h"
#include "cancun-transcript.h"
#include "cancun-fold.h"
#include "cancun-air.h"

static void initialize_sha(void) {
  uint8_t data[352]={0};
  for (unsigned i=0;i<64;i++) xp_store32(data+4*i,xp_k[i]);
  for (unsigned i=0;i<8;i++) xp_store32(data+256+4*i,xp_iv[i]);
  memcpy(data+288,"PV11open",8);
  data[288+48]=128;
  xp_store32(data+288+60,384);
  for (unsigned i=0;i<sizeof data;i+=32) {
    word32(data+i); lit(CONSTANTS+i); op(E_STORE);
  }
}

static void reply(unsigned verdict) {
  lit(verdict); lit(0); op(E_STORE);
  lit(1); lit(31); op(E_RETURN);
}

int xc_build(XCImage *image,const XProgram *record) {
  uint8_t pub[XP_STATEMENT];
  XClaim c=expected(0);
  if (!image || !xp_statement(record,&c,pub,sizeof pub)) return 0;
  memset(image,0,sizeof *image);
  a=(Assembly){.img=image,.weight=1};
  REQUIRE(END_REG*32<=CONSTANTS && BLOCK+64<=ALPHAS && GAMMAS+8*XP_WIDTH+24<=16384);
  a.reject=label(); a.coin=label(); a.path=label(); a.power=label(); a.pack=label();
  framing(pub);
  transcript();
  a.group=XC_AIR;
  initialize_sha();
  assign(POSITION,FIRST);
  Loop q=loop(QUERY,XP_QUERIES);
    a.group=XC_TRANSCRIPT;
    query_index();
    a.group=XC_PATH;
    first_pairs();
    composition();
    folds();
  end(q);
  a.group=XC_FRAME;
  get(POSITION); lit(XC_SIZE); op(E_EQ); must_true();
  reply(1);
  mark(a.reject);
  reply(0);
  coin_routine();
  power_routine();
  path_routine();
  pack_routine();
  REQUIRE(!a.height);
  for (unsigned i=0;i<a.fixups;i++) {
    Fix f=a.patch[i];
    unsigned pc=a.where[f.target];
    REQUIRE(pc && pc<image->length && image->code[pc]==E_LABEL);
    image->code[f.at]=(uint8_t)(pc>>8);
    image->code[f.at+1]=(uint8_t)pc;
  }
  image->peak+=a.extra;
  image->memory=16384;
  uint64_t expansion;
  REQUIRE(evm_memory(0,image->memory,&expansion));
  image->parts[XC_FRAME]+=expansion;
  for (unsigned i=0;i<XC_GROUPS;i++) image->gas+=image->parts[i];
  return 1;
}
