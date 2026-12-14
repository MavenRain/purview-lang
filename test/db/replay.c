/* Replace definition zero, drop the old checker and reuse only the
   portable derivations. The independent side always checks fresh text. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "db/proof.h"

#define MUST(c) do { if (!(c)) { fprintf(stderr,"replay:%d: %s\n",__LINE__,#c); exit(1); } } while (0)
enum { MAX_TEST=20 };
static void init(Kernel *k) {
  memset(k,0,sizeof *k);
  arena_init(&k->arena,(size_t)256<<20);
  k->file="replay.lang";
  k->fuel=4000000;
}

static int full(Kernel *k, const char *src) {
  TokenList toks;
  jmp_buf failure;
  k->abort=&failure;
  if (setjmp(failure)) return 0;
  MUST(lex_source(&k->arena,k->file,src,strlen(src),&toks,&k->diag));
  MUST(parse_source(&k->arena,k->file,ORIGIN_PROGRAM,&toks,&k->decls,&k->diag));
  program(k);
  return 1;
}

static void encode(Kernel *k, Profile *p, Record *out, Hash *names, Buffer *proof) {
  jmp_buf failure;
  k->abort=&failure;
  if (setjmp(failure)) { diag_print(&k->diag,stderr); exit(1); }
  MUST(k->done<MAX_TEST);
  for (size_t i=0; i<k->done; i++) {
    Catalog c={k,p,names,i};
    Record t=type_record(&c,k->defs[i].value.ty);
    out[i]=definition_record(&c,i,t.hash);
    if (proof) {
      unsigned char edges[MAX_TEST]={0};
      Proof a=collect_proof(k,i);
      proof[i]=save_proof(&c,i,a,out[i].hash,edges);
    }
    names[i]=out[i].hash;
  }
}

static int replay_all(Kernel *k, Profile *p, Buffer *stored, Hash *original,
                      size_t n, Record *out, Stats *stats) {
  jmp_buf failure;
  k->abort=&failure;
  if (setjmp(failure)) return 0;
  Hash names[MAX_TEST];
  Definition *defs=allocate(k,n*sizeof *defs);
  *defs=k->defs[0];
  k->defs=defs;
  for (size_t i=0; i<n; i++) {
    unsigned char edges[MAX_TEST]={0};
    k->owner=i;
    Catalog c={k,p,names,i};
    Proof proof={0};
    if (i) {
      Catalog old={k,p,original,i};
      proof=load_proof(&old,i,original[i],stored[i].p,stored[i].n,edges);
      MUST(edges[0] || edges[i-1]);
      k->defs[i]=(Definition){"dependent",proof_value(proof)};
      k->name=k->defs[i].name;
      k->done=i+1;
      reuse_steps(k,proof);
    }
    Record t=type_record(&c,k->defs[i].value.ty);
    out[i]=definition_record(&c,i,t.hash);
    if (i) replay(k,proof,stats);
    names[i]=out[i].hash;
  }
  return 1;
}

static void compare(Profile *p, const char *deps, const char *edit, const char *rule) {
  char src[8192];
  Kernel old, replacement, fresh;
  init(&old);
  init(&replacement);
  init(&fresh);
  snprintf(src,sizeof src,"def price := 19\n%s",deps);
  if (!full(&old,src)) { diag_print(&old.diag,stderr); exit(1); }
  Record before[MAX_TEST], after[MAX_TEST], checked[MAX_TEST];
  Hash original[MAX_TEST], expected[MAX_TEST];
  Buffer proof[MAX_TEST];
  encode(&old,p,before,original,proof);
  size_t n=old.done;
  for (size_t i=1; i<n; i++) {
    unsigned char *copy=malloc(proof[i].n);
    MUST(copy);
    memcpy(copy,proof[i].p,proof[i].n);
    proof[i].p=copy;
  }
  arena_release(&old.arena);
  snprintf(src,sizeof src,"def price := %s\n",edit);
  MUST(full(&replacement,src));
  strcat(src,deps);
  Stats stats={0};
  int want=full(&fresh,src);
  int got=replay_all(&replacement,p,proof,original,n,after,&stats);
  if (want!=got || (rule && (!replacement.diag.set || strcmp(replacement.diag.code,rule)))) {
    fprintf(stderr,"case %s with %s: fresh=%d replay=%d\n",deps,edit,want,got);
    if (fresh.diag.set) diag_print(&fresh.diag,stderr);
    if (replacement.diag.set) diag_print(&replacement.diag,stderr);
    exit(1);
  }
  MUST(want==!rule && stats.ordinary==0 && replacement.ordinary==1);
  if (got) {
    if (!stats.replays) fprintf(stderr,"no comparisons in %s with edit %s, heads %u\n",deps,edit,stats.heads);
    MUST(stats.replays>0);
    encode(&fresh,p,checked,expected,NULL);
    for (size_t i=0; i<n; i++) MUST(hash_equal(after[i].hash,checked[i].hash));
  } else {
    MUST(replacement.site && replacement.site->line>=2);
    MUST(strstr(replacement.diag.msg,"expected") && strstr(replacement.diag.msg,"observed"));
  }
  for (size_t i=1; i<n; i++) free(proof[i].p);
  arena_release(&replacement.arena);
  arena_release(&fresh.arena);
}

int main(void) {
  Kernel k;
  init(&k);
  jmp_buf failure;
  k.abort=&failure;
  if (setjmp(failure)) { diag_print(&k.diag,stderr); return 1; }
  Profile p;
  init_profile(&k,&p);
  const char *cases[]={
    "def law : Path Nat price 19 := refl",
    "def from : Fin price := 7\ndef tagged : Fin 19 := from",
    "def law : (x : Nat) -> Path Nat (natSub x price) (natSub x 19) := fun x => refl",
    "def f : (i : I) -> Nat := fun i => hcomp Nat (on (at0 i) (fun j => price) emptySys) 19",
    "def bound : AddFits price 18446744073709551596 := fits\ndef used := natAdd price 18446744073709551596 bound",
    "def used := natAdd price 18446744073709551596 fits",
    "def product := natMul price 970881267037344821 fits",
    "def alias := price\ndef use : Path Nat alias 19 := refl",
    "def law : (d : D 1) -> (i : I) -> Nat := fun d i => hcomp Nat (on (both (d1 d 0) (at0 i)) (fun j => price) emptySys) 19",
    "def choose := flagIf (natEq price 19) 19 20\ndef law : Path Nat choose 19 := refl"
  };
  const char *codes[]={"TYPE_REFL","TYPE_MISMATCH","TYPE_REFL","HCOMP_CAP","REFUSE_TRAP",
                       "REFUSE_TRAP","REFUSE_TRAP","TYPE_REFL","HCOMP_CAP","TYPE_REFL"};
  for (size_t i=0; i<sizeof cases/sizeof *cases; i++) {
    compare(&p,cases[i],"natAdd 10 9 fits",NULL);
    compare(&p,cases[i],"20",codes[i]);
  }
  compare(&p,"def x : Fin price := 18","18","REFUSE_INDEX");
  compare(&p,"def x : Fin price := 18","20",NULL);
  compare(&p,"def out := natAdd price 1 fits","20",NULL);
  compare(&p,"def out := flagIf flagYes 42 price","20",NULL);
  compare(&p,"def f := fun (i : I) => price\ndef g := fun (j : I) => f (j /\\ j)","20",NULL);
  compare(&p,"def elem := option price (fun (x : Nat) => x) none","20",NULL);
  puts("replay: 26 fresh comparisons across saved derivations, zero ordinary dependent checks");
  arena_release(&k.arena);
  return 0;
}
