/* Algebraic intermediate representation for the fixed record. The
   loops, indices and choices below depend only on the public schedule.
   Each residual is polynomial in two adjacent rows and public selectors.
   There is no lookup indexed by a trace element. */
#include "field.h"

typedef XBase F;

static F add(F x,F y) { return xf_add(x,y); }
static F sub(F x,F y) { return xf_sub(x,y); }
static F mul(F x,F y) { return xf_mul(x,y); }

static void emit(XResiduals *out,F v) {
  if (out->count<XP_MAX_RESIDUALS) out->v[out->count]=v;
  out->count++;
}

static F range(const F *s,unsigned lo,unsigned hi) {
  F x=0;
  for (unsigned j=lo;j<hi;j++) x=add(x,s[j]);
  return x;
}

static void booleans(XResiduals *out,const F *v,unsigned count) {
  for (unsigned i=0;i<count;i++) emit(out,mul(v[i],sub(v[i],1)));
}

static F pack(const F *bits,unsigned n) {
  F y=0;
  while (n) y=add(add(y,y),bits[--n]);
  return y;
}

static F limb(uint32_t x,unsigned j) { return (x>>(j*16))&65535; }
static F word(const F *h,unsigned i,unsigned j) { return pack(h+32*i+16*j,16); }

static F xor2(F a,F b) { return sub(add(a,b),mul(2,mul(a,b))); }

/* Rotates for the first two offsets. z is a shift for the small sigmas. */
static F sigma(const F *v,unsigned j,unsigned x,unsigned y,unsigned z,int shift) {
  F result=0;
  for (unsigned i=16*j;i<16*j+16;i++) {
    F last=shift && i+z>=32?0:v[(i+z)%32];
    F bit=xor2(xor2(v[(i+x)%32],v[(i+y)%32]),last);
    result=add(result,mul(1u<<(i%16),bit));
  }
  return result;
}

static F logic(const F *v,unsigned j,int choose) {
  F result=0;
  for (unsigned i=16*j;i<16*j+16;i++) {
    F a=v[i],b=v[32+i],c=v[64+i];
    F bit=choose?add(c,mul(a,sub(b,c))):add(mul(a,b),mul(c,xor2(a,b)));
    result=add(result,mul(1u<<(i%16),bit));
  }
  return result;
}

/* A carry enters the high half and leaves both halves. */
static F reduced(F v,const F *carry,unsigned width,unsigned j) {
  F in=j?pack(carry,width):0;
  return sub(add(v,in),mul(65536,pack(carry+width*j,width)));
}

/* On an active edge write value, on other edges stutter. No last
   edge. The polynomial has just one schedule factor per term. */
static void update(XResiduals *out,F edge,F active,F before,F after,F value) {
  emit(out,sub(mul(edge,sub(after,before)),mul(active,sub(value,before))));
}

static void sha(const XClaim *c,const F *r,const F *q,const F *s,XResiduals *out) {
  const F *h=r+X_STATE,*next=q+X_STATE,*w=r+X_WORD,*b=r+X_BITS;
  F edge=sub(1,s[127]),round=range(s,0,64),expand=range(s,0,48);
  booleans(out,h,256);
  booleans(out,b,64+16+16);
  for (unsigned i=0;i<16;i++) {
    emit(out,mul(sub(1,i<12?round:expand),r[X_SHA+i]));
    emit(out,mul(sub(1,s[64]),r[X_FEED+i]));
  }
  const uint32_t block[16]={0x50563131,0x6f70656e,0,0,0,0,0,0,0,0,0,0,0x80000000,0,0,384};
  for (unsigned j=0;j<2;j++) {
    /* All initial nonce words reach position 1. Every generated word
       reaches 14. Bind those two decompositions even on the final row. */
    emit(out,sub(w[2+j],pack(b+16*j,16)));
    emit(out,sub(w[28+j],pack(b+32+16*j,16)));
    for (unsigned i=0;i<16;i++) {
      unsigned index=2*i+j;
      if (i<2 || i>=10) {
        F v=i==10?r[X_RIGHT+2+j]:i==11?r[X_RIGHT+j]:limb(block[i],j);
        emit(out,mul(s[0],sub(w[index],v)));
      }
      if (i<15) update(out,edge,round,w[index],q[X_WORD+index],w[index+2]);
    }
    F schedule=add(add(w[j],w[18+j]),
                   add(sigma(b,j,7,18,3,1),sigma(b+32,j,17,19,10,1)));
    F new_word=reduced(schedule,r+X_SHA+12,2,j);
    F last=w[30+j],change=sub(q[X_WORD+30+j],last);
    emit(out,sub(add(mul(edge,change),mul(round,last)),mul(expand,new_word)));

    F constant=0;
    for (unsigned t=0;t<64;t++) constant=add(constant,mul(s[t],limb(xp_k[t],j)));
    F t1=add(add(word(h,7,j),constant),w[j]);
    t1=add(t1,add(sigma(h+128,j,6,11,25,0),logic(h+128,j,1)));
    F t2=add(sigma(h,j,2,13,22,0),logic(h,j,0));
    F a=reduced(add(t1,t2),r+X_SHA,3,j);
    F e=reduced(add(t1,word(h,3,j)),r+X_SHA+6,3,j);
    for (unsigned i=0;i<8;i++) {
      F old=word(h,i,j),initial=limb(xp_iv[i],j);
      F value=i==0?a:i==4?e:word(h,i-1,j);
      emit(out,mul(s[0],sub(old,initial)));
      update(out,edge,round,old,word(next,i,j),value);
      F digest=limb(xp_read32(c->commitment+4*i),j);
      F feed=reduced(add(old,initial),r+X_FEED+2*i,1,j);
      emit(out,mul(s[64],sub(feed,digest)));
    }
  }
}

