/* Reference prover. This file, trace generation and polynomial
   transforms are absent from the standalone verifier. */
#include <stdlib.h>
#include <string.h>
#include "polynomial.h"
#include "bytes/internal.h"

typedef struct {
  uint8_t salt[XP_N][32],nodes[2*XP_N][32];
} Commitment;

typedef struct {
  XTrace trace;
  XRow extended[XP_N];
  XExt tmp[XP_N],quotient[XP_N],blind[XP_N],folds[2*XP_N];
  Commitment tree[XP_ROUNDS+1];
  uint8_t state[32],encoded[XP_PROOF];
  XRandom random_bytes;
  void *context;
} Prover;

static XExt *layer(Prover *p,unsigned round) {
  return p->folds+2*(XP_N-(XP_N>>round));
}

static void extension(uint8_t *to,XExt v) {
  xp_store32(to,v.a);
  xp_store32(to+4,v.b);
}

static void hash_parts(unsigned tag,unsigned index,const uint8_t *a,unsigned n,
                       const uint8_t *b,unsigned m,uint8_t out[32]) {
  /* All lengths here are fixed by the prover. The largest message
     is a salt followed by one complete extended row. */
  uint8_t buf[16+32+4*XP_WIDTH];
  memcpy(buf,"PV11",4);
  xp_store32(buf+4,tag);
  xp_store32(buf+8,index);
  xp_store32(buf+12,n+m);
  memcpy(buf+16,a,n);
  if (m) memcpy(buf+16+n,b,m);
  pv_keccak256(buf,16+n+m,out);
}

static void absorb(Prover *p,unsigned step,const uint8_t *message,unsigned n) {
  hash_parts(0x300+step,0,p->state,32,message,n,p->state);
}

static int draw(Prover *p,XBase *out) {
  for (unsigned i=0;i<XP_TRIES;i++) {
    uint8_t b[4];
    if (!p->random_bytes(p->context,b,4)) return 0;
    XBase x=xp_read32(b)&0x7fffffff;
    if (x<XP_P) {
      *out=x;
      return 1;
    }
  }
  return 0;
}

static int challenge(const Prover *p,unsigned kind,XExt *out) {
  for (unsigned i=0;i<XP_TRIES;i++) {
    uint8_t hash[32];
    hash_parts(0x400+kind,i,p->state,32,NULL,0,hash);
    XBase a=xp_read32(hash)&0x7fffffff,b=xp_read32(hash+4)&0x7fffffff;
    if (a<XP_P && b && b<XP_P) {
      *out=(XExt){a,b};
      return 1;
    }
  }
  return 0;
}

static unsigned leaf(Prover *p,unsigned tree,unsigned i,uint8_t *dst) {
  memcpy(dst,p->tree[tree].salt[i],32);
  if (!tree) {
    for (unsigned j=0;j<XP_WIDTH;j++) xp_store32(dst+32+4*j,p->extended[i].v[j]);
    return 32+4*XP_WIDTH;
  }
  if (tree==1) {
    extension(dst+32,p->quotient[i]);
    extension(dst+40,p->blind[i]);
    return 48;
  }
  extension(dst+32,layer(p,tree-1)[i]);
  return 40;
}

static unsigned tree_size(unsigned tree) {
  return tree<2?XP_N:XP_N>>(tree-1);
}

static int commit(Prover *p,unsigned tree) {
  unsigned n=tree_size(tree);
  Commitment *t=p->tree+tree;
  for (unsigned i=0;i<n;i++) {
    uint8_t bytes[32+4*XP_WIDTH];
    if (!p->random_bytes(p->context,t->salt[i],32)) return 0;
    unsigned len=leaf(p,tree,i,bytes);
    hash_parts(0x100+tree,i,bytes,len,NULL,0,t->nodes[n+i]);
  }
  for (unsigned i=n-1;i;i--)
    hash_parts(0x200+tree,i,t->nodes[2*i],32,t->nodes[2*i+1],32,t->nodes[i]);
  memcpy(p->encoded+XP_HEADER+32*tree,t->nodes[1],32);
  if (!tree) absorb(p,1,p->encoded,XP_HEADER+32);
  else absorb(p,tree+1,t->nodes[1],32);
  return 1;
}

