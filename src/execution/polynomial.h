#ifndef PURVIEW_EXECUTION_POLYNOMIAL_H
#define PURVIEW_EXECUTION_POLYNOMIAL_H

#include "field.h"

/* Private prover operations on fixed radix-two domains. */
void xp_evaluate(XExt *f,unsigned n,XBase offset);
void xp_interpolate(XExt *f,unsigned n,XBase offset);
void xp_fold(const XExt *src,XExt *dst,unsigned n,XBase offset,XExt beta);
int xp_finish(XExt final[32],XBase offset);
#endif
