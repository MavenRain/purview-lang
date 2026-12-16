/* Weak-head computation. An irreducible operation stays in the term.
   A tool limit always leaves through refuse, including inside conversion. */
#include <string.h>
#include "kernel/kernel.h"
#include "bytes/bytes.h"

const char *tag_name(int tag) {
  static const char *const names[TAG_COUNT] = {
    "var","path-name","directed-name","ref","Type","Pi","Sigma","fun","app",
    "PathP","path","@","I","D","endpoint","meet","join","graph",
    "Nat","number","Unit","unit","Flag","flag","Prod","Sum","Option","pair",
    "pack","first","second","witness","payload","inl","inr","none","some",
    "flagIf","either","option","Fin","bounded","finValue","Map","NonZero",
    "AddFits","MulFits","fits","natAdd","natMul","natSub","natLe","natEq",
    "checkedAdd","checkedMul","checkedDiv","checkedMod",
    "bot","top","at0","at1","d0","d1","both","union","emptySys","on","hcomp","transp",
    "Glue","via","glue","unglue",
    "Coeq","classOf","link","coeqInd","Trunc","inc","squash","truncInd",
    "SetTrunc","setInc","squash2","setInd","List","nil","cons","listInd","caseInd",
    "Free","leaf","fork","freeInd","byteRun","pageRun"
  };
  return names[tag];
}

static int path_tag(int t) {
  return t == END || t == MEET || t == JOIN || t == PVAR;
}

Cover *path_nf(Kernel *k, N *x) {
  enter_kernel(k);
  Cover *r = allocate(k,sizeof *r);
  if (x->tag == END) {
    r->n = x->val != 0;
  } else if (x->tag == PVAR) {
    int i = k->ctx.paths;
    Local *l = k->ctx.locals;
    for (; l; l = l->prev) if (l->var->tag == PVAR) {
      i--;
      if (l->var == x) break;
    }
    if (!l || i < 0) refuse(k,"DIM_SCOPE","unbound path name");
    r->n = 1;
    r->a[0].one = UINT64_C(1) << i;
  } else if (x->tag == MEET || x->tag == JOIN) {
    Cover *a = path_nf(k,x->a[0]);
    Cover *b = path_nf(k,x->a[1]);
    if (!(x->tag == MEET ? cover_and(r,a,b) : cover_or(r,a,b)))
      refuse(k,"DIM_LIMIT","path antichain exceeds the clause bound");
  } else refuse(k,"DIM_SORT","expected a Dedekind dimension");
  leave_kernel(k);
  return r;
}

int path_end(Kernel *k, N *x) {
  Cover *p = path_nf(k,x);
  if (cover_forced(p,k->ctx.face)) return 1;
  for (int i = 0; i < p->n; i++)
    if (!(p->a[i].one & k->ctx.face.zero)) return -1;
  return 0;
}

static Local *active_dvar(Kernel *k) {
  for (Local *l = k->ctx.locals; l; l = l->prev)
    if (l->var->tag == DVAR && !l->hidden) return l;
  return NULL;
}

Dir *dir_nf_in(Kernel *k, N *x, N **owner, int *shift) {
  enter_kernel(k);
  Dir *f = allocate(k,sizeof *f);
  if (x->tag == DVAR) {
    int found = 0;
    for (int i = 0; i < k->ctx.dir_depth; i++) {
      if (k->ctx.dirs[i].var == x) {
        if (!dir_id(f,k->ctx.dirs[i].dim)) refuse(k,"DIM_SCOPE","unbound directed block");
        if (owner) *owner = x;
        if (shift) *shift = k->ctx.dirs[i].shift;
        found = 1;
        break;
      }
    }
    if (!found) {
      Local *l = k->ctx.directed >= 0 ? active_dvar(k) : NULL;
      if (!l || l->var != x || l->dom->val != (uint64_t)k->ctx.directed ||
          !dir_id(f,k->ctx.directed))
        refuse(k,"DIM_SCOPE","unbound directed block");
      if (owner) *owner = x;
      if (shift) *shift = P_MAX + k->ctx.dir_bits;
    }
  } else if (x->tag == GRAPH) {
    Dir constant = {0,0,{0}};
    if (owner) *owner = NULL;
    if (shift) *shift = P_MAX;
    Dir *input = x->count ? dir_nf_in(k,x->a[0],owner,shift) : &constant;
    if (!dir_after(f,x->map,input)) refuse(k,"DIM_MAP","ill-typed graph substitution");
  } else refuse(k,"DIM_SORT","expected a directed graph map");
  leave_kernel(k);
  return f;
}

