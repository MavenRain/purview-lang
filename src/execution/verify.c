/* Bounded, read-only verifier. No trace generator, transforms, compiler,
   files, heap allocation, RNG or proof-specified loop bounds. */
#include <string.h>
#include "field.h"
#include "bytes/internal.h"

typedef struct { const uint8_t *p; size_t left; } Cursor;
typedef struct {
  const uint8_t *root[XP_ROUNDS+1];
  uint8_t transcript[32];
  XExt coefficients[XP_FINAL],beta[XP_ROUNDS],gamma,shift;
  XExt constraints[XP_CONSTRAINTS],columns[XP_WIDTH];
} Challenges;

static const uint8_t *take(Cursor *r,size_t n) {
  if (n>r->left) return NULL;
  const uint8_t *p=r->p;
  r->left-=n;
  r->p+=n;
  return p;
}

/* The reader uses direct complex-pair arithmetic. No shared prover
   code for batching, evaluation, folds or Lagrange interpolation. */
static XExt product(XExt v,XExt w) {
  uint64_t a=v.a,b=v.b,x=w.a,y=w.b;
  return (XExt){(XBase)((a*x+31*(b*y%XP_P))%XP_P),(XBase)((a*y+b*x)%XP_P)};
}

static XExt times(XExt a,XBase b) {
  return (XExt){xf_mul(a.a,b),xf_mul(a.b,b)};
}

static int same(XExt a,XExt b) { return a.a==b.a && a.b==b.b; }

static void digest(unsigned kind,unsigned index,const uint8_t *bytes,unsigned n,uint8_t *out) {
  /* Largest payload is one 32-byte salt and 480 words. */
  uint8_t framed[1968]={'P','V','1','1'};
  xp_store32(framed+4,kind);
  xp_store32(framed+8,index);
  xp_store32(framed+12,n);
  memcpy(framed+16,bytes,n);
  pv_keccak256(framed,16+n,out);
}

static void message(Challenges *c,unsigned step,const uint8_t *data,unsigned n) {
  uint8_t bytes[32+XP_STATEMENT];
  memcpy(bytes,c->transcript,32);
  memcpy(bytes+32,data,n);
  digest(768+step,0,bytes,32+n,c->transcript);
}

static int sample(const Challenges *c,unsigned id,XExt *z) {
  for (unsigned i=0;i<XP_TRIES;i++) {
    uint8_t b[32];
    digest(1024+id,i,c->transcript,32,b);
    z->a=xp_read32(b)%UINT32_C(2147483648);
    z->b=xp_read32(b+4)%UINT32_C(2147483648);
    if (z->a<XP_P && z->b && z->b<XP_P) return 1;
  }
  return 0;
}

static int prefix(Challenges *c,Cursor *r,const uint8_t *statement) {
  uint8_t fixed[XP_HEADER];
  xp_header(fixed,1);
  const uint8_t *header=take(r,XP_HEADER);
  if (!header || memcmp(header,fixed,sizeof fixed)) return 0;
  message(c,0,statement,XP_STATEMENT);
  for (unsigned t=0;t<=XP_ROUNDS;t++) {
    c->root[t]=take(r,32);
    if (!c->root[t]) return 0;
    if (t==0) {
      message(c,1,header,XP_HEADER+32);
      XExt alpha;
      if (!sample(c,0,&alpha)) return 0;
      c->constraints[0]=(XExt){1,0};
      for (unsigned j=1;j<XP_CONSTRAINTS;j++)
        c->constraints[j]=product(c->constraints[j-1],alpha);
    } else {
      message(c,t+1,c->root[t],32);
      if (t==1) {
        if (!sample(c,1,&c->gamma)) return 0;
        XExt power={1,0},square=product(c->gamma,c->gamma);
        for (unsigned j=0;j<XP_WIDTH;j++) {
          c->columns[j]=product(power,square);
          power=product(power,c->gamma);
        }
        c->shift=power;
      }
      if (!sample(c,t+1,&c->beta[t-1])) return 0;
    }
  }
  const uint8_t *p=take(r,8*XP_FINAL);
  if (!p) return 0;
  for (unsigned j=0;j<XP_FINAL;j++) {
    XExt z={xp_read32(p+8*j),xp_read32(p+8*j+4)};
    if (z.a>=XP_P || z.b>=XP_P) return 0;
    c->coefficients[j]=z;
  }
  message(c,8,p,8*XP_FINAL);
  return r->left==XP_QUERIES*XP_QUERY;
}

static int authenticate(const Challenges *c,Cursor *r,unsigned tree,unsigned index,XBase *out) {
  unsigned n=tree<2?2048:2048u>>(tree-1);
  unsigned words=tree==0?XP_WIDTH:tree==1?4:2;
  if (index>=n) return 0;
  const uint8_t *leaf=take(r,32+4*words);
  if (!leaf) return 0;
  for (unsigned i=0;i<words;i++) {
    out[i]=xp_read32(leaf+32+4*i);
    if (out[i]>=XP_P) return 0;
  }
  uint8_t hash[32];
  digest(256+tree,index,leaf,32+4*words,hash);
  for (unsigned pos=n+index;pos>1;pos>>=1) {
    uint8_t pair[64];
    const uint8_t *sibling=take(r,32);
    if (!sibling) return 0;
    memcpy(pair+(pos&1)*32,hash,32);
    memcpy(pair+((pos&1)^1)*32,sibling,32);
    digest(512+tree,pos>>1,pair,64,hash);
  }
  return !memcmp(hash,c->root[tree],32);
}

