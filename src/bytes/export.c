/* Only built for the freestanding, single-page Wasm template. */
#include <stddef.h>
#include "abi.h"

void *memcpy(void *dst,const void *src,size_t n) {
  uint8_t *p=dst;
  const uint8_t *q=src;
  for (size_t i=0;i<n;i++) p[i]=q[i];
  return dst;
}
void *memset(void *dst,int b,size_t n) {
  uint8_t *p=dst;
  for (size_t i=0;i<n;i++) p[i]=(uint8_t)b;
  return dst;
}

unsigned run_bytes(unsigned size,unsigned op) {
  const uint8_t *input=(const uint8_t *)BYTE_AT;
  uint8_t *result=(uint8_t *)BYTE_RESULT;
  if (!input_ok(input,size)) return 0;
#ifdef PV_PAGES
  return packet(1,op,input,size,result);
#else
  return byte_packet(op,input,size,result);
#endif
}
