/* Bidirectional rules. Terms in a telescope use fresh variables, never
   textual substitution. Only the checker constructs core applications. */
#include <string.h>
#include "kernel/kernel.h"
#include "bytes/bytes.h"

typedef const Term T;
typedef struct { const char *name; int tag, arity; } Builtin;
enum { PATHP = TAG_COUNT, REFL, VERTEX, DMAP, TABLE, UNSAFE_DIV, HBACK, TBACK, EQUIV };
static const Builtin ops[] = {
  {"Nat",NAT,0},{"Unit",UNIT,0},{"unit",STAR,0},{"Flag",FLAG,0},
  {"flagYes",BIT,0},{"flagNo",BIT,0},{"flagIf",IF,3},
  {"Prod",PROD,2},{"Sum",SUM,2},{"Option",OPTION,1},
  {"pair",PAIR,2},{"pack",PACK,2},{"witness",WIT,1},{"payload",PAY,1},
  {"first",FST,1},{"second",SND,1},{"inl",INL,1},{"inr",INR,1},
  {"none",NONE,0},{"some",SOME,1},{"either",EITHER,3},{"option",OPT,3},
  {"Path",PATH,3},{"PathP",PATHP,3},{"refl",REFL,0},{"$at",AT,2},
  {"I",INTERVAL,0},{"D",SHAPE,1},{"i0",END,0},{"i1",END,0},
  {"$meet",MEET,2},{"$join",JOIN,2},{"dmap",DMAP,2},{"vertex",VERTEX,1},
  {"dtable",TABLE,3},
  {"top",TOP,0},{"bot",BOTTOM,0},{"at0",P0,1},{"at1",P1,1},{"d0",D0,2},{"d1",D1,2},
  {"both",AND,2},{"union",OR,2},{"emptySys",NO_ARMS,0},{"on",ARM,3},
  {"hcomp",HCOMP,3},{"transp",TRANSP,3},{"hcompBack",HBACK,3},{"transpBack",TBACK,3},
  {"Equiv",EQUIV,2},{"Glue",GLUE,2},{"via",VIA,2},{"glue",INTRO,3},{"unglue",UNGLUE,2},
  {"Coeq",COEQ,4},{"classOf",CLASS_OF,2},{"link",LINK,2},{"coeqInd",COEQ_IND,5},
  {"Trunc",TRUNC,1},{"inc",INC,2},{"squash",SQUASH,3},{"truncInd",TRUNC_IND,5},
  {"SetTrunc",SET_TRUNC,1},{"setInc",SET_INC,2},{"squash2",SQUASH2,5},{"setInd",SET_IND,5},
  {"Fin",FIN,1},{"finValue",FIN_VAL,1},{"Map",MAP,2},{"NonZero",NONZERO,1},
  {"List",LIST,1},{"nil",NIL,0},{"cons",CONS,2},{"listInd",LIST_IND,5},
  {"caseInd",CASE_IND,5},
  {"Free",FREE_TREE,3},{"leaf",LEAF,2},{"fork",FORK,3},{"freeInd",FREE_IND,5},
  {"byteRun",BYTE_RUN,2},
  {"pageRun",PAGE_RUN,2},
  {"AddFits",FIT_ADD,2},{"MulFits",FIT_MUL,2},{"fits",FIT,0},
  {"natAdd",ADD,3},{"natMul",MUL,3},{"natSub",SUB,2},{"natEq",EQ,2},
  {"natLe",LE,2},{"natDiv",UNSAFE_DIV,2},{"natMod",UNSAFE_DIV,2},
  {"checkedAdd",TRY_ADD,2},{"checkedMul",TRY_MUL,2},
  {"checkedDiv",TRY_DIV,2},{"checkedMod",TRY_MOD,2}
};

static const Builtin *builtin(const char *s) {
  for (size_t i = 0; i < sizeof ops/sizeof *ops; i++)
    if (!strcmp(ops[i].name,s)) return ops + i;
  return NULL;
}

static int is(T *t, const char *s) {
  return t->kind == TERM_VAR && !strcmp(t->name,s);
}

int protected_name(const char *name) { return builtin(name)!=NULL; }

static void need(Kernel *k, int ok, const char *why) {
  if (!ok) refuse(k,"TYPE_MISMATCH",why);
}

static void fibrant(Kernel *k, int level) {
  if (level == EXTERNAL) refuse(k,"UNIVERSE","dimension judgements cannot inhabit a universe");
}

/* An inferred constructor has no surface type expression on which to
   run type_term. Check the same formation premise on each field. */
static N *field_type(Kernel *k, N *ty) {
  if (ty->external) refuse(k,"UNIVERSE","a data field requires a type in a guest universe");
  return ty;
}

static Judgement inferred_pair(Kernel *k, Judgement a, Judgement b) {
  N *type = node(k,PROD,2,field_type(k,a.ty),field_type(k,b.ty));
  return (Judgement){node(k,PAIR,2,a.x,b.x),type};
}

static void fresh_name(Kernel *k, const char *s) {
  if (s && builtin(s)) refuse(k,"REFUSE_NAME","a binder cannot shadow a kernel operation");
}

static int higher(int a, int b) { return a > b ? a : b; }

static N *domain(Kernel *k, T *t, int *lev) {
  *lev = EXTERNAL;
  if (is(t,"I")) return node(k,INTERVAL,0);
  if (t->kind == TERM_APP && is(t->left,"D")) {
    if (t->right->kind != TERM_NAT || t->right->nat > D_MAX)
      refuse(k,"DIM_LIMIT","D takes a supported literal dimension");
    return literal(k,SHAPE,t->right->nat);
  }
  return type_term(k,t,lev);
}

static N *opened(Kernel *k, N *pi, N *x) {
  return open_body(k,pi,x);
}

