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

/* Earlier, unrelated allocations must neither alter a proof's local IDs
   nor require a copy of the whole session index for every saved trace. */
static void repeat_traces(Profile *p) {
  static Kernel k;
  init(&k);
  MUST(full(&k,"def x := 19\ndef y := caseInd Flag (fun b => Nat) x 1 flagYes"));
  Record defs[2];
  Buffer before[2];
  Hash names[2];
  MUST(k.done==2);
  encode(&k,p,defs,names,before);
  jmp_buf failure;
  k.abort=&failure;
  if (setjmp(failure)) { diag_print(&k.diag,stderr); exit(1); }
  for (int i=0; i<16384; i++) (void)node(&k,UNIT,0);
  Proof proofs[]={collect_proof(&k,0),collect_proof(&k,1)};
  k.arena.limit_bytes=k.arena.used_bytes+(1u<<20);
  for (unsigned i=0; i<32; i++) {
    size_t j=i%2;
    Catalog c={&k,p,names,j};
    unsigned char edges[2]={0};
    Buffer b=save_proof(&c,j,proofs[j],names[j],edges);
    MUST(b.n==before[j].n && !memcmp(b.p,before[j].p,b.n));
    MUST(!j || (edges[0]&CALLS));
  }
  arena_release(&k.arena);
  puts("traces: 32 identical saves after 16384 unrelated nodes within 1 MiB");
}

/* Every entry starts with the same price definition. Compare both
   outcomes with a separate parse and check, including all active hashes. */
static void cell_replay(Profile *p) {
  const struct { const char *source, *code; } cases[]={
    {"def familyAt : Nat -> Type 0 := fun n => Free (Fin price) (fun c => Fin n) Nat\n"
     "def compareName : Path (Type 0) (familyAt price) (familyAt 19) := refl","TYPE_REFL"},
    {"def named : Unit -> Nat := fun u => price\n"
     "def familyAt : Nat -> Type 0 := fun n => Free (Fin price) (fun c => Fin n) Nat\n"
     "def compareCall : Path (Type 0) (familyAt (named unit)) (familyAt 19) := refl","TYPE_REFL"},
    {"def T := Free Flag (fun b => Fin price) Nat\n"
     "def x := fork T flagYes (fun (u : Fin 19) => leaf T (finValue u))","TYPE_MISMATCH"},
    {"def T := flagIf (natEq price 19) (Free Unit (fun b => Unit) Nat) Flag\n"
     "def l := leaf T 19","DB_TYPE_CHANGE"},
    {"def law : (C : Type 0) -> (B : C -> Type 0) -> "
     "Path (Free C B Nat) (leaf (Free C B Nat) price) (leaf (Free C B Nat) 19) :="
     " fun C B => refl","TYPE_REFL"},
    {"def T := Free (Fin price) (fun x => Unit) Nat\n"
     "def tree := fork T 18 (fun u => leaf T price)\n"
     "def law : Path Nat"
     " (freeInd T (fun x => Nat) (fun n => n) (fun b f ih => ih unit) tree) 19 := refl",
     "TYPE_REFL"},
    {"def T := Free (Fin price) (fun c => Unit) Nat\n"
     "def proof := freeInd T (fun x => Path Nat price 19)"
     " (fun n => refl) (fun c f ih => ih unit) (leaf T 0)","TYPE_REFL"},
    {"def T := Free Unit (fun b => Unit) (Fin price)\n"
     "def law : (t : T) -> Path Nat"
     " (freeInd T (fun x => Nat) (fun n => 0) (fun b f ih => price) t)"
     " (freeInd T (fun x => Nat) (fun n => 0) (fun b f ih => 19) t) := fun t => refl",
     "TYPE_REFL"},
    {"def T := Free Unit (fun b => Unit) (Fin price)\n"
     "def dead := freeInd T (fun t => Nat) (fun n => 0)"
     " (fun b f ih => natAdd price 18446744073709551596 fits) (leaf T 0)","REFUSE_TRAP"},
    {"def T := Free Unit (fun b => Fin price) Nat\n"
     "def mixed : (d : D 1) -> (i : I) -> T := fun d i => fork T unit (fun u =>"
     " leaf T (hcomp Nat (on (both (d1 d 0) (at0 i)) (fun r => price) emptySys) 19))",
     "HCOMP_CAP"}
  };
  for (size_t i=0; i<sizeof cases/sizeof *cases; i++) {
    compare(p,cases[i].source,"natAdd 10 9 fits",NULL);
    compare(p,cases[i].source,"20",cases[i].code);
  }
}