static int check_point(const Challenges *c,const XClaim *claim,const XRow *r,
                       XBase x,const XBase *values,XExt *result) {
  /* Sum the geometric series at x/h^i using its seven dyadic factors.
     Cross multiply the quotient identity. No division by x-h^i. */
  XBase z=xf_sub(xf_pow(x,XP_H),1),s[XP_H];
  if (!x || !z) return 0;
  XBase step=xf_pow(31,(XP_P-1)-(XP_P-1)/XP_H),y=x;
  for (unsigned i=0;i<XP_H;i++,y=xf_mul(y,step)) {
    XBase b=y,l=1;
    for (unsigned j=1;j<XP_H;j*=2) {
      l=xf_mul(l,xf_add(1,b));
      b=xf_mul(b,b);
    }
    s[i]=xf_mul(l,XP_P-(XP_P-1)/XP_H);
  }
  XResiduals eq;
  xp_air(claim,r,r+1,s,&eq);
  if (eq.count!=XP_CONSTRAINTS) return 0;
  XExt total={0,0},q={values[0],values[1]},pad={values[2],values[3]};
  for (unsigned i=0;i<XP_CONSTRAINTS;i++)
    total=xe_add(total,times(c->constraints[i],eq.v[i]));
  if (!same(total,times(q,z))) return 0;
  XExt low={0,0};
  for (unsigned i=0;i<XP_WIDTH;i++) low=xe_add(low,times(c->columns[i],r->v[i]));
  XExt high=product(times(low,xf_pow(x,XP_BOUND-XP_TRACE_DEG)),c->shift);
  *result=xe_add(xe_add(low,high),xe_add(product(q,c->gamma),pad));
  return 1;
}

/* Interpolate the line at beta through (x,lo), (-x,hi). */
static XExt line(XExt lo,XExt hi,XBase x,XExt beta) {
  XExt t=times(beta,xf_pow(x,XP_P-2));
  XExt a={xf_add(1,t.a),t.b},b={xf_sub(1,t.a),xf_sub(0,t.b)};
  return times(xe_add(product(lo,a),product(hi,b)),(XP_P+1)/2);
}

static int query(const Challenges *c,const XClaim *claim,Cursor *r,unsigned j) {
  uint8_t seed[32];
  digest(1280+j,0,c->transcript,32,seed);
  unsigned index=xp_read32(seed)&1023;
  XBase x=xf_mul(31,xf_pow(31,index*((XP_P-1)/XP_N)));
  XRow rows[2][2];
  for (unsigned side=0;side<2;side++) {
    unsigned at=index+side*1024;
    if (!authenticate(c,r,0,at,rows[side][0].v) ||
        !authenticate(c,r,0,(at+16)%2048,rows[side][1].v)) return 0;
  }
  XExt pair[2];
  for (unsigned side=0;side<2;side++) {
    XBase v[4];
    if (!authenticate(c,r,1,index+side*1024,v) ||
        !check_point(c,claim,rows[side],side?XP_P-x:x,v,&pair[side])) return 0;
  }
  XExt value=line(pair[0],pair[1],x,c->beta[0]);
  for (unsigned round=1;round<XP_ROUNDS;round++) {
    x=xf_mul(x,x);
    unsigned half=1024u>>round,which=index>=half;
    index%=half;
    for (unsigned side=0;side<2;side++) {
      XBase v[2];
      if (!authenticate(c,r,round+1,index+side*half,v)) return 0;
      pair[side]=(XExt){v[0],v[1]};
    }
    if (!same(value,pair[which])) return 0;
    if (which) x=XP_P-x;
    value=line(pair[0],pair[1],x,c->beta[round]);
  }
  x=xf_mul(x,x);
  XExt final={0,0};
  for (unsigned i=XP_FINAL;i--;) final=xe_add(times(final,x),c->coefficients[i]);
  return same(value,final);
}

int xp_verify(const XProgram *program,const XClaim *expected,
              const uint8_t *statement,size_t length,const uint8_t *proof,size_t size) {
  uint8_t canonical[XP_STATEMENT];
  if (!statement || !proof || length!=XP_STATEMENT || size!=XP_PROOF ||
      !xp_statement(program,expected,canonical,sizeof canonical) ||
      memcmp(statement,canonical,sizeof canonical)) return 0;
  Cursor r={proof,size};
  Challenges c={0};
  if (!prefix(&c,&r,statement)) return 0;
  for (unsigned j=0;j<XP_QUERIES;j++) {
    size_t before=r.left;
    if (!query(&c,expected,&r,j) || before-r.left!=XP_QUERY) return 0;
  }
  return !r.left;
}