static Cell project_dir_cell(Cell face, int shift, int dim) {
  if (!dim) return (Cell){0,0};
  uint64_t mask = (UINT64_C(1) << dim) - 1;
  return (Cell){((face.zero >> shift) & mask) << P_MAX,
                ((face.one  >> shift) & mask) << P_MAX};
}

static int dir_constant(const Dir *f) {
  int size = 1 << f->src;
  for (int i = 1; i < size; i++) if (f->v[i] != f->v[0]) return 0;
  return 1;
}

static int same_map(Kernel *k, N *a, N *b) {
  N *oa = NULL, *ob = NULL;
  int sa = P_MAX, sb = P_MAX;
  Dir *f = dir_nf_in(k,a,&oa,&sa), *g = dir_nf_in(k,b,&ob,&sb);
  Dir *ina = allocate(k,sizeof *ina), *inb = allocate(k,sizeof *inb);
  Cell ca = project_dir_cell(k->ctx.face,sa,f->src);
  Cell cb = project_dir_cell(k->ctx.face,sb,g->src);
  if (!cell_inclusion(ina,f->src,ca) || !dir_after(f,f,ina) ||
      !cell_inclusion(inb,g->src,cb) || !dir_after(g,g,inb))
    refuse(k,"DIM_MAP","invalid directed restriction");
  if (f->dst != g->dst) return 0;
  int fc = dir_constant(f), gc = dir_constant(g);
  if (fc && gc) return f->v[0] == g->v[0];
  if (fc != gc) return 0;
  return oa == ob && dir_equal(f,g);
}

static N *arithmetic(Kernel *k, N *x) {
  N *u = whnf(k,x->a[0]);
  N *v = whnf(k,x->a[1]);
  if (u->tag != NUM || v->tag != NUM) return x;
  uint64_t a = u->val, b = v->val, z = 0;
  int bad = 0;
  switch (x->tag) {
  case LE: return literal(k,BIT,a <= b);
  case EQ: return literal(k,BIT,a == b);
  case SUB: return literal(k,NUM,a < b ? 0 : a-b);
  case ADD: case TRY_ADD:
    bad = a > UINT64_MAX - b;
    if (!bad) z = a + b;
    break;
  case MUL: case TRY_MUL:
    bad = b && a > UINT64_MAX / b;
    if (!bad) z = a * b;
    break;
  case TRY_DIV: case TRY_MOD:
    bad = !b;
    if (!bad) z = x->tag == TRY_DIV ? a/b : a%b;
    break;
  }
  if (x->tag == ADD || x->tag == MUL) {
    if (bad) refuse(k,"REFUSE_TRAP","fit evidence contradicts operands");
    return literal(k,NUM,z);
  }
  return bad ? node(k,NONE,0) : node(k,SOME,1,literal(k,NUM,z));
}

static N *beta(Kernel *k, N *x) {
  N *calls[MAX_ARGS], *args[MAX_ARGS], *h = x;
  int left = 0;
  while (h->tag == APP && left < MAX_ARGS) {
    calls[left++] = h;
    h = h->a[0];
  }
  N *fn = whnf(k,h), *p = fn;
  if (fn->tag != LAM) {
    if (fn == h) return x;
    N *result = fn;
    while (left) {
      N *c = calls[--left];
      result = c->count == 3 ? app_typed(k,result,c->a[1],c->a[2]) : node(k,APP,2,result,c->a[1]);
      result->external = c->external;
    }
    return result;
  }
  int n = 0;
  while (left && p->tag == LAM) {
    args[n++] = calls[--left]->a[1];
    p = p->a[2];
  }
  N *result = n == 1 ? open_body(k,fn,args[0]) : open_many(k,fn,args,n);
  while (left) {
    N *c = calls[--left];
    result = c->count == 3 ? app_typed(k,result,c->a[1],c->a[2]) : node(k,APP,2,result,c->a[1]);
    result->external = c->external;
  }
  return result;
}