static Judgement typed_mode(Kernel *k, T *t, N *hint, unsigned mode);
static Judgement typed(Kernel *k, T *t, N *hint) {
  return typed_mode(k,t,hint,0);
}

/* Allocate an annotation on entry, fill in its conclusion on return.
   The trace then gives the preorder of the successful derivation,
   including premises whose types the surface program omitted. */
static Event *annotation(Kernel *k, T *t, N *hint) {
  Event *e=record(k,EV_TYPED,NULL,NULL,hint,(unsigned)t->kind);
  e->site=t;
  return e;
}

static N *conclude(Event *e, N *x, N *ty) {
  e->a=x;
  e->ty=ty;
  return x;
}

N *check(Kernel *k, T *t, N *ty) { return typed(k,t,ty).x; }
Judgement infer(Kernel *k, T *t) { return typed(k,t,NULL); }

N *type_term(Kernel *k, T *t, int *level) {
  Judgement j = typed_mode(k,t,NULL,TYPE_INPUT);
  N *u = whnf(k,j.ty);
  if (u->tag != UNIV) refuse(k,"UNIVERSE","expected a type");
  *level = (int)u->val;
  record(k,EV_UNIVERSE,j.ty,j.x,u,(unsigned)*level)->site = t;
  return j.x;
}

static N *dim(Kernel *k, T *t) {
  enter_kernel(k);
  Event *e=annotation(k,t,NULL);
  N *r = NULL;
  if (is(t,"i0") || is(t,"i1")) r = literal(k,END,is(t,"i1"));
  else if (t->kind == TERM_VAR) {
    Local *l = lookup(k,t->name);
    if (l && l->dom->tag == INTERVAL) r = l->var;
  } else if (t->kind == TERM_APP && t->left->kind == TERM_APP) {
    T *h = t->left->left;
    if (is(h,"$meet") || is(h,"$join")) {
      N *a = dim(k,t->left->right);
      N *b = dim(k,t->right);
      r = node(k,is(h,"$meet") ? MEET : JOIN,2,a,b);
    }
  }
  if (!r) refuse(k,"DIM_SORT","expected i0, i1, a path name, meet or join");
  leave_kernel(k);
  return conclude(e,r,node(k,INTERVAL,0));
}

static N *interval(Kernel *k, T *t) {
  N *r = dim(k,t);
  (void)path_nf(k,r);
  return r;
}

static N *direction(Kernel *k, T *t, int *n) {
  enter_kernel(k);
  Event *e=annotation(k,t,NULL);
  Local *l = t->kind == TERM_VAR ? lookup(k,t->name) : NULL;
  if (l && l->dom->tag == SHAPE) {
    *n = (int)l->dom->val;
    leave_kernel(k);
    return conclude(e,l->var,l->dom);
  }
  if (t->kind != TERM_APP || t->right->kind != TERM_VAR)
    refuse(k,"DIM_SORT","expected a directed map");
  N *input = NULL;
  int m = 0;
  Dir *f = allocate(k,sizeof *f);
  const char *s = t->right->name;
  T *h = t->left;
  if (h->kind == TERM_APP && h->left->kind == TERM_APP && is(h->left->left,"dtable")) {
    input = direction(k,h->left->right,&m);
    if (h->right->kind != TERM_NAT || h->right->nat > D_MAX ||
        s[0] != 'v' || strlen(s+1) != (size_t)1 << m)
      refuse(k,"DIM_MAP","bad vertex table size");
    f->src = m;
    f->dst = (int)h->right->nat;
    for (int x = 0; x < (1 << m); x++) {
      const char *alphabet = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_'";
      const char *v = strchr(alphabet,s[1+x]);
      if (!v) refuse(k,"DIM_MAP","invalid vertex");
      f->v[x] = (unsigned char)(v-alphabet);
    }
    if (!dir_valid(f)) refuse(k,"DIM_MAP","table violates the oriented dimension condition");
  } else {
    if (h->kind == TERM_APP && is(h->left,"dmap")) input = direction(k,h->right,&m);
    else if (!is(h,"vertex")) refuse(k,"DIM_SORT","expected dmap, dtable or vertex");
    if (s[0] != 'm' || strlen(s+1) > D_MAX) refuse(k,"DIM_MAP","bad face word");
    char w[D_MAX+1];
    strcpy(w,s+1);
    for (int i = 0; w[i]; i++) if (w[i] == 'x') w[i] = '?';
    if (!dir_word(f,m,w)) refuse(k,"DIM_MAP","face needs a valid graph map");
  }
  *n = f->dst;
  N *r = input ? node(k,GRAPH,1,input) : node(k,GRAPH,0);
  r->map = f;
  leave_kernel(k);
  return conclude(e,r,literal(k,SHAPE,*n));
}

static N *argument(Kernel *k, T *t, N *dom) {
  if (dom->tag == INTERVAL) return interval(k,t);
  if (dom->tag == SHAPE) {
    int n;
    N *v = direction(k,t,&n);
    if (dom->val != (uint64_t)n) refuse(k,"DIM_MAP","wrong target shape");
    return v;
  }
  return check(k,t,dom);
}

