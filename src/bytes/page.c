/* D6. The witness is finite data, independent of a storage codec. */
#include "page.h"

enum { ITEMS=65536, FIVE=5242880, SIX=6291456 };
static const Slice absent={0,0};
static const Forest clear_forest={0};

/* Every number above the largest comparison is observationally equal.
   Testing the accumulator before the next byte avoids wraparound. */
static int quantity(Slice *s,unsigned *n) {
  Slice digits;
  if (!take(s,8,&digits)) return 0;
  unsigned a=0;
  for (unsigned i=0;i<8;i++) {
    if (a>SIX/256) { a=SIX+1; break; }
    a=256*a+digits.p[i];
  }
  *n=a>SIX?SIX+1:a;
  return 1;
}
static int limit(Slice *s,unsigned *n) {
  unsigned b;
  *n=ITEMS;
  if (!flag(s,&b) || (b && !quantity(s,n))) return 0;
  if (*n>ITEMS) *n=ITEMS;
  return 1;
}
static unsigned collect(Slice s,Writer *out) {
  unsigned max,runs,total=0,bytes=0,more=0;
  if (!limit(&s,&max) || !number(&s,PV_INPUT/16,&runs)) return PV_NONE;
  for (unsigned i=0;i<runs;i++) {
    unsigned copies,size;
    if (!quantity(&s,&copies) || !copies || !quantity(&s,&size)) return PV_NONE;
    if (more) continue;
    unsigned add=max-total;
    if (add>copies) add=copies;
    if (size && bytes<=FIVE) {
      /* Unsigned long division over the 23 possible budget bits. */
      unsigned rest=0,fit=0;
      for (unsigned bit=23;bit;bit--) {
        rest=2*rest+(((FIVE-bytes)>>(bit-1))&1);
        fit=2*fit+(rest>=size);
        if (rest>=size) rest-=size;
      }
      if (!total && !fit) fit=1;
      if (add>fit) add=fit;
    }
    if (bytes>FIVE) add=0;
    total+=add;
    bytes+=size*add;
    more=add<copies;
  }
  if (s.n) return PV_NONE;
  for (unsigned i=0;i<5;i++) put(out,0);
  put(out,total>>16); put(out,total>>8); put(out,total); put(out,more);
  return ACCEPT;
}
static unsigned frame(Slice s) {
  unsigned ok,h,n,bytes;
  if (!flag(&s,&ok) || !quantity(&s,&h) || !quantity(&s,&n) ||
      !quantity(&s,&bytes) || s.n) return PV_NONE;
  if (!ok) return SERIALIZATION;
  return h==WIDTH && n==1 && bytes<=SIX?ACCEPT:INVALID;
}

static void hash_value(unsigned mode,Slice value,uint8_t *h) {
  if (mode==ETHEREUM) pv_keccak256(value.p,value.n,h);
  else pv_sha256(value.p,value.n,h);
}
static void emit_boundary(Writer *w,unsigned mode,Slice key,Slice value) {
  option_field(w,key);
  if (!key.p) return;
  put(w,value.p!=0);
  if (value.p) {
    uint8_t h[WIDTH];
    hash_value(mode,value,h); write_bytes(w,h,WIDTH);
  }
}
static int publish_table(unsigned m,Table *t,const Forest *f) {
  return m!=ETHEREUM || convert(t,f,0,1,1);
}
static unsigned matches(unsigned m,Slice h,const Table *t,const Forest *f) {
  uint8_t root[WIDTH];
  if (m==MERKLEDB && !t->n && !f->n) return h.p?ROOT_MISMATCH:ACCEPT;
  if (!pv_fold(m,t,absent,f,root)) return INVALID;
  return order(h,(Slice){root,WIDTH})?ROOT_MISMATCH:ACCEPT;
}

/* Proof nodes are returned in search order. Account and storage paths
   are separate. The ordinary verifier recomputes the entire canonical
   witness from its rows and compares it to the frozen input. */
