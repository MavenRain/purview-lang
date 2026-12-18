/* Witness construction with native integers. No constraint evaluator
   is used to choose a bit, carry or state value. */
#include <string.h>
#include "air.h"

static uint32_t rotr(uint32_t a,unsigned n) {
  return (a>>n)|(a<<(32-n));
}

static void bits(XBase *dst,unsigned count,uint32_t x) {
  for (unsigned i=0;i<count;i++) dst[i]=(x>>i)&1;
}

static uint32_t sum(const uint32_t *values,unsigned n,XBase *carry,unsigned width) {
  uint32_t c=0,result=0;
  for (unsigned j=0;j<2;j++) {
    for (unsigned i=0;i<n;i++) c+=(values[i]>>(16*j))&65535;
    result|=(c&65535)<<(16*j);
    c>>=16;
    bits(carry+width*j,width,c);
  }
  return result;
}

static void compression(uint32_t h[8],uint32_t w[16],unsigned t,XBase *r) {
  uint32_t a=h[0],b=h[1],c=h[2],e=h[4],f=h[5],g=h[6];
  uint32_t v[]={h[7],rotr(e,6)^rotr(e,11)^rotr(e,25),(e&f)^(~e&g),xp_k[t],w[0],
                rotr(a,2)^rotr(a,13)^rotr(a,22),(a&b)^(a&c)^(b&c)};
  uint32_t new_a=sum(v,7,r+X_SHA,3);
  v[5]=h[3];
  uint32_t new_e=sum(v,6,r+X_SHA+6,3);
  memmove(h+1,h,7*sizeof *h);
  h[0]=new_a;
  h[4]=new_e;

  uint32_t x=w[1],y=w[14],next=0;
  if (t<48) {
    uint32_t words[]={w[0],rotr(x,7)^rotr(x,18)^(x>>3),w[9],rotr(y,17)^rotr(y,19)^(y>>10)};
    next=sum(words,4,r+X_SHA+12,2);
  }
  memmove(w,w+1,15*sizeof *w);
  w[15]=next;
}

static void machine(XBase *r,unsigned t,uint64_t x,uint64_t y) {
  r[X_PC]=t<=64?0:t<=66?t-64:3;
  r[X_OP]=t==66?14:0;
  r[X_A]=t==65;
  r[X_B]=t==66;
  r[X_HALT]=t>=67;
  unsigned carry=0;
  for (unsigned j=0;j<4;j++) {
    r[X_LEFT+j]=(x>>(16*j))&65535;
    r[X_RIGHT+j]=(y>>(16*j))&65535;
    if (t>=65) r[X_REG0+j]=r[X_LEFT+j];
    if (t>=66) r[X_REG1+j]=r[X_RIGHT+j];
    if (t>=67) {
      unsigned v=r[X_REG0+j]+r[X_REG1+j]+carry;
      bits(r+X_SUM+16*j,16,v);
      carry=r[X_CARRY+j]=v>>16;
    }
  }
  if (t>=67) {
    r[X_SOME]=1-carry;
    r[X_LENGTH]=2+8*r[X_SOME];
    if (!carry) for (unsigned j=0;j<4;j++) r[X_PAYLOAD+j]=((x+y)>>(16*j))&65535;
  }
}

int xp_trace(const XClaim *c,const XOpening *opening,XTrace *trace) {
  uint64_t x=c->x,y=opening->y;
  uint32_t h[8],w[16]={0x50563131,0x6f70656e};
  for (unsigned i=0;i<8;i++) w[2+i]=xp_read32(opening->nonce+4*i);
  w[10]=(uint32_t)(y>>32);
  w[11]=(uint32_t)y;
  w[12]=0x80000000;
  w[15]=384;
  memcpy(h,xp_iv,sizeof h);
  memset(trace,0,sizeof *trace);
  for (unsigned t=0;t<XP_H;t++) {
    XBase *r=trace->row[t].v;
    machine(r,t,x,y);
    for (unsigned j=0;j<8;j++) bits(r+X_STATE+32*j,32,h[j]);
    for (unsigned j=0;j<16;j++) {
      r[X_WORD+2*j]=w[j]&65535;
      r[X_WORD+2*j+1]=w[j]>>16;
    }
    bits(r+X_BITS,32,w[1]);
    bits(r+X_BITS+32,32,w[14]);
    if (t<64) compression(h,w,t,r);
    if (t==64) for (unsigned j=0;j<8;j++) {
      uint32_t pair[]={h[j],xp_iv[j]};
      if (sum(pair,2,r+X_FEED+2*j,1)!=xp_read32(c->commitment+4*j)) return 0;
    }
  }
  const XBase *last=trace->row[XP_H-1].v;
  if (c->answer[0] || last[X_SOME]!=c->answer[1] || last[X_LENGTH]!=c->written) return 0;
  for (unsigned i=0;i<4;i++)
    if (last[X_PAYLOAD+i]!=256u*c->answer[8-2*i]+c->answer[9-2*i]) return 0;
  return 1;
}
