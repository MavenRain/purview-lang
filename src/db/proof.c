/* A proof is a sequence of typing premises over a shared, portable DAG.
   Only the outer demands survive. Their intermediate reductions must be
   computed again. Reference slots disambiguate aliases and are bound to
   the snapshot's hashes in the dependency table at the end. */
#include <limits.h>
#include <string.h>
#include "db/proof.h"

static const char *const rule[]={
  NULL,"TYPE_MISMATCH","TYPE_REFL","PATH_BOUNDARY","TRANSP_CONST",
  "GLUE_BOUNDARY","HCOMP_CAP"
};
enum { HEADER=88, EVENT_BYTES=56, MAX_STEPS=65536, MAX_NODES=262144 };

static void require(Kernel *k, int ok) {
  if (!ok) refuse(k,"DB_EVIDENCE","expected complete checked trace, observed missing or invalid evidence");
}

static int durable(const Event *e, size_t owner) {
  return e->owner==owner && !e->computed && !e->speculative && e->kind!=EV_PROFILE;
}

Proof collect_proof(Kernel *k, size_t owner) {
  size_t n=0;
  for (Event *e=k->trace; e; e=e->prev)
    if (durable(e,owner)) n++;
  require(k,n>1 && n<=MAX_STEPS);
  Proof p={allocate(k,n*sizeof(Event *)),n};
  for (Event *e=k->trace; e; e=e->prev)
    if (durable(e,owner)) p.step[--n]=e;
  require(k,p.step[p.count-1]->kind==EV_DECLARE);
  return p;
}

Judgement proof_value(Proof p) {
  Event *d=p.step[p.count-1];
  return (Judgement){d->a,d->ty};
}

void reuse_steps(Kernel *k, Proof p) {
  for (size_t i=0; i<p.count; i++) {
    Event *e=p.step[i];
    e->prev=k->trace;
    k->trace=e;
  }
}

typedef struct {
  Buffer *buf;
  unsigned *index;
  size_t n, owner, count;
  unsigned char *edges;
} Graph;

static unsigned intern(Graph *g, N *x) {
  if (!x) return 0;
  Buffer *b=g->buf;
  Kernel *k=b->k;
  require(k,x->id && x->id<=k->serial);
  if (g->index[x->id]) return g->index[x->id];
  enter_kernel(k);
  require(k,node_valid(x->tag,x->count,x->val,x->map));
  unsigned child[5];
  for (int i=0; i<x->count; i++) child[i]=intern(g,x->a[i]);
  require(k,g->n<MAX_NODES);
  put_word(b,x->tag+1,2);
  put_word(b,x->count,1);
  put_word(b,x->external,1);
  put_word(b,x->val,8);
  if (x->tag==REF) {
    require(k,x->val<g->count && x->val!=g->owner);
    g->edges[x->val]|=SUPPORT;
  }
  if (x->map) {
    put_word(b,x->map->src,1);
    put_word(b,x->map->dst,1);
    put_bytes(b,x->map->v,1u<<x->map->src);
  }
  for (int i=0; i<x->count; i++) put_word(b,child[i],4);
  leave_kernel(k);
  return g->index[x->id]=(unsigned)++g->n;
}

static void in_type(Kernel *k, N *x, unsigned char *edges) {
  enter_kernel(k);
  if (x->tag==REF) edges[x->val]|=IN_TYPE;
  for (int i=0; i<x->count; i++) in_type(k,x->a[i],edges);
  leave_kernel(k);
}

static unsigned rule_id(Kernel *k, const Event *e) {
  if (!e->rule) return 0;
  for (unsigned i=1; i<sizeof rule/sizeof *rule; i++)
    if (!strcmp(e->rule,rule[i])) return i;
  refuse(k,"DB_EVIDENCE","unknown conversion rule");
  return 0;
}

static void write_step(Buffer *b, Graph *g, Event *e) {
  const Term *s=e->site;
  unsigned *ix=g->index;
  require(b->k,s && e->kind<EV_KINDS);
  put_word(b,e->kind,1);
  put_word(b,e->mode,4);
  put_word(b,rule_id(b->k,e),1);
  put_word(b,e->depth,2);
  put_word(b,e->ty ? ix[e->ty->id] : 0,4);
  put_word(b,e->a ? ix[e->a->id] : 0,4);
  put_word(b,e->b && e->kind!=EV_REF ? ix[e->b->id] : 0,4);
  put_word(b,s->line,4);
  put_word(b,s->col,4);
  put_word(b,s->end_line,4);
  put_word(b,s->end_col,4);
  put_word(b,e->ctx.face.zero,8);
  put_word(b,e->ctx.face.one,8);
  put_word(b,e->ctx.paths,1);
  put_word(b,e->ctx.directed+1,1);
  size_t n=0;
  for (Local *l=e->ctx.locals; l; l=l->prev) n++;
  require(b->k,n<=MAX_DEPTH);
  put_word(b,n,2);
  for (Local *l=e->ctx.locals; l; l=l->prev) {
    put_word(b,ix[l->var->id],4);
    put_word(b,ix[l->dom->id],4);
    put_word(b,l->hidden,1);
  }
}

