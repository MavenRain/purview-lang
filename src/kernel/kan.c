#include "kernel/kernel.h"

/* A face is a sieve, not a set of vertices. Normalize when needed, so
   endpoint tests still have their original arguments after substitution. */
static void bounded(Kernel *k, int ok) {
  if (!ok) refuse(k,"FACE_LIMIT","face normalization or splitting exceeds its bound");
}

Cover *face_nf(Kernel *k, N *f) {
  enter_kernel(k);
  Cover *r = allocate(k,sizeof *r);
  switch (f->tag) {
  case TOP: r->n = 1; break;
  case BOTTOM: break;
  case P0: case P1:
    bounded(k,path_face(r,path_nf(k,f->a[0]),f->tag == P1));
    break;
  case D0: case D1: {
    uint64_t b = D_BIT(f->val);
    Cover *v = allocate(k,sizeof *v);
    v->n = 1;
    v->a[0] = (Cell){f->tag == D0 ? b : 0,f->tag == D1 ? b : 0};
    int shift = P_MAX;
    Subst s = {.d = *dir_nf_in(k,f->a[0],NULL,&shift)};
    bounded(k,cover_pull(r,v,&s));
    if (shift > P_MAX) {
      for (int i = 0; i < r->n; i++) {
        r->a[i].zero = (r->a[i].zero >> P_MAX) << shift;
        r->a[i].one  = (r->a[i].one  >> P_MAX) << shift;
      }
    }
    break;
  }
  case AND: case OR: {
    Cover *a = face_nf(k,f->a[0]);
    Cover *b = face_nf(k,f->a[1]);
    bounded(k,f->tag == AND ? cover_and(r,a,b) : cover_or(r,a,b));
    break;
  }
  default: refuse(k,"DIM_SORT","expected a face");
  }
  leave_kernel(k);
  return r;
}

/* Split a disjunctive input into principal cells. The reified guards
   mention the actual binders, so beta reduction pulls them back too. */
N *cell_guard(Kernel *k, Cell cell) {
  N *guard = node(k,TOP,0);
  int i = k->ctx.paths;
  for (Local *l = k->ctx.locals; l; l = l->prev) {
    if (l->hidden) continue;
    if (l->var->tag == PVAR) {
      uint64_t bit = UINT64_C(1) << --i;
      if ((cell.one | cell.zero) & bit) {
        N *f = node(k,cell.one & bit ? P1 : P0,1,l->var);
        guard = node(k,AND,2,guard,f);
      }
    }
    if (l->var->tag == DVAR) {
      int dim = k->ctx.directed, shift = P_MAX + k->ctx.dir_bits;
      for (int d = 0; d < k->ctx.dir_depth; d++) {
        if (k->ctx.dirs[d].var == l->var) {
          dim = k->ctx.dirs[d].dim;
          shift = k->ctx.dirs[d].shift;
          break;
        }
      }
      for (int j = 0; j < dim; j++) {
        uint64_t bit = UINT64_C(1) << (shift + j);
        if ((cell.one | cell.zero) & bit) {
          N *f = node(k,cell.one & bit ? D1 : D0,1,l->var);
          f->val = (uint64_t)j;
          guard = node(k,AND,2,guard,f);
        }
      }
    }
  }
  return guard;
}

Cover *extent(Kernel *k, N *sys) {
  Cover *r = allocate(k,sizeof *r);
  for (; sys->tag == ARM; sys = sys->a[2])
    bounded(k,cover_or(r,r,face_nf(k,sys->a[0])));
  return r;
}

N *forced_arm(Kernel *k, N *sys) {
  for (; sys->tag == ARM; sys = sys->a[2]) {
    int yes = cover_forced(face_nf(k,sys->a[0]),k->ctx.face);
    record(k,EV_FORCE,NULL,sys->a[0],sys->a[1],(unsigned)yes);
    if (yes) return sys->a[1];
  }
  return NULL;
}

static int same_arm(Kernel *k, N *a, N *b) {
  N *x = a->a[1], *y = b->a[1];
  if ((x->tag == VIA) != (y->tag == VIA)) return 0;
  if (x->tag == VIA) {
    if (!same(k,NULL,x->a[0],y->a[0])) return 0;
    x = x->a[1];
    y = y->a[1];
  }
  return same(k,NULL,a->a[3],b->a[3]) && same(k,a->a[3],x,y);
}

