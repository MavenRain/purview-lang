#ifndef PURVIEW_EXECUTION_AIR_H
#define PURVIEW_EXECUTION_AIR_H

#include "execution.h"

enum {
  XP_P=2013265921, XP_G=31, XP_H=128, XP_MASK=64, XP_N=2048,
  XP_TRACE_DEG=192, XP_BOUND=576, XP_ROUNDS=6, XP_QUERIES=12,
  XP_FINAL=9, XP_TRIES=64, XP_HEADER=64,
  XP_PREFIX=360, XP_QUERY=12976, XP_ROW_PATH=2304, XP_PAIR_PATH=400
};
enum {
  X_STATE=0, X_WORD=X_STATE+256, X_BITS=X_WORD+32,
  X_SHA=X_BITS+64, X_FEED=X_SHA+16, X_LEFT=X_FEED+16,
  X_RIGHT=X_LEFT+4, X_REG0=X_RIGHT+4, X_REG1=X_REG0+4,
  X_SUM=X_REG1+4, X_CARRY=X_SUM+64, X_PAYLOAD=X_CARRY+4,
  X_SOME=X_PAYLOAD+4, X_LENGTH, X_STATUS, X_PC, X_OP, X_A, X_B,
  X_HALT, XP_WIDTH
};
typedef uint32_t XBase;
typedef struct { XBase a,b; } XExt;
typedef struct { XBase v[XP_WIDTH]; } XRow;
typedef struct { XRow row[XP_H]; } XTrace;

/* A fixed list of base-field residuals. The reference prover and the
   verifier perform their own batching and vanishing-polynomial division. */
enum { XP_CONSTRAINTS=615, XP_MAX_RESIDUALS=640 };
typedef struct { XBase v[XP_MAX_RESIDUALS]; unsigned count; } XResiduals;
void xp_air(const XClaim *claim,const XRow *cur,const XRow *next,
            const XBase weights[XP_H],XResiduals *out);
int xp_trace(const XClaim *claim,const XOpening *opening,XTrace *trace);

extern const uint32_t xp_iv[8],xp_k[64];
void xp_header(uint8_t out[XP_HEADER],int proof);
void xp_store32(uint8_t *out,uint32_t word);
uint32_t xp_read32(const uint8_t *in);

#endif
