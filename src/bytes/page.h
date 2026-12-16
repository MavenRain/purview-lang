#ifndef PURVIEW_PAGE_H
#define PURVIEW_PAGE_H
#include "rows.h"

enum {
  POINT_MAKE, POINT_CHECK, ETH_PROOF, RANGE_MAKE, RANGE_CHECK, CHANGE_MAKE,
  CHANGE_SHAPE, CHANGE_CHECK, COLLECT, FRAME, COMPLETED
};
/* Malformed input returns none. The inner sum distinguishes a claim
   rejected by the verifier from an invalid byte representation. */
enum {
  ACCEPT, EMPTY_POINT, EMPTY_RANGE, MISSING_END, MISSING_START, OTHER_MODE,
  INVALID, ROOT_MISMATCH, FULL, SERIALIZATION
};
static inline int option_hash(Slice *s,Slice *h) {
  unsigned b;
  *h=(Slice){0,0};
  return flag(s,&b) && (!b || take(s,WIDTH,h));
}
static inline void option_field(Writer *w,Slice s) {
  put(w,s.p!=0);
  if (s.p) write_field(w,s);
}
static inline Slice at_key(const Table *t,Slice k) {
  for (unsigned i=0;i<t->n;i++)
    if (!order(t->row[i].key,k)) return t->row[i].value;
  return (Slice){0,0};
}
static inline void emit_rows(Writer *w,const Table *t,int patch) {
  write_number(w,t->n);
  for (unsigned i=0;i<t->n;i++) {
    const Row *r=t->row+i;
    write_field(w,r->key);
    if (patch) option_field(w,r->value);
    else write_field(w,r->value);
  }
}
static inline int same_field(Slice a,Slice b) {
  return (!a.p)==(!b.p) && !order(a,b);
}
static inline int add_row(Table *t,Slice k,Slice x) {
  if (t->n>=ROWS) return 0;
  t->row[t->n].key=k;
  t->row[t->n++].value=x;
  return 1;
}
unsigned pv_completed(Slice s,Writer *out);
#endif