/* Only the encoded bytes survive a graph walk. Reserving a session-sized
   index per definition would exhaust the arena on the S4 library. Keep
   the scratch local to this kernel and start numbering afresh each time. */
static unsigned *empty_index(Kernel *k) {
  size_t n=(size_t)k->serial+1;
  if (!n || n>SIZE_MAX/(2*sizeof(unsigned)))
    refuse(k,"CHECK_MEMORY","proof index size");
  if (k->proof_capacity<n) {
    k->proof_index=allocate(k,2*n*sizeof(unsigned));
    k->proof_capacity=2*n;
  }
  memset(k->proof_index,0,n*sizeof(unsigned));
  return k->proof_index;
}

static Graph index_proof(Catalog *c, size_t owner, Proof proof, Buffer *b, unsigned char *edges) {
  Kernel *k=c->k;
  memset(edges,0,c->count);
  Graph g={b,empty_index(k),0,owner,c->count,edges};
  for (size_t i=0; i<proof.count; i++) {
    Event *e=proof.step[i];
    intern(&g,e->ty);
    intern(&g,e->a);
    if (e->kind==EV_REF) edges[e->a->val]|=CALLS;
    else intern(&g,e->b);
    for (Local *l=e->ctx.locals; l; l=l->prev) {
      intern(&g,l->var);
      intern(&g,l->dom);
    }
  }
  in_type(k,proof_value(proof).ty,edges);
  for (Event *e=k->trace; e; e=e->prev)
    if (e->owner==owner && !e->speculative && e->kind==EV_STEP && e->a->tag==REF) {
      require(k,e->a->val<c->count && e->a->val!=owner);
      edges[e->a->val]|=UNFOLDS;
    }
  return g;
}

/* The pinned prelude is rechecked by library_init. Use the same graph
   walk to recover its edges without persisting a second proof copy. */
void proof_links(Catalog *c, size_t owner, Proof proof, unsigned char *edges) {
  Buffer b={.k=c->k};
  (void)index_proof(c,owner,proof,&b,edges);
}

Buffer save_proof(Catalog *c, size_t owner, Proof proof, Hash def, unsigned char *edges) {
  Buffer b={.k=c->k};
  put_bytes(&b,"pvtrace1",8);
  put_bytes(&b,c->profile->rules.v,32);
  put_bytes(&b,def.v,32);
  put_word(&b,owner,4);
  put_word(&b,proof.count,4);
  put_word(&b,0,8);
  Graph g=index_proof(c,owner,proof,&b,edges);
  set_word(b.p+80,g.n,4);
  for (size_t i=0; i<proof.count; i++) write_step(&b,&g,proof.step[i]);
  size_t count=0;
  for (size_t i=0; i<c->count; i++) if (edges[i]) {
    put_word(&b,i,4);
    put_word(&b,edges[i],1);
    put_bytes(&b,c->names[i].v,32);
    count++;
  }
  set_word(b.p+84,count,4);
  Hash seal;
  p2_hash(seal.v,&c->profile->params,b.p,b.n);
  put_bytes(&b,seal.v,32);
  return b;
}

typedef struct {
  Kernel *k;
  const unsigned char *p;
  size_t left, n;
  N **node;
  unsigned *depth;
} Input;

static const unsigned char *consume(Input *in, size_t n) {
  require(in->k,n<=in->left);
  const unsigned char *p=in->p;
  in->p+=n;
  in->left-=n;
  return p;
}

static uint64_t read_num(Input *in, int width) {
  return get_word(consume(in,(size_t)width),width);
}

static N *link_node(Input *in, unsigned *depth) {
  size_t i=(size_t)read_num(in,4);
  require(in->k,i<=in->n && (i || !depth));
  if (depth && *depth<=in->depth[i]) *depth=in->depth[i]+1;
  return in->node[i];
}

