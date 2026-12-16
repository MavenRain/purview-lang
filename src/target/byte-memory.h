#ifndef PURVIEW_BYTE_MEMORY_H
#define PURVIEW_BYTE_MEMORY_H

#include "target/byte.h"

/* The embedding provides live objects of the specified sizes on a
   flat address space. Compare distances so an endpoint cannot wrap. */
static inline int disjoint(const void *a,size_t n,const void *b,size_t m) {
  uintptr_t x=(uintptr_t)a,y=(uintptr_t)b;
  return !n || !m || (x<y?y-x>=n:x-y>=m);
}

static inline const char *buffers(const void *space,size_t bytes,
    const uint8_t *in,size_t n,uint8_t *out,size_t cap,size_t *written) {
  if (!in || n>BYTE_IN) return "REFUSE_ENCODING";
  if ((bytes && !space) || !out || cap<BYTE_OUT || !written ||
      !disjoint(in,n,out,BYTE_OUT) || !disjoint(in,n,written,sizeof *written) ||
      !disjoint(out,BYTE_OUT,written,sizeof *written) ||
      !disjoint(space,bytes,in,n) || !disjoint(space,bytes,out,BYTE_OUT) ||
      !disjoint(space,bytes,written,sizeof *written)) return "REFUSE_MEMORY";
  return NULL;
}
#endif