static int point_image(unsigned m,Slice k,const Table *t,Writer *out) {
  Slice value=at_key(t,k),address=k;
  put(out,m); write_field(out,k); option_field(out,value);
  emit_boundary(out,m,k,value); emit_rows(out,t,0);
  if (m==ETHEREUM && address.n>WIDTH) address.n=WIDTH;
  if (!pv_trail(m,t,absent,address,out)) return 0;
  if (m==ETHEREUM && k.n==2*WIDTH && has_account(t,k))
    return pv_trail(m,t,address,(Slice){k.p+WIDTH,WIDTH},out);
  write_number(out,0);
  return !out->bad;
}
static int trail_shape(Slice *s) {
  unsigned n;
  if (!number(s,4*ROWS,&n)) return 0;
  for (unsigned i=0;i<n;i++) {
    Slice node;
    if (!field(s,PV_INPUT,&node)) return 0;
  }
  return 1;
}
static unsigned point(Slice s,Writer *w,int check) {
  unsigned m,mode;
  Slice h=absent,k,named,answer,bound,digest_bytes;
  Table t;
  if (!flag(&s,&m) || (check && !option_hash(&s,&h)) ||
      !field(&s,PV_INPUT,&k)) return PV_NONE;
  Slice frozen=s;
  if (check) {
    if (!flag(&s,&mode)) return PV_NONE;
    if (mode!=m) return OTHER_MODE;
    if (!field(&s,PV_INPUT,&named) || !edge(&s,&answer) ||
        !edge(&s,&bound) || !bound.p || !option_hash(&s,&digest_bytes)) return PV_NONE;
  }
  if (!table(&s,m,0,0,&t) || (check && (!trail_shape(&s) || !trail_shape(&s))) ||
      s.n || !publish_table(m,&t,&clear_forest)) return PV_NONE;
  if (!t.n) return EMPTY_POINT;
  unsigned at=w->n;
  if (!point_image(m,k,&t,w)) {
    if (!check) return FULL;
    w->bad=0;
    return INVALID;
  }
  if (!check) return ACCEPT;
  if (order(frozen,(Slice){w->p+at,w->n-at})) return INVALID;
  unsigned rc=matches(m,h,&t,&clear_forest);
  if (rc) return rc;
  w->n=at; put(w,m); option_field(w,at_key(&t,k));
  return ACCEPT;
}

/* The account has already passed the canonical RLP checks. */
static void export_scalar(Slice *s,Writer *w) {
  unsigned tag=*s->p,n=tag<128?1:tag-128;
  if (tag>=128) { s->p++; s->n--; }
  write_field(w,(Slice){s->p,n});
  s->p+=n; s->n-=n;
}
static unsigned ethereum(Slice s,Writer *w) {
  unsigned m,n;
  Slice a,requests;
  Table t;
  if (!flag(&s,&m)) return PV_NONE;
  if (m!=ETHEREUM) return OTHER_MODE;
  if (!take(&s,WIDTH,&a) || !number(&s,ROWS,&n) || !take(&s,n*WIDTH,&requests) ||
      !table(&s,m,0,0,&t) || s.n || !publish_table(m,&t,&clear_forest)) return PV_NONE;
  Slice account_bytes=at_key(&t,a);
  write_bytes(w,a.p,WIDTH);
  if (account_bytes.p) {
    if (!rlp_list(&account_bytes)) return INVALID;
    export_scalar(&account_bytes,w); export_scalar(&account_bytes,w);
    write_bytes(w,account_bytes.p+34,WIDTH); write_bytes(w,account_bytes.p+1,WIDTH);
  } else {
    uint8_t h[WIDTH],empty=128;
    write_number(w,0); write_number(w,0);
    pv_keccak256(&empty,0,h); write_bytes(w,h,WIDTH);
    pv_keccak256(&empty,1,h); write_bytes(w,h,WIDTH);
  }
  if (!pv_trail(m,&t,absent,a,w)) return FULL;
  write_number(w,n);
  for (unsigned i=0;i<n;i++) {
    Slice slot={requests.p+i*WIDTH,WIDTH};
    uint8_t key[2*WIDTH];
    for (unsigned j=0;j<WIDTH;j++) { key[j]=a.p[j]; key[WIDTH+j]=slot.p[j]; }
    write_bytes(w,slot.p,WIDTH);
    option_field(w,at_key(&t,(Slice){key,2*WIDTH}));
    if (!pv_trail(m,&t,a,slot,w)) return FULL;
  }
  return ACCEPT;
}

