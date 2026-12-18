/* Public-statement simulator for a programmable ideal oracle. Leave
   the ordinary hash and standalone reader alone. All test coins below
   are predictable. This file never reads a witness, prover or proof. */
#include "test.h"
#include "ideal.h"
#include "execution/polynomial.h"
#include "bytes/internal.h"

typedef struct {
  uint8_t labels[XP_ROUNDS+1][2*XP_N][32];
  uint8_t payload[XP_QUERIES*16][32+4*XP_WIDTH];
  uint8_t *opened[XP_ROUNDS+1][XP_N];
  XExt mixed[XP_ROUNDS+1][XP_N];
  XExt alpha,gamma;
  uint8_t state[32],buffer[32];
  unsigned seed,serial,at,leaves;
  int omit;
  Seen seen;
} Simulation;
static Simulation view;

static unsigned size_of(unsigned tree) {
  return tree<2?XP_N:XP_N>>(tree-1);
}
static unsigned width(unsigned tree) {
  return tree==0?XP_WIDTH:tree==1?4:2;
}

void model_omit(int omit) { view.omit=omit; }

/* One selected preimage per internal node and per opened leaf.
   Match the whole point, including the prefix and both children. */
void model_hash(const uint8_t *p,unsigned n,uint8_t *out) {
  if (n>=16 && !memcmp(p,"PV11",4) && xp_read32(p+12)==n-16) {
    unsigned tag=xp_read32(p+4),i=xp_read32(p+8),t=tag%256;
    if (t<=XP_ROUNDS) {
      unsigned m=size_of(t);
      if (tag/256==1 && view.omit!=1 && i<m && n==48+4*width(t) &&
          view.opened[t][i] && !memcmp(p+16,view.opened[t][i],n-16)) {
        memcpy(out,view.labels[t][m+i],32);
        return;
      }
      if (tag/256==2 && view.omit!=2 && i>0 && i<m && n==80 &&
          !memcmp(p+16,view.labels[t][2*i],32) &&
          !memcmp(p+48,view.labels[t][2*i+1],32)) {
        memcpy(out,view.labels[t][i],32);
        return;
      }
    }
  }
  pv_keccak256(p,n,out);
}

static void sample_bytes(uint8_t *out) {
  uint8_t input[16]="modelrng";
  xp_store32(input+8,view.seed);
  xp_store32(input+12,view.serial++);
  pv_keccak256(input,sizeof input,out);
}
static XBase scalar(void) {
  for (unsigned k=0;k<XP_TRIES;k++) {
    if (!view.at) sample_bytes(view.buffer);
    unsigned v=xp_read32(view.buffer+view.at)&0x7fffffff;
    view.at=(view.at+4)%32;
    if (v<XP_P) return v;
  }
  REQUIRE(0);
  return 0;
}

static void frame(unsigned tag,unsigned i,const uint8_t *p,unsigned n,uint8_t *out) {
  uint8_t data[48+XP_STATEMENT]="PV11";
  REQUIRE(n<=XP_STATEMENT);
  xp_store32(data+4,tag);
  xp_store32(data+8,i);
  xp_store32(data+12,32+n);
  memcpy(data+16,view.state,32);
  if (n) memcpy(data+48,p,n);
  pv_keccak256(data,48+n,out);
}
static XExt coin(unsigned id) {
  for (unsigned i=0;i<XP_TRIES;i++) {
    uint8_t data[32];
    frame(1024+id,i,NULL,0,data);
    XBase a=xp_read32(data)&0x7fffffff;
    XBase b=xp_read32(data+4)&0x7fffffff;
    if (a<XP_P && b && b<XP_P) return (XExt){a,b};
    view.seen.retries++;
  }
  REQUIRE(0);
  return (XExt){0,0};
}
static void write_pair(uint8_t *at,XExt v) {
  xp_store32(at,v.a);
  xp_store32(at+4,v.b);
}

/* The full mixed polynomial is uniform given the masks and gamma
   because the independent pad spans exactly this polynomial space. */
static void public_prefix(const uint8_t *statement,uint8_t *out) {
  xp_header(out,1);
  frame(768,0,statement,XP_STATEMENT,view.state);
  for (unsigned t=0;t<=XP_ROUNDS;t++) {
    for (unsigned i=1;i<2*size_of(t);i++) sample_bytes(view.labels[t][i]);
    memcpy(out+XP_HEADER+32*t,view.labels[t][1],32);
  }
  frame(769,0,out,XP_HEADER+32,view.state);
  view.alpha=coin(0);
  frame(770,0,view.labels[1][1],32,view.state);
  view.gamma=coin(1);
  for (unsigned i=0;i<XP_BOUND;i++) {
    view.mixed[0][i].a=scalar();
    view.mixed[0][i].b=scalar();
  }
  XBase offset=XP_G;
  xp_evaluate(view.mixed[0],XP_N,offset);
  for (unsigned i=0;i<XP_ROUNDS;i++) {
    xp_fold(view.mixed[i],view.mixed[i+1],XP_N>>i,offset,coin(2+i));
    offset=xf_mul(offset,offset);
    if (i+1<XP_ROUNDS) frame(771+i,0,view.labels[2+i][1],32,view.state);
  }
  REQUIRE(xp_finish(view.mixed[XP_ROUNDS],offset));
  uint8_t *coeff=out+XP_PREFIX-8*XP_FINAL;
  for (unsigned i=0;i<XP_FINAL;i++) write_pair(coeff+8*i,view.mixed[XP_ROUNDS][i]);
  frame(776,0,coeff,8*XP_FINAL,view.state);
}

