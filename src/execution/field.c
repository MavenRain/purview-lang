#include "field.h"

/* Inputs are canonical. Twice p fits in uint32_t. The largest base
   product is below 2^62. Reduce before multiplying by the nonsquare. */
XBase xf_add(XBase a,XBase b) {
  uint32_t c=a+b;
  return c>=XP_P?c-XP_P:c;
}

XBase xf_sub(XBase a,XBase b) {
  return a>=b?a-b:a+XP_P-b;
}

XBase xf_mul(XBase a,XBase b) {
  return (XBase)((uint64_t)a*b%XP_P);
}

XBase xf_pow(XBase a,XBase n) {
  XBase v=1;
  while (n) {
    if (n&1) v=xf_mul(v,a);
    a=xf_mul(a,a);
    n>>=1;
  }
  return v;
}

XExt xe_add(XExt x,XExt y) {
  return (XExt){xf_add(x.a,y.a),xf_add(x.b,y.b)};
}

XExt xe_mul(XExt x,XExt y) {
  XBase ac=xf_mul(x.a,y.a),bd=xf_mul(x.b,y.b);
  XBase sum=xf_mul(xf_add(x.a,x.b),xf_add(y.a,y.b));
  return (XExt){xf_add(ac,xf_mul(XP_G,bd)),xf_sub(xf_sub(sum,ac),bd)};
}
