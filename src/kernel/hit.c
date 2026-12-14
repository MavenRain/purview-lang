/* Three fixed higher inductive signatures. Their path and square
   methods are ordinary dependent paths, checked with both boundaries. */
#include "kernel/kernel.h"

static N *path(Kernel *k, N *a, N *x, N *y) {
  return node(k,PATH,3,constant_line(k,a),x,y);
}

/* The path over p from u to v. */
static N *over(Kernel *k, N *t, N *m, N *p, N *ty, N *u, N *v) {
  N *i = node(k,PVAR,0);
  N *body = app_typed(k,m,at_path(k,p,i,ty),t);
  return node(k,PATH,3,bind(k,LAM,node(k,INTERVAL,0),i,body),u,v);
}

static N *link_type(Kernel *k, N *q, N *a) {
  N *x = node(k,CLASS_OF,2,q,app_typed(k,q->a[2],a,q->a[0]));
  N *y = node(k,CLASS_OF,2,q,app_typed(k,q->a[3],a,q->a[0]));
  return path(k,q,x,y);
}

static N *edge_case(Kernel *k, N *q, N *m, N *b, N *a) {
  N *link = node(k,LINK,2,q,a);
  N *u = app_typed(k,b,app_typed(k,q->a[2],a,q->a[0]),q->a[1]);
  N *v = app_typed(k,b,app_typed(k,q->a[3],a,q->a[0]),q->a[1]);
  return over(k,q,m,link,link_type(k,q,a),u,v);
}

/* x,y,p,q,u,v,l,r where l and r lie over p and q. */
static N *square_case(Kernel *k, N *a, N *m, N *t, N **s) {
  N *edge = path(k,t,s[0],s[1]);
  N *sq = node(k,SQUASH2,5,a,s[0],s[1],s[2],s[3]);
  N *i = node(k,PVAR,0);
  N *slice = at_path(k,sq,i,path(k,edge,s[2],s[3]));
  N *body = over(k,t,m,slice,edge,s[4],s[5]);
  return node(k,PATH,3,bind(k,LAM,node(k,INTERVAL,0),i,body),s[6],s[7]);
}

static N *method(Kernel *k, int op, N *a, N *t, N *m, N *b) {
  N *x = node(k,VAR,0);
  if (op == COEQ_IND) return bind(k,PI,a->a[0],x,edge_case(k,a,m,b,x));
  N *y = node(k,VAR,0);
  N *u = node(k,VAR,0), *v = node(k,VAR,0);
  N *edge = path(k,t,x,y);
  N *px = app_typed(k,m,x,t), *py = app_typed(k,m,y,t);
  if (op == TRUNC_IND) {
    N *result = over(k,t,m,node(k,SQUASH,3,a,x,y),edge,u,v);
    result = bind(k,PI,px,u,bind(k,PI,py,v,result));
    return bind(k,PI,t,x,bind(k,PI,t,y,result));
  }
  N *s[] = {x,y,node(k,VAR,0),node(k,VAR,0),u,v,node(k,VAR,0),node(k,VAR,0)};
  N *dom[] = {t,t,edge,edge,px,py,over(k,t,m,s[2],edge,u,v),over(k,t,m,s[3],edge,u,v)};
  N *result = square_case(k,a,m,t,s);
  for (int i = 7; i >= 0; i--) result = bind(k,PI,dom[i],s[i],result);
  return result;
}

static N *input_type(Kernel *k, const Term *s, int *lev) {
  N *a = type_term(k,s,lev);
  if (*lev >= EXTERNAL) refuse(k,"UNIVERSE","a higher inductive parameter must be fibrant");
  return a;
}

Judgement hit(Kernel *k, int op, const Term **arg) {
  int lev;
  N *a = input_type(k,arg[0],&lev);
  if (op == COEQ) {
    int other;
    N *b = input_type(k,arg[1],&other);
    N *ab = arrow(k,a,b);
    N *f = check(k,arg[2],ab), *g = check(k,arg[3],ab);
    return (Judgement){node(k,COEQ,4,a,b,f,g),universe(k,lev > other ? lev : other)};
  }
  if (op == TRUNC || op == SET_TRUNC)
    return (Judgement){node(k,op,1,a),universe(k,lev)};

  N *t, *dom;
  int point;
  if (op == CLASS_OF || op == LINK || op == COEQ_IND) {
    a = whnf(k,a);
    if (a->tag != COEQ) refuse(k,"TYPE_MISMATCH","expected a coequalizer");
    if (op == LINK) {
      N *x = check(k,arg[1],a->a[0]);
      return (Judgement){node(k,LINK,2,a,x),link_type(k,a,x)};
    }
    t = a;
    dom = a->a[1];
    point = CLASS_OF;
  } else {
    int set = op == SET_INC || op == SQUASH2 || op == SET_IND;
    t = node(k,set ? SET_TRUNC : TRUNC,1,a);
    dom = a;
    point = set ? SET_INC : INC;
  }
  if (op == point)
    return (Judgement){node(k,point,2,a,check(k,arg[1],dom)),t};
  if (op == SQUASH || op == SQUASH2) {
    N *x = check(k,arg[1],t), *y = check(k,arg[2],t);
    N *edge = path(k,t,x,y);
    if (op == SQUASH) return (Judgement){node(k,SQUASH,3,a,x,y),edge};
    N *p = check(k,arg[3],edge), *q = check(k,arg[4],edge);
    return (Judgement){node(k,SQUASH2,5,a,x,y,p,q),path(k,edge,p,q)};
  }
  N *m = motive(k,arg[1],t);
  N *z = node(k,VAR,0);
  N *b = check(k,arg[2],bind(k,PI,dom,z,app_typed(k,m,node(k,point,2,a,z),t)));
  N *c = check(k,arg[3],method(k,op,a,t,m,b));
  N *r = check(k,arg[4],t);
  return (Judgement){node(k,op,5,a,m,b,c,r),app_typed(k,m,r,t)};
}

