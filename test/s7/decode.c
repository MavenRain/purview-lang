/* Challenge the inner decoder on unbound bytes as well as testing
   exact artifact identity in compare.c. Never execute a mutation. */
#include "checks.h"
#include "target/byte-machine.h"

static ByteMachine m;
static uint8_t b[BYTE_MODULE+1];
static size_t n;
static unsigned tests;
static void reject(size_t at,unsigned value) {
  CHECK(at<n && value!=b[at]);
  uint8_t old=b[at];
  b[at]=(uint8_t)value;
  if (byte_decode(&m,b,n,0)) {
    fprintf(stderr,"decoder accepted change at %zu to %u\n",at,value);
    exit(1);
  }
  b[at]=old;
  tests++;
}

int main(void) {
  FILE *f=fopen("build/bytes.wasm","rb");
  CHECK(f);
  n=fread(b,1,sizeof b,f);
  CHECK(n>256 && n<sizeof b && !ferror(f) && !fclose(f));
  CHECK(b[155]==47);
  for (unsigned op=0;op<OPERATIONS;op++) {
    b[155]=(uint8_t)op;
    CHECK(byte_decode(&m,b,n,op));
    CHECK(!byte_decode(&m,b,n,(op+1)%OPERATIONS));
  }
  b[155]=0;
  CHECK(!byte_decode(&m,b,SIZE_MAX,0));
  CHECK(!byte_decode(&m,b,n+1,0));
  for (size_t i=0;i<n;i+=37) { CHECK(!byte_decode(&m,b,i,0)); tests++; }
  reject(0,1); reject(4,2); reject(8,2);
  reject(10,255); reject(11,0); reject(13,126); reject(15,126);
  reject(77,2); reject(79,31); reject(80,16);
  reject(112,2); reject(115,0); reject(116,2); reject(117,2);
  reject(118,7); reject(120,2); reject(122,0); reject(125,193);
  reject(128,8); reject(131,3); reject(133,'c'); reject(145,1);
  reject(146,11); reject(149,31); reject(150,7); reject(151,1);
  reject(152,0); reject(152,0x40); reject(152,0x11); reject(152,0x1b);
  reject(153,1); reject(154,0x42); reject(155,17);
  reject(156,0x6a); reject(157,0); reject(157,32); reject(158,2);
  reject(161,0); reject(162,255); reject(163,0x7d);
  reject(164,4); reject(165,0x7f);
  printf("S7 decoder %u refusals and %u selector pairs\n",tests+2,OPERATIONS);
  return 0;
}