typedef struct { Range span; unsigned limit; } Request;
typedef struct { Slice key,value_hash; } Boundary;
typedef struct {
  Range covered;
  Table items,outside;
  Forest forest;
  Boundary left,right;
} Witness;
static int request(Slice *s,Request *q) {
  return edge(s,&q->span.lo) && edge(s,&q->span.hi) && limit(s,&q->limit);
}
static int bounds(Range span) {
  return !span.lo.p || !span.hi.p || order(span.lo,span.hi)<=0;
}
static int read_boundary(Slice *s,Boundary *e) {
  e->value_hash=absent;
  return edge(s,&e->key) && (!e->key.p || option_hash(s,&e->value_hash));
}
static int check_answer(unsigned m,const Boundary *b,Slice value) {
  if (!b->key.p) return 1;
  if (!value.p) return !b->value_hash.p;
  uint8_t h[WIDTH];
  hash_value(m,value,h);
  return !order(b->value_hash,(Slice){h,WIDTH});
}
static int endpoint(unsigned m,const Boundary *b,const Table *t,int patch) {
  if (patch) {
    for (unsigned i=0;i<t->n;i++)
      if (!order(t->row[i].key,b->key)) return check_answer(m,b,t->row[i].value);
    return 1;
  }
  return check_answer(m,b,at_key(t,b->key));
}
/* A full key with order equal to a present zero-length key differs
   from an unbounded end. In particular a deletion can anchor a page. */
static int shorter(Range span,Range certified) {
  return !same_field(span.hi,certified.hi);
}
static void covered(Writer *w,unsigned mode,Range span) {
  put(w,mode); option_field(w,span.lo); option_field(w,span.hi);
}
static void continuation(Writer *w,Range request,Range span) {
  if (!shorter(request,span)) { put(w,0); return; }
  put(w,1);
  write_number(w,span.hi.n+1); write_bytes(w,span.hi.p,span.hi.n); put(w,0);
  option_field(w,request.hi);
}

/* One step in the ordered union. Read either side at most once. */
typedef struct { Slice key,a,b; } Pair;
static int advance(const Table *a,const Table *b,unsigned *i,unsigned *j,Pair *p) {
  if (*i==a->n && *j==b->n) return 0;
  int cmp=*i==a->n?1:*j==b->n?-1:order(a->row[*i].key,b->row[*j].key);
  p->a=absent; p->b=absent;
  if (cmp<=0) {
    p->key=a->row[*i].key; p->a=a->row[(*i)++].value;
  }
  if (cmp>=0) {
    p->key=b->row[*j].key; p->b=b->row[(*j)++].value;
  }
  return 1;
}
static unsigned generate(Slice s,Writer *w,int change) {
  Table start,end,list;
  Request q;
  unsigned m,found=1;
  start.n=0; list.n=0;
  if (!flag(&s,&m) || !request(&s,&q) || (change && !flag(&s,&found))) return PV_NONE;
  /* Resolve the end before attempting to open any start revision. */
  if (!found) return MISSING_END;
  if (!table(&s,m,0,0,&end) || !publish_table(m,&end,&clear_forest)) return PV_NONE;
  if (change) {
    if (!flag(&s,&found)) return PV_NONE;
    if (!found) return s.n?PV_NONE:MISSING_START;
    if (!table(&s,m,0,0,&start) || !publish_table(m,&start,&clear_forest)) return PV_NONE;
  }
  if (s.n) return PV_NONE;
  Range span=q.span;
  if (!bounds(span) || !q.limit) return INVALID;
  if (!change && !end.n && !span.lo.p && !span.hi.p) return EMPTY_RANGE;
  unsigned i=0,j=0;
  Pair p;
  while (advance(&start,&end,&i,&j,&p)) {
    if (!inside(span,p.key) || same_field(p.a,p.b)) continue;
    if (list.n==q.limit) { span.hi=list.row[list.n-1].key; break; }
    if (!add_row(&list,p.key,p.b)) return FULL;
  }
  put(w,m); option_field(w,span.hi); emit_rows(w,&list,change);
  emit_boundary(w,m,span.lo,at_key(&end,span.lo));
  emit_boundary(w,m,span.hi,at_key(&end,span.hi));
  /* Emit an explicit finite exterior. The checker also accepts
     commitments for whole disjoint subtrees at actual child edges. */
  list.n=0;
  for (unsigned k=0;k<end.n;k++) {
    const Row *r=end.row+k;
    if (!inside(span,r->key) && !add_row(&list,r->key,r->value)) return FULL;
  }
  emit_rows(w,&list,0); write_number(w,0);
  return ACCEPT;
}

