#include <string.h>
#include "air.h"
#include "bytes/internal.h"

uint32_t xp_read32(const uint8_t *p) {
  return (uint32_t)p[0]<<24 | (uint32_t)p[1]<<16 | (uint32_t)p[2]<<8 | p[3];
}

void xp_store32(uint8_t *p,uint32_t n) {
  for (unsigned i=0;i<4;i++) p[3-i]=(uint8_t)(n>>(8*i));
}

static void store64(uint8_t *p,uint64_t n) {
  xp_store32(p,(uint32_t)(n>>32));
  xp_store32(p+4,(uint32_t)n);
}

void xp_commit(const XOpening *w,uint8_t out[32]) {
  uint8_t buf[48]="PV11open";
  memcpy(buf+8,w->nonce,32);
  store64(buf+40,w->y);
  pv_sha256(buf,sizeof buf,out);
}

void xp_header(uint8_t out[XP_HEADER],int proof) {
  static const uint32_t params[]={XP_P,XP_G,XP_H,XP_MASK,XP_N,XP_WIDTH,XP_TRACE_DEG,XP_BOUND,
                                  XP_QUERIES,XP_ROUNDS,XP_FINAL,XP_PROOF,XP_STATEMENT,XP_TRIES};
  memcpy(out,proof?"pv11fri1":"pv11stmt",8);
  for (unsigned i=0;i<14;i++) xp_store32(out+8+4*i,params[i]);
}

int xp_statement(const XProgram *program,const XClaim *c,uint8_t *out,size_t size) {
  /* Keccak-256 of the independently reconstructed 486-byte record.
     A new program or allowance needs a new profile and review. */
  static const uint8_t pin[32]={
    0x12,0x60,0x84,0x54,0x5d,0x40,0x42,0x8c,0xfa,0xa8,0xd4,0x0c,0x23,0xb8,0x5b,0x4e,
    0xc0,0x0b,0x9b,0x82,0x1b,0x66,0xaa,0x78,0xc7,0xba,0x90,0xc7,0x0e,0xd1,0x26,0xb5
  };
  static const uint8_t zero[32]={0};
  if (!program || !c || !out || size!=XP_STATEMENT ||
      !memcmp(c->request,zero,32) || !memcmp(c->authority,zero,32) ||
      memcmp(c->authority,c->observer,32) || c->epoch!=c->observed_at || c->x!=c->observed ||
      c->answer[0] || c->answer[1]>1 || c->written!=2u+8u*c->answer[1] ||
      (c->written==2 && memcmp(c->answer+2,zero,8))) return 0;
  uint8_t hash[32];
  pv_keccak256(program->bytes,XP_PROGRAM,hash);
  if (memcmp(pin,hash,32)) return 0;
  xp_header(out,0);
  memcpy(out+64,program->bytes,XP_PROGRAM);
  memcpy(out+550,c->request,32);
  memcpy(out+582,c->authority,32);
  store64(out+614,c->epoch);
  store64(out+622,c->x);
  memcpy(out+630,c->commitment,32);
  out[662]=(uint8_t)c->written;
  memcpy(out+663,c->answer,10);
  return 1;
}