static void read_node(Input *in, size_t owner, size_t total, unsigned char *edges) {
  Kernel *k=in->k;
  int tag=(int)read_num(in,2)-1;
  int count=(int)read_num(in,1);
  unsigned external=(unsigned)read_num(in,1);
  uint64_t v=read_num(in,8);
  Dir *d=NULL;
  if (tag==GRAPH) {
    d=allocate(k,sizeof *d);
    d->src=(int)read_num(in,1);
    d->dst=(int)read_num(in,1);
    require(k,d->src<=D_MAX && d->dst<=D_MAX);
    size_t n=1u<<d->src;
    memcpy(d->v,consume(in,n),n);
  }
  require(k,external<=1 && node_valid(tag,count,v,d));
  if (tag==REF) {
    require(k,v<total && v!=owner);
    edges[v]|=SUPPORT;
  }
  N *x=reserve_node(k,tag,count);
  x->external=external;
  x->val=v;
  x->map=d;
  unsigned depth=1;
  for (int i=0; i<count; i++) x->a[i]=link_node(in,&depth);
  require(k,depth<=MAX_DEPTH);
  if (tag==PI || tag==SIG || tag==ABS || tag==LAM)
    require(k,x->a[1]->tag==variable_sort(x->a[0]->tag) &&
            (tag!=ABS || x->a[1]->tag==PVAR));
  if (tag==LEAF || tag==FORK || tag==FREE_IND)
    require(k,x->a[0]->tag==FREE_TREE);
  if (tag==CLASS_OF || tag==LINK || tag==COEQ_IND)
    require(k,x->a[0]->tag==COEQ);
  if (tag==INTRO || tag==UNGLUE)
    require(k,x->a[0]->tag==GLUE);
  if (tag==AT)
    require(k,x->a[2]->tag==PATH);
  if (tag==EITHER)
    require(k,x->a[3]->tag==SUM);
  if (tag==OPT)
    require(k,x->a[3]->tag==OPTION);
  if (tag==GLUE) {
    N *s=x->a[1];
    for (; s->tag==ARM; s=s->a[2]) require(k,s->a[1]->tag==VIA);
    require(k,s->tag==NO_ARMS);
  }
  in->node[++in->n]=x;
  in->depth[in->n]=depth;
}

static int valid_step(Event *e) {
  N *x=e->a, *y=e->b, *t=e->ty;
  switch (e->kind) {
  case EV_TYPED: return t && x && (e->mode&~TYPE_INPUT)<=TERM_UNIV &&
      (!(e->mode&TYPE_INPUT) || !y);
  case EV_REF: return t && x && x->tag==REF && !y;
  case EV_LOCAL: case EV_BIND: return t && x && x->tag<=DVAR;
  case EV_DECLARE: return t && x && (y ? y==t && e->mode==1 : !e->mode);
  case EV_HEAD: return x && y && e->mode<=1;
  case EV_REQUIRE: return x && y && e->rule;
  case EV_SUBST: return x && y && t && !e->mode &&
      (x->tag==PI || x->tag==SIG || x->tag==LAM || x->tag==ABS);
  case EV_UNIVERSE: return x && y && t && y->tag==UNIV && e->mode==y->val;
  case EV_INDEX: return x && y && t && t->tag==FIN && x->tag==FIN_LIT && y->tag==NUM;
  case EV_FIT: return x && y && t && (t->tag==FIT_ADD || t->tag==FIT_MUL) &&
      t->a[0]==x && t->a[1]==y && e->mode==(unsigned)t->tag;
  case EV_ERASE: return x && y && t && (y->tag==ADD || y->tag==MUL) &&
      t->tag==(y->tag==ADD ? FIT_ADD : FIT_MUL) && y->a[2]==x &&
      t->a[0]==y->a[0] && t->a[1]==y->a[1];
  case EV_FACE: return x && y && t && e->mode<COVER_MAX;
  case EV_FORCE: return x && y && e->mode<=1;
  case EV_FALLBACK: return !x && !y && !t;
  case EV_THIN: return e->mode<=D_MAX;
  case EV_OVERLAP: case EV_COVER: return x && y &&
      (x->tag==ARM || x->tag==NO_ARMS) && (y->tag==ARM || y->tag==NO_ARMS);
  default: return 0;
  }
}