/* Lower and upper envelopes of all full keys under the nibble prefix.
   An opaque state child in Ethereum covers the account and every slot
   of every possible address in that subtree. */
static int separate(unsigned mode,Range span,const Exterior *e) {
  uint8_t buf[KEY];
  unsigned from=e->scope.n,n=from+e->prefix.n;
  for (unsigned i=0;i<from;i++) buf[i]=e->scope.p[i];
  for (unsigned i=0;i<e->prefix.n;i++) buf[from+i]=e->prefix.p[i];
  unsigned least=mode==ETHEREUM?from+WIDTH:n;
  for (unsigned i=n;i<least;i++) buf[i]=0;
  if (span.hi.p && order(span.hi,(Slice){buf,least})<0) return 1;
  unsigned most=mode==ETHEREUM?2*WIDTH:KEY;
  if (e->depth&1) buf[n-1]|=15;
  for (unsigned i=n;i<most;i++) buf[i]=255;
  return span.lo.p && order((Slice){buf,most},span.lo)<0;
}

static int valid_values(unsigned m,const Table *t) {
  if (m==ETHEREUM) for (unsigned i=0;i<t->n;i++) {
    Row r;
    r.value=t->row[i].value;
    if (t->row[i].key.n==WIDTH && r.value.p && !account(&r,0,0)) return 0;
  }
  return 1;
}
static unsigned structure(unsigned m,const Request *q,int change,const Witness *w) {
  Range span=w->covered;
  const Table *items=&w->items;
  if (!valid_values(m,items) || !valid_values(m,&w->outside)) return PV_NONE;
  if (!q->limit || !bounds(q->span) || !bounds(span) || items->n>q->limit ||
      (q->span.hi.p && (!span.hi.p || order(span.hi,q->span.hi)>0)) ||
      (shorter(q->span,span) &&
       (!items->n || !same_field(items->row[items->n-1].key,span.hi)))) return INVALID;
  if (!same_field(span.lo,w->left.key) || !same_field(span.hi,w->right.key) ||
      (same_field(span.lo,span.hi) && !same_field(w->left.value_hash,w->right.value_hash)) ||
      !endpoint(m,&w->left,items,change) || !endpoint(m,&w->right,items,change))
    return INVALID;
  for (unsigned i=0;i<items->n;i++)
    if (!inside(span,items->row[i].key)) return INVALID;
  for (unsigned i=0;i<w->outside.n;i++)
    if (inside(span,w->outside.row[i].key)) return INVALID;
  for (unsigned i=0;i<w->forest.n;i++)
    if (!w->forest.path[i].depth || !separate(m,span,w->forest.path+i)) return INVALID;
  if (!change && !q->span.lo.p && !q->span.hi.p && !items->n) return EMPTY_RANGE;
  return ACCEPT;
}
static unsigned candidate(const Witness *w,const Table *base,int change,Table *x) {
  Pair p;
  unsigned i=0,j=0;
  x->n=0;
  while (advance(base,&w->items,&i,&j,&p)) {
    /* A missing edit is different from an explicit deletion. */
    int listed=j && !order(w->items.row[j-1].key,p.key);
    Slice v=listed?p.b:change || !inside(w->covered,p.key)?p.a:absent;
    if (v.p && !add_row(x,p.key,v)) return FULL;
  }
  return ACCEPT;
}
static unsigned finish_page(unsigned m,Slice trusted,const Witness *w,
                            const Table *x,int change) {
  /* Only the fork observes the target exterior. With no boundaries
     structure has excluded any exterior, so this is all of x. */
  Table fork;
  Pair p;
  unsigned i=0,j=0;
  fork.n=0;
  while (advance(x,&w->outside,&i,&j,&p)) {
    Slice v=inside(w->covered,p.key)?p.a:p.b;
    if (v.p && !add_row(&fork,p.key,v)) return FULL;
  }
  for (i=0;i<w->forest.n;i++) {
    Slice scope=w->forest.path[i].scope;
    if (scope.p && !has_account(&fork,scope)) return INVALID;
  }
  if (!publish_table(m,&fork,&w->forest)) return INVALID;
  unsigned rc=matches(m,trusted,&fork,&w->forest);
  if (rc) return rc;
  if (!check_answer(m,&w->left,at_key(&fork,w->left.key)) ||
      !check_answer(m,&w->right,at_key(&fork,w->right.key))) return INVALID;
  /* A range names the exact published bytes. A change has already been
     interpreted logically, including erasure of supplied storage roots. */
  if (!change) for (i=0;i<w->items.n;i++) {
    const Row *r=w->items.row+i;
    if (!same_field(r->value,at_key(&fork,r->key))) return INVALID;
  }
  return ACCEPT;
}
static unsigned verify(Slice s,Writer *out,unsigned op) {
  unsigned m,mode;
  Slice trusted;
  Request q;
  Witness w;
  Table base,x;
  int shape=op==CHANGE_SHAPE,change=op!=RANGE_CHECK;
  if (!flag(&s,&m) || !option_hash(&s,&trusted) || !request(&s,&q) ||
      (!shape && (!table(&s,m,0,0,&base) || !valid_values(m,&base))) ||
      !flag(&s,&mode)) return PV_NONE;
  if (m!=mode) return OTHER_MODE;
  w.covered.lo=q.span.lo;
  if (!edge(&s,&w.covered.hi) || !table(&s,m,change,0,&w.items) ||
      !read_boundary(&s,&w.left) || !read_boundary(&s,&w.right) ||
      !table(&s,m,0,0,&w.outside) || !exterior(&s,m,0,0,&w.forest) || s.n)
    return PV_NONE;
  unsigned rc=structure(m,&q,change,&w);
  if (rc) return rc;
  covered(out,m,w.covered);
  if (shape) return ACCEPT;
  rc=candidate(&w,&base,change,&x);
  if (rc) return rc;
  rc=finish_page(m,trusted,&w,&x,change);
  if (rc) return rc;
  if (m==ETHEREUM && !convert(&x,&clear_forest,0,0,0)) return INVALID;
  emit_rows(out,&w.items,change); emit_rows(out,&x,0);
  continuation(out,q.span,w.covered);
  return ACCEPT;
}

