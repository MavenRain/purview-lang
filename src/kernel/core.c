/* Scope and explicit simultaneous substitution for the Purview kernel. */
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include "kernel/kernel.h"

void refuse(Kernel *k, const char *code, const char *why) {
  int line = k->site ? k->site->line : 1;
  int col = k->site ? k->site->col : 1;
  /* A family declaration has neither a body nor a type term. */
  if (!k->site && k->name && k->done<k->decls.count) {
    const Decl *d=&k->decls.items[k->done];
    if (d->name==k->name) { line=d->line; col=d->col; }
  }
  diag_fail(diag_subject(&k->diag,k->name,line,col),code,k->name,"%s:%d:%d: %s",k->file,line,col,why);
  longjmp(*k->abort,1);
}

void enter_kernel(Kernel *k) {
  if (!k->fuel) refuse(k,"CHECK_BUDGET","work limit while checking the term");
  k->fuel--;
  if (k->depth >= MAX_DEPTH) refuse(k,"CHECK_DEPTH","term nesting limit");
  k->depth++;
}

void leave_kernel(Kernel *k) { k->depth--; }

void *allocate(Kernel *k, size_t bytes) {
  void *p = arena_alloc(&k->arena,bytes);
  if (!p) refuse(k,"CHECK_MEMORY","checker allocation limit");
  return p;
}

N *reserve_node(Kernel *k, int tag, int count) {
  N *x = allocate(k,sizeof(N) + (size_t)count * sizeof(N *));
  x->id = ++k->serial;
  x->tag = tag;
  x->external = tag == INTERVAL || tag == SHAPE;
  x->count = count;
  return x;
}

N *node(Kernel *k, int tag, int count, ...) {
  N *x = reserve_node(k,tag,count);
  va_list ap;
  va_start(ap,count);
  for (int i = 0; i < count; i++) x->a[i] = va_arg(ap,N *);
  va_end(ap);
  return x;
}

N *literal(Kernel *k, int tag, uint64_t val) {
  N *x = reserve_node(k,tag,0);
  x->val = val;
  return x;
}

N *universe(Kernel *k, int level) {
  N *u = literal(k,UNIV,(uint64_t)level);
  u->external = level >= 2; /* classifiers without a higher guest universe */
  return u;
}

N *bind(Kernel *k, int tag, N *dom, N *x, N *body) {
  N *r = node(k,tag,3,dom,x,body);
  if (tag == PI) r->external = dom->external || body->external;
  return r;
}

int variable_sort(int domain) {
  return domain == INTERVAL ? PVAR : domain == SHAPE ? DVAR : VAR;
}

N *arrow(Kernel *k, N *dom, N *cod) {
  return bind(k,PI,dom,node(k,variable_sort(dom->tag),0),cod);
}

N *app_typed(Kernel *k, N *f, N *a, N *dom) { return node(k,APP,3,f,a,dom); }

N *at_path(Kernel *k, N *p, N *i, N *type) {
  return node(k,AT,3,p,i,type);
}

N *constant_line(Kernel *k, N *x) {
  return bind(k,LAM,node(k,INTERVAL,0),node(k,PVAR,0),x);
}

Local *lookup(Kernel *k, const char *name) {
  for (Local *l = k->ctx.locals; l; l = l->prev)
    if (l->name && !strcmp(name,l->name)) {
      if (l->hidden) refuse(k,"DIM_SORT","an independent block cannot use this variable");
      return l;
    }
  return NULL;
}

N *push(Kernel *k, const char *name, N *dom) {
  Local *l = allocate(k,sizeof *l);
  int tag = variable_sort(dom->tag);
  if (dom->tag == INTERVAL) {
    if (k->ctx.paths == P_MAX) refuse(k,"DIM_LIMIT","too many path names");
    k->ctx.paths++;
  }
  if (dom->tag == SHAPE) {
    if (k->ctx.directed >= 0) refuse(k,"DIM_SORT","use one directed block");
    k->ctx.directed = (int)dom->val;
  }
  *l = (Local){name,node(k,tag,0),dom,k->ctx.locals,0};
  k->ctx.locals = l;
  record(k,EV_BIND,dom,l->var,NULL,0);
  return l->var;
}