static Judgement lambda(Kernel *k, T *t, N *want) {
  Context save = k->ctx;
  int lev = 0;
  fresh_name(k,t->name);
  N *dom = t->left ? domain(k,t->left,&lev) : NULL;
  if (want && want->tag == PATH) {
    if (dom && dom->tag != INTERVAL) refuse(k,"DIM_SORT","a path abstracts I");
    dom = node(k,INTERVAL,0);
    N *v = push(k,t->name,dom);
    N *body = check(k,t->right,app_typed(k,want->a[0],v,dom));
    N *abs = bind(k,ABS,dom,v,body);
    k->ctx = save;
    for (int end = 0; end < 2; end++) {
      N *r = literal(k,END,end);
      demand(k,app_typed(k,want->a[0],r,dom),open_body(k,abs,r),want->a[end+1],"PATH_BOUNDARY");
    }
    return (Judgement){abs,want};
  }
  if (want) {
    need(k,want->tag == PI,"lambda needs a function or path type");
    if (dom) demand(k,NULL,dom,want->a[0],"TYPE_MISMATCH");
    dom = want->a[0];
  }
  if (!dom) refuse(k,"TYPE_INFER","give a domain to this lambda");
  if (dom->tag == SHAPE) independent_block(k,want,NULL,NULL);
  N *v = push(k,t->name,dom);
  Judgement body = typed(k,t->right,want ? opened(k,want,v) : NULL);
  k->ctx = save;
  N *pi = want ? want : bind(k,PI,dom,v,body.ty);
  return (Judgement){bind(k,LAM,dom,v,body.x),pi};
}

static Judgement product_type(Kernel *k, T *t) {
  int p,q;
  fresh_name(k,t->name);
  Context saved = k->ctx;
  N *dom = domain(k,t->left,&p);
  N *x = push(k,t->name,dom);
  N *cod = type_term(k,t->right,&q);
  k->ctx = saved;
  int tag = t->kind == TERM_PI ? PI : SIG;
  if (tag == SIG) fibrant(k,higher(p,q));
  return (Judgement){bind(k,tag,dom,x,cod),universe(k,higher(p,q))};
}

static N *line_type(Kernel *k, T *t, int *level) {
  if (t->kind != TERM_LAM) {
    Judgement j = infer(k,t);
    N *pi = whnf(k,j.ty);
    need(k,pi->tag == PI && pi->a[0]->tag == INTERVAL,"expected a type line over I");
    Context saved = k->ctx;
    N *i = push(k,NULL,pi->a[0]);
    N *u = whnf(k,opened(k,pi,i));
    if (u->tag != UNIV) refuse(k,"UNIVERSE","line must land in a universe");
    *level = (int)u->val;
    fibrant(k,*level);
    k->ctx = saved;
    return j.x;
  }
  if (t->left && !is(t->left,"I")) refuse(k,"DIM_SORT","expected a line over I");
  Event *e=annotation(k,t,NULL);
  fresh_name(k,t->name);
  Context saved = k->ctx;
  N *dom = node(k,INTERVAL,0);
  N *v = push(k,t->name,dom);
  N *a = type_term(k,t->right,level);
  fibrant(k,*level);
  k->ctx = saved;
  return conclude(e,bind(k,LAM,dom,v,a),bind(k,PI,dom,v,universe(k,*level)));
}

static N *family_type(Kernel *k, T *t, N *dom, int *level) {
  Context saved = k->ctx;
  if (t->kind == TERM_LAM && !t->left) {
    Event *e=annotation(k,t,NULL);
    fresh_name(k,t->name);
    N *v = push(k,t->name,dom);
    N *body = type_term(k,t->right,level);
    fibrant(k,*level);
    k->ctx = saved;
    return conclude(e,bind(k,LAM,dom,v,body),bind(k,PI,dom,v,universe(k,*level)));
  }
  Judgement j = infer(k,t);
  N *pi = whnf(k,j.ty);
  need(k,pi->tag == PI,"expected a motive");
  demand(k,NULL,pi->a[0],dom,"TYPE_MISMATCH");
  N *v = push(k,NULL,dom);
  N *u = whnf(k,open_body(k,pi,v));
  if (u->tag != UNIV || u->val >= EXTERNAL)
    refuse(k,"UNIVERSE","the motive must return a fibrant type");
  *level = (int)u->val;
  k->ctx = saved;
  return j.x;
}

N *motive(Kernel *k, T *t, N *dom) {
  int level;
  return family_type(k,t,dom,&level);
}

static Judgement path_op(Kernel *k, int op, T **a, N *want) {
  N *iv = node(k,INTERVAL,0);
  if (op == REFL) {
    if (!want) refuse(k,"TYPE_INFER","refl needs a path type");
    need(k,want->tag == PATH,"refl expects a path");
    N *line = want->a[0], *x = want->a[1];
    N *base = app_typed(k,line,literal(k,END,0),iv);
    Context save = k->ctx;
    N *i = push(k,NULL,iv);
    demand(k,NULL,app_typed(k,line,i,iv),base,"TYPE_REFL");
    k->ctx = save;
    demand(k,whnf(k,base),x,want->a[2],"TYPE_REFL");
    return (Judgement){bind(k,ABS,iv,node(k,PVAR,0),x),want};
  }
  if (op == AT) {
    Judgement j = infer(k,a[0]);
    N *t = whnf(k,j.ty);
    need(k,t->tag == PATH,"@ requires a path");
    N *i = interval(k,a[1]);
    return (Judgement){at_path(k,j.x,i,t),app_typed(k,t->a[0],i,iv)};
  }
  int level;
  N *line = op == PATH ? constant_line(k,type_term(k,a[0],&level)) : line_type(k,a[0],&level);
  fibrant(k,level);
  N *x = check(k,a[1],app_typed(k,line,literal(k,END,0),iv));
  N *y = check(k,a[2],app_typed(k,line,literal(k,END,1),iv));
  return (Judgement){node(k,PATH,3,line,x,y),universe(k,level)};
}

/* Only a missing inference input is recoverable. A budget failure,
   ill-typed term or broken obligation is never a reason to try again. */
static int attempt(Kernel *k, T *t, Judgement *out) {
  jmp_buf retry;
  jmp_buf *outer = k->abort;
  Context saved = k->ctx;
  const Term *site = k->site;
  unsigned depth = k->depth;
  Event *saved_trace = k->trace;
  k->abort = &retry;
  if (!setjmp(retry)) {
    *out = infer(k,t);
    k->abort = outer;
    return 1;
  }
  k->abort = outer;
  if (strcmp(k->diag.code,"TYPE_INFER")) longjmp(*outer,1);
  diag_init(&k->diag);
  k->site = site;
  k->ctx = saved;
  k->depth = depth;
  for (Event *e = k->trace; e != saved_trace; e = e->prev) e->speculative = 1;
  record(k,EV_FALLBACK,NULL,NULL,NULL,0)->site = t;
  return 0;
}

