/* The same bounded partition serves both folds. A Path is either a
   complete key with a value or a supplied child commitment at a known
   nibble boundary. A Node covers [lo,hi) in this ordered sequence. */
#include "internal.h"

typedef struct {
  Slice key, value;
  unsigned end, opaque;
} Path;
typedef struct {
  unsigned lo, hi, start, end, first, children;
  uint8_t ref[WIDTH];
  unsigned len;
} Node;
enum { PATHS=2*ROWS, NODES=2*PATHS-1 };

static unsigned digit(const Path *p,unsigned i) {
  return (p->key.p[i/2]>>((i&1)?0:4))&15;
}
static unsigned shared(const Path *a,const Path *b,unsigned i) {
  while (i<a->end && i<b->end && digit(a,i)==digit(b,i)) i++;
  return i;
}
/* Insertion order never contributes to a digest. Padded prefix bytes
   need the nibble count to distinguish an odd path from its zero child. */
static void insert(Path *p,unsigned *count,Slice key,Slice value,unsigned end,unsigned opaque) {
  unsigned j=(*count)++;
  while (j) {
    int o=order(p[j-1].key,key);
    if (o<0 || (!o && p[j-1].end<=end)) break;
    p[j]=p[j-1]; j--;
  }
  p[j].key=key; p[j].value=value; p[j].end=end; p[j].opaque=opaque;
}

static unsigned partition(const Path *p,unsigned n,Node *a) {
  unsigned size=1;
  a[0].lo=0; a[0].hi=n; a[0].start=0;
  for (unsigned index=0;index<size;index++) {
    Node *v=a+index;
    unsigned i=v->lo;
    v->end=shared(p+i,p+v->hi-1,v->start);
    if (p[i].end==v->end) {
      if (p[i].opaque && (v->start!=v->end || i+1!=v->hi)) return 0;
      i++;
    }
    v->first=size;
    while (i<v->hi) {
      if (size>=NODES || p[i].end<=v->end) return 0;
      unsigned k=digit(&p[i],v->end);
      Node *child=a+size++;
      child->lo=i++; child->start=v->end+1;
      while (i<v->hi && p[i].end>v->end && digit(&p[i],v->end)==k) i++;
      child->hi=i;
    }
    v->children=size-v->first;
  }
  return size;
}

static int merkle_node(const Path *p,Node *a,Node *v) {
  uint8_t buf[KEY+16*33+40];
  Writer w={buf,0,sizeof buf,0};
  const Path *head=p+v->lo;
  put(&w,v->children);
  for (unsigned i=0;i<v->children;i++) {
    Node *c=a+v->first+i;
    put(&w,digit(p+c->lo,v->end));
    write_bytes(&w,c->ref,WIDTH);
  }
  put(&w,v->end==head->end);
  if (v->end==head->end) {
    Slice s=head->value;
    if (s.n<WIDTH) { put(&w,s.n); write_bytes(&w,s.p,s.n); }
    else {
      uint8_t hash[WIDTH];
      pv_sha256(s.p,s.n,hash);
      put(&w,WIDTH); write_bytes(&w,hash,WIDTH);
    }
  }
  unsigned bits=v->end*4;
  if (bits>=128) { put(&w,128|(bits&127)); bits>>=7; }
  put(&w,bits);
  write_bytes(&w,head->key.p,v->end/2);
  if (v->end&1) put(&w,digit(head,v->end-1)<<4);
  if (w.bad) return 0;
  pv_sha256(buf,w.n,v->ref); v->len=WIDTH;
  return 1;
}

/* HP encodes the suffix from the incoming edge to this node. */
static void compact(Writer *w,const Path *p,const Node *v,unsigned terminal) {
  uint8_t buf[WIDTH+1];
  unsigned i=v->start,n=1,odd=(v->end-i)&1;
  buf[0]=(uint8_t)((terminal<<5)|(odd<<4));
  if (odd) buf[0]|=(uint8_t)digit(p,i++);
  for (;i<v->end;i+=2) buf[n++]=(uint8_t)((digit(p,i)<<4)|digit(p,i+1));
  string(w,buf,n);
}
static void child_ref(Writer *w,const Node *c) {
  if (c->len==WIDTH) put(w,128+WIDTH);
  write_bytes(w,c->ref,c->len);
}
/* Space for the list header is reserved immediately before w->p. */
static int finish(Writer *w,Node *v) {
  uint8_t buf[3];
  Writer h={buf,0,sizeof buf,0};
  if (w->bad) return 0;
  header(&h,192,w->n);
  uint8_t *p=w->p-h.n;
  unsigned n=w->n+h.n;
  for (unsigned i=0;i<h.n;i++) p[i]=buf[i];
  if (n<WIDTH) {
    for (unsigned i=0;i<n;i++) v->ref[i]=p[i];
    v->len=n;
  } else {
    pv_keccak256(p,n,v->ref);
    v->len=WIDTH;
  }
  return 1;
}
static int mpt_node(const Path *p,Node *a,Node *v) {
  uint8_t buf[VALUE+43];
  Writer w={buf+3,0,sizeof buf-3,0};
  const Path *head=p+v->lo;
  if (!v->children) {
    compact(&w,head,v,1);
    string(&w,head->value.p,head->value.n);
  } else {
    /* The state and storage keys each have exactly 64 nibbles. */
    if (v->end==head->end || v->children<2) return 0;
    unsigned i=0;
    for (unsigned k=0;k<16;k++) {
      if (i<v->children && digit(p+a[v->first+i].lo,v->end)==k) {
        child_ref(&w,a+v->first+i); i++;
      } else put(&w,128);
    }
    put(&w,128);
    if (v->start<v->end) {
      if (!finish(&w,v)) return 0;
      w.n=0;
      compact(&w,head,v,0);
      child_ref(&w,v);
    }
  }
  return finish(&w,v);
}

