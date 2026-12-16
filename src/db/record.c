/* The v1 wire table is append-only. Its row numbers start at one and
   the kernel tag in each row is checked at startup. A changed rule or
   signature needs a new manifest. Nothing in this file hashes worlds. */
#include <string.h>
#include "db/record.h"

typedef struct { int tag, arity; const char *signature; } Rule;
static const Rule rules[] = {
  {VAR,0,"var:local"}, {PVAR,0,"path-var:I"}, {DVAR,0,"directed-var:D"},
  {REF,0,"reference:resolved-type"},
  {UNIV,0,"Type n:Type(n+1)"}, {PI,3,"Pi A B:max(A,B)"},
  {SIG,3,"Sigma A B:max(A,B)"}, {LAM,3,"lambda A x b:Pi A B"},
  {APP,-2,"apply f x [A]:B[x]"}, {PATH,3,"PathP A x y:level(A)"},
  {ABS,3,"abstract I i b:PathP A b[0] b[1]"}, {AT,3,"at p i P:A[i]"},
  {INTERVAL,0,"I:external"}, {SHAPE,0,"D n:external"},
  {END,0,"endpoint:I"}, {MEET,2,"meet:I,I->I"}, {JOIN,2,"join:I,I->I"},
  {GRAPH,-1,"graph f [d]:D dst"},
  {NAT,0,"Nat:Type0"}, {NUM,0,"word:Nat"}, {UNIT,0,"Unit:Type0"},
  {STAR,0,"unit:Unit"}, {FLAG,0,"Flag:Type0"}, {BIT,0,"bool:Flag"},
  {PROD,2,"Prod A B:max(A,B)"}, {SUM,2,"Sum A B:max(A,B)"},
  {OPTION,1,"Option A:level(A)"}, {PAIR,2,"pair a b:Prod A B"},
  {PACK,2,"pack a b:Sigma A B"}, {FST,2,"first p T:A"}, {SND,2,"second p T:B"},
  {WIT,-3,"witness p [T]:A"}, {PAY,2,"payload p T:B[witness p]"},
  {INL,1,"inl a:Sum A B"}, {INR,1,"inr b:Sum A B"},
  {NONE,0,"none:Option A"}, {SOME,1,"some a:Option A"},
  {IF,4,"flagIf c a b A:A"}, {EITHER,5,"either f g x T C:C"},
  {OPT,5,"option b f x T B:B"}, {FIN,1,"Fin n:Type0"},
  {FIN_LIT,0,"index i<n:Fin n"}, {FIN_VAL,1,"finValue i:Nat"},
  {MAP,2,"Map K V:max(K,V)"}, {NONZERO,1,"NonZero n:Type0"},
  {FIT_ADD,2,"AddFits x y:Type0"}, {FIT_MUL,2,"MulFits x y:Type0"},
  {FIT,0,"fits:word-bound"}, {ADD,3,"natAdd x y p:Nat"},
  {MUL,3,"natMul x y p:Nat"}, {SUB,2,"natSub x y:Nat"},
  {LE,2,"natLe x y:Flag"}, {EQ,2,"natEq x y:Flag"},
  {TRY_ADD,2,"checkedAdd x y:Option Nat"}, {TRY_MUL,2,"checkedMul x y:Option Nat"},
  {TRY_DIV,2,"checkedDiv x y:Option Nat"}, {TRY_MOD,2,"checkedMod x y:Option Nat"},
  {BOTTOM,0,"bot:face"}, {TOP,0,"top:face"}, {P0,1,"at0 i:face"},
  {P1,1,"at1 i:face"}, {D0,1,"d0 d n:face"}, {D1,1,"d1 d n:face"},
  {AND,2,"both a b:face"}, {OR,2,"union a b:face"}, {NO_ARMS,0,"emptySys:system"},
  {ARM,4,"on face x rest A:system"}, {HCOMP,3,"hcomp A s a:A"},
  {TRANSP,3,"transp A face a:A[other]"}, {GLUE,2,"Glue B s:level(B)"},
  {VIA,2,"via A e:equivalence-arm"}, {INTRO,3,"glue G s b:G"},
  {UNGLUE,2,"unglue G x:base(G)"}, {COEQ,4,"Coeq A B f g:max(A,B)"},
  {CLASS_OF,2,"classOf Q b:Q"}, {LINK,2,"link Q a:Path Q (f a)* (g a)*"},
  {COEQ_IND,5,"coeqInd Q P b c z:P z"}, {TRUNC,1,"Trunc A:level(A)"},
  {INC,2,"inc A a:Trunc A"}, {SQUASH,3,"squash A x y:Path (Trunc A) x y"},
  {TRUNC_IND,5,"truncInd A P b c z:P z"}, {SET_TRUNC,1,"SetTrunc A:level(A)"},
  {SET_INC,2,"setInc A a:SetTrunc A"},
  {SQUASH2,5,"squash2 A x y p q:Path (Path (SetTrunc A) x y) p q"},
  {SET_IND,5,"setInd A P b c z:P z"}, {LIST,1,"List A:level(A)"},
  {NIL,0,"nil:List A"}, {CONS,2,"cons x xs:List A"},
  {LIST_IND,5,"listInd A P z f xs:P xs"},
  {CASE_IND,5,"caseInd T P l r s:P s (Flag yes/no,Option none/some,Sum inl/inr)"},
  {FREE_TREE,3,"Free C (B:C->Type) X:max(C,B,X)<=1"},
  {LEAF,2,"leaf T x:T (T=Free C B X,x:X)"},
  {FORK,3,"fork T c f:T (T=Free C B X,c:C,f:B c->T)"},
  {FREE_IND,5,"freeInd T P l n t:P t (leaf x=>l x,fork c f=>n c f (ind.f))"},
  {BYTE_RUN,2,"byteRun:Fin17->Bytes->Option Bytes (Bytes=List Fin256; rows-v1; SHA256 Keccak256 forget publish canonical root delta changes rebase replace apply mask logical storage exterior prefix lookup; caps 8192/9216/16/2048/1024)"},
  {PAGE_RUN,2,"pageRun:Fin11->Bytes->Option Bytes (Bytes=List Fin256; pages-v1; provePoint checkPoint ethGetProof proveRange checkRange proveChanges changeStructure checkChanges collectItems checkEnvelope completedCalls; parse only on parent miss; caps 8192/9216/16/2048/1024/65536/5242880/32/1/6291456/64/128)"}
};