static void machine(const XClaim *c,const F *r,const F *q,const F *s,XResiduals *out) {
  F edge=sub(1,s[127]),halt=range(s,67,128),op=s[66];
  /* Decode the only three records admitted by the program pin.
     Both unused operands and each immediate are zero in that record. */
  emit(out,sub(r[X_PC],add(s[65],add(mul(2,op),mul(3,halt)))));
  emit(out,sub(r[X_OP],mul(14,op)));
  emit(out,sub(r[X_A],s[65]));
  emit(out,sub(r[X_B],op));
  emit(out,sub(r[X_HALT],halt));
  emit(out,r[X_STATUS]);
  booleans(out,r+X_SUM,64+4);
  for (unsigned j=0;j<4;j++) {
    F x=r[X_LEFT+j],y=r[X_RIGHT+j];
    emit(out,mul(s[0],sub(x,(c->x>>(16*j))&65535)));
    emit(out,mul(edge,sub(q[X_LEFT+j],x)));
    emit(out,mul(edge,sub(q[X_RIGHT+j],y)));
    F a=r[X_REG0+j],b=r[X_REG1+j];
    emit(out,mul(s[0],a));
    emit(out,mul(s[0],b));
    update(out,edge,s[64],a,q[X_REG0+j],x);
    update(out,edge,s[65],b,q[X_REG1+j],y);
    F old=pack(r+X_SUM+16*j,16),sum=pack(q+X_SUM+16*j,16);
    F carry=r[X_CARRY+j],next=q[X_CARRY+j];
    emit(out,mul(s[0],old));
    emit(out,mul(s[0],carry));
    F value=add(a,b);
    if (j) value=add(value,q[X_CARRY+j-1]);
    update(out,edge,op,old,sum,sub(value,mul(65536,next)));
    emit(out,mul(sub(edge,op),sub(next,carry)));
    emit(out,sub(r[X_PAYLOAD+j],mul(r[X_SOME],old)));
    F expected=256u*c->answer[8-2*j]+c->answer[9-2*j];
    emit(out,mul(s[127],sub(r[X_PAYLOAD+j],expected)));
  }
  emit(out,sub(r[X_SOME],mul(halt,sub(1,r[X_CARRY+3]))));
  emit(out,sub(r[X_LENGTH],add(mul(2,halt),mul(8,r[X_SOME]))));
  emit(out,mul(s[127],sub(r[X_LENGTH],(F)c->written)));
  emit(out,mul(s[127],sub(r[X_SOME],c->answer[1])));
  emit(out,mul(s[127],sub(r[X_STATUS],c->answer[0])));
}

void xp_air(const XClaim *claim,const XRow *cur,const XRow *next,
            const XBase weights[XP_H],XResiduals *out) {
  out->count=0;
  sha(claim,cur->v,next->v,weights,out);
  machine(claim,cur->v,next->v,weights,out);
}
