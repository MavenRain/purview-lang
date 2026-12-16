#ifndef PURVIEW_BYTES_ABI_H
#define PURVIEW_BYTES_ABI_H
#include "bytes.h"

enum { BYTE_IN=PV_INPUT+8, BYTE_OUT=PV_OUTPUT+10, BYTE_AT=45056,
       BYTE_RESULT=53264, BYTE_STACK=40960 };

/* The common layout has one length-prefixed byte input. The answer
   starts with success, then an option tag and a length if present. */
static inline int input_ok(const uint8_t *in,unsigned n) {
  if (n<8 || n>BYTE_IN) return 0;
  for (unsigned i=0;i<6;i++) if (in[i]) return 0;
  return (unsigned)in[6]*256+in[7]==n-8;
}
static inline unsigned packet(unsigned pages,unsigned op,const uint8_t *in,unsigned n,uint8_t *out) {
  unsigned len=pages?pv_page(op,in+8,n-8,out+10):pv_bytes(op,in+8,n-8,out+10);
  out[0]=0;
  out[1]=len!=PV_NONE;
  if (len==PV_NONE) return 2;
  for (unsigned i=2;i<8;i++) out[i]=0;
  out[8]=(uint8_t)(len>>8);
  out[9]=(uint8_t)len;
  return len+10;
}
static inline unsigned byte_packet(unsigned op,const uint8_t *in,unsigned n,uint8_t *out) {
  return packet(0,op,in,n,out);
}
#endif