/* notary 68a7ae7 check_pair_part and errand eeb80ab rule_projection.
   Infer the unused field too. Both branches must have the same product. */
static Judgement projected(Kernel *k, T *t, int side, N *hint) {
  enter_kernel(k);
  Judgement p;
  Event *e=NULL;
  if (t->kind == TERM_APP && t->left->kind == TERM_APP && is(t->left->left,"pair")) {
    e=annotation(k,t,NULL);
    Judgement a = typed(k,t->left->right,side == FST ? hint : NULL);
    Judgement b = typed(k,t->right,side == SND ? hint : NULL);
    p = inferred_pair(k,a,b);
  } else if (t->kind == TERM_APP && t->left->kind == TERM_APP &&
             t->left->left->kind == TERM_APP && is(t->left->left->left,"flagIf")) {
    e=annotation(k,t,NULL);
    N *c = check(k,t->left->left->right,node(k,FLAG,0));
    Judgement a = projected(k,t->left->right,side,hint);
    N *b = check(k,t->right,a.ty);
    p = (Judgement){node(k,IF,4,c,a.x,b,a.ty),a.ty};
  } else p = infer(k,t);
  if (e) conclude(e,p.x,p.ty);
  leave_kernel(k);
  return p;
}

static N *branch_dom(Kernel *k, T *t, N *id) {
  if (t->kind == TERM_LAM) {
    if (t->left) {
      int level;
      N *a = type_term(k,t->left,&level);
      fibrant(k,level);
      return a;
    }
    if (id && is(t->right,t->name)) return field_type(k,id);
  }
  N *pi = whnf(k,infer(k,t).ty);
  need(k,pi->tag == PI,"expected a function branch");
  need(k,pi->a[0]->tag != INTERVAL && pi->a[0]->tag != SHAPE,"expected a value domain");
  return field_type(k,pi->a[0]);
}

/* Recover the scrutinee from the branch domains only if needed.
   The result is homogeneous, so a dependent result needs a motive. */
static Judgement split(Kernel *k, int op, T **a, N *want) {
  Judgement s;
  if (!attempt(k,a[2],&s)) {
    N *b = branch_dom(k,a[1],op == OPT ? want : NULL);
    N *ty = op == OPT ? node(k,OPTION,1,b) : node(k,SUM,2,branch_dom(k,a[0],NULL),b);
    s = (Judgement){check(k,a[2],ty),ty};
  }
  N *st = whnf(k,s.ty);
  need(k,st->tag == (op == OPT ? OPTION : SUM),"wrong scrutinee type");
  N *u, *r = want;
  if (op == OPT) {
    Judgement z = typed(k,a[0],want);
    r = z.ty;
    u = z.x;
  } else if (want) {
    u = check(k,a[0],arrow(k,st->a[0],r));
  } else {
    Judgement f = infer(k,a[0]);
    N *ft = whnf(k,f.ty);
    need(k,ft->tag == PI,"either needs a function branch");
    demand(k,NULL,ft->a[0],st->a[0],"TYPE_MISMATCH");
    r = ft->a[2];
    /* No locally bound value may escape into the result. */
    if (mentions(k,r,ft->a[1])) refuse(k,"TYPE_INFER","give a constant result type");
    u = f.x;
  }
  N *v = check(k,a[1],arrow(k,st->a[op == EITHER],r));
  return (Judgement){node(k,op,5,u,v,s.x,st,r),r};
}

static Judgement word(Kernel *k, int op, T **a, N *want) {
  N *nat = node(k,NAT,0);
  if (op == FIT) {
    if (!want) refuse(k,"TYPE_INFER","fits needs an arithmetic obligation");
    need(k,want->tag == FIT_ADD || want->tag == FIT_MUL,"fits needs AddFits or MulFits");
    N *x = whnf(k,want->a[0]);
    N *y = whnf(k,want->a[1]);
    if (x->tag != NUM || y->tag != NUM ||
        (want->tag == FIT_ADD ? x->val > UINT64_MAX - y->val :
         y->val && x->val > UINT64_MAX / y->val))
      refuse(k,"REFUSE_TRAP","cannot establish word bound");
    record(k,EV_FIT,want,want->a[0],want->a[1],(unsigned)want->tag);
    return (Judgement){node(k,FIT,0),want};
  }
  if (op == FIN_VAL) {
    Judgement j = infer(k,a[0]);
    need(k,whnf(k,j.ty)->tag == FIN,"finValue requires a bounded index");
    return (Judgement){node(k,FIN_VAL,1,j.x),nat};
  }
  if (op == UNSAFE_DIV) refuse(k,"REFUSE_PARTIAL","use checkedDiv or checkedMod");
  N *x = check(k,a[0],nat);
  if (op == FIN || op == NONZERO)
    return (Judgement){node(k,op,1,x),universe(k,0)};
  N *y = check(k,a[1],nat);
  if (op == FIT_ADD || op == FIT_MUL)
    return (Judgement){node(k,op,2,x,y),universe(k,0)};
  if (op == ADD || op == MUL) {
    N *claim = node(k,op == ADD ? FIT_ADD : FIT_MUL,2,x,y);
    N *p = check(k,a[2],claim);
    N *r = node(k,op,3,x,y,p);
    record(k,EV_ERASE,claim,p,r,(unsigned)op);
    return (Judgement){r,nat};
  }
  N *ty = nat;
  if (op == EQ || op == LE) ty = node(k,FLAG,0);
  if (op >= TRY_ADD && op <= TRY_MOD) ty = node(k,OPTION,1,nat);
  return (Judgement){node(k,op,2,x,y),ty};
}