/* Force only a concrete selector and list. In particular, failure to
   see a constructor on a neutral argument is never evidence of none. */
static N *byte_run(Kernel *k,N *x) {
  N *idx=whnf(k,x->a[0]);
  if (idx->tag!=FIN_LIT) return x;
  int pages=x->tag==PAGE_RUN;
  if (idx->val>=(pages?PV_PAGE_OPS:PV_OPERATIONS)) refuse(k,"REFUSE_INDEX","invalid byte operation");
  N *tail=whnf(k,x->a[1]);
  if (tail->tag!=CONS && tail->tag!=NIL) return x;
  uint8_t *p=allocate(k,PV_INPUT);
  unsigned n=0;
  while (tail->tag==CONS) {
    if (n==PV_INPUT) return node(k,NONE,0);
    N *b=whnf(k,tail->a[0]);
    if (b->tag!=FIN_LIT) return x;
    if (b->val>255) refuse(k,"REFUSE_INDEX","invalid byte");
    p[n++]=(uint8_t)b->val;
    tail=whnf(k,tail->a[1]);
  }
  if (tail->tag!=NIL) return x;
  unsigned fuel=pages?65536+64*n:4096+16*n;
  if (k->fuel<fuel) refuse(k,"CHECK_BUDGET","byte reduction limit");
  k->fuel-=fuel;
  uint8_t *out=allocate(k,PV_OUTPUT);
  unsigned len=pages?pv_page((unsigned)idx->val,p,n,out):pv_bytes((unsigned)idx->val,p,n,out);
  if (len==PV_NONE) return node(k,NONE,0);
  N *answer=node(k,NIL,0);
  while (len) answer=node(k,CONS,2,literal(k,FIN_LIT,out[--len]),answer);
  return node(k,SOME,1,answer);
}

static N *step(Kernel *k, N *x) {
  N *a;
  switch (x->tag) {
  case GLUE: case INTRO: case UNGLUE:
  case HCOMP: case TRANSP: return kan_step(k,x);
  case COEQ_IND: case TRUNC_IND: case SET_IND: return hit_step(k,x);
  case MAP: return arrow(k,x->a[0],node(k,OPTION,1,x->a[1]));
  case BYTE_RUN: case PAGE_RUN: return byte_run(k,x);
  case CASE_IND: {
    N *t = whnf(k,x->a[0]);
    a = whnf(k,x->a[4]);
    if (t->tag == FLAG && a->tag == BIT) return x->a[a->val ? 2 : 3];
    if (t->tag == OPTION && a->tag == NONE) return x->a[2];
    if ((t->tag == OPTION && a->tag == SOME) ||
        (t->tag == SUM && (a->tag == INL || a->tag == INR)))
      return app_typed(k,x->a[a->tag == INL ? 2 : 3],a->a[0],t->a[a->tag == INR]);
    break;
  }
  case FREE_IND: {
    N *t = x->a[0], *p = x->a[1], *l = x->a[2], *n = x->a[3];
    a = whnf(k,x->a[4]);
    if (a->tag == LEAF) return app_typed(k,l,a->a[1],t->a[2]);
    if (a->tag == FORK) {
      N *c = a->a[1], *f = a->a[2];
      N *pos = app_typed(k,t->a[1],c,t->a[0]);
      N *b = node(k,VAR,0), *child = app_typed(k,f,b,pos);
      N *ih = bind(k,LAM,pos,b,node(k,FREE_IND,5,t,p,l,n,child));
      N *ih_type = bind(k,PI,pos,b,app_typed(k,p,child,t));
      N *step = app_typed(k,app_typed(k,n,c,t->a[0]),f,arrow(k,pos,t));
      return app_typed(k,step,ih,ih_type);
    }
    break;
  }
  case LIST_IND:
    a = whnf(k,x->a[4]);
    if (a->tag == NIL) return x->a[2];
    if (a->tag == CONS) {
      N *list = node(k,LIST,1,x->a[0]);
      N *ih = node(k,LIST_IND,5,x->a[0],x->a[1],x->a[2],x->a[3],a->a[1]);
      return app_typed(k,app_typed(k,app_typed(k,x->a[3],a->a[0],x->a[0]),
                       a->a[1],list),ih,app_typed(k,x->a[1],a->a[1],list));
    }
    break;
  case REF: return k->defs[x->val].value.x;
  case APP: return beta(k,x);
  case AT: {
    int end = path_end(k,x->a[1]);
    if (end >= 0) return x->a[2]->a[1+end];
    a = whnf(k,x->a[0]);
    if (a->tag == ABS) return open_body(k,a,x->a[1]);
    break;
  }
  case FST: case SND: case WIT: case PAY:
    a = whnf(k,x->a[0]);
    if (a->tag == PACK || a->tag == PAIR) return a->a[x->tag == SND || x->tag == PAY];
    break;
  case IF:
    a = whnf(k,x->a[0]);
    if (a->tag == BIT) return x->a[a->val ? 1 : 2];
    break;
  case EITHER: case OPT:
    a = whnf(k,x->a[2]);
    if (a->tag == NONE) return x->a[0];
    if (a->tag == INL || a->tag == INR || a->tag == SOME) {
      N *dom = x->count >= 4 ? x->a[3]->a[a->tag == INR] : NULL;
      N *r = dom ? app_typed(k,x->a[a->tag != INL],a->a[0],dom) :
                   node(k,APP,2,x->a[a->tag != INL],a->a[0]);
      r->external = x->external;
      return r;
    }
    break;
  case FIN_VAL:
    a = whnf(k,x->a[0]);
    if (a->tag == FIN_LIT) return literal(k,NUM,a->val);
    break;
  case ADD: case MUL: case SUB: case LE: case EQ:
  case TRY_ADD: case TRY_MUL: case TRY_DIV: case TRY_MOD:
    return arithmetic(k,x);
  }
  return x;
}

