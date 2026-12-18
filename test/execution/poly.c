#include "test.h"
#include "execution/polynomial.h"

static XExt direct(const XExt *coeff,unsigned bound,XBase x) {
  uint64_t a=0,b=0;
  while (bound) {
    bound--;
    a=(a*x+coeff[bound].a)%XP_P;
    b=(b*x+coeff[bound].b)%XP_P;
  }
  return (XExt){(XBase)a,(XBase)b};
}

static void equal(XExt a,XExt b) {
  REQUIRE(a.a==b.a && a.b==b.b);
}

void test_poly(void) {
  static XExt coeff[XP_N],points[XP_N],next[XP_N];
  for (unsigned i=0;i<XP_BOUND;i++) coeff[i]=(XExt){3*i*i+17,7*i*i+6};
  memcpy(points,coeff,sizeof coeff);
  xp_evaluate(points,XP_N,31);
  unsigned n=XP_N,limit=XP_BOUND;
  XBase offset=31;
  for (unsigned r=0;r<=6;r++) {
    XBase w=xf_pow(31,(XP_P-1)/n),x=offset;
    for (unsigned j=0;j<n;j++,x=xf_mul(x,w)) equal(points[j],direct(coeff,limit,x));
    if (r==6) break;
    XExt beta={r+20,98-r};
    xp_fold(points,next,n,offset,beta);
    memcpy(points,next,n/2*sizeof *points);
    for (unsigned i=0;i<limit/2;i++) coeff[i]=xe_add(coeff[2*i],xe_mul(beta,coeff[2*i+1]));
    n/=2;
    limit/=2;
    offset=xf_mul(offset,offset);
  }
  REQUIRE(n==32 && limit==9);
  REQUIRE(xp_finish(points,offset));
  for (unsigned i=0;i<limit;i++) equal(points[i],coeff[i]);
  for (unsigned i=9;i<32;i++) {
    memset(points,0,32*sizeof *points);
    memcpy(points,coeff,9*sizeof *points);
    points[i].b=1;
    xp_evaluate(points,32,offset);
    REQUIRE(!xp_finish(points,offset));
  }
  xp_evaluate(coeff,128,1);
  XExt saved=coeff[117];
  xp_interpolate(coeff,128,1);
  xp_evaluate(coeff,128,1);
  equal(coeff[117],saved);
  puts("execution: 4064 direct evaluations, 6 folds, all 23 forbidden final terms");
}