static Event *read_step(Input *in, size_t owner, unsigned char *edges) {
  Kernel *k=in->k;
  Event *e=allocate(k,sizeof *e);
  e->owner=owner;
  e->kind=(unsigned)read_num(in,1);
  e->mode=(unsigned)read_num(in,4);
  unsigned id=(unsigned)read_num(in,1);
  require(k,id<sizeof rule/sizeof *rule && (id!=0)==(e->kind==EV_REQUIRE));
  e->rule=rule[id];
  e->depth=(unsigned)read_num(in,2);
  require(k,e->depth<=MAX_DEPTH);
  e->ty=link_node(in,NULL);
  e->a=link_node(in,NULL);
  e->b=link_node(in,NULL);
  require(k,valid_step(e));
  if (e->kind==EV_REF) edges[e->a->val]|=CALLS;
  Term *s=allocate(k,sizeof *s);
  s->line=(int)read_num(in,4);
  s->col=(int)read_num(in,4);
  s->end_line=(int)read_num(in,4);
  s->end_col=(int)read_num(in,4);
  require(k,s->line>0 && s->col>0 && s->end_col>0 &&
      (s->end_line>s->line || (s->end_line==s->line && s->end_col>s->col)));
  e->site=s;
  Context *c=&e->ctx;
  c->face.zero=read_num(in,8);
  c->face.one=read_num(in,8);
  c->paths=(int)read_num(in,1);
  c->directed=(int)read_num(in,1)-1;
  size_t n=(size_t)read_num(in,2);
  require(k,n<=MAX_DEPTH && n<=in->left/9 && c->paths<=P_MAX &&
          c->directed<=D_MAX && !(c->face.zero&c->face.one));
  uint64_t mask=(UINT64_C(1)<<c->paths)-1;
  if (c->directed>=0) mask|=D_BIT(c->directed)-D_BIT(0);
  require(k,!((c->face.zero|c->face.one)&~mask));
  Local **next=&c->locals;
  int paths=0, directed=-1;
  for (size_t i=0; i<n; i++) {
    Local *l=allocate(k,sizeof *l);
    *next=l;
    next=&l->prev;
    l->var=link_node(in,NULL);
    l->dom=link_node(in,NULL);
    l->hidden=(int)read_num(in,1);
    require(k,l->var && l->dom && l->var->tag==variable_sort(l->dom->tag) && l->hidden<=1);
    if (l->var->tag==PVAR) {
      require(k,l->dom->tag==INTERVAL && !l->hidden);
      paths++;
    }
    if (l->var->tag==DVAR && !l->hidden) {
      require(k,l->dom->tag==SHAPE && directed<0);
      directed=(int)l->dom->val;
    }
  }
  require(k,paths==c->paths && directed==c->directed);
  return e;
}

Proof load_proof(Catalog *c, size_t owner, Hash def, const void *bytes, size_t len,
                 unsigned char *edges) {
  Kernel *k=c->k;
  const unsigned char *p=bytes;
  require(k,p && len>=HEADER+32 && len<=MAX_RECORD && !memcmp(p,"pvtrace1",8) &&
      !memcmp(p+8,c->profile->rules.v,32) && !memcmp(p+40,def.v,32) && get_word(p+72,4)==owner);
  size_t steps=(size_t)get_word(p+76,4), nodes=(size_t)get_word(p+80,4);
  size_t links=(size_t)get_word(p+84,4);
  Input in={.k=k,.p=p+HEADER,.left=len-HEADER-32};
  require(k,steps>=2 && steps<=MAX_STEPS && nodes && nodes<=MAX_NODES &&
      links<=c->count && steps*EVENT_BYTES+nodes*12+links*37<=in.left);
  Hash seal;
  p2_hash(seal.v,&c->profile->params,p,len-32);
  require(k,!memcmp(seal.v,p+len-32,32));
  memset(edges,0,c->count);
  in.node=allocate(k,(nodes+1)*sizeof(N *));
  in.depth=allocate(k,(nodes+1)*sizeof(unsigned));
  while (in.n<nodes) read_node(&in,owner,c->count,edges);
  Proof result={allocate(k,steps*sizeof(Event *)),steps};
  unsigned typed=0;
  for (size_t i=0; i<steps; i++) {
    Event *e=read_step(&in,owner,edges);
    require(k,(e->kind==EV_DECLARE)==(i+1==steps));
    if (e->kind==EV_TYPED) typed++;
    result.step[i]=e;
  }
  require(k,typed && in.left==links*37);
  in_type(k,proof_value(result).ty,edges);
  size_t next=0;
  for (size_t i=0; i<links; i++) {
    size_t j=(size_t)read_num(&in,4);
    unsigned mask=(unsigned)read_num(&in,1);
    require(k,j>=next && j<c->count && j!=owner && mask && mask<=ALL_EDGES &&
        (mask&~UNFOLDS)==edges[j] && !memcmp(consume(&in,32),c->names[j].v,32));
    while (next<j) require(k,!edges[next++]);
    edges[next++]=(unsigned char)mask;
  }
  while (next<c->count) require(k,!edges[next++]);
  return result;
}
