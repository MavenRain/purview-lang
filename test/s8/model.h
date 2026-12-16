#ifndef PURVIEW_PAGE_MODEL_H
#define PURVIEW_PAGE_MODEL_H
#include "../s7/checks.h"

/* These numbers and encoders belong to the test model. */
enum { GEN_POINT, READ_POINT, EXPORT_ETH, GEN_RANGE, READ_RANGE, GEN_CHANGES,
       CHECK_SHAPE8, READ_CHANGES, COLLECT_ITEMS, FRAME_INFO, WORLD_TRACE, PAGE_COUNT };
enum { YES_PAGE, EMPTY_KEY, EMPTY_RANGE, NO_END, NO_START, WRONG_MODE,
       INVALID_PAGE, WRONG_HASH, CAPACITY, NO_SERIAL };
static inline void octet(V *v,unsigned a) {
  CHECK(a<=255 && v->n<sizeof v->p);
  v->p[v->n++]=(uint8_t)a;
}
static inline void raw8(V *v,const uint8_t *p,unsigned n) {
  CHECK(n<=sizeof v->p-v->n);
  if (n) memcpy(v->p+v->n,p,n);
  v->n+=n;
}
static inline void num(V *v,uint64_t a) {
  for (int i=7;i>=0;i--) octet(v,(unsigned)(a>>(8*i))&255);
}
static inline void join(V *v,const V *x) { raw8(v,x->p,x->n); }
static inline void field8(V *v,const V *x) { num(v,x->n); join(v,x); }
static inline void present(V *v,const V *x) {
  octet(v,x!=NULL);
  if (x) field8(v,x);
}
static inline void tagged8(V *v,unsigned a) { v->n=0; octet(v,a); }
static inline void hash8(unsigned m,const V *v,V *hash) {
  (m==MERKLE?reference_sha:reference_keccak)(v->p,v->n,hash->p);
  hash->n=32;
}
static inline void boundary(V *v,unsigned m,const V *key,const V *answer) {
  present(v,key);
  if (key) {
    octet(v,answer!=NULL);
    if (answer) {
      V h;
      hash8(m,answer,&h);
      join(v,&h);
    }
  }
}
static inline void trust(V *v,unsigned mode,const V *hash) {
  tagged8(v,mode); octet(v,hash!=NULL);
  if (hash) { CHECK(hash->n==32); join(v,hash); }
}
static inline void query8(V *v,const V *lo,const V *hi,int limit) {
  present(v,lo); present(v,hi);
  octet(v,limit>=0);
  if (limit>=0) num(v,(unsigned)limit);
}
static inline void pair8(V *v,const V *k,const V *x) { field8(v,k); field8(v,x); }
static inline void next8(V *v,const V *k,const V *hi) {
  octet(v,k!=NULL);
  if (k) { num(v,k->n+1); join(v,k); octet(v,0); present(v,hi); }
}
#define STATUS(op,in,status) do { V response; tagged8(&response,status); OK(op,in,response); } while (0)
void page_cases(void);
void output_edges(void);
void point_cases(void);
void storage_cases(void);
void limit_cases(void);
void limit_products(void);
void product_cases(void);
void world_cases(void);
void world_products(void);
void scan_trace(V *request,V *reply);
#endif