void set_word(unsigned char *p, uint64_t v, int width) {
  while (width) { p[--width]=(unsigned char)v; v >>= 8; }
}

uint64_t get_word(const unsigned char *p, int width) {
  uint64_t n=0;
  for (int i=0; i<width; i++) n=(n<<8)|p[i];
  return n;
}

void put_bytes(Buffer *b, const void *v, size_t n) {
  if (n>MAX_RECORD-b->n) refuse(b->k,"DB_LIMIT","record exceeds 8 MiB");
  if (b->n+n>b->cap) {
    size_t cap=b->cap ? b->cap : 128;
    while (cap<b->n+n) cap*=2;
    unsigned char *p=allocate(b->k,cap);
    if (b->n) memcpy(p,b->p,b->n);
    b->p=p;
    b->cap=cap;
  }
  if (n) memcpy(b->p+b->n,v,n);
  b->n+=n;
}

void put_word(Buffer *b, uint64_t v, int width) {
  unsigned char p[8];
  set_word(p,v,width);
  put_bytes(b,p,(size_t)width);
}

void hash_hex(Hash h, char out[65]) {
  const char *hex="0123456789abcdef";
  for (int i=0; i<32; i++) {
    out[2*i]=hex[h.v[i]>>4];
    out[2*i+1]=hex[h.v[i]&15];
  }
  out[64]=0;
}

int hash_equal(Hash a, Hash b) { return !memcmp(a.v,b.v,32); }

static void header(Buffer *b, Profile *p, int kind) {
  put_bytes(b,"purview\0\1",9);
  put_word(b,kind,1);
  put_bytes(b,p->rules.v,32);
}

