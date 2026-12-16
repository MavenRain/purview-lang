/* Slow independent oracle. Insert unsorted keys into a full radix
   trie. Contract unary vertices only while reading the trie back. */
#include "checks.h"

typedef struct { unsigned edge[16],count,only; const V *value; } Vertex;
static Vertex pool[1+2*ROW_MAX*2048];
static unsigned used;
static uint8_t path[2048];

static unsigned fresh(void) {
  CHECK(used<sizeof pool/sizeof pool[0]);
  memset(pool+used,0,sizeof pool[0]);
  return used++;
}

static void insert(const V *key,const V *value) {
  unsigned v=0;
  for (unsigned i=0;i<key->n;i++) {
    unsigned pair[2]={key->p[i]/16,key->p[i]%16};
    for (int j=0;j<2;j++) {
      unsigned k=pair[j];
      if (!pool[v].edge[k]) {
        pool[v].edge[k]=fresh();
        pool[v].count++;
        pool[v].only=k;
      }
      v=pool[v].edge[k];
    }
  }
  CHECK(!pool[v].value);
  pool[v].value=value;
}

static void byte(V *s,unsigned b) {
  CHECK(b<256 && s->n<sizeof s->p);
  s->p[s->n++]=(uint8_t)b;
}
static void add(V *s,const V *data) {
  CHECK(data->n<=sizeof s->p-s->n);
  memcpy(s->p+s->n,data->p,data->n);
  s->n+=data->n;
}
static void rlp(V *s,const V *data,int list) {
  unsigned tag=list?192:128;
  if (list || data->n!=1 || data->p[0]>=128) {
    if (data->n<56) byte(s,tag+data->n);
    else {
      unsigned length=data->n,n=0;
      uint8_t rev[4];
      while (length) {
        rev[n++]=(uint8_t)length;
        length/=256;
      }
      byte(s,tag+55+n);
      while (n) byte(s,rev[--n]);
    }
  }
  add(s,data);
}
static void uvar(V *s,unsigned n) {
  do {
    byte(s,n%128+(n>=128?128:0));
    n/=128;
  } while (n);
}
static void packed(V *s,unsigned a,unsigned b) {
  while (a<b) {
    byte(s,16*path[a]+(a+1<b?path[a+1]:0));
    a+=2;
  }
}
static void hex_prefix(V *s,unsigned a,unsigned b,int leaf) {
  V data;
  data.n=0;
  unsigned hi=2*leaf+(b-a)%2;
  byte(&data,hi*16+(hi%2?path[a]:0));
  packed(&data,a+hi%2,b);
  rlp(s,&data,0);
}
static void link_child(V *s,const V *enc) {
  if (enc->n<=31) add(s,enc);
  else {
    V d;
    d.n=32;
    reference_keccak(enc->p,enc->n,d.p);
    rlp(s,&d,0);
  }
}

static void visit(unsigned mode,unsigned index,unsigned from,V *out) {
  unsigned pos=from;
  const Vertex *v=pool+index;
  while (!v->value && v->count==1) {
    unsigned i=v->only;
    CHECK(pos<sizeof path);
    path[pos++]=(uint8_t)i;
    v=pool+v->edge[i];
  }
  V body,child;
  body.n=out->n=0;
  if (mode==MERKLE) uvar(&body,v->count);
  if (v->count) {
    CHECK(pos<sizeof path);
    for (unsigned i=0;i<16;i++) {
      if (v->edge[i]) {
        path[pos]=(uint8_t)i;
        visit(mode,v->edge[i],pos+1,&child);
        if (mode==MERKLE) { uvar(&body,i); add(&body,&child); }
        else link_child(&body,&child);
      } else if (mode==ETH) byte(&body,128);
    }
  }
  if (mode==MERKLE) {
    byte(&body,v->value!=NULL);
    if (v->value) {
      if (v->value->n>=32) {
        V d;
        d.n=32;
        reference_sha(v->value->p,v->value->n,d.p);
        uvar(&body,d.n); add(&body,&d);
      } else {
        uvar(&body,v->value->n); add(&body,v->value);
      }
    }
    uvar(&body,4*pos);
    packed(&body,0,pos);
    reference_sha(body.p,body.n,out->p); out->n=32;
  } else {
    if (v->value) {
      CHECK(!v->count && pos==64);
      hex_prefix(&body,from,pos,1);
      rlp(&body,v->value,0);
    } else {
      CHECK(v->count>=2);
      byte(&body,128);
      if (from<pos) {
        child.n=0;
        rlp(&child,&body,1);
        body.n=0;
        hex_prefix(&body,from,pos,0);
        link_child(&body,&child);
      }
    }
    rlp(out,&body,1);
  }
}

static void group(const V *keys,const V *values,unsigned n) {
  CHECK(n>0 && n<=ROW_MAX);
  for (unsigned i=n;i>0;i--) insert(keys+i-1,values+i-1);
}

static void read_root(unsigned mode,V *digest) {
  V top;
  visit(mode,0,0,&top);
  digest->n=32;
  if (mode==ETH) reference_keccak(top.p,top.n,digest->p);
  else { CHECK(top.n==32); memcpy(digest->p,top.p,32); }
}

void reference_root(unsigned mode,const V *keys,const V *values,unsigned n,V *digest) {
  used=0;
  CHECK(fresh()==0);
  group(keys,values,n);
  read_root(mode,digest);
}

void reference_pair(unsigned mode,const V *keys,const V *values,V *digest) {
  used=0;
  CHECK(fresh()==0);
  group(keys,values,ROW_MAX);
  group(keys+ROW_MAX,values+ROW_MAX,ROW_MAX);
  read_root(mode,digest);
}