static N *head(Kernel *k, N *x, int stop_at_glue) {
  N *raw = x;
  enter_kernel(k);
  k->computing++;
  for (;;) {
    if (stop_at_glue && x->tag == GLUE) break;
    if (!k->fuel) refuse(k,"CHECK_BUDGET","head reduction limit");
    k->fuel--;
    N *r = step(k,x);
    if (r == x) break;
    N *unfolded = x->tag == REF ? k->defs[x->val].value.ty : NULL;
    record(k,EV_STEP,unfolded,x,r,(unsigned)stop_at_glue);
    x = r;
  }
  k->computing--;
  record(k,EV_HEAD,NULL,raw,x,(unsigned)stop_at_glue);
  leave_kernel(k);
  return x;
}

N *whnf(Kernel *k, N *x) { return head(k,x,0); }
N *presentation(Kernel *k, N *x) { return head(k,x,1); }

static int under(Kernel *k, N *dom, N *a, N *b, int kind, N *ty) {
  Context save = k->ctx;
  if (dom->tag == SHAPE && !enter_independent(k,ty,a,b)) {
    Local *act = active_dvar(k);
    int shift = P_MAX + k->ctx.dir_bits;
    int next_bits = k->ctx.dir_bits + k->ctx.directed;
    if (!act || k->ctx.dir_depth >= DIR_MAX_STACK || P_MAX + next_bits + (int)dom->val > 64) {
      k->ctx = save;
      refuse(k,"DIM_LIMIT","nested directed blocks exceed conversion bound");
    }
    k->ctx.dirs[k->ctx.dir_depth++] = (DirBlock){act->var,k->ctx.directed,shift};
    k->ctx.dir_bits = next_bits;
    k->ctx.directed = -1;
  }
  N *v = push(k,NULL,dom);
  N *left, *right, *body = NULL;
  if (kind == PATH) {
    left = at_path(k,a,v,ty);
    right = at_path(k,b,v,ty);
    body = app_typed(k,ty->a[0],v,node(k,INTERVAL,0));
  } else if (kind == PI) {
    left = app_typed(k,a,v,dom);
    right = app_typed(k,b,v,dom);
    body = open_body(k,ty,v);
  } else {
    left = open_body(k,a,v);
    right = open_body(k,b,v);
  }
  int ok = same(k,body,left,right);
  k->ctx = save;
  return ok;
}