typedef struct Image Image;
struct Image {
  N *from, *to;
  const Image *tail;
};

/* Variables are distinct objects. Freshen each crossed binder and stop
   at a replacement, even if it mentions other variables in the domain.
   References are closed. No evaluation takes place during substitution. */
static N *replace(Kernel *k, N *x, const Image *env) {
  enter_kernel(k);
  N *r = x;
  if (x->tag == VAR || x->tag == PVAR || x->tag == DVAR) {
    for (const Image *e = env; e; e = e->tail)
      if (x == e->from) { r = e->to; break; }
  } else if (x->tag == PI || x->tag == SIG || x->tag == LAM || x->tag == ABS) {
    N *dom = replace(k,x->a[0],env);
    N *v = node(k,x->a[1]->tag,0);
    Image under = {x->a[1],v,env};
    r = bind(k,x->tag,dom,v,replace(k,x->a[2],&under));
  } else if (x->tag == CONS && x->count == 2) {
    size_t len = 0;
    N *cur = x;
    while (cur->tag == CONS && cur->count == 2) {
      if (len) {
        if (!k->fuel) refuse(k,"CHECK_BUDGET","work limit while checking the term");
        k->fuel--;
      }
      len++;
      cur = cur->a[1];
    }
    N *small[64];
    N **spine = len <= 64 ? small : allocate(k,len * sizeof(N *));
    cur = x;
    for (size_t i = 0; i < len; i++) {
      spine[i] = cur;
      cur = cur->a[1];
    }
    N *tail = replace(k,cur,env);
    for (size_t i = len; i > 0; i--) {
      N *c = spine[i - 1];
      N *head = replace(k,c->a[0],env);
      if (head != c->a[0] || tail != c->a[1]) {
        N *next = reserve_node(k,c->tag,c->count);
        next->external = c->external;
        next->val = c->val;
        next->map = c->map;
        next->a[0] = head;
        next->a[1] = tail;
        tail = next;
      } else tail = c;
    }
    r = tail;
  } else if (x->count) {
    for (int j = 0; j < x->count; j++) {
      N *part = replace(k,x->a[j],env);
      if (part != x->a[j] && r == x) {
        r = reserve_node(k,x->tag,x->count);
        r->external = x->external;
        r->val = x->val;
        r->map = x->map;
        memcpy(r->a,x->a,(size_t)x->count * sizeof(N *));
      }
      if (r != x) r->a[j] = part;
    }
  }
  leave_kernel(k);
  return r;
}

N *open_body(Kernel *k, N *binder, N *a) {
  Image env = {binder->a[1],a,NULL};
  N *result = replace(k,binder->a[2],&env);
  record(k,EV_SUBST,result,binder,a,0);
  return result;
}

int mentions(Kernel *k, N *term, N *v) {
  enter_kernel(k);
  int found = 0;
  while (term->tag == CONS && term->count == 2) {
    if (term == v || mentions(k,term->a[0],v)) { found = 1; break; }
    term = term->a[1];
    if (!k->fuel) refuse(k,"CHECK_BUDGET","work limit while checking the term");
    k->fuel--;
  }
  if (!found) {
    found = term == v;
    for (int j = 0; j < term->count && !found; j++) found = mentions(k,term->a[j],v);
  }
  leave_kernel(k);
  return found;
}

/* Adjacent checked lambda binders form a telescope. Each image has
   already been checked at the domain with the earlier images applied.
   Do one traversal of the remaining body, never of the images. */
N *open_many(Kernel *k, N *fn, N *const *args, int n) {
  if (n < 1 || n > MAX_ARGS) refuse(k,"CHECK_ARITY","invalid substitution length");
  Image env[MAX_ARGS];
  N *p = fn;
  for (int i = 0; i < n; i++) {
    if (p->tag != LAM) refuse(k,"CHECK_INTERNAL","expected a lambda prefix");
    env[i] = (Image){p->a[1],args[i],i ? &env[i-1] : NULL};
    record(k,EV_SUBST,p->a[0],p,args[i],(unsigned)i+1);
    p = p->a[2];
  }
  N *result = replace(k,p,&env[n-1]);
  record(k,EV_BATCH,NULL,fn,result,(unsigned)n);
  return result;
}