static Record finish(Buffer *b, Profile *p) {
  Record r={.bytes=b->p,.len=b->n};
  p2_hash(r.hash.v,&p->params,b->p,b->n);
  return r;
}

static void signature(Buffer *b, int tag) {
  const char *s=rules[tag].signature;
  put_word(b,(unsigned)tag+1,2);
  put_word(b,strlen(s),8);
  put_bytes(b,s,strlen(s));
}

void init_profile(Kernel *k, Profile *p) {
  static const char version[]="purview/rules/1/" PURVIEW_KERNEL_VERSION "/transparent-all/d6/i32/u01/word64";
  Buffer m={.k=k};
  p2_params(&p->params);
  put_bytes(&m,version,sizeof version);
  if (sizeof rules/sizeof *rules!=TAG_COUNT) refuse(k,"DB_RULE","incomplete node table");
  for (int i=0; i<TAG_COUNT; i++) {
    if (rules[i].tag!=i) refuse(k,"DB_RULE","changed v1 tag");
    signature(&m,i);
    put_word(&m,(unsigned char)rules[i].arity,1);
  }
  p->rules=finish(&m,p).hash;
  for (int i=0; i<TAG_COUNT; i++) {
    Buffer b={.k=k};
    header(&b,p,REC_PRIMITIVE);
    signature(&b,i);
    p->prim[i]=finish(&b,p);
  }
}

static int number(int tag) {
  return tag==UNIV || tag==NUM || tag==BIT || tag==END || tag==SHAPE ||
         tag==FIN_LIT || tag==D0 || tag==D1 || tag==HCOMP || tag==TRANSP;
}

int node_valid(int tag, int count, uint64_t val, const Dir *map) {
  if (tag<0 || tag>=TAG_COUNT) return 0;
  if (tag==GRAPH)
    return map && (count==1 || (!count && !map->src)) &&
           map->src>=0 && map->src<=D_MAX && map->dst>=0 && map->dst<=D_MAX &&
           !val && dir_valid(map);
  if (map) return 0;
  if (tag==APP ? count!=2 && count!=3 :
      tag==WIT ? count!=1 && count!=2 : count!=rules[tag].arity) return 0;
  switch (tag) {
  case UNIV: return val<=EXTERNAL;
  case NUM: case FIN_LIT: case REF: return 1;
  case BIT: case END: case HCOMP: case TRANSP: return val<=1;
  case SHAPE: return val<=D_MAX;
  case D0: case D1: return val<D_MAX;
  default: return val==0;
  }
}

static int binder(int tag) { return tag==PI || tag==SIG || tag==LAM || tag==ABS; }

static void tree(Catalog *c, Buffer *b, N *x, Local *env) {
  Kernel *k=c->k;
  enter_kernel(k);
  if (!x || !node_valid(x->tag,x->count,x->val,x->map))
    refuse(k,"DB_NODE","invalid core node");
  int t=x->tag;
  put_word(b,t+1,2);
  if (t<=DVAR) {
    unsigned idx=0;
    while (env && env->var!=x) { idx++; env=env->prev; }
    if (!env) refuse(k,"DB_SCOPE","free variable in checked tree");
    put_word(b,idx,8);
  } else if (t==REF) {
    if (x->val>=c->count) refuse(k,"DB_REF","unresolved definition");
    put_bytes(b,c->names[x->val].v,32);
  } else {
    put_bytes(b,c->profile->prim[t].hash.v,32);
    if (number(t)) put_word(b,x->val,8);
    if (rules[t].arity<0) put_word(b,x->count,8);
    if (t==GRAPH) {
      const Dir *d=x->map;
      put_word(b,d->src,8);
      put_word(b,d->dst,8);
      put_word(b,1u<<d->src,8);
      put_bytes(b,d->v,1u<<d->src);
    }
    if (binder(t)) {
      Local l={NULL,x->a[1],x->a[0],env,0};
      if (l.var->tag!=variable_sort(l.dom->tag) || (t==ABS && l.dom->tag!=INTERVAL))
        refuse(k,"DB_SCOPE","invalid binder sort");
      tree(c,b,l.dom,env);
      put_word(b,l.var->tag+1,2);
      tree(c,b,x->a[2],&l);
    } else {
      for (int i=0; i<x->count; i++) tree(c,b,x->a[i],env);
    }
  }
  leave_kernel(k);
}