static int same_motive(Kernel *k, N *dom, N *a, N *b) {
  Context saved = k->ctx;
  N *v = push(k,NULL,dom);
  int ok = same(k,NULL,app_typed(k,a,v,dom),app_typed(k,b,v,dom));
  k->ctx = saved;
  return ok;
}

static int same_line(Kernel *k, N *a, N *b) {
  return same_motive(k,node(k,INTERVAL,0),a,b);
}

/* Stay within one beta batch and require every domain annotation. */
static N *named_head(N *x) {
  for (int n = 0; n < MAX_ARGS && x->tag == APP && x->count == 3; n++)
    x = x->a[0];
  return x->tag == REF ? x : NULL;
}

static N *alias_step(Kernel *k, N *x) {
  N *r = beta(k,x);
  record(k,EV_STEP,NULL,x,r,0);
  return r;
}

static int names_term(Kernel *k, N *x, N *term) {
  if (x->tag != REF) return 0;
  Judgement def = k->defs[x->val].value;
  if (!same_structure(k,def.x,term)) return 0;
  record(k,EV_STEP,def.ty,x,def.x,0);
  return 1;
}

static void mark_speculative(Kernel *k, Event *saved) {
  for (Event *e = k->trace; e != saved; e = e->prev) e->speculative = 1;
}

/* A shared family can duplicate an argument at every use. Try typed
   congruence on names, exact definitions and a few named beta steps.
   General reduction here would force even discarded arithmetic. */
static int same_alias(Kernel *k, N *a, N *b, int *left) {
  if (same_structure(k,a,b)) return 1;
  if (!*left || a->external != b->external) return 0;
  --*left;
  if (names_term(k,a,b) || names_term(k,b,a)) return 1;
  N *x = named_head(a), *y = named_head(b);
  if (x && y && x->val == y->val && a->tag == APP && b->tag == APP)
    return same_alias(k,a->a[0],b->a[0],left) &&
           same_alias(k,a->a[2],b->a[2],left) &&
           same_alias(k,a->a[1],b->a[1],left);
  if (x && a->tag == APP && k->defs[x->val].value.x->tag == LAM) {
    Event *saved = k->trace;
    if (same_alias(k,alias_step(k,a),b,left)) return 1;
    mark_speculative(k,saved);
  }
  if (y && b->tag == APP && k->defs[y->val].value.x->tag == LAM) {
    Event *saved = k->trace;
    if (same_alias(k,a,alias_step(k,b),left)) return 1;
    mark_speculative(k,saved);
  }
  return 0;
}

