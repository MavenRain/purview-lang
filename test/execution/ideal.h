#ifndef PURVIEW_TEST_EXECUTION_IDEAL_H
#define PURVIEW_TEST_EXECUTION_IDEAL_H

#include "execution/air.h"

/* Test-only arithmetic and observations in ideal models. These
   functions have no entry in the compiler or the verifier. */
typedef struct {
  uint64_t challenges,exceptions;
  unsigned visited,paired,air_degree,identity_degree,points;
} Estimate;

typedef struct {
  unsigned rows,pairs,folds,packets;
  unsigned duplicates,neighbors,retries;
} Seen;

int interaction(unsigned threshold,unsigned shift,unsigned rounds,Estimate *out);
int simulate(const XProgram *program,const XClaim *claim,unsigned seed,
             uint8_t *out,Seen *seen);
int model_check(const XProgram *program,const XClaim *claim,const uint8_t *statement,
                size_t size,const uint8_t *proof,size_t length);
void model_hash(const uint8_t *p,unsigned n,uint8_t *out);
void model_omit(int omit);
#endif
