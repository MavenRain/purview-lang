/* Bounded interpretation of the D4 and D5 row operations. Keep the
   input immutable. Only canonical encodings are compared as bytes. */
#include "internal.h"

enum {
  SHA, KECCAK, FORGET, PUBLISH, CANONICAL, ROOT, DELTA, CHANGES, REBASE,
  REPLACE, APPLY, MASK, LOGICAL, STORAGE, EXTERIOR, PREFIX, LOOKUP
};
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
static int interval(Slice *r,Range *span) {
  Slice request;
  return edge(r,&span->lo) && edge(r,&request) && edge(r,&span->hi) &&
    (!request.p || (span->hi.p && order(span->hi,request)<=0)) &&
    (!span->lo.p || !span->hi.p || order(span->lo,span->hi)<=0);
}
static int inside(Range span,Slice key) {
  return (!span.lo.p || order(span.lo,key)<=0) && (!span.hi.p || order(key,span.hi)<=0);
}
static int starts(Slice key,Slice prefix) {
  return key.n>=prefix.n && !order((Slice){key.p,prefix.n},prefix);
}

static int table(Slice *s,unsigned mode,int patch,int slots,Table *t) {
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
static int exterior(Slice *s,unsigned mode,int slots,const Table *t,Forest *f) {
  if (!number(s,ROWS,&f->n)) return 0;
  for (unsigned i=0;i<f->n;i++) {
    Exterior *e=f->path+i;
    unsigned scoped;
    if (!flag(s,&scoped) || (scoped && (mode!=ETHEREUM || slots))) return 0;
    e->scope=(Slice){0,0};
    if (scoped && (!take(s,WIDTH,&e->scope) || !has_account(t,e->scope))) return 0;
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

/* Pointwise over the union of up to three sorted domains. A null row
   is absent. A present edit with a null value means delete. */
static int same(const Row *a,const Row *b) {
  return a && b?!order(a->value,b->value):a==b;
}
static unsigned merge(Writer *w,unsigned op,const Table *tables,unsigned nt,
                      Range span,Slice query) {
  unsigned at[3]={0,0,0},count=0;
  int patch=op==DELTA || op==CHANGES || op==MASK;
  write_number(w,0);
  for (;;) {
    Slice key={0,0};
    const Row *x[3]={0,0,0};
    for (unsigned i=0;i<nt;i++) {
      const Table *t=tables+i;
      if (at[i]>=t->n) continue;
      Slice k=t->row[at[i]].key;
      if (!key.p || order(k,key)<0) key=k;
    }
    if (!key.p) break;
    for (unsigned i=0;i<nt;i++) {
      const Table *t=tables+i;
      if (at[i]<t->n && !order(key,t->row[at[i]].key)) x[i]=t->row+at[i]++;
    }
    const Row *v=x[0];
    if (patch) {
      if (same(x[0],x[1]) || (op==MASK && !inside(span,key))) continue;
      v=x[1];
    } else if (op==REBASE) v=same(x[0],x[1])?x[2]:x[1];
    else if (op==REPLACE || op==APPLY || op==LOGICAL) {
      if (inside(span,key) && (op==REPLACE || x[1])) v=x[1];
    } else if (op==PREFIX && starts(key,query)) continue;
    if (!patch && (!v || !v->value.p)) continue;
    write_field(w,key);
    if (patch) put(w,v!=0);
    if (v) write_field(w,v->value);
    count++;
  }
  w->p[8]=(uint8_t)count;
  return w->bad?PV_NONE:w->n;
}

static unsigned rows(unsigned op,Slice s,uint8_t *out) {
  Table t[3];
  Forest f;
  f.n=0;
  unsigned mode=ETHEREUM,nt=1;
  Range span={{0,0},{0,0}};
  Slice query={0,0},top={0,0};
  int storage=op==STORAGE,root=op==ROOT || op==EXTERIOR;
  if (!storage && !flag(&s,&mode)) return PV_NONE;
  if (op>=REPLACE && op<=LOGICAL && !interval(&s,&span)) return PV_NONE;
  if (op>=DELTA && op<=LOGICAL) nt=op==REBASE?3:2;
  for (unsigned i=0;i<nt;i++) {
    int patch=i==1 && (op==APPLY || op==LOGICAL);
    if (!table(&s,mode,patch,storage,t+i)) return PV_NONE;
  }
  if ((storage || op==EXTERIOR) && !exterior(&s,mode,storage,t,&f)) return PV_NONE;
  if ((op==PREFIX || op==LOOKUP) && !field(&s,op==PREFIX?KEY:PV_INPUT,&query)) return PV_NONE;
  if (s.n) return PV_NONE;
  if (op==REPLACE || op==APPLY || op==LOGICAL)
    for (unsigned i=0;i<t[1].n;i++)
      if (!inside(span,t[1].row[i].key)) return PV_NONE;
  if (storage) return pv_fold(mode,t,top,&f,out)?WIDTH:PV_NONE;
  if (mode==ETHEREUM) {
    int publish=root || op==PUBLISH || op==CANONICAL || op==CHANGES || op==LOOKUP;
    for (unsigned i=0;i<nt;i++) {
      int logical=op==PUBLISH || (op==LOGICAL && i==1);
      if (!convert(t+i,&f,logical,publish,root)) return PV_NONE;
    }
  }
  Writer w={out,0,PV_OUTPUT,0};
  if (op==LOOKUP) {
    for (unsigned i=0;i<t->n;i++) {
      if (!order(t->row[i].key,query)) {
        put(&w,1); write_field(&w,t->row[i].value);
        return w.bad?PV_NONE:w.n;
      }
    }
    put(&w,0); return w.n;
  }
  if (root) {
    int present=mode==ETHEREUM || t->n || f.n;
    if (present && !pv_fold(mode,t,top,&f,out+2)) return PV_NONE;
    put(&w,mode); put(&w,present);
    return present?w.n+WIDTH:w.n;
  }
  put(&w,mode);
  return merge(&w,op,t,nt,span,query);
}

unsigned pv_bytes(unsigned op,const uint8_t *p,unsigned n,uint8_t *out) {
  if (op>=PV_OPERATIONS || n>PV_INPUT) return PV_NONE;
  if (op==SHA) pv_sha256(p,n,out);
  else if (op==KECCAK) pv_keccak256(p,n,out);
  else return rows(op,(Slice){p,n},out);
  return WIDTH;
}