int compatible(Kernel *k, N *a, N *b) {
  Cell on = k->ctx.face;
  int ok = 1;
  for (; ok && a->tag == ARM; a = a->a[2]) {
    Cover *f = face_nf(k,a->a[0]);
    for (N *u = b; ok && u->tag == ARM; u = u->a[2]) {
      Cover *g = face_nf(k,u->a[0]);
      for (int i = 0; ok && i < f->n; i++) {
        Cell c;
        if (!cell_meet(&c,on,f->a[i])) continue;
        for (int j = 0; ok && j < g->n; j++) {
          Cell meet;
          if (!cell_meet(&meet,c,g->a[j])) continue;
          k->ctx.face = meet;
          ok = same_arm(k,a,u);
          k->ctx.face = on;
        }
      }
    }
  }
  return ok;
}

/* Equiv A B expands to a function whose fibres have centres and
   contractions. The fibre at y uses paths from y to f x (CCHM 5.3).
   This is a type expression, never evidence of equivalence. */
N *equiv_type(Kernel *k, N *a, N *b) {
  N *f = node(k,VAR,0), *y = node(k,VAR,0), *x = node(k,VAR,0);
  N *c = node(k,VAR,0), *w = node(k,VAR,0);
  N *fib = bind(k,SIG,a,x,node(k,PATH,3,constant_line(k,b),y,app_typed(k,f,x,a)));
  N *contract = bind(k,PI,fib,w,node(k,PATH,3,constant_line(k,fib),c,w));
  N *proof = bind(k,PI,b,y,bind(k,SIG,fib,c,contract));
  return bind(k,SIG,arrow(k,a,b),f,proof);
}

/* Eta in figure 4 of CCHM. Compare the total projection and the
   elements of the partial types, even if the projection is not injective
   for judgemental equality. */
int glue_equal(Kernel *k, N *type, N *x, N *y) {
  N *a = node(k,UNGLUE,2,type,x), *b = node(k,UNGLUE,2,type,y);
  if (!same(k,type->a[0],a,b)) return 0;
  Cell save = k->ctx.face;
  for (N *s = type->a[1]; s->tag == ARM; s = s->a[2]) {
    Cover *f = face_nf(k,s->a[0]);
    for (int j = 0; j < f->n; j++) {
      Cell c;
      if (!cell_meet(&c,save,f->a[j])) continue;
      k->ctx.face = c;
      int ok = same(k,s->a[1]->a[0],x,y);
      k->ctx.face = save;
      if (!ok) return 0;
    }
  }
  return 1;
}

/* Glue rules from CCHM figure 4. For composition and transport use
   CHM definition 3 and the homogeneous boundary rule. The mirror
   changes the start end. Only discrete lines get the additional rule. */
N *kan_step(Kernel *k, N *x) {
  if (x->tag == GLUE || x->tag == INTRO) {
    N *a = forced_arm(k,x->a[1]);
    return !a ? x : x->tag == GLUE ? a->a[0] : a;
  }
  if (x->tag == UNGLUE) {
    N *via = forced_arm(k,x->a[0]->a[1]);
    if (via)
      return app_typed(k,node(k,WIT,2,via->a[1],equiv_type(k,via->a[0],x->a[0]->a[0])),
                       x->a[1],via->a[0]);
    N *b = whnf(k,x->a[1]);
    return b->tag == INTRO ? b->a[2] : x;
  }
  if (x->tag == HCOMP) {
    N *tube = forced_arm(k,x->a[1]);
    return tube ? app_typed(k,tube,literal(k,END,1-x->val),node(k,INTERVAL,0)) : x;
  }
  N *line = x->a[0], *base = x->a[2];
  if (cover_forced(face_nf(k,x->a[1]),k->ctx.face)) return base;
  Context saved = k->ctx;
  N *iv = node(k,INTERVAL,0);
  N *i = push(k,NULL,iv);
  N *generic = whnf(k,app_typed(k,line,i,iv));
  int tag = generic->tag;
  int discrete = tag == NAT || tag == UNIT || tag == FLAG ||
                 tag == FIN || tag == NONZERO || tag == FIT_ADD || tag == FIT_MUL;
  int constant = discrete && same(k,NULL,generic,app_typed(k,line,literal(k,END,x->val),iv));
  k->ctx = saved;
  return constant ? base : x;
}