static N *face_term(Kernel *k, T *t) {
  enter_kernel(k);
  N *r = NULL;
  if (is(t,"bot") || is(t,"top")) r = node(k,is(t,"top") ? TOP : BOTTOM,0);
  else if (t->kind == TERM_APP) {
    T *h = t->left;
    if (is(h,"at0") || is(h,"at1"))
      r = node(k,is(h,"at1") ? P1 : P0,1,interval(k,t->right));
    else if (h->kind == TERM_APP) {
      T *f = h->left;
      if (is(f,"d0") || is(f,"d1")) {
        int n;
        N *d = direction(k,h->right,&n);
        if (t->right->kind != TERM_NAT || t->right->nat >= (uint64_t)n)
          refuse(k,"DIM_MAP","endpoint coordinate outside this shape");
        r = node(k,is(f,"d1") ? D1 : D0,1,d);
        r->val = t->right->nat;
      } else if (is(f,"union") || is(f,"both")) {
        N *a = face_term(k,h->right);
        N *b = face_term(k,t->right);
        r = node(k,is(f,"union") ? OR : AND,2,a,b);
      }
    }
  }
  if (!r) refuse(k,"DIM_SORT","expected an endpoint face, both, union, top or bot");
  leave_kernel(k);
  return r;
}

typedef struct {
  int mode, start;
  N *type, *base;
} Boundary;

static N *check_arm(Kernel *k, T *t, Boundary rule, N **ty) {
  if (rule.mode == GLUE) {
    if (t->kind != TERM_APP || t->left->kind != TERM_APP || !is(t->left->left,"via"))
      refuse(k,"GLUE_TYPE","each arm needs via TYPE EQUIVALENCE");
    int level;
    N *a = type_term(k,t->left->right,&level);
    if (level != rule.start) refuse(k,"UNIVERSE","Glue must stay in one universe");
    *ty = equiv_type(k,a,rule.type);
    N *e = check(k,t->right,*ty);
    return node(k,VIA,2,a,e);
  }
  if (rule.mode == INTRO) {
    N *via = forced_arm(k,rule.type->a[1]);
    if (!via) refuse(k,"GLUE_COVER","value clause lies outside the type system");
    *ty = via->a[0];
    N *x = check(k,t,*ty);
    N *out = app_typed(k,node(k,WIT,2,via->a[1],equiv_type(k,*ty,rule.type->a[0])),x,*ty);
    demand(k,rule.type->a[0],out,rule.base,"GLUE_BOUNDARY");
    return x;
  }
  N *iv = node(k,INTERVAL,0);
  *ty = arrow(k,iv,rule.type);
  N *tube = check(k,t,*ty);
  N *at_cap = app_typed(k,tube,literal(k,END,rule.start),iv);
  demand(k,rule.type,at_cap,rule.base,"HCOMP_CAP");
  return tube;
}

static N *system_term(Kernel *k, T *t, Boundary rule) {
  N *sys = node(k,NO_ARMS,0);
  int count = 0;
  Cell saved = k->ctx.face;
  while (!is(t,"emptySys")) {
    if (t->kind != TERM_APP || t->left->kind != TERM_APP ||
        t->left->left->kind != TERM_APP || !is(t->left->left->left,"on"))
      refuse(k,"TYPE_SYSTEM","use on FACE VALUE REST or emptySys");
    N *guard = face_term(k,t->left->left->right);
    Cover *f = face_nf(k,guard);
    int live = 0;
    for (int i = 0; i < f->n; i++) {
      Cell c;
      if (!cell_meet(&c,saved,f->a[i])) continue;
      live++;
      if (++count > COVER_MAX) refuse(k,"FACE_LIMIT","too many partial elements");
      k->ctx.face = c;
      N *ty;
      N *x = check_arm(k,t->left->right,rule,&ty);
      record(k,EV_FACE,ty,guard,x,(unsigned)i)->site = t;
      k->ctx.face = saved;
      N *arm = node(k,ARM,4,f->n == 1 ? guard : cell_guard(k,f->a[i]),x,node(k,NO_ARMS,0),ty);
      record(k,EV_OVERLAP,NULL,arm,sys,0)->site=t;
      if (!compatible(k,arm,sys)) refuse(k,"FACE_OVERLAP","branches disagree on a common face");
      sys = node(k,ARM,4,arm->a[0],x,sys,ty);
    }
    if (!live) refuse(k,"EMPTY_FACE","omit an impossible clause");
    t = t->right;
  }
  return sys;
}

static Judgement kan(Kernel *k, int op, T **a) {
  int level, start = op == HBACK || op == TBACK;
  if (op == HCOMP || op == HBACK) {
    N *type = type_term(k,a[0],&level);
    fibrant(k,level);
    N *cap = check(k,a[2],type);
    Boundary rule = {HCOMP,start,type,cap};
    N *r = node(k,HCOMP,3,type,system_term(k,a[1],rule),cap);
    r->val = (uint64_t)start;
    return (Judgement){r,type};
  }
  N *iv = node(k,INTERVAL,0);
  N *line = line_type(k,a[0],&level);
  N *guard = face_term(k,a[1]);
  Cover *f = face_nf(k,guard);
  N *from = app_typed(k,line,literal(k,END,start),iv);
  N *base = check(k,a[2],from);
  Context saved = k->ctx;
  for (int i = 0; i < f->n; ++i) {
    Cell c;
    if (!cell_meet(&c,saved.face,f->a[i])) continue;
    k->ctx.face = c;
    N *j = push(k,NULL,iv);
    demand(k,universe(k,level),app_typed(k,line,j,iv),from,"TRANSP_CONST");
    k->ctx = saved;
  }
  N *r = node(k,TRANSP,3,line,guard,base);
  r->val = (uint64_t)start;
  return (Judgement){r,app_typed(k,line,literal(k,END,1-start),iv)};
}