/* Keep the witness tables out of the completed-call stack. */
#ifdef __wasm__
__attribute__((noinline))
#endif
static unsigned witness(unsigned op,Slice s,Writer *w) {
  if (op<=POINT_CHECK) return point(s,w,op==POINT_CHECK);
  if (op==ETH_PROOF) return ethereum(s,w);
  if (op==RANGE_MAKE || op==CHANGE_MAKE) return generate(s,w,op==CHANGE_MAKE);
  return verify(s,w,op);
}
unsigned pv_page(unsigned op,const uint8_t *p,unsigned n,uint8_t *out) {
  if (op>=PV_PAGE_OPS || n>PV_INPUT) return PV_NONE;
  Slice s={p,n};
  uint8_t scratch[PV_OUTPUT];
  Writer w={scratch,1,PV_OUTPUT,0};
  unsigned status;
  if (op<=CHANGE_CHECK) status=witness(op,s,&w);
  else if (op==COLLECT) status=collect(s,&w);
  else if (op==FRAME) status=frame(s);
  else status=pv_completed(s,&w);
  if (status==PV_NONE) return status;
  if (w.bad) status=FULL;
  if (status) w.n=1;
  scratch[0]=(uint8_t)status;
  for (unsigned i=0;i<w.n;i++) out[i]=scratch[i];
  return w.n;
}