static void frame(Catalog *c, Buffer *b, N *x, Event *annotation) {
  size_t at=b->n;
  Context *ctx=annotation ? &annotation->ctx : NULL;
  put_word(b,0,8);
  if (ctx) {
    size_t n=0;
    for (Local *l=ctx->locals; l; l=l->prev) n++;
    put_word(b,n,8);
    for (Local *l=ctx->locals; l; l=l->prev) put_word(b,l->var->tag+1,2);
  }
  tree(c,b,x,ctx ? ctx->locals : NULL);
  /* Reserved tag zero distinguishes the additional subject of a type
     judgement. A checked domain or HIT presentation can disappear from
     the enclosing body after conversion, even when it contains a REF. */
  if (annotation && (annotation->mode&TYPE_INPUT)) {
    put_word(b,0,2);
    tree(c,b,annotation->a,ctx->locals);
  }
  set_word(b->p+at,b->n-at-8,8);
}

Record type_record(Catalog *c, N *type) {
  Buffer b={.k=c->k};
  header(&b,c->profile,REC_TYPE);
  frame(c,&b,type,NULL);
  return finish(&b,c->profile);
}

Record definition_record(Catalog *c, size_t owner, Hash type) {
  Kernel *k=c->k;
  Buffer b={.k=k};
  header(&b,c->profile,REC_DEFINITION);
  put_bytes(&b,type.v,32);
  frame(c,&b,k->defs[owner].value.x,NULL);
  size_t count=0;
  int declared=0;
  for (Event *e=k->trace; e; e=e->prev) {
    if (e->owner!=owner || e->speculative) continue;
    if (e->kind==EV_DECLARE) declared++;
    if (e->kind==EV_TYPED) count++;
  }
  if (declared!=1 || !count) refuse(k,"DB_EVIDENCE","missing typing derivation");
  Event **ann=allocate(k,count*sizeof *ann);
  size_t j=count;
  for (Event *e=k->trace; e; e=e->prev)
    if (e->owner==owner && !e->speculative && e->kind==EV_TYPED) ann[--j]=e;
  put_word(&b,count,8);
  for (size_t i=0; i<count; i++) frame(c,&b,ann[i]->ty,ann[i]);
  return finish(&b,c->profile);
}

/* The wire validator does not construct terms. All sizes are checked
   against the enclosing frame before any cursor movement. */
typedef struct { const unsigned char *p; size_t left; } Reader;
typedef struct {
  unsigned char sort[2*MAX_DEPTH];
  int n;
  Profile *profile;
  ReferenceCheck check;
  void *ctx;
} Scope;

static const unsigned char *take(Reader *r, uint64_t n) {
  if (n>r->left) return NULL;
  const unsigned char *p=r->p;
  r->p+=(size_t)n;
  r->left-=(size_t)n;
  return p;
}

static int word(Reader *r, int w, uint64_t *out) {
  const unsigned char *q=take(r,w);
  if (!q) return 0;
  *out=get_word(q,w);
  return 1;
}

static int digest(Reader *r) {
  Fe x;
  const unsigned char *q=take(r,32);
  return q && fr_from_be32(&x,q);
}