/* Use the same constructor fibers for checking and typed congruence.
   The first branch handles yes, none or inl respectively. */
N *case_branch(Kernel *k, N *type, N *family, int right) {
  N *t = whnf(k,type);
  if (t->tag == FLAG)
    return app_typed(k,family,literal(k,BIT,!right),type);
  if (t->tag == OPTION && !right)
    return app_typed(k,family,node(k,NONE,0),type);
  need(k,t->tag == OPTION || t->tag == SUM,"caseInd requires Flag, Option or Sum");
  N *dom = t->a[t->tag == SUM && right];
  int tag = t->tag == OPTION ? SOME : right ? INR : INL;
  N *v = node(k,VAR,0);
  return bind(k,PI,dom,v,app_typed(k,family,node(k,tag,1,v),type));
}

static Judgement case_ind(Kernel *k, T **a) {
  int level;
  N *t = type_term(k,a[0],&level);
  fibrant(k,level);
  N *p = motive(k,a[1],t);
  N *l = check(k,a[2],case_branch(k,t,p,0));
  N *r = check(k,a[3],case_branch(k,t,p,1));
  N *s = check(k,a[4],t);
  return (Judgement){node(k,CASE_IND,5,t,p,l,r,s),app_typed(k,p,s,t)};
}

/* Checked containers have exactly one recursive field, B c -> T.
   C, B and X are already formed when T becomes available. */
N *free_branch(Kernel *k, N *tree, N *family, int fork) {
  N *v = node(k,VAR,0);
  if (!fork)
    return bind(k,PI,tree->a[2],v,app_typed(k,family,node(k,LEAF,2,tree,v),tree));
  N *pos = app_typed(k,tree->a[1],v,tree->a[0]);
  N *f = node(k,VAR,0), *b = node(k,VAR,0);
  N *ih = bind(k,PI,pos,b,app_typed(k,family,app_typed(k,f,b,pos),tree));
  N *goal = app_typed(k,family,node(k,FORK,3,tree,v,f),tree);
  return bind(k,PI,tree->a[0],v,bind(k,PI,arrow(k,pos,tree),f,arrow(k,ih,goal)));
}

static Judgement free_op(Kernel *k, int op, T **a) {
  int level;
  if (op == FREE_TREE) {
    int arity, result;
    N *c = type_term(k,a[0],&level);
    fibrant(k,level);
    N *b = family_type(k,a[1],c,&arity);
    N *x = type_term(k,a[2],&result);
    fibrant(k,result);
    level = higher(level,higher(arity,result));
    if (level > 1) refuse(k,"UNIVERSE","Free requires fields in Type 0 or Type 1");
    return (Judgement){node(k,FREE_TREE,3,c,b,x),universe(k,level)};
  }
  N *t = whnf(k,type_term(k,a[0],&level));
  need(k,t->tag == FREE_TREE,"expected a Free type");
  if (op == LEAF) {
    N *x = check(k,a[1],t->a[2]);
    return (Judgement){node(k,LEAF,2,t,x),t};
  }
  if (op == FORK) {
    N *c = check(k,a[1],t->a[0]);
    N *pos = app_typed(k,t->a[1],c,t->a[0]);
    N *f = check(k,a[2],arrow(k,pos,t));
    return (Judgement){node(k,FORK,3,t,c,f),t};
  }
  N *p = motive(k,a[1],t);
  N *l = check(k,a[2],free_branch(k,t,p,0));
  N *n = check(k,a[3],free_branch(k,t,p,1));
  N *s = check(k,a[4],t);
  return (Judgement){node(k,FREE_IND,5,t,p,l,n,s),app_typed(k,p,s,t)};
}

static Judgement list_ind(Kernel *k, T **a) {
  int level;
  N *elem = type_term(k,a[0],&level);
  fibrant(k,level);
  N *list = node(k,LIST,1,elem);
  N *p = motive(k,a[1],list);
  N *z = check(k,a[2],app_typed(k,p,node(k,NIL,0),list));
  N *x = node(k,VAR,0), *xs = node(k,VAR,0);
  N *next = app_typed(k,p,node(k,CONS,2,x,xs),list);
  N *step = bind(k,PI,elem,x,bind(k,PI,list,xs,arrow(k,app_typed(k,p,xs,list),next)));
  N *f = check(k,a[3],step);
  N *arg = check(k,a[4],list);
  return (Judgement){node(k,LIST_IND,5,elem,p,z,f,arg),app_typed(k,p,arg,list)};
}