static int extend(Prover *p) {
  XExt *v=p->tmp;
  for (unsigned col=0;col<XP_WIDTH;col++) {
    memset(v,0,sizeof p->tmp);
    for (unsigned i=0;i<XP_H;i++) v[i].a=p->trace.row[i].v[col];
    xp_interpolate(v,XP_H,1);
    for (unsigned i=0;i<XP_MASK;i++) {
      if (!draw(p,&v[XP_H+i].a)) return 0;
      v[i].a=xf_sub(v[i].a,v[XP_H+i].a);
    }
    xp_evaluate(v,XP_N,XP_G);
    for (unsigned i=0;i<XP_N;i++) p->extended[i].v[col]=v[i].a;
  }
  return 1;
}

/* L_i(x) = (x^H - 1) h^i / (H (x - h^i)). Batch invert the H
   nonzero denominators on the disjoint evaluation coset. */
static void weights(XBase x,XBase z,const XBase *h,XBase *l) {
  XBase prod=1;
  for (unsigned i=0;i<XP_H;i++) {
    l[i]=prod;
    prod=xf_mul(prod,xf_sub(x,h[i]));
  }
  XBase inv=xf_mul(z,xf_pow(xf_mul(prod,XP_H),XP_P-2));
  for (unsigned i=XP_H;i--;) {
    l[i]=xf_mul(h[i],xf_mul(l[i],inv));
    inv=xf_mul(inv,xf_sub(x,h[i]));
  }
}

static int compose(Prover *p,const XClaim *c,XExt alpha) {
  XBase omega=xf_pow(XP_G,(XP_P-1)/XP_N),x=XP_G;
  XBase generator=xf_pow(omega,XP_N/XP_H),h[XP_H]={1};
  for (unsigned j=1;j<XP_H;j++) h[j]=xf_mul(h[j-1],generator);
  for (unsigned i=0;i<XP_N;i++) {
    XBase l[XP_H],z=xf_sub(xf_pow(x,XP_H),1);
    if (!z) return 0;
    weights(x,z,h,l);
    XResiduals eq;
    xp_air(c,&p->extended[i],&p->extended[(i+XP_N/XP_H)%XP_N],l,&eq);
    if (eq.count!=XP_CONSTRAINTS) return 0;
    XExt v={0,0};
    for (unsigned j=eq.count;j--;) {
      v=xe_mul(v,alpha);
      v.a=xf_add(v.a,eq.v[j]);
    }
    XBase inv=xf_pow(z,XP_P-2);
    p->quotient[i]=(XExt){xf_mul(v.a,inv),xf_mul(v.b,inv)};
    x=xf_mul(x,omega);
  }
  return 1;
}

static int blind_quotient(Prover *p) {
  /* The second column is a fresh full-degree pad for the FRI input.
     It is fixed in the same tree before drawing the batching scalar. */
  for (unsigned i=0;i<XP_BOUND;i++)
    if (!draw(p,&p->blind[i].a) || !draw(p,&p->blind[i].b)) return 0;
  xp_evaluate(p->blind,XP_N,XP_G);
  return commit(p,1);
}

static void mix(Prover *p,XExt gamma) {
  XExt shift={1,0};
  for (unsigned i=0;i<XP_WIDTH;i++) shift=xe_mul(shift,gamma);
  XBase x=XP_G,omega=xf_pow(XP_G,(XP_P-1)/XP_N);
  for (unsigned i=0;i<XP_N;i++) {
    XExt v={0,0};
    for (unsigned j=XP_WIDTH;j--;) {
      v=xe_mul(v,gamma);
      v.a=xf_add(v.a,p->extended[i].v[j]);
    }
    XBase r=xf_pow(x,XP_BOUND-XP_TRACE_DEG);
    XExt factor={xf_add(1,xf_mul(r,shift.a)),xf_mul(r,shift.b)};
    v=xe_mul(gamma,xe_mul(v,factor));
    p->folds[i]=xe_add(p->blind[i],xe_mul(gamma,xe_add(p->quotient[i],v)));
    x=xf_mul(x,omega);
  }
}

