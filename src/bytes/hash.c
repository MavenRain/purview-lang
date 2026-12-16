/* Freestanding bounded hashes for view data. The program database
   uses its own implementation and its own byte domains. */
#include "internal.h"

static uint32_t rotr(uint32_t x,unsigned n) {
  return (x>>n)|(x<<(32-n));
}

static void compress(uint32_t *h,const uint8_t *p) {
  static const uint32_t k[64]={
    0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
    0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
    0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
    0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
    0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
    0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
    0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
    0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
  };
  uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],z=h[7],w[16];
  for (unsigned i=0;i<64;i++) {
    if (i<16) {
      w[i]=((uint32_t)p[0]<<24)|((uint32_t)p[1]<<16)|((uint32_t)p[2]<<8)|p[3];
      p+=4;
    } else {
      uint32_t x=w[(i+1)&15],y=w[(i+14)&15];
      w[i&15]+=w[(i+9)&15]+(rotr(x,7)^rotr(x,18)^(x>>3))+(rotr(y,17)^rotr(y,19)^(y>>10));
    }
    uint32_t t=z+(rotr(e,6)^rotr(e,11)^rotr(e,25))+((e&f)^(~e&g))+k[i]+w[i&15];
    uint32_t u=(rotr(a,2)^rotr(a,13)^rotr(a,22))+((a&b)^(a&c)^(b&c));
    z=g; g=f; f=e; e=d+t; d=c; c=b; b=a; a=t+u;
  }
  h[0]+=a; h[1]+=b; h[2]+=c; h[3]+=d;
  h[4]+=e; h[5]+=f; h[6]+=g; h[7]+=z;
}

void pv_sha256(const uint8_t *p,unsigned n,uint8_t *out) {
  uint32_t h[8];
  h[0]=0x6a09e667; h[1]=0xbb67ae85; h[2]=0x3c6ef372; h[3]=0xa54ff53a;
  h[4]=0x510e527f; h[5]=0x9b05688c; h[6]=0x1f83d9ab; h[7]=0x5be0cd19;
  unsigned bits=8*n;
  while (n>=64) { compress(h,p); p+=64; n-=64; }
  uint8_t tail[64];
  for (unsigned i=0;i<n;i++) tail[i]=p[i];
  tail[n++]=128;
  while (n<64) tail[n++]=0;
  if (bits%512>=448) {
    compress(h,tail);
    for (unsigned i=0;i<64;i++) tail[i]=0;
  }
  for (unsigned i=0;i<4;i++) tail[63-i]=(uint8_t)(bits>>(8*i));
  compress(h,tail);
  for (unsigned i=0;i<32;i++) out[i]=(uint8_t)(h[i/4]>>(24-8*(i%4)));
}

static uint64_t rol(uint64_t x,unsigned n) {
  return (x<<n)|(x>>(64-n));
}

static void permutation(uint64_t *s) {
  static const uint64_t rc[24]={
    0x0000000000000001ULL,0x0000000000008082ULL,0x800000000000808aULL,0x8000000080008000ULL,
    0x000000000000808bULL,0x0000000080000001ULL,0x8000000080008081ULL,0x8000000000008009ULL,
    0x000000000000008aULL,0x0000000000000088ULL,0x0000000080008009ULL,0x000000008000000aULL,
    0x000000008000808bULL,0x800000000000008bULL,0x8000000000008089ULL,0x8000000000008003ULL,
    0x8000000000008002ULL,0x8000000000000080ULL,0x000000000000800aULL,0x800000008000000aULL,
    0x8000000080008081ULL,0x8000000000008080ULL,0x0000000080000001ULL,0x8000000080008008ULL
  };
  static const uint8_t next[24]={10,7,11,17,18,3,5,16,8,21,24,4,15,23,19,13,12,2,20,14,22,9,6,1};
  static const uint8_t rot[24]={1,3,6,10,15,21,28,36,45,55,2,14,27,41,56,8,25,43,62,18,39,61,20,44};
  for (unsigned r=0;r<24;r++) {
    uint64_t a[5];
    for (unsigned i=0;i<5;i++) a[i]=s[i]^s[i+5]^s[i+10]^s[i+15]^s[i+20];
    for (unsigned i=0;i<5;i++) {
      uint64_t d=a[(i+4)%5]^rol(a[(i+1)%5],1);
      for (unsigned j=i;j<25;j+=5) s[j]^=d;
    }
    uint64_t v=s[1];
    for (unsigned i=0;i<24;i++) {
      uint64_t old=s[next[i]];
      s[next[i]]=rol(v,rot[i]);
      v=old;
    }
    for (unsigned j=0;j<25;j+=5) {
      for (unsigned i=0;i<5;i++) a[i]=s[i+j];
      for (unsigned i=0;i<5;i++) s[j+i]=a[i]^((~a[(i+1)%5])&a[(i+2)%5]);
    }
    s[0]^=rc[r];
  }
}

void pv_keccak256(const uint8_t *p,unsigned n,uint8_t *out) {
  uint64_t s[25];
  for (unsigned i=0;i<25;i++) s[i]=0;
  while (n>=136) {
    for (unsigned i=0;i<136;i++) s[i/8]^=(uint64_t)p[i]<<(8*(i%8));
    permutation(s); p+=136; n-=136;
  }
  for (unsigned i=0;i<n;i++) s[i/8]^=(uint64_t)p[i]<<(8*(i%8));
  s[n/8]^=(uint64_t)1<<(8*(n%8));
  s[16]^=(uint64_t)1<<63;
  permutation(s);
  for (unsigned i=0;i<32;i++) out[i]=(uint8_t)(s[i/8]>>(8*(i%8)));
}