static Judgement operation(Kernel *k, const Builtin *b, T **a, N *want) {
  int op = b->tag;
  switch (op) {
  case COEQ: case CLASS_OF: case LINK: case COEQ_IND:
  case TRUNC: case INC: case SQUASH: case TRUNC_IND:
  case SET_TRUNC: case SET_INC: case SQUASH2: case SET_IND: return hit(k,op,a);
  case EQUIV: case GLUE: case INTRO: case UNGLUE: {
    int level;
    N *type = type_term(k,a[0],&level);
    fibrant(k,level);
    if (op == EQUIV) {
      int other;
      N *r = type_term(k,a[1],&other);
      if (level != other) refuse(k,"UNIVERSE","equivalence endpoints need the same level");
      return (Judgement){equiv_type(k,type,r),universe(k,level)};
    }
    if (op == GLUE) {
      Boundary rule = {GLUE,level,type,NULL};
      N *s = system_term(k,a[1],rule);
      return (Judgement){node(k,GLUE,2,type,s),universe(k,level)};
    }
    N *g = presentation(k,type);
    if (g->tag != GLUE) refuse(k,"GLUE_TYPE","give the Glue presentation");
    if (op == UNGLUE) {
      N *x = check(k,a[1],type);
      return (Judgement){node(k,UNGLUE,2,g,x),g->a[0]};
    }
    N *base = check(k,a[2],g->a[0]);
    Boundary rule = {INTRO,0,g,base};
    N *s = system_term(k,a[1],rule);
    record(k,EV_COVER,NULL,g->a[1],s,0);
    if (!cover_equal(extent(k,g->a[1]),extent(k,s),k->ctx.face))
      refuse(k,"GLUE_COVER","value clauses must cover exactly the type face");
    return (Judgement){node(k,INTRO,3,g,s,base),type};
  }
  case HCOMP: case HBACK: case TRANSP: case TBACK: return kan(k,op,a);
  case VIA: case TOP: case BOTTOM: case P0: case P1: case D0: case D1:
  case AND: case OR: case NO_ARMS: case ARM:
    refuse(k,"DIM_SORT","a face or system cannot be used as a value");
    break;
  case END: case INTERVAL: case SHAPE: case DMAP: case VERTEX:
  case TABLE: case MEET: case JOIN:
    refuse(k,"DIM_SORT","dimensions are not values");
    break;
  case PATH: case PATHP: case REFL: case AT: return path_op(k,op,a,want);
  case NAT: case UNIT: case FLAG: return (Judgement){node(k,op,0),universe(k,0)};
  case STAR: return (Judgement){node(k,STAR,0),node(k,UNIT,0)};
  case BIT: return (Judgement){literal(k,BIT,!strcmp(b->name,"flagYes")),node(k,FLAG,0)};
  case LIST_IND: return list_ind(k,a);
  case CASE_IND: return case_ind(k,a);
  case FREE_TREE: case LEAF: case FORK: case FREE_IND: return free_op(k,op,a);
  case BYTE_RUN: case PAGE_RUN: {
    N *idx = node(k,FIN,1,literal(k,NUM,op==PAGE_RUN?PV_PAGE_OPS:PV_OPERATIONS));
    N *bytes = node(k,LIST,1,node(k,FIN,1,literal(k,NUM,256)));
    N *op_index = check(k,a[0],idx);
    N *input = check(k,a[1],bytes);
    return (Judgement){node(k,op,2,op_index,input),node(k,OPTION,1,bytes)};
  }
  case NIL: case CONS: {
    if (!want) refuse(k,"TYPE_INFER","give the list element type");
    need(k,want->tag == LIST,"expected a list");
    if (op == NIL) return (Judgement){node(k,NIL,0),want};
    N *head = check(k,a[0],want->a[0]);
    N *tail = check(k,a[1],want);
    return (Judgement){node(k,CONS,2,head,tail),want};
  }
  case SUM: case PROD: case MAP: case OPTION: case LIST: {
    int p,q;
    N *x = type_term(k,a[0],&p);
    fibrant(k,p);
    if (op == OPTION || op == LIST) return (Judgement){node(k,op,1,x),universe(k,p)};
    N *y = type_term(k,a[1],&q);
    fibrant(k,q);
    return (Judgement){node(k,op,2,x,y),universe(k,higher(p,q))};
  }
  case PACK: case PAIR: {
    if (!want) {
      if (op == PACK) refuse(k,"TYPE_INFER","pack needs a Sigma type");
      Judgement x = infer(k,a[0]);
      Judgement y = infer(k,a[1]);
      return inferred_pair(k,x,y);
    }
    need(k,want->tag == (op == PACK ? SIG : PROD),"wrong pair type");
    N *x = check(k,a[0],want->a[0]);
    N *y = check(k,a[1],op == PACK ? opened(k,want,x) : want->a[1]);
    return (Judgement){node(k,op,2,x,y),want};
  }
  case FST: case SND: case WIT: case PAY: {
    int dep = op == WIT || op == PAY;
    Judgement p;
    if (dep || !want || attempt(k,a[0],&p)) {
      if (dep || !want) p = infer(k,a[0]);
    } else p = projected(k,a[0],op,want);
    N *ty = whnf(k,p.ty);
    need(k,ty->tag == (dep ? SIG : PROD),"projection expects a pair");
    N *r = op == PAY ? opened(k,ty,node(k,WIT,2,p.x,ty)) : ty->a[op == SND];
    return (Judgement){node(k,op,2,p.x,ty),r};
  }
  case NONE: case SOME: case INL: case INR: {
    if (!want && op == SOME) {
      Judgement j = infer(k,a[0]);
      return (Judgement){node(k,SOME,1,j.x),node(k,OPTION,1,field_type(k,j.ty))};
    }
    if (!want) refuse(k,"TYPE_INFER","constructor needs a sum or option type");
    need(k,want->tag == (op == INL || op == INR ? SUM : OPTION),"wrong constructor type");
    if (op == NONE) return (Judgement){node(k,NONE,0),want};
    return (Judgement){node(k,op,1,check(k,a[0],want->a[op == INR])),want};
  }
  case IF: {
    N *c = check(k,a[0],node(k,FLAG,0));
    Judgement j = typed(k,a[1],want);
    N *v = check(k,a[2],j.ty);
    return (Judgement){node(k,IF,4,c,j.x,v,j.ty),j.ty};
  }
  case EITHER: case OPT: return split(k,op,a,want);
  default: return word(k,op,a,want);
  }
  return (Judgement){NULL,NULL};
}

static Judgement apply_term(Kernel *k, Judgement f, T *t) {
  N *pi = whnf(k,f.ty);
  if (pi->tag != PI) refuse(k,"TYPE_NOT_FUNCTION","application needs a function");
  N *x = argument(k,t,pi->a[0]);
  return (Judgement){node(k,APP,3,f.x,x,pi->a[0]),opened(k,pi,x)};
}

