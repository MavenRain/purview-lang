/* Replay runs in the candidate environment. Every REF already addresses
   its active slot. Only the bytes emitted for that slot change. */
#include <stdio.h>
#include <string.h>
#include "db/proof.h"

/* A small diagnostic must stay bounded even on a shared DAG. Stop
   expanding once the enclosing term can no longer show the result. */
static void brief(Kernel *k, N *x, char out[96], unsigned depth) {
  if (x->tag==NUM || x->tag==FIN_LIT)
    snprintf(out,96,"%llu",(unsigned long long)x->val);
  else if (x->tag==BIT) snprintf(out,96,"%s",x->val ? "flagYes" : "flagNo");
  else if (x->tag==END) snprintf(out,96,"%s",x->val ? "i1" : "i0");
  else if (x->tag==REF) snprintf(out,96,"%s",k->defs[x->val].name);
  else if (x->tag<=DVAR) {
    unsigned i=1;
    Local *l=k->ctx.locals;
    while (l && l->var!=x) { l=l->prev; i++; }
    if (l) snprintf(out,96,"v%u",i);
    else snprintf(out,96,"%s",tag_name(x->tag));
  }
  else if (x->tag==UNIV) snprintf(out,96,"Type %u",(unsigned)x->val);
  else if (!depth && (x->tag==FIN || x->tag==NONZERO)) {
    N *v=whnf(k,x->a[0]);
    if (v->tag==NUM) snprintf(out,96,"%s %llu",tag_name(x->tag),(unsigned long long)v->val);
    else snprintf(out,96,"%s %s",tag_name(x->tag),tag_name(v->tag));
  } else {
    int n=snprintf(out,96,"%s",tag_name(x->tag));
    if (depth>=3 && x->count) {
      snprintf(out+n,96-n," ...");
      return;
    }
    for (int i=0; i<x->count && n<95; i++) {
      char arg[96];
      brief(k,x->a[i],arg,depth+1);
      n+=snprintf(out+n,96-n,x->a[i]->count ? " (%s)" : " %s",arg);
    }
    if (n>=95) strcpy(out+92,"...");
  }
}

static void describe(Kernel *k, N *x, char out[96]) {
  brief(k,x,out,0);
}

static void mismatch(Kernel *k, const char *rule, N *expected, N *observed) {
  char msg[360], a[96], b[96];
  describe(k,expected,a);
  describe(k,observed,b);
  snprintf(msg,sizeof msg,"expected %s, observed %s%s%s",a,b,
           k->different[0] ? ", first difference " : "",k->different);
  refuse(k,rule,msg);
}

static void replay_step(Kernel *k, Event *e, Stats *s) {
  N *x=e->a, *y=e->b, *ty=e->ty;
  k->different[0]=0;
  switch (e->kind) {
  case EV_REQUIRE:
    s->replays++;
    if (!same(k,ty,x,y)) mismatch(k,e->rule,whnf(k,y),whnf(k,x));
    break;
  case EV_HEAD: {
    s->heads++;
    N *now=e->mode ? presentation(k,x) : whnf(k,x);
    /* The only literal heads consumed by typing are operands of
       EV_INDEX and EV_FIT. Re-run their predicates on the new words. */
    if (y->tag==NUM && now->tag==NUM) e->b=now;
    else if (!same_structure(k,y,now)) mismatch(k,"DB_TYPE_CHANGE",y,now);
    break;
  }
  case EV_REF: {
    Judgement v=k->defs[x->val].value;
    if (!v.ty || !v.x) refuse(k,"DB_REF","expected checked reference, observed empty binding");
    /* This premise compares two closed types before weakening. In a
       directed caller, opening a larger closed telescope after weakening
       could otherwise make two independent D blocks appear dependent. */
    Context caller=k->ctx;
    k->ctx=(Context){.directed=-1};
    s->replays++;
    int ok=same_structure(k,ty,v.ty);
    if (!ok) (void)same(k,NULL,v.ty,ty);
    k->ctx=caller;
    if (!ok)
      mismatch(k,"DB_TYPE_CHANGE",ty,v.ty);
    e->b=v.x;
    break;
  }
  case EV_INDEX: {
    s->indexes++;
    N *bound=whnf(k,ty->a[0]);
    if (bound->tag!=NUM || x->val>=bound->val) {
      char why[200], b[96];
      describe(k,bound,b);
      snprintf(why,sizeof why,"expected index below %s, observed %llu",b,(unsigned long long)x->val);
      refuse(k,"REFUSE_INDEX",why);
    }
    e->b=bound;
    break;
  }
  case EV_FIT: {
    s->fits++;
    N *a=whnf(k,x), *b=whnf(k,y);
    if (a->tag!=NUM || b->tag!=NUM ||
        (ty->tag==FIT_ADD ? a->val>UINT64_MAX-b->val : b->val && a->val>UINT64_MAX/b->val)) {
      char l[96], r[96], why[300];
      describe(k,a,l);
      describe(k,b,r);
      snprintf(why,sizeof why,"expected %s within Nat, observed %s %s %s",
               tag_name(ty->tag),l,ty->tag==FIT_ADD ? "+" : "*",r);
      refuse(k,"REFUSE_TRAP",why);
    }
    break;
  }
  case EV_UNIVERSE: {
    N *u=whnf(k,ty);
    if (u->tag!=UNIV || u->val!=e->mode) mismatch(k,"UNIVERSE",y,u);
    break;
  }
  case EV_OVERLAP:
    s->replays++;
    if (!compatible(k,x,y))
      refuse(k,"FACE_OVERLAP","expected matching partial values, observed conflicting values on the intersection");
    break;
  case EV_COVER:
    s->replays++;
    if (!cover_equal(extent(k,x),extent(k,y),k->ctx.face))
      refuse(k,"GLUE_COVER","expected exact Glue coverage, observed different faces");
    break;
  case EV_FORCE:
    if ((unsigned)cover_forced(face_nf(k,x),k->ctx.face)!=e->mode)
      refuse(k,"GLUE_COVER","expected recorded face forcing, observed a changed restriction");
    break;
  case EV_FACE: {
    Cover *cover=face_nf(k,x);
    if (e->mode>=(unsigned)cover->n || !cover_forced(cover,k->ctx.face))
      refuse(k,"FACE","expected live arm, observed an uncovered face");
    break;
  }
  case EV_SUBST: {
    N *r=open_body(k,x,y);
    if (!same_structure(k,ty,r)) mismatch(k,"DB_SUBST",ty,r);
    break;
  }
  case EV_THIN:
    if (!enter_independent(k,ty,x,y))
      refuse(k,"DIM_SORT","expected independent block, observed directed capture");
    break;
  case EV_LOCAL: case EV_BIND: case EV_TYPED: case EV_DECLARE:
  case EV_ERASE: case EV_FALLBACK:
    /* These are structural conclusions. Their referenced premises,
       including the checked term of every erased argument, are steps. */
    break;
  default: refuse(k,"DB_EVIDENCE","expected a typing rule, observed a reduction step");
  }
}

void replay(Kernel *k, Proof proof, Stats *stats) {
  Context saved=k->ctx;
  const Term *site=k->site;
  unsigned checks=k->ordinary;
  unsigned depth=k->depth;
  for (size_t i=0; i<proof.count; i++) {
    Event *e=proof.step[i];
    k->ctx=e->ctx;
    k->site=e->site;
    k->depth=e->depth;
    replay_step(k,e,stats);
  }
  k->ctx=saved;
  k->site=site;
  k->depth=depth;
  if (checks!=k->ordinary) refuse(k,"DB_INTERNAL","unexpected ordinary check during replay");
}