int main(void) {
  Kernel k;
  init(&k);
  jmp_buf failure;
  k.abort=&failure;
  if (setjmp(failure)) { diag_print(&k.diag,stderr); return 1; }
  Profile p;
  init_profile(&k,&p);
  repeat_traces(&p);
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
  const char *dependent[]={
    "def choice := caseInd Flag (fun b => Nat) 19 0 (natEq price 19)\n"
    "def law : Path Nat choice 19 := refl",
    "def proof := caseInd (Option Nat) (fun o => Path Nat (option 19 (fun n => price) o) 19)"
    " refl (fun n => refl) none",
    "def law : (s : Sum Unit Nat) -> Path Nat"
    " (caseInd (Sum Unit Nat) (fun t => Nat) (fun u => price) (fun n => n) s)"
    " (caseInd (Sum Unit Nat) (fun t => Nat) (fun u => 19) (fun n => n) s) := fun s => refl"
  };
  for (size_t i=0; i<sizeof dependent/sizeof *dependent; i++) {
    compare(&p,dependent[i],"natAdd 10 9 fits",NULL);
    compare(&p,dependent[i],"20","TYPE_REFL");
  }
  const char *alias=
    "def domain := flagIf (natEq price 19) (Option Nat) Flag\n"
    "def readCase : domain -> Nat := fun x => caseInd domain (fun t => Nat) 0 (fun n => n) x";
  compare(&p,alias,"natAdd 10 9 fits",NULL);
  compare(&p,alias,"20","DB_TYPE_CHANGE");
  puts("replay: 34 fresh comparisons across saved derivations, zero ordinary dependent checks");
  cell_replay(&p);
  puts("cells: 20 fresh comparisons across saved derivations, zero ordinary dependent checks");
  const char *bytes[]={
    "def law : Path (Option (List (Fin 256)))"
    " (byteRun (flagIf (natEq price 19) 0 1) nil) (byteRun 0 nil) := refl",
    "def data : List (Fin 256) := cons (flagIf (natEq price 19) 1 0) nil\n"
    "def law : Path (Option (List (Fin 256))) (byteRun 1 data) (byteRun 1 (cons 1 nil)) := refl",
    "def law : (xs : List (Fin 256)) -> Path (Option (List (Fin 256)))"
    " (byteRun (flagIf (natEq price 19) 2 3) xs) (byteRun 2 xs) := fun xs => refl",
    "def law : (i : Fin 17) -> Path (Option (List (Fin 256)))"
    " (byteRun i (cons (flagIf (natEq price 19) 7 8) nil)) (byteRun i (cons 7 nil)) := fun i => refl"
  };
  for (size_t i=0;i<sizeof bytes/sizeof *bytes;i++) {
    compare(&p,bytes[i],"natAdd 10 9 fits",NULL);
    compare(&p,bytes[i],"20","TYPE_REFL");
  }
  puts("bytes: 8 fresh comparisons across saved derivations, zero ordinary dependent checks");
  const char *pages[]={
    "def law : Path (Option (List (Fin 256)))"
    " (pageRun (flagIf (natEq price 19) 2 1) (cons 1 nil)) (some (cons 5 nil)) := refl",
    "def data : List (Fin 256) := cons (flagIf (natEq price 19) 1 0) nil\n"
    "def law : Path (Option (List (Fin 256))) (pageRun 2 data) (pageRun 2 (cons 1 nil)) := refl",
    "def law : (xs : List (Fin 256)) -> Path (Option (List (Fin 256)))"
    " (pageRun (flagIf (natEq price 19) 6 7) xs) (pageRun 6 xs) := fun xs => refl",
    "def law : (i : Fin 11) -> Path (Option (List (Fin 256)))"
    " (pageRun i (cons (flagIf (natEq price 19) 7 8) nil)) (pageRun i (cons 7 nil)) := fun i => refl"
  };
  for (size_t i=0;i<sizeof pages/sizeof *pages;i++) {
    compare(&p,pages[i],"natAdd 10 9 fits",NULL);
    compare(&p,pages[i],"20","TYPE_REFL");
  }
  puts("pages: 8 fresh comparisons across saved derivations, zero ordinary dependent checks");
  arena_release(&k.arena);
  return 0;
}