/* Returns the tag plus one. Zero is invalid. */
static int scan_tree(Reader *r, Scope *s, int depth) {
  uint64_t raw, v=0, n;
  if (depth>=MAX_DEPTH || !word(r,2,&raw) || !raw || raw>TAG_COUNT) return 0;
  int tag=(int)raw-1;
  if (tag<=DVAR)
    return word(r,8,&v) && v<(uint64_t)s->n && s->sort[s->n-1-(int)v]==raw ? (int)raw : 0;
  if (tag==REF) {
    const unsigned char *hash=r->p;
    return digest(r) && (!s->check || s->check(s->ctx,hash)) ? (int)raw : 0;
  }
  const unsigned char *q=take(r,32);
  if (!q || memcmp(q,s->profile->prim[tag].hash.v,32)) return 0;
  if (number(tag) && !word(r,8,&v)) return 0;
  int arity=rules[tag].arity;
  if (arity<0) {
    if (!word(r,8,&n) || n>5) return 0;
    arity=(int)n;
  }
  Dir d={0};
  if (tag==GRAPH) {
    uint64_t m,to;
    if (!word(r,8,&m) || m>D_MAX || !word(r,8,&to) || to>D_MAX ||
        !word(r,8,&n) || n!=(1u<<m) || !(q=take(r,n))) return 0;
    d.src=(int)m;
    d.dst=(int)to;
    memcpy(d.v,q,(size_t)n);
  }
  if (!node_valid(tag,arity,v,tag==GRAPH ? &d : NULL)) return 0;
  if (binder(tag)) {
    int dom=scan_tree(r,s,depth+1);
    if (!dom || !word(r,2,&n) || n<1 || n>3 || s->n>=2*MAX_DEPTH) return 0;
    if (n!=(unsigned)variable_sort(dom-1)+1 || (tag==ABS && n!=PVAR+1)) return 0;
    s->sort[s->n++]=(unsigned char)n;
    if (!scan_tree(r,s,depth+1)) return 0;
    s->n--;
  } else {
    int child[5]={0};
    for (int i=0; i<arity; i++) {
      child[i]=scan_tree(r,s,depth+1);
      if (!child[i]) return 0;
    }
    if ((tag==LEAF || tag==FORK || tag==FREE_IND) && child[0]!=FREE_TREE+1) return 0;
    if ((tag==CLASS_OF || tag==LINK || tag==COEQ_IND) && child[0]!=COEQ+1) return 0;
    if ((tag==INTRO || tag==UNGLUE) && child[0]!=GLUE+1) return 0;
    if (tag==AT && child[2]!=PATH+1) return 0;
    if (tag==EITHER && child[3]!=SUM+1) return 0;
    if (tag==OPT && child[3]!=OPTION+1) return 0;
    if (tag==GLUE && child[1]!=ARM+1 && child[1]!=NO_ARMS+1) return 0;
  }
  return (int)raw;
}

static int scan_frame(Reader *r, Scope *s, int open) {
  uint64_t n, t;
  if (!word(r,8,&n) || n>r->left) return 0;
  Reader f={take(r,n),(size_t)n};
  s->n=0;
  if (open) {
    if (!word(&f,8,&n) || n>MAX_DEPTH) return 0;
    s->n=(int)n;
    for (int i=s->n-1; i>=0; i--) {
      if (!word(&f,2,&t) || t<1 || t>3) return 0;
      s->sort[i]=(unsigned char)t;
    }
  }
  if (!scan_tree(&f,s,0)) return 0;
  if (open && f.left && (!word(&f,2,&t) || t || !scan_tree(&f,s,0))) return 0;
  return !f.left;
}

int record_valid(Profile *p, const unsigned char *bytes, size_t n) {
  return validate_links(p,bytes,n,NULL,NULL);
}

int validate_links(Profile *p, const unsigned char *bytes, size_t n, ReferenceCheck check, void *ctx) {
  Scope s={.profile=p,.check=check,.ctx=ctx};
  if (!bytes || n<42 || n>MAX_RECORD || memcmp(bytes,"purview\0\1",9) ||
      memcmp(bytes+10,p->rules.v,32)) return 0;
  Reader r={bytes+42,n-42};
  uint64_t count;
  switch (bytes[9]) {
  case REC_PRIMITIVE:
    if (!word(&r,2,&count) || !count || count>TAG_COUNT) return 0;
    return n==p->prim[count-1].len && !memcmp(bytes,p->prim[count-1].bytes,n);
  case REC_TYPE: return scan_frame(&r,&s,0) && !r.left;
  case REC_DEFINITION:
    if (!digest(&r) || !scan_frame(&r,&s,0) || !word(&r,8,&count) ||
        !count || count>r.left/26) return 0;
    for (uint64_t i=0; i<count; i++) if (!scan_frame(&r,&s,1)) return 0;
    return !r.left;
  default: return 0;
  }
}