static int compare(Kernel *k, N *ty, N *a, N *b) {
  if (a == b || same_structure(k,a,b)) return 1;
  if (a->tag == APP && b->tag == APP) {
    N *x = named_head(a), *y = named_head(b);
    int left = 2 * MAX_ARGS;
    if (x && y && x->val == y->val) {
      Event *saved = k->trace;
      if (same_alias(k,a,b,&left)) return 1;
      mark_speculative(k,saved);
    }
  }
  N *a0 = a, *b0 = b;
  a = whnf(k,a);
  b = whnf(k,b);
  if (a == b || ((a != a0 || b != b0) && same_structure(k,a,b))) return 1;
  if (path_tag(a->tag) && path_tag(b->tag))
    return cover_equal(path_nf(k,a),path_nf(k,b),k->ctx.face);
  if (a->tag >= BOTTOM && a->tag <= OR && b->tag >= BOTTOM && b->tag <= OR)
    return cover_equal(face_nf(k,a),face_nf(k,b),k->ctx.face);
  if ((a->tag == NO_ARMS || a->tag == ARM) && (b->tag == NO_ARMS || b->tag == ARM))
    return cover_equal(extent(k,a),extent(k,b),k->ctx.face) && compatible(k,a,b);
  if ((a->tag == DVAR || a->tag == GRAPH) && (b->tag == DVAR || b->tag == GRAPH))
    return same_map(k,a,b);
  if (ty) {
    ty = whnf(k,ty);
    if (ty->tag == GLUE && (a->tag == INTRO || b->tag == INTRO))
      return glue_equal(k,ty,a,b);
    if (ty->tag == PI && (a->tag == LAM || b->tag == LAM))
      return under(k,ty->a[0],a,b,PI,ty);
    if (ty->tag == PATH && (a->tag == ABS || b->tag == ABS))
      return under(k,node(k,INTERVAL,0),a,b,PATH,ty);
    if ((ty->tag == SIG || ty->tag == PROD) &&
        (a->tag == PACK || b->tag == PACK || a->tag == PAIR || b->tag == PAIR)) {
      int first = ty->tag == SIG ? WIT : FST;
      int second = ty->tag == SIG ? PAY : SND;
      N *xa = node(k,first,2,a,ty), *xb = node(k,first,2,b,ty);
      if (!same(k,ty->a[0],xa,xb)) return 0;
      N *cod = ty->tag == SIG ? open_body(k,ty,xa) : ty->a[1];
      return same(k,cod,node(k,second,2,a,ty),node(k,second,2,b,ty));
    }
  }
  if (a->tag != b->tag || a->val != b->val) return 0;
  if (a->tag == APP) {
    /* Surface applications retain the checked domain. Generated
       applications may share it after their heads agree. */
    if (!same(k,NULL,a->a[0],b->a[0])) return 0;
    N *x = a->count == 3 ? a->a[2] : NULL;
    N *y = b->count == 3 ? b->a[2] : NULL;
    if (x && y && !same(k,NULL,x,y)) return 0;
    return same(k,x ? x : y,a->a[1],b->a[1]);
  }
  if (a->tag == FST || a->tag == SND || a->tag == WIT || a->tag == PAY) {
    N *x = a->count == 2 ? a->a[1] : NULL;
    N *y = b->count == 2 ? b->a[1] : NULL;
    if (x && y && !same(k,NULL,x,y)) return 0;
    return same(k,x ? x : y,a->a[0],b->a[0]);
  }
  if (a->count != b->count) return 0;
  if (a->tag == VAR) return 0;
  if (a->tag == SOME)
    return same(k,ty && ty->tag == OPTION ? ty->a[0] : NULL,a->a[0],b->a[0]);
  if (a->tag == INL || a->tag == INR)
    return same(k,ty && ty->tag == SUM ? ty->a[a->tag == INR] : NULL,a->a[0],b->a[0]);
  if (a->tag == CONS) {
    N *elem = ty && ty->tag == LIST ? ty->a[0] : NULL;
    for (;;) {
      if (!same(k,elem,a->a[0],b->a[0])) return 0;
      a = a->a[1];
      b = b->a[1];
      if (a == b || same_structure(k,a,b)) return 1;
      if (a->tag == APP && b->tag == APP) {
        N *x = named_head(a), *y = named_head(b);
        int left = 2 * MAX_ARGS;
        if (x && y && x->val == y->val) {
          Event *saved = k->trace;
          if (same_alias(k,a,b,&left)) return 1;
          mark_speculative(k,saved);
        }
      }
      N *a1 = a, *b1 = b;
      a = whnf(k,a);
      b = whnf(k,b);
      if (a == b || ((a != a1 || b != b1) && same_structure(k,a,b))) return 1;
      if (a->tag != CONS || b->tag != CONS || a->count != 2 || b->count != 2 ||
          a->val != b->val)
        return same(k,ty,a,b);
      if (!k->fuel) refuse(k,"CHECK_BUDGET","work limit while checking the term");
      k->fuel--;
    }
  }
  if (a->tag == BYTE_RUN || a->tag == PAGE_RUN)
    return same(k,node(k,FIN,1,literal(k,NUM,a->tag==PAGE_RUN?PV_PAGE_OPS:PV_OPERATIONS)),a->a[0],b->a[0]) &&
           same(k,node(k,LIST,1,node(k,FIN,1,literal(k,NUM,256))),a->a[1],b->a[1]);
  if (a->tag == IF)
    return same(k,NULL,a->a[3],b->a[3]) && same(k,node(k,FLAG,0),a->a[0],b->a[0]) &&
           same(k,a->a[3],a->a[1],b->a[1]) && same(k,a->a[3],a->a[2],b->a[2]);
  if (a->tag == AT)
    return same(k,NULL,a->a[2],b->a[2]) && same(k,NULL,a->a[1],b->a[1]) &&
           same(k,a->a[2],a->a[0],b->a[0]);
  if (a->tag == UNGLUE)
    return same(k,NULL,a->a[0],b->a[0]) && same(k,a->a[0],a->a[1],b->a[1]);
  if (a->tag == INTRO)
    return same(k,NULL,a->a[0],b->a[0]) && same(k,NULL,a->a[1],b->a[1]) &&
           same(k,a->a[0]->a[0],a->a[2],b->a[2]);
  if (a->tag == EITHER || a->tag == OPT) {
    N *st = a->a[3], *r = a->a[4];
    if (!same(k,NULL,st,b->a[3]) || !same(k,NULL,r,b->a[4]) ||
        !same(k,st,a->a[2],b->a[2])) return 0;
    if (a->tag == OPT)
      return same(k,r,a->a[0],b->a[0]) &&
             same(k,arrow(k,st->a[0],r),a->a[1],b->a[1]);
    return same(k,arrow(k,st->a[0],r),a->a[0],b->a[0]) &&
           same(k,arrow(k,st->a[1],r),a->a[1],b->a[1]);
  }
  if (a->tag == COEQ) {
    if (!same(k,NULL,a->a[0],b->a[0]) || !same(k,NULL,a->a[1],b->a[1])) return 0;
    N *ab = arrow(k,a->a[0],a->a[1]);
    return same(k,ab,a->a[2],b->a[2]) && same(k,ab,a->a[3],b->a[3]);
  }
  if (a->tag == CLASS_OF || a->tag == LINK)
    return same(k,NULL,a->a[0],b->a[0]) &&
           same(k,a->a[0]->a[a->tag == CLASS_OF],a->a[1],b->a[1]);
  if (a->tag == INC || a->tag == SET_INC)
    return same(k,NULL,a->a[0],b->a[0]) && same(k,a->a[0],a->a[1],b->a[1]);
  if (a->tag == SQUASH) {
    if (!same(k,NULL,a->a[0],b->a[0])) return 0;
    N *t = node(k,TRUNC,1,a->a[0]);
    return same(k,t,a->a[1],b->a[1]) && same(k,t,a->a[2],b->a[2]);
  }
  if (a->tag == SQUASH2) {
    if (!same(k,NULL,a->a[0],b->a[0])) return 0;
    N *t = node(k,SET_TRUNC,1,a->a[0]);
    N *edge = node(k,PATH,3,constant_line(k,t),a->a[1],a->a[2]);
    return same(k,t,a->a[1],b->a[1]) && same(k,t,a->a[2],b->a[2]) &&
           same(k,edge,a->a[3],b->a[3]) && same(k,edge,a->a[4],b->a[4]);
  }
  if (a->tag == FREE_TREE)
    return same(k,NULL,a->a[0],b->a[0]) &&
           same_motive(k,a->a[0],a->a[1],b->a[1]) &&
           same(k,NULL,a->a[2],b->a[2]);
  if (a->tag == LEAF || a->tag == FORK) {
    N *t = a->a[0];
    if (!same(k,NULL,t,b->a[0])) return 0;
    if (a->tag == LEAF) return same(k,t->a[2],a->a[1],b->a[1]);
    if (!same(k,t->a[0],a->a[1],b->a[1])) return 0;
    N *pos = app_typed(k,t->a[1],a->a[1],t->a[0]);
    return same(k,arrow(k,pos,t),a->a[2],b->a[2]);
  }
  if (a->tag == CASE_IND || a->tag == FREE_IND) {
    N *(*branch)(Kernel *, N *, N *, int) = a->tag == FREE_IND ? free_branch : case_branch;
    N *t = a->a[0], *p = a->a[1];
    return same(k,NULL,t,b->a[0]) && same_motive(k,t,p,b->a[1]) &&
           same(k,branch(k,t,p,0),a->a[2],b->a[2]) &&
           same(k,branch(k,t,p,1),a->a[3],b->a[3]) &&
           same(k,t,a->a[4],b->a[4]);
  }
  if (a->tag == LIST_IND) {
    if (!same(k,NULL,a->a[0],b->a[0])) return 0;
    N *list = node(k,LIST,1,a->a[0]);
    if (!same_motive(k,list,a->a[1],b->a[1])) return 0;
    if (!same(k,app_typed(k,a->a[1],node(k,NIL,0),list),a->a[2],b->a[2])) return 0;
    N *x = node(k,VAR,0), *xs = node(k,VAR,0);
    N *step = bind(k,PI,a->a[0],x,bind(k,PI,list,xs,
      arrow(k,app_typed(k,a->a[1],xs,list),app_typed(k,a->a[1],node(k,CONS,2,x,xs),list))));
    return same(k,step,a->a[3],b->a[3]) && same(k,list,a->a[4],b->a[4]);
  }
  if (a->tag == COEQ_IND || a->tag == TRUNC_IND || a->tag == SET_IND)
    return hit_equal(k,a,b);
  if (a->tag == HCOMP)
    return same(k,NULL,a->a[0],b->a[0]) && same(k,NULL,a->a[1],b->a[1]) &&
           same(k,a->a[0],a->a[2],b->a[2]);
  if (a->tag == TRANSP)
    return same_line(k,a->a[0],b->a[0]) && same(k,NULL,a->a[1],b->a[1]) &&
           same(k,app_typed(k,a->a[0],literal(k,END,a->val),node(k,INTERVAL,0)),a->a[2],b->a[2]);
  if (a->tag == PATH) {
    /* Compare the families under a fresh name first. Each boundary
       then has a common type, including for a path stored on @. */
    int ok = same_line(k,a->a[0],b->a[0]);
    N *iv = node(k,INTERVAL,0);
    for (int e = 0; ok && e < 2; e++)
      ok = same(k,app_typed(k,a->a[0],literal(k,END,e),iv),a->a[1+e],b->a[1+e]);
    return ok;
  }
  if (a->tag == PI || a->tag == SIG || a->tag == ABS || a->tag == LAM)
    return same(k,NULL,a->a[0],b->a[0]) && under(k,a->a[0],a,b,0,NULL);
  for (int i = 0; i < a->count; ++i)
    if (!same(k,NULL,a->a[i],b->a[i])) return 0;
  return 1;
}

