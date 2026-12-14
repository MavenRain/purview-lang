/* The in-memory record keeps the checked graph. This report is a
   projection for inspection, not a format for reusing a judgement. */
#include <stdio.h>
#include "kernel/kernel.h"

Event *record(Kernel *k, unsigned kind, N *ty, N *a, N *b, unsigned mode) {
  Event *e = allocate(k,sizeof *e);
  e->prev = k->trace;
  e->owner = k->owner;
  e->ctx = k->ctx;
  e->site = k->site;
  e->depth = k->depth;
  e->computed = k->computing != 0;
  e->kind = kind;
  e->mode = mode;
  e->ty = ty;
  e->a = a;
  e->b = b;
  k->trace = e;
  return e;
}

static void show(Kernel *k, N *x) {
  if (x->tag == NUM || x->tag == FIN_LIT) printf("%llu",(unsigned long long)x->val);
  else if (x->tag == BIT) fputs(x->val ? "flagYes" : "flagNo",stdout);
  else if (x->tag == REF) printf("ref(%s)",k->defs[x->val].name);
  else fputs(tag_name(x->tag),stdout);
}

typedef struct { unsigned refs, unfolds, retries; } Use;

void report_evidence(Kernel *k, size_t owner) {
  Use *use = allocate(k,(1+k->done)*sizeof *use);
  unsigned count[EV_KINDS] = {0};
  unsigned scoped = 0, restricted = 0, trials = 0;
  for (Event *e = k->trace; e; e = e->prev) {
    if (e->owner != owner) continue;
    if (e->speculative) trials++;
    else {
      count[e->kind]++;
      if (e->ctx.locals) scoped++;
      if (e->ctx.face.zero || e->ctx.face.one) restricted++;
    }
    if (e->kind == EV_REF || (e->kind == EV_STEP && e->a->tag == REF)) {
      Use *u = use+e->a->val;
      if (e->speculative) u->retries++;
      else if (e->kind == EV_REF) u->refs++;
      else u->unfolds++;
    }
  }
  if (!count[EV_DECLARE]) refuse(k,"REFUSE_EVIDENCE","incomplete derivation");
  printf("kernel=" PURVIEW_KERNEL_VERSION " transparent=all name=%s typed=%u comparisons=%u heads=%u "
         "substitutions=%u scoped=%u restricted=%u fallback=%u speculative=%u\n",
         k->defs[owner].name,count[EV_TYPED],count[EV_COMPARE],count[EV_HEAD],
         count[EV_SUBST],scoped,restricted,count[EV_FALLBACK],trials);
  for (size_t i = 0; i < k->done; i++) {
    Use u = use[i];
    if (!u.refs && !u.unfolds && !u.retries) continue;
    Definition d = k->defs[i];
    printf("ref %s value=",d.name);
    show(k,d.value.x);
    fputs(" type=",stdout);
    show(k,d.value.ty);
    printf(" uses=%u unfolds=%u speculative=%u\n",u.refs,u.unfolds,u.retries);
  }
}
