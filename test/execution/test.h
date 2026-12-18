#ifndef PURVIEW_EXECUTION_TEST_H
#define PURVIEW_EXECUTION_TEST_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "execution/air.h"

#define REQUIRE(x) do { if (!(x)) { \
  fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); \
} } while (0)

void test_entry(XProgram *program);
void vector_entry(XProgram *program);
void write_vectors(const XProgram *program);
void test_trace(void);
void test_proof(const XProgram *program);
void test_wire(const XProgram *program);
void test_math(void);
void test_poly(void);

static inline void integer(uint8_t *s,uint64_t n) {
  for (unsigned i=0;i<8;i++) s[7-i]=(uint8_t)(n>>(8*i));
}

/* One row of the test model. All coins and private values in this
   corpus are public. Use subtraction to decide the carry out. */
static inline void example(XClaim *c,XOpening *w,uint64_t x,uint64_t y) {
  memset(c,0,sizeof *c);
  for (unsigned i=0;i<32;i++) {
    c->request[i]=(uint8_t)(i+1);
    c->authority[i]=c->observer[i]=(uint8_t)(32-i);
    w->nonce[i]=(uint8_t)i;
  }
  c->epoch=c->observed_at=19;
  c->observed=c->x=x;
  w->y=y;
  xp_commit(w,c->commitment);
  c->written=2;
  if (x<=UINT64_MAX-y) {
    c->answer[1]=1;
    integer(c->answer+2,x+y);
    c->written=10;
  }
}
#endif
