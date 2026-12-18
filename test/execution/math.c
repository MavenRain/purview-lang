#include "test.h"
#include "execution/field.h"

/* A small independent oracle. Keep a 64-bit accumulator and use the
   defining polynomial twice, without Karatsuba or the field helpers. */
static uint64_t power(uint64_t x,uint32_t n) {
  uint64_t y=1;
  for (uint32_t bit=UINT32_C(1)<<31;bit;bit>>=1) {
    y=y*y%XP_P;
    if (n&bit) y=y*x%XP_P;
  }
  return y;
}

void test_math(void) {
  REQUIRE(XP_P==2013265921 && XP_G==31 && XP_P-1==15*(1<<27));
  for (uint64_t i=2;i*i<=XP_P;i++) REQUIRE(XP_P%i);
  REQUIRE(power(XP_G,XP_P-1)==1 && power(XP_G,(XP_P-1)/2)==XP_P-1);
  REQUIRE(power(XP_G,(XP_P-1)/3)!=1 && power(XP_G,(XP_P-1)/5)!=1);
  XBase omega=xf_pow(XP_G,(XP_P-1)/XP_N);
  REQUIRE(omega==power(31,(XP_P-1)/2048) && power(omega,1024)==XP_P-1);
  REQUIRE(power(31,2048)!=1 && XP_N/XP_H==16);
  uint32_t seed=2;
  for (unsigned i=0;i<8192;i++) {
    uint32_t v[4];
    for (unsigned j=0;j<4;j++) {
      seed=seed*1664525u+1013904223u;
      v[j]=i<16?((i>>j)&1)*(XP_P-1):seed%XP_P;
    }
    XExt a={v[0],v[1]},b={v[2],v[3]},m=xe_mul(a,b),s=xe_add(a,b);
    uint64_t l=a.a,r=a.b,u=b.a,w=b.b;
    REQUIRE(xf_add(a.a,b.a)==(l+u)%XP_P && xf_sub(a.a,b.a)==(l+XP_P-u)%XP_P);
    REQUIRE(xf_mul(a.a,b.a)==l*u%XP_P);
    REQUIRE(s.a==(l+u)%XP_P && s.b==(r+w)%XP_P);
    REQUIRE(m.a==(l*u+31*(r*w%XP_P))%XP_P && m.b==(l*w+r*u)%XP_P);
    if (l) REQUIRE(xf_mul(a.a,xf_pow(a.a,XP_P-2))==1);
  }
  puts("execution: prime, generator, extension and 8192 arithmetic vectors");
}