static N *recur(Kernel *k, N *call, N *x) {
  return node(k,call->tag,5,call->a[0],call->a[1],call->a[2],call->a[3],x);
}

/* Inspect only the scrutinee. Its forced endpoints compute first. Each
   recursive call is on a constructor input or a slice of an input path.
   An open variable or an unforced formal composition stays neutral. */
N *hit_step(Kernel *k, N *call) {
  N *a = call->a[0], *m = call->a[1], *b = call->a[2], *c = call->a[3];
  N *z = whnf(k,call->a[4]);
  if (z->tag == CLASS_OF || z->tag == INC || z->tag == SET_INC) {
    N *dom = call->tag == COEQ_IND ? a->a[1] : a;
    return app_typed(k,b,z->a[1],dom);
  }
  if (z->tag != AT) return call;
  N *p = whnf(k,z->a[0]), *j = z->a[1];
  if (p->tag == LINK)
    return at_path(k,app_typed(k,c,p->a[1],a->a[0]),j,edge_case(k,a,m,b,p->a[1]));
  if (p->tag == SQUASH) {
    N *t = node(k,TRUNC,1,a);
    N *x = p->a[1], *y = p->a[2];
    N *u = recur(k,call,x), *v = recur(k,call,y);
    N *step = app_typed(k,app_typed(k,app_typed(k,app_typed(k,c,x,t),y,t),u,app_typed(k,m,x,t)),
                        v,app_typed(k,m,y,t));
    return at_path(k,step,j,over(k,t,m,p,z->a[2],u,v));
  }
  if (p->tag != AT) return call;
  N *sq = whnf(k,p->a[0]);
  if (sq->tag != SQUASH2) return call;
  N *s[8] = {sq->a[1],sq->a[2],sq->a[3],sq->a[4]};
  N *t = node(k,SET_TRUNC,1,a);
  N *edge = path(k,t,s[0],s[1]);
  for (int e = 0; e < 2; e++) {
    s[4+e] = recur(k,call,s[e]);
    N *r = node(k,PVAR,0);
    N *body = recur(k,call,at_path(k,s[2+e],r,edge));
    s[6+e] = bind(k,ABS,node(k,INTERVAL,0),r,body);
  }
  N *dom[8] = {t,t,edge,edge,app_typed(k,m,s[0],t),app_typed(k,m,s[1],t),
               over(k,t,m,s[2],edge,s[4],s[5]),over(k,t,m,s[3],edge,s[4],s[5])};
  for (int n = 0; n < 8; n++) c = app_typed(k,c,s[n],dom[n]);
  N *ty = square_case(k,a,m,t,s);
  N *slice = at_path(k,c,p->a[1],ty);
  return at_path(k,slice,j,open_body(k,ty->a[0],p->a[1]));
}

int hit_equal(Kernel *k, N *a, N *b) {
  if (!same(k,NULL,a->a[0],b->a[0])) return 0;
  int op = a->tag;
  N *t, *dom;
  int point;
  if (op == COEQ_IND) {
    t = a->a[0];
    dom = t->a[1];
    point = CLASS_OF;
  } else {
    int set = op == SET_IND;
    t = node(k,set ? SET_TRUNC : TRUNC,1,a->a[0]);
    dom = a->a[0];
    point = set ? SET_INC : INC;
  }
  Context saved = k->ctx;
  N *v = push(k,NULL,t);
  int ok = same(k,NULL,app_typed(k,a->a[1],v,t),app_typed(k,b->a[1],v,t));
  k->ctx = saved;
  if (!ok) return 0;
  N *z = node(k,VAR,0);
  N *base_ty = bind(k,PI,dom,z,app_typed(k,a->a[1],node(k,point,2,a->a[0],z),t));
  if (!same(k,base_ty,a->a[2],b->a[2])) return 0;
  N *meth_ty = method(k,op,a->a[0],t,a->a[1],a->a[2]);
  return same(k,meth_ty,a->a[3],b->a[3]) && same(k,t,a->a[4],b->a[4]);
}