int pv_fold(unsigned mode,const Table *t,Slice scope,const Forest *forest,uint8_t *out) {
  Path p[PATHS];
  Node nodes[NODES];
  unsigned n=0;
  for (unsigned i=0;i<t->n;i++) {
    Slice key=t->row[i].key;
    if (mode==ETHEREUM) {
      if (key.n!=scope.n+WIDTH || order(scope,(Slice){key.p,scope.n})) continue;
      key.p+=scope.n;
      key.n=WIDTH;
    }
    insert(p,&n,key,t->row[i].value,2*key.n,0);
  }
  for (unsigned i=0;i<forest->n;i++) {
    const Exterior *e=forest->path+i;
    if (!order(e->scope,scope)) insert(p,&n,e->prefix,e->digest,e->depth,1);
  }
  if (!n) {
    if (mode==MERKLEDB) return 0;
    uint8_t empty=128;
    pv_keccak256(&empty,1,out);
    return 1;
  }
  unsigned size=partition(p,n,nodes);
  if (!size) return 0;
  while (size) {
    Node *v=nodes+--size;
    const Path *h=p+v->lo;
    if (h->opaque && h->end==v->end) {
      for (unsigned i=0;i<WIDTH;i++) v->ref[i]=h->value.p[i];
      v->len=WIDTH;
    } else if (mode==MERKLEDB) {
      if (!merkle_node(p,nodes,v)) return 0;
    } else if (!mpt_node(p,nodes,v)) return 0;
  }
  if (nodes->len<WIDTH) pv_keccak256(nodes->ref,nodes->len,out);
  else for (unsigned i=0;i<WIDTH;i++) out[i]=nodes->ref[i];
  return 1;
}

#if !defined(__wasm__) || defined(PV_PAGES)
/* The search proves absence at a mismatching compressed path, at a
   missing child, or at a branch with no value. Keep the node where the
   search stopped. The storage query has already lost its address. */
static void count_bytes(Writer *w,unsigned n) {
  for (unsigned i=0;i<6;i++) put(w,0);
  put(w,n>>8); put(w,n);
}
static void node_bytes(Writer *out,const Writer *body) {
  if (body->bad) { out->bad=1; return; }
  count_bytes(out,body->n+1+(body->n>=56)+(body->n>=256));
  header(out,192,body->n);
  write_bytes(out,body->p,body->n);
}
/* In an extension, emit the branch after its reference. Keep both
   preimages until the order and the matching path are known. */
static unsigned mpt_image(Writer *out,const Path *p,Node *a,Node *v,int matched) {
  uint8_t bytes[VALUE+43];
  Writer body={bytes+3,0,sizeof bytes-3,0};
  const Path *h=p+v->lo;
  if (!v->children) {
    compact(&body,h,v,1);
    string(&body,h->value.p,h->value.n);
  } else {
    unsigned k=0;
    for (unsigned i=0;i<v->children;i++) {
      Node *c=a+v->first+i;
      unsigned d=digit(p+c->lo,v->end);
      while (k<d) { put(&body,128); k++; }
      child_ref(&body,c); k++;
    }
    while (k<17) { put(&body,128); k++; }
    if (v->start<v->end) {
      Node link;
      if (!finish(&body,&link)) { out->bad=1; return 0; }
      uint8_t prefix[68];
      Writer ext={prefix,0,sizeof prefix,0};
      compact(&ext,h,v,0);
      child_ref(&ext,&link);
      node_bytes(out,&ext);
      if (!matched) return 1;
      node_bytes(out,&body);
      return 2;
    }
  }
  node_bytes(out,&body);
  return 1;
}
int pv_trail(unsigned mode,const Table *t,Slice scope,Slice query,Writer *out) {
  Path p[ROWS],q={query,{0,0},2*query.n,0};
  Node a[2*ROWS-1];
  unsigned n=0,offset=out->n,count=0;
  /* A full witness is in key order already. It has no opaque children. */
  for (unsigned i=0;i<t->n;i++) {
    Slice key=t->row[i].key;
    if (mode==ETHEREUM) {
      if (key.n!=scope.n+WIDTH || order(scope,(Slice){key.p,scope.n})) continue;
      key=(Slice){key.p+scope.n,WIDTH};
    }
    p[n++]=(Path){key,t->row[i].value,2*key.n,0};
  }
  count_bytes(out,0);
  if (!n || out->bad) return !out->bad;
  unsigned size=partition(p,n,a);
  if (!size) return 0;
  while (size) {
    Node *v=a+--size;
    if (!(mode==MERKLEDB?merkle_node(p,a,v):mpt_node(p,a,v))) return 0;
  }
  Node *v=a;
  for (;;) {
    int matched=shared(p+v->lo,&q,v->start)>=v->end;
    if (mode==MERKLEDB) {
      count_bytes(out,WIDTH); write_bytes(out,v->ref,WIDTH); count++;
    } else count+=mpt_image(out,p,a,v,matched);
    if (out->bad || !matched || q.end<=v->end) break;
    unsigned child=0;
    while (child<v->children &&
           digit(p+a[v->first+child].lo,v->end)!=digit(&q,v->end)) child++;
    if (child==v->children) break;
    v=a+v->first+child;
  }
  out->p[offset+7]=(uint8_t)count;
  return !out->bad;
}
#endif