static void read_row(XRow *r,unsigned i) {
  const uint8_t *data=view.opened[0][i];
  REQUIRE(data);
  for (unsigned col=0;col<XP_WIDTH;col++) r->v[col]=xp_read32(data+32+4*col);
}

/* Only the public statement and two masked rows occur in Q(x).
   Solve for the unique B(x) consistent with their actual linear mix. */
static void auxiliary(const XClaim *claim,unsigned i,uint8_t *out) {
  XRow r,s;
  read_row(&r,i);
  read_row(&s,(i+XP_N/XP_H)%XP_N);
  XBase x=xf_mul(31,xf_pow(31,((XP_P-1)/XP_N)*i));
  XBase z=xf_sub(xf_pow(x,XP_H),1);
  XBase point=1,omega=xf_pow(31,(XP_P-1)/XP_H),weights[XP_H];
  for (unsigned j=0;j<XP_H;j++,point=xf_mul(point,omega)) {
    XBase denom=xf_mul(XP_H,xf_sub(x,point));
    weights[j]=xf_mul(xf_mul(z,point),xf_pow(denom,XP_P-2));
  }
  XResiduals terms;
  xp_air(claim,&r,&s,weights,&terms);
  REQUIRE(terms.count==XP_CONSTRAINTS && z);
  XExt q={0,0};
  for (unsigned j=terms.count;j--;)
    q=xe_add(xe_mul(q,view.alpha),(XExt){terms.v[j],0});
  q=xe_mul(q,(XExt){xf_pow(z,XP_P-2),0});
  XExt power={1,0},sum={0,0};
  for (unsigned j=0;j<XP_WIDTH;j++) {
    sum=xe_add(sum,xe_mul(power,(XExt){r.v[j],0}));
    power=xe_mul(power,view.gamma);
  }
  XExt factor=xe_add((XExt){1,0},xe_mul(power,(XExt){xf_pow(x,384),0}));
  XExt trace=xe_mul(view.gamma,xe_mul(sum,factor));
  XExt known=xe_mul(view.gamma,xe_add(trace,q)),f=view.mixed[0][i];
  write_pair(out,q);
  write_pair(out+8,(XExt){xf_sub(f.a,known.a),xf_sub(f.b,known.b)});
}

static unsigned open_at(const XClaim *claim,unsigned t,unsigned i,uint8_t *out,unsigned at) {
  unsigned n=size_of(t),bytes=32+4*width(t);
  REQUIRE(i<n && at<=XP_PROOF-bytes);
  uint8_t *leaf=view.opened[t][i];
  if (!leaf) {
    REQUIRE(view.leaves<16*XP_QUERIES);
    leaf=view.payload[view.leaves++];
    view.opened[t][i]=leaf;
    sample_bytes(leaf);
    if (!t) {
      for (unsigned j=0;j<XP_WIDTH;j++) xp_store32(leaf+32+4*j,scalar());
      view.seen.rows++;
    } else if (t==1) {
      auxiliary(claim,i,leaf+32);
      view.seen.pairs++;
    } else {
      write_pair(leaf+32,view.mixed[t-1][i]);
      view.seen.folds++;
    }
  }
  memcpy(out+at,leaf,bytes);
  at+=bytes;
  for (unsigned j=n+i;j>1;j>>=1) {
    REQUIRE(at<=XP_PROOF-32);
    memcpy(out+at,view.labels[t][j^1],32);
    at+=32;
  }
  return at;
}

int simulate(const XProgram *program,const XClaim *claim,unsigned seed,
             uint8_t *out,Seen *seen) {
  uint8_t statement[XP_STATEMENT];
  if (!xp_statement(program,claim,statement,sizeof statement)) return 0;
  memset(&view,0,sizeof view);
  view.seed=seed;
  public_prefix(statement,out);
  unsigned at=XP_PREFIX;
  for (unsigned q=0;q<XP_QUERIES;q++) {
    uint8_t digest[32];
    frame(1280+q,0,NULL,0,digest);
    unsigned start=at,index=xp_read32(digest)%(XP_N/2);
    int repeated=view.opened[1][index]!=NULL;
    view.seen.duplicates+=repeated;
    for (unsigned side=0;side<2;side++) {
      unsigned i=index+side*(XP_N/2),next=(i+XP_N/XP_H)%XP_N;
      if (!repeated) {
        view.seen.neighbors+=view.opened[0][i]!=NULL;
        view.seen.neighbors+=view.opened[0][next]!=NULL;
      }
      at=open_at(claim,0,i,out,at);
      at=open_at(claim,0,next,out,at);
    }
    for (unsigned t=1;t<=XP_ROUNDS;t++) {
      unsigned half=size_of(t)/2;
      at=open_at(claim,t,index%half,out,at);
      at=open_at(claim,t,index%half+half,out,at);
    }
    REQUIRE(at-start==XP_QUERY);
    view.seen.packets++;
  }
  *seen=view.seen;
  return at==XP_PROOF;
}
