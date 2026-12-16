/* Separate C definitions for the comparison. No production headers.
   SHA-256 derives its constants from prime roots. Keccak uses coordinates,
   triangular offsets and the round bit generator. */
#include "checks.h"

static int fits_power(uint64_t x,unsigned n,unsigned prime) {
  /* Compare x^n to prime * 2^(32*n) using base 65536.
     x has at most 37 bits and n is two or three. */
  uint64_t a[9]={1};
  for (unsigned i=0;i<n;i++) {
    uint64_t b[9]={0};
    for (unsigned j=0;j<3*i+1 && j<7;j++)
      for (unsigned k=0;k<3;k++)
        b[j+k]+=a[j]*((x>>(16*k))&65535);
    for (unsigned j=0;j<9;j++) {
      a[j]=b[j]&65535;
      if (j<8) b[j+1]+=b[j]>>16;
    }
  }
  for (int j=8;j>=0;j--) {
    unsigned digit=(unsigned)j==2*n?prime:0;
    if (a[j]!=digit) return a[j]<digit;
  }
  return 1;
}
static uint32_t fraction(unsigned p,unsigned n) {
  uint64_t x=0;
  for (int i=36;i>=0;i--) {
    uint64_t y=x|((uint64_t)1<<i);
    if (fits_power(y,n,p)) x=y;
  }
  return (uint32_t)x;
}

static uint32_t right(uint32_t x,int n) { return (x>>n)|(x<<(32-n)); }

void reference_sha(const uint8_t *msg,unsigned n,uint8_t *out) {
  static uint32_t initial[8],k[64];
  if (!k[0]) {
    for (unsigned p=2,j=0;j<64;p++) {
      unsigned d=2;
      while (d*d<=p && p%d) d++;
      if (d*d<=p) continue;
      if (j<8) initial[j]=fraction(p,2);
      k[j++]=fraction(p,3);
    }
    CHECK(initial[7]==0x5be0cd19 && k[63]==0xc67178f2);
  }
  uint8_t buf[DATA_MAX+128]={0};
  CHECK(n<=DATA_MAX);
  unsigned z=((n+72)/64)*64;
  memcpy(buf,msg,n);
  buf[n]=128;
  for (unsigned i=0;i<8;i++) buf[z-1-i]=(uint8_t)(((uint64_t)n*8)>>(8*i));
  uint32_t h[8];
  memcpy(h,initial,sizeof h);
  for (unsigned j=0;j<z;j+=64) {
    uint32_t w[64]={0},s[8];
    memcpy(s,h,sizeof s);
    for (unsigned i=0;i<64;i++) w[i/4]=w[i/4]*256+buf[j+i];
    for (unsigned i=16;i<64;i++) {
      uint32_t a=w[i-15],b=w[i-2];
      w[i]=w[i-16]+(right(a,7)^right(a,18)^(a>>3))
        +w[i-7]+(right(b,17)^right(b,19)^(b>>10));
    }
    for (unsigned i=0;i<64;i++) {
      uint32_t a=s[0],e=s[4];
      uint32_t t=s[7]+(right(e,6)^right(e,11)^right(e,25))
        +(s[6]^(e&(s[5]^s[6])))+k[i]+w[i];
      uint32_t u=(right(a,2)^right(a,13)^right(a,22))
        +((a&s[1])|(s[2]&(a|s[1])));
      for (unsigned l=7;l;l--) s[l]=s[l-1];
      s[4]+=t;
      s[0]=t+u;
    }
    for (unsigned i=0;i<8;i++) h[i]+=s[i];
  }
  for (unsigned i=0;i<32;i++) out[i]=(uint8_t)(h[i/4]>>(24-8*(i%4)));
}

static uint64_t left(uint64_t x,unsigned n) {
  return n?(x<<n)|(x>>(64-n)):x;
}

static void permute(uint64_t a[5][5]) {
  unsigned off[5][5]={{0}},x=1,y=0;
  uint8_t lfsr=1;
  for (unsigned t=1;t<=24;t++) {
    off[x][y]=(t*(t+1)/2)%64;
    unsigned z=(2*x+3*y)%5;
    x=y; y=z;
  }
  for (unsigned r=0;r<24;r++) {
    uint64_t c[5]={0},b[5][5];
    for (x=0;x<5;x++) for (y=0;y<5;y++) c[x]^=a[x][y];
    for (x=0;x<5;x++) for (y=0;y<5;y++)
      b[y][(2*x+3*y)%5]=left(a[x][y]^c[(x+4)%5]^left(c[(x+1)%5],1),off[x][y]);
    for (x=0;x<5;x++) for (y=0;y<5;y++)
      a[x][y]=b[x][y]^(~b[(x+1)%5][y]&b[(x+2)%5][y]);
    for (unsigned j=0;j<7;j++) {
      if (lfsr&1) a[0][0]^=(uint64_t)1<<((1u<<j)-1);
      lfsr=(uint8_t)((lfsr<<1)^((lfsr&128)?0x71:0));
    }
  }
}

void reference_keccak(const uint8_t *msg,unsigned n,uint8_t *out) {
  uint64_t a[5][5]={{0}};
  uint8_t buf[DATA_MAX+136]={0};
  CHECK(n<=DATA_MAX);
  unsigned z=136*(n/136+1);
  memcpy(buf,msg,n);
  buf[n]=1;
  buf[z-1]|=128;
  for (unsigned i=0;i<z;i+=136) {
    for (unsigned j=0;j<136;j++)
      a[(j/8)%5][j/40]^=(uint64_t)buf[i+j]<<((j%8)*8);
    permute(a);
  }
  for (unsigned i=0;i<32;i++) out[i]=(uint8_t)(a[i/8][0]>>((i%8)*8));
}
