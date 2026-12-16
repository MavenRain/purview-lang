#ifndef PURVIEW_ROWS_H
#define PURVIEW_ROWS_H
#include "internal.h"

typedef struct { Slice lo, hi; } Range;

static int take(Slice *s,unsigned n,Slice *out) {
  if (s->n<n) return 0;
  out->p=s->p; out->n=n; s->p+=n; s->n-=n;
  return 1;
}
static int flag(Slice *s,unsigned *b) {
  if (!s->n || *s->p>1) return 0;
  *b=*s->p++; s->n--;
  return 1;
}
static int number(Slice *s,unsigned limit,unsigned *out) {
  if (s->n<8) return 0;
  unsigned n=0;
  for (unsigned i=0;i<8;i++) {
    n=256*n+s->p[i];
    if (n>limit) return 0; /* limit <= PV_INPUT, including intermediate prefixes */
  }
  s->p+=8; s->n-=8; *out=n;
  return 1;
}
static int field(Slice *s,unsigned limit,Slice *out) {
  unsigned n;
  return number(s,limit,&n) && take(s,n,out);
}
static void write_number(Writer *w,unsigned n) {
  for (unsigned i=0;i<6;i++) put(w,0);
  put(w,n>>8); put(w,n);
}
static void write_field(Writer *w,Slice b) {
  write_number(w,b.n); write_bytes(w,b.p,b.n);
}
static int edge(Slice *r,Slice *s) {
  unsigned b;
  s->p=0; s->n=0;
  return flag(r,&b) && (!b || field(r,PV_INPUT,s));
}
static inline int interval(Slice *r,Range *span) {
  Slice request;
  return edge(r,&span->lo) && edge(r,&request) && edge(r,&span->hi) &&
    (!request.p || (span->hi.p && order(span->hi,request)<=0)) &&
    (!span->lo.p || !span->hi.p || order(span->lo,span->hi)<=0);
}
static inline int inside(Range span,Slice key) {
  return (!span.lo.p || order(span.lo,key)<=0) && (!span.hi.p || order(key,span.hi)<=0);
}
static inline int starts(Slice key,Slice prefix) {
  return key.n>=prefix.n && !order((Slice){key.p,prefix.n},prefix);
}

static inline int table(Slice *s,unsigned mode,int patch,int slots,Table *t) {
  if (!number(s,ROWS,&t->n)) return 0;
  for (unsigned i=0;i<t->n;i++) {
    Row *r=t->row+i;
    unsigned present=1;
    if (!field(s,KEY,&r->key) || (i && order(r[-1].key,r->key)>=0)) return 0;
    if (mode==ETHEREUM && r->key.n!=WIDTH && (slots || r->key.n!=2*WIDTH)) return 0;
    if (patch && !flag(s,&present)) return 0;
    r->value=(Slice){0,0};
    if (present && (!field(s,VALUE,&r->value) || (mode==ETHEREUM && !r->value.n))) return 0;
  }
  return 1;
}

static int has_account(const Table *t,Slice key) {
  for (unsigned i=0;i<t->n;i++)
    if (!order(t->row[i].key,(Slice){key.p,WIDTH})) return 1;
  return 0;
}
static inline int exterior(Slice *s,unsigned mode,int slots,const Table *t,Forest *f) {
  if (!number(s,ROWS,&f->n)) return 0;
  for (unsigned i=0;i<f->n;i++) {
    Exterior *e=f->path+i;
    unsigned scoped;
    if (!flag(s,&scoped) || (scoped && (mode!=ETHEREUM || slots))) return 0;
    e->scope=(Slice){0,0};
    if (scoped && (!take(s,WIDTH,&e->scope) || (t && !has_account(t,e->scope)))) return 0;
    if (!number(s,mode==ETHEREUM?2*WIDTH:2*KEY,&e->depth) ||
        !take(s,(e->depth+1)/2,&e->prefix) ||
        ((e->depth&1) && (e->prefix.p[e->depth/2]&15)) ||
        !take(s,WIDTH,&e->digest)) return 0;
    if (i) {
      int o=order(e[-1].scope,e->scope);
      if (o>0 || (!o && order(e[-1].prefix,e->prefix)>=0)) return 0;
    }
  }
  return 1;
}

/* An account is short enough that only the list itself can use a
   long form, with exactly one byte giving its payload length. */
static int rlp_list(Slice *s) {
  if (s->n<1) return 0;
  unsigned tag=*s->p++; s->n--;
  if (tag==248) {
    if (!s->n || *s->p<56) return 0;
    tag=192+*s->p++; s->n--;
  } else if (tag<192 || tag>247) return 0;
  return tag==192+s->n;
}
static int scalar(Slice *s,unsigned limit) {
  if (!s->n) return 0;
  unsigned a=*s->p++; s->n--;
  if (a<128) return a!=0;
  unsigned n=a-128;
  if (n>limit || n>s->n || (n && !*s->p) || (n==1 && *s->p<128)) return 0;
  s->p+=n; s->n-=n;
  return 1;
}
static int digest(Slice *s) {
  if (s->n<33 || s->p[0]!=160) return 0;
  s->p+=33; s->n-=33;
  return 1;
}
static int account(Row *a,int logical,const uint8_t *root) {
  Slice s=a->value;
  if (!rlp_list(&s)) return 0;
  const uint8_t *start=s.p;
  if (!scalar(&s,8) || !scalar(&s,32)) return 0;
  unsigned n=(unsigned)(s.p-start);
  if (!logical && !digest(&s)) return 0;
  const uint8_t *code=s.p;
  if (!digest(&s) || s.n) return 0;
  Writer w={a->account,0,sizeof a->account,0};
  header(&w,192,n+33+(root?33:0));
  write_bytes(&w,start,n);
  if (root) string(&w,root,WIDTH);
  write_bytes(&w,code,33);
  a->value=(Slice){a->account,w.n};
  return !w.bad;
}
static int convert(Table *t,const Forest *f,int logical,int publish,int complete) {
  for (unsigned i=0;i<t->n;i++) {
    Row *a=t->row+i;
    if (a->key.n==2*WIDTH) {
      if (complete && !has_account(t,a->key)) return 0;
    } else if (a->value.p) {
      uint8_t root[WIDTH];
      if (publish && !pv_fold(ETHEREUM,t,a->key,f,root)) return 0;
      if (!account(a,logical,publish?root:0)) return 0;
    }
  }
  return 1;
}
#endif