static Judgement spine(Kernel *k, T *t, N *want) {
  int n = 0;
  T *args[MAX_ARGS];
  T *h = t;
  while (h->kind == TERM_APP) {
    if (n == MAX_ARGS) refuse(k,"CHECK_ARITY","application spine exceeds limit");
    args[MAX_ARGS-1-n++] = h->right;
    h = h->left;
  }
  T **a = args + MAX_ARGS-n;
  Judgement j = {NULL,NULL};
  int used = 0;
  Event *prefix[MAX_ARGS]={0};
  const Builtin *b = h->kind==TERM_VAR ? builtin(h->name) : NULL;
  int first=b ? b->arity : h->kind==TERM_VAR ? 0 : 1;
  T *part=t;
  for (int i=n-1; i>=first; --i) {
    part=part->left;
    prefix[i]=annotation(k,part,NULL);
  }
  if (h->kind == TERM_VAR) {
    Local *l = lookup(k,h->name);
    if (b) {
      if (n < b->arity) {
        if (b->tag == ADD || b->tag == MUL)
          refuse(k,"REFUSE_TRAP","supply fit evidence or use checked arithmetic");
        refuse(k,"TYPE_ARITY","kernel operation is missing an argument");
      }
      used = b->arity;
      j = operation(k,b,a,n == used ? want : NULL);
    } else if (l) {
      if (l->var->tag != VAR) refuse(k,"DIM_SORT","dimension used as an ordinary value");
      j = (Judgement){l->var,l->dom};
      record(k,EV_LOCAL,j.ty,j.x,NULL,0)->site = h;
    } else {
      size_t i = 0;
      while (i < k->decls.count && strcmp(h->name,k->decls.items[i].name)) i++;
      if (i == k->decls.count) refuse(k,"NAME_UNKNOWN",h->name);
      if (i >= k->done || !k->defs[i].value.x || i==k->owner)
        refuse(k,"REFUSE_REC","only earlier definitions are in scope");
      j = (Judgement){literal(k,REF,i),k->defs[i].value.ty};
      record(k,EV_REF,j.ty,j.x,k->defs[i].value.x,0)->site = h;
    }
  } else j = infer(k,h);
  for (; used < n; used++) {
    if (prefix[used]) conclude(prefix[used],j.x,j.ty);
    j=apply_term(k,j,a[used]);
  }
  return j;
}

static Judgement elaborate(Kernel *k, T *t, N *want) {
  switch (t->kind) {
  case TERM_UNIV:
    if (t->nat > 1) refuse(k,"UNIVERSE","the supported levels are Type 0 and Type 1");
    return (Judgement){universe(k,(int)t->nat),universe(k,(int)t->nat+1)};
  case TERM_NAT:
    if (want && want->tag == FIN) {
      N *bound = whnf(k,want->a[0]);
      if (bound->tag != NUM || t->nat >= bound->val)
        refuse(k,"REFUSE_INDEX","index is not below a known bound");
      N *literal_index = literal(k,FIN_LIT,t->nat);
      record(k,EV_INDEX,want,literal_index,bound,0);
      return (Judgement){literal_index,want};
    }
    return (Judgement){literal(k,NUM,t->nat),node(k,NAT,0)};
  case TERM_PI: case TERM_SIGMA: return product_type(k,t);
  case TERM_LAM: return lambda(k,t,want);
  case TERM_VAR: case TERM_APP: return spine(k,t,want);
  }
  refuse(k,"CHECK_INTERNAL","unknown syntax node");
  return (Judgement){NULL,NULL};
}

static Judgement typed_mode(Kernel *k, T *t, N *hint, unsigned mode) {
  T *site = k->site;
  k->site = t;
  enter_kernel(k);
  Event *e=annotation(k,t,hint);
  e->mode |= mode;
  Judgement j = elaborate(k,t,hint ? whnf(k,hint) : NULL);
  /* A type-valued expression may still be neutral (for example a
     flagIf between two schemas). Retain its classifier through opening. */
  if (j.ty->tag == UNIV && j.ty->val == EXTERNAL) { j.x->external = 1; j.x->fp = 0; }
  conclude(e,j.x,j.ty);
  if (hint) {
    demand(k,NULL,j.ty,hint,"TYPE_MISMATCH");
    j.ty = hint;
  }
  leave_kernel(k);
  k->site = site;
  return j;
}

void check_declaration(Kernel *k, size_t index) {
  Decl *d=&k->decls.items[index];
  k->ordinary++;
  k->owner=index;
  k->name=d->name;
  k->site=d->body ? d->body : d->type;
  if (d->kind==DECL_AXIOM) refuse(k,"REFUSE_AXIOM","a declaration needs a proof");
  if (d->kind==DECL_FAMILY) refuse(k,"REFUSE_DATA","unchecked families are not admitted");
  if (d->is_rec) refuse(k,"REFUSE_REC","use a checked eliminator");
  fresh_name(k,d->name);
  int level;
  N *type=d->type ? type_term(k,d->type,&level) : NULL;
  Judgement j=typed(k,d->body,type);
  k->defs[index]=(Definition){d->name,j};
  record(k,EV_DECLARE,j.ty,j.x,type,d->type!=NULL);
}

void program(Kernel *k) {
  const char *input = k->file;
  k->defs = allocate(k,(1+k->decls.count)*sizeof *k->defs);
  k->ctx.directed = -1;
  for (; k->done < k->decls.count; k->done++) {
    Decl *d = &k->decls.items[k->done];
    k->file = d->origin == ORIGIN_DOMAIN ? "kernel/prelude.lang" : input;
    k->name=d->name;
    k->site=d->body ? d->body : d->type;
    for (size_t i = 0; i < k->done; i++)
      if (!strcmp(k->defs[i].name,d->name)) refuse(k,"REFUSE_NAME","duplicate definition");
    check_declaration(k,k->done);
  }
  k->file = input;
}
