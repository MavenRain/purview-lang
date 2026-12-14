/* Inspect the retained premises, not the CLI projection. */
#include <stdio.h>
#include <string.h>
#include "kernel/kernel.h"

#define REQUIRE(p) do { if (!(p)) { fprintf(stderr,"evidence:%d: %s\n",__LINE__,#p); return 1; } } while (0)
static int audit(Kernel *k) {
  int implicit = 0, old = 0, binder = 0, raw = 0, face = 0, map = 0, meet = 0;
  int recovery = 0, proof = 0, unresolved = 0, erased = 0, index = 0;
  unsigned declarations = 0, simultaneous = 0;
  for (Event *e = k->trace; e; e = e->prev) {
    REQUIRE(e->site && e->site->line > 0 && e->site->col > 0);
    REQUIRE(e->site->end_line > e->site->line ||
            (e->site->end_line == e->site->line && e->site->end_col > e->site->col));
    REQUIRE(e->owner < k->done);
    const char *name = k->defs[e->owner].name;
    if (e->kind == EV_DECLARE) {
      declarations++;
      REQUIRE(e->a == k->defs[e->owner].value.x && e->ty == k->defs[e->owner].value.ty);
    }
    if (e->kind == EV_REF) {
      REQUIRE(e->a->tag == REF && e->a->val < e->owner);
      REQUIRE(e->b == k->defs[e->a->val].value.x && e->ty == k->defs[e->a->val].value.ty);
      if (!strcmp(name,"choose") && !strcmp(k->defs[e->a->val].name,"next")) unresolved++;
    }
    if (e->kind == EV_HEAD && !strcmp(name,"tagged") && e->a->tag == REF &&
        e->a->val == 0 && e->b->tag == NUM && e->b->val == 19) old++;
    if (e->kind == EV_COMPARE && !strcmp(name,"tagged") &&
        e->a->tag == FIN && e->b->tag == FIN &&
        e->a->a[0]->tag == NUM && e->b->a[0]->tag == REF) implicit++;
    if (e->kind == EV_COMPARE && !strcmp(name,"underneath") &&
        e->ctx.locals && e->ctx.locals->var->tag == VAR) {
      binder++;
      if (e->a->tag == SUB && e->a->a[1]->tag == REF &&
          e->b->tag == SUB && e->b->a[1]->tag == NUM && e->ty && e->ty->tag == NAT) raw++;
    }
    if (e->kind == EV_COMPARE && !strcmp(name,"diagonal") &&
        e->ctx.paths >= 1 && e->ctx.directed == 1 && e->ctx.face.zero && e->ctx.face.one)
      face++;
    if (e->kind == EV_SUBST && !strcmp(name,"used")) {
      if (e->a->a[0]->tag == SHAPE && e->b->tag == GRAPH) map++;
      if (e->a->a[0]->tag == INTERVAL && e->b->tag == MEET) meet++;
    }
    if (e->kind == EV_FALLBACK && !strcmp(name,"recovered")) recovery++;
    if (e->kind == EV_INDEX && !strcmp(name,"token")) index++;
    if (e->kind == EV_FIT && !strcmp(name,"erased") && e->a->tag == REF) proof++;
    if (e->kind == EV_ERASE && !strcmp(name,"answer") && e->a->tag == REF) erased++;
    if (e->kind == EV_BATCH && !strcmp(name,"turnLaw") && e->mode == 2) simultaneous++;
  }
  REQUIRE(declarations == k->done);
  REQUIRE(implicit && old && binder && raw && face && map && meet);
  REQUIRE(recovery == 1 && unresolved && proof && erased && index);
  REQUIRE(simultaneous);
  /* The same variable objects occur in domain and image. A sequential
     replacement that rewrites images would turn this swap into a diagonal. */
  N *turn = k->defs[k->done-2].value.x;
  REQUIRE(turn->tag == LAM && turn->a[2]->tag == LAM);
  N *args[] = {turn->a[2]->a[1],turn->a[1]};
  N *swapped = open_many(k,turn,args,2);
  REQUIRE(swapped->tag == PAIR && swapped->a[0] == args[0] && swapped->a[1] == args[1]);
  printf("evidence: %u definitions, captured raw comparisons, scope, support and obligations\n",declarations);
  return 0;
}

static int run(Kernel *k) {
  jmp_buf fail;
  k->abort = &fail;
  if (setjmp(fail)) return 1;
  char text[8192];
  k->file = "test/kernel/support.lang";
  FILE *f = fopen(k->file,"rb");
  REQUIRE(f);
  size_t len = fread(text,1,sizeof text,f);
  REQUIRE(len < sizeof text && !ferror(f) && !fclose(f));
  TokenList tokens;
  REQUIRE(lex_source(&k->arena,k->file,text,len,&tokens,&k->diag));
  REQUIRE(parse_source(&k->arena,k->file,ORIGIN_PROGRAM,&tokens,&k->decls,&k->diag));
  program(k);
  return audit(k);
}

int main(void) {
  Kernel k = {0};
  k.fuel = 4000000;
  arena_init(&k.arena,(size_t)256 << 20);
  int status = run(&k);
  if (k.diag.set) diag_print(&k.diag,stderr);
  arena_release(&k.arena);
  return status;
}