static uint64_t mix64(uint64_t h, uint64_t v) {
  return h ^ (v + UINT64_C(0x9e3779b97f4a7c15) + (h << 6) + (h >> 2));
}

static uint64_t node_fp(Kernel *k, N *x) {
  if (!x) return 0;
  if (x->fp) return x->fp;
  enter_kernel(k);
  if (x->tag == CONS && x->count == 2) {
    size_t len = 0;
    N *cur = x;
    while (cur && cur->tag == CONS && cur->count == 2 && !cur->fp) {
      if (len) {
        if (!k->fuel) refuse(k,"CHECK_BUDGET","work limit while checking the term");
        k->fuel--;
      }
      len++;
      cur = cur->a[1];
    }
    N *small[64];
    N **spine = len <= 64 ? small : allocate(k,len * sizeof(N *));
    cur = x;
    for (size_t i = 0; i < len; i++) {
      spine[i] = cur;
      cur = cur->a[1];
    }
    uint64_t tail_fp = node_fp(k,cur);
    for (size_t i = len; i > 0; i--) {
      N *c = spine[i - 1];
      uint64_t h = mix64(UINT64_C(0xcbf29ce484222325),(uint64_t)c->tag + 1);
      h = mix64(h,(uint64_t)c->count);
      h = mix64(h,c->val);
      h = mix64(h,(uint64_t)c->external);
      h = mix64(h,node_fp(k,c->a[0]));
      h = mix64(h,tail_fp);
      if (!h) h = 1;
      c->fp = h;
      tail_fp = h;
    }
    leave_kernel(k);
    return x->fp;
  }
  uint64_t h = mix64(UINT64_C(0xcbf29ce484222325),(uint64_t)x->tag + 1);
  h = mix64(h,(uint64_t)x->count);
  h = mix64(h,x->val);
  h = mix64(h,(uint64_t)x->external);
  if (x->tag == GRAPH && x->map) {
    h = mix64(h,(uint64_t)x->map->src);
    h = mix64(h,(uint64_t)x->map->dst);
    int n = 1 << x->map->src;
    for (int i = 0; i < n; i++) h = mix64(h,x->map->v[i]);
  }
  for (int i = 0; i < x->count; i++) h = mix64(h,node_fp(k,x->a[i]));
  leave_kernel(k);
  if (!h) h = 1;
  x->fp = h;
  return h;
}

typedef struct StructPair StructPair;
struct StructPair { N *a, *b; const StructPair *prev; };

/* Literal structural equality up to fresh binder names. */
static int identical(Kernel *k, N *x, N *y, const StructPair *scope,
                     unsigned *seen_a, unsigned *seen_b) {
  if (!x || !y || x->tag != y->tag || x->count != y->count || x->val != y->val ||
      x->external != y->external) return 0;
  if (x->tag <= DVAR) {
    for (const StructPair *p = scope; p; p = p->prev)
      if (x == p->a || y == p->b) return x == p->a && y == p->b;
    return x == y;
  }
  if (node_fp(k,x) != node_fp(k,y)) return 0;
  if (!scope) {
    if (x == y) return 1;
    unsigned h = ((x->id * 2654435761u) ^ (y->id * 2246822519u)) & 255u;
    if (seen_a[h] == x->id && seen_b[h] == y->id) return 1;
  }
  if (x->tag == GRAPH && !dir_equal(x->map,y->map)) return 0;
  enter_kernel(k);
  int ok = 1;
  if (x->tag == PI || x->tag == SIG || x->tag == ABS || x->tag == LAM) {
    StructPair here = {x->a[1],y->a[1],scope};
    ok = here.a->tag == here.b->tag &&
         identical(k,x->a[0],y->a[0],scope,seen_a,seen_b) &&
         identical(k,x->a[2],y->a[2],&here,seen_a,seen_b);
  } else if (x->tag == CONS && x->count == 2) {
    N *cx = x, *cy = y;
    while (cx->tag == CONS && cx->count == 2 && cy->tag == CONS && cy->count == 2) {
      if (cx != x) {
        if (cx->val != cy->val || cx->external != cy->external) { ok = 0; break; }
        if (node_fp(k,cx) != node_fp(k,cy)) { ok = 0; break; }
        if (!scope) {
          if (cx == cy) break;
          unsigned h = ((cx->id * 2654435761u) ^ (cy->id * 2246822519u)) & 255u;
          if (seen_a[h] == cx->id && seen_b[h] == cy->id) break;
        }
        if (!k->fuel) refuse(k,"CHECK_BUDGET","work limit while checking the term");
        k->fuel--;
      }
      if (!identical(k,cx->a[0],cy->a[0],scope,seen_a,seen_b)) { ok = 0; break; }
      cx = cx->a[1];
      cy = cy->a[1];
      if (!cx || !cy) { ok = 0; break; }
    }
    if (ok && !(cx->tag == CONS && cx->count == 2 && cy->tag == CONS && cy->count == 2))
      ok = identical(k,cx,cy,scope,seen_a,seen_b);
  } else {
    for (int i = 0; i < x->count && ok; i++)
      ok = identical(k,x->a[i],y->a[i],scope,seen_a,seen_b);
  }
  leave_kernel(k);
  if (ok && !scope) {
    unsigned h = ((x->id * 2654435761u) ^ (y->id * 2246822519u)) & 255u;
    seen_a[h] = x->id;
    seen_b[h] = y->id;
  }
  return ok;
}