static void describe(N *x, char buf[40]) {
  if (x->tag == NUM || x->tag == FIN_LIT)
    snprintf(buf,40,"%llu",(unsigned long long)x->val);
  else if (x->tag == UNIV || x->tag == BIT || x->tag == SHAPE)
    snprintf(buf,40,"%s %u",tag_name(x->tag),(unsigned)x->val);
  else if (x->tag == VAR || x->tag == DVAR || x->tag == PVAR)
    snprintf(buf,40,"%s#%u",tag_name(x->tag),x->id);
  else snprintf(buf,40,"%s",tag_name(x->tag));
}

int same(Kernel *k, N *ty, N *a, N *b) {
  enter_kernel(k);
  k->computing++;
  int r = compare(k,ty,a,b);
  record(k,EV_COMPARE,ty,a,b,(unsigned)r);
  if (!r && !k->different[0]) {
    char l[40], h[40];
    describe(whnf(k,a),l);
    describe(whnf(k,b),h);
    snprintf(k->different,sizeof k->different,"%s vs %s",l,h);
  }
  k->computing--;
  leave_kernel(k);
  return r;
}

void demand(Kernel *k, N *ty, N *a, N *b, const char *code) {
  record(k,EV_REQUIRE,ty,a,b,0)->rule = code;
  k->different[0] = 0;
  if (!same(k,ty,a,b)) {
    char msg[180];
    snprintf(msg,sizeof msg,"cannot convert %s to %s (%s)",
             tag_name(whnf(k,a)->tag),tag_name(whnf(k,b)->tag),k->different);
    refuse(k,code,msg);
  }
}