static int fold_all(Prover *p) {
  XBase offset=XP_G;
  for (unsigned i=0;i<XP_ROUNDS;i++) {
    XExt beta;
    if (!challenge(p,i+2,&beta)) return 0;
    xp_fold(layer(p,i),layer(p,i+1),XP_N>>i,offset,beta);
    offset=xf_mul(offset,offset);
    if (i+1<XP_ROUNDS && !commit(p,i+2)) return 0;
  }
  return xp_finish(layer(p,XP_ROUNDS),offset);
}

static unsigned opening(Prover *p,unsigned tree,unsigned i,unsigned where) {
  unsigned n=tree_size(tree);
  unsigned size=tree==0?XP_ROW_PATH:tree==1?XP_PAIR_PATH:40+32*(12-tree);
  if (i>=n || where>XP_PROOF-size) return 0;
  unsigned pos=where+leaf(p,tree,i,p->encoded+where);
  for (unsigned node=n+i;node>1;node/=2) {
    memcpy(p->encoded+pos,p->tree[tree].nodes[node^1],32);
    pos+=32;
  }
  return pos;
}

static int publish(Prover *p) {
  uint8_t *coeff=p->encoded+XP_PREFIX-XP_FINAL*8;
  for (unsigned i=0;i<XP_FINAL;i++) extension(coeff+8*i,layer(p,XP_ROUNDS)[i]);
  absorb(p,8,coeff,XP_FINAL*8);
  unsigned pos=XP_PREFIX;
  for (unsigned j=0;j<XP_QUERIES;j++) {
    uint8_t digest[32];
    hash_parts(0x500+j,0,p->state,32,NULL,0,digest);
    unsigned index=xp_read32(digest)%(XP_N/2);
    for (unsigned side=0;side<2;side++) {
      unsigned i=index+side*(XP_N/2);
      pos=opening(p,0,i,pos);
      if (!pos) return 0;
      pos=opening(p,0,(i+XP_N/XP_H)%XP_N,pos);
      if (!pos) return 0;
    }
    for (unsigned tree=1;tree<=XP_ROUNDS;tree++) {
      unsigned half=tree_size(tree)/2;
      index%=half;
      pos=opening(p,tree,index,pos);
      if (!pos) return 0;
      pos=opening(p,tree,index+half,pos);
      if (!pos) return 0;
    }
  }
  return pos==XP_PROOF;
}

static int produce(Prover *p,const XClaim *c,const uint8_t *statement) {
  xp_header(p->encoded,1);
  absorb(p,0,statement,XP_STATEMENT);
  XExt alpha,gamma;
  if (!extend(p) || !commit(p,0) || !challenge(p,0,&alpha) ||
      !compose(p,c,alpha) || !blind_quotient(p) || !challenge(p,1,&gamma)) return 0;
  mix(p,gamma);
  return fold_all(p) && publish(p);
}

int xp_prove(const XProgram *program,const XClaim *c,const XOpening *w,
             XRandom random_bytes,void *context,uint8_t *proof,size_t size) {
  uint8_t statement[XP_STATEMENT];
  if (!w || !random_bytes || !proof || size!=XP_PROOF ||
      !xp_statement(program,c,statement,sizeof statement)) return 0;
  Prover *p=calloc(1,sizeof *p);
  if (!p) return 0;
  p->random_bytes=random_bytes;
  p->context=context;
  int ok=xp_trace(c,w,&p->trace) && produce(p,c,statement);
  if (ok) memcpy(proof,p->encoded,XP_PROOF);
  /* Wipe the witness trace, blinding values and salts before free. */
  volatile uint8_t *q=(volatile uint8_t *)p;
  for (size_t i=0;i<sizeof *p;i++) q[i]=0;
  free(p);
  return ok;
}
