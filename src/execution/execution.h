#ifndef PURVIEW_EXECUTION_H
#define PURVIEW_EXECUTION_H

#include <stddef.h>
#include <stdint.h>

/* One experimental relation. No program selection from a proof.
   The caller supplies the independently checked program and observation.
   All live objects, including input and output spans, must be disjoint. */
enum {
  XP_PROGRAM=486, XP_STATEMENT=673, XP_PROOF=156072
};
typedef struct { uint8_t bytes[XP_PROGRAM]; } XProgram;
typedef struct {
  uint8_t request[32], authority[32], observer[32], commitment[32];
  uint64_t epoch, observed_at, observed, x;
  uint8_t answer[10];
  size_t written;
} XClaim;
typedef struct { uint64_t y; uint8_t nonce[32]; } XOpening;

/* Each successful call must fill n bytes with fresh independent uniform
   private randomness. No short fills, retries after failure or seed reuse. */
typedef int (*XRandom)(void *context,uint8_t *out,size_t n);

void xp_commit(const XOpening *opening,uint8_t out[32]);
int xp_statement(const XProgram *program,const XClaim *claim,
                 uint8_t *statement,size_t size);
int xp_prove(const XProgram *program,const XClaim *claim,const XOpening *opening,
             XRandom random_bytes,void *context,uint8_t *proof,size_t size);
int xp_verify(const XProgram *program,const XClaim *expected,
              const uint8_t *statement,size_t length,const uint8_t *proof,size_t size);

#endif