int same_structure(Kernel *k, N *x, N *y) {
  if (x == y) return 1;
  if (!x || !y || x->tag != y->tag || x->count != y->count || x->val != y->val ||
      x->external != y->external) return 0;
  if (x->tag <= DVAR) return 0;
  if (node_fp(k,x) != node_fp(k,y)) return 0;
  unsigned seen_a[256] = {0}, seen_b[256];
  return identical(k,x,y,NULL,seen_a,seen_b);
}

/* Weaken only an independent schema along the projection to the point.
   Leave shadowed names and locals independent of the old block in place.
   Path names are independent of both directed blocks. */
int enter_independent(Kernel *k, N *type, N *left, N *right) {
  if (k->ctx.directed < 0) return 1;
  Local *slice[MAX_DEPTH];
  unsigned char dep[MAX_DEPTH];
  int n = 0, found = 0;
  for (Local *l = k->ctx.locals; l; l = l->prev) {
    if (n >= MAX_DEPTH) return 0;
    slice[n] = l;
    dep[n] = 0;
    n++;
    if (l->var->tag == DVAR && !l->hidden) { found = 1; break; }
  }
  if (!found) return 0;
  dep[n - 1] = 1;
  for (int i = n - 2; i >= 0; i--) {
    if (slice[i]->var->tag == PVAR) continue;
    for (int j = i + 1; j < n; j++)
      if (dep[j] && mentions(k,slice[i]->dom,slice[j]->var)) { dep[i] = 1; break; }
  }
  for (int i = 0; i < n; i++) {
    if (!dep[i]) continue;
    if ((type && mentions(k,type,slice[i]->var)) ||
        (left && mentions(k,left,slice[i]->var)) ||
        (right && mentions(k,right,slice[i]->var)))
      return 0;
  }
  record(k,EV_THIN,type,left,right,(unsigned)k->ctx.directed);
  Local **next = &k->ctx.locals;
  for (int i = 0; i < n; i++) {
    Local *copy = allocate(k,sizeof *copy);
    *copy = *slice[i];
    if (dep[i]) copy->hidden = 1;
    *next = copy;
    next = &copy->prev;
  }
  int shift = P_MAX + k->ctx.dir_bits;
  uint64_t clear = k->ctx.directed ? (((UINT64_C(1) << k->ctx.directed) - 1) << shift) : 0;
  k->ctx.directed = -1;
  k->ctx.face.zero &= ~clear;
  k->ctx.face.one &= ~clear;
  return 1;
}

void independent_block(Kernel *k, N *type, N *left, N *right) {
  if (!enter_independent(k,type,left,right))
    refuse(k,"DIM_SORT","the schema depends on the previous directed block");
}
