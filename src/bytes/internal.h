#ifndef PURVIEW_BYTES_INTERNAL_H
#define PURVIEW_BYTES_INTERNAL_H

#include "bytes.h"

enum { ROWS=16, VALUE=2048, KEY=1024, WIDTH=32, ETHEREUM=0, MERKLEDB=1 };
typedef struct { const uint8_t *p; unsigned n; } Slice;
typedef struct { uint8_t *p; unsigned n, cap; int bad; } Writer;
typedef struct { Slice key, value; uint8_t account[110]; } Row;
typedef struct { Slice scope, prefix, digest; unsigned depth; } Exterior;
typedef struct { Exterior path[ROWS]; unsigned n; } Forest;
typedef struct { Row row[ROWS]; unsigned n; } Table;

static inline void put(Writer *w,unsigned v) {
  if (w->n>=w->cap) w->bad=1;
  else w->p[w->n++]=(uint8_t)v;
}
static inline void write_bytes(Writer *w,const uint8_t *p,unsigned n) {
  if (n>w->cap-w->n) { w->bad=1; return; }
  for (unsigned i=0;i<n;i++) w->p[w->n++]=p[i];
}
static inline int order(Slice a,Slice b) {
  unsigned n=a.n<b.n?a.n:b.n;
  for (unsigned i=0;i<n;i++) if (a.p[i]!=b.p[i]) return a.p[i]<b.p[i]?-1:1;
  return a.n==b.n?0:(a.n<b.n?-1:1);
}
/* Canonical RLP. All recorded lengths are at most 65535. */
static inline void header(Writer *w,unsigned base,unsigned n) {
  if (n<56) put(w,base+n);
  else {
    put(w,base+56+(n>=256));
    if (n>=256) put(w,n>>8);
    put(w,n);
  }
}
static inline void string(Writer *w,const uint8_t *p,unsigned n) {
  if (n!=1 || p[0]>=128) header(w,128,n);
  write_bytes(w,p,n);
}

void pv_sha256(const uint8_t *p,unsigned n,uint8_t *out);
void pv_keccak256(const uint8_t *p,unsigned n,uint8_t *out);
/* For the state trie use account keys only. For a storage trie use
   the suffix after scope. An empty scope also serves standalone slots. */
int pv_fold(unsigned mode,const Table *t,Slice scope,const Forest *forest,uint8_t *out);
int pv_trail(unsigned mode,const Table *t,Slice scope,Slice query,Writer *out);

#endif
