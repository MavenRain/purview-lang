#include "models.h"

static int transaction_tests(void);

void updates(void) {
  CHECK(transaction_tests() > 0);
}

/* Symbolic identities stand for complete immutable records. No hashes,
   compiler or persistent storage are used by this transaction model. */
typedef enum { NAT, FLAG } Type;
typedef enum { LITERAL, SUM, BOOLEAN } Syntax;
typedef struct { Syntax tag; int x, y; } Body;
typedef struct {
  int generation;
  Body price;
  Type inferred, caller, transitive;
  int ordinary_ref, indirect_ref, conversion_ref, proof_ref;
  int required_value, proof_value;
} Snapshot;

typedef struct {
  int checks, rewrites, conversions, tests, contracts, proofs;
} Work;
typedef struct {
  int mask;
  Type caller, indirect;
  int expected_index, claim;
} Replacements;
typedef enum {
  ACCEPTED, STALE, MISSING_EDIT, WRONG_TYPE, BAD_CONVERSION,
  BAD_TEST, BAD_CONTRACT, BAD_PROOF, NO_TRACE
} Outcome;

static Type infer(Body b) { return b.tag == BOOLEAN ? FLAG : NAT; }
static int reduce(Body b) { return b.tag == SUM ? b.x + b.y : b.x; }

static int index_of(Body b) {
  int v = reduce(b);
  return v < 19 ? v : 19;
}

static int consistent(Snapshot s) {
  return s.inferred == infer(s.price) && s.caller == s.inferred &&
         s.transitive == s.caller && s.required_value == index_of(s.price) &&
         s.proof_value == reduce(s.price) && s.ordinary_ref == s.generation && s.indirect_ref == s.generation &&
         s.conversion_ref == s.generation && s.proof_ref == s.generation;
}

/* Four dependents: an ordinary caller, its caller, a conversion at an
   index, and a reflexivity proof. Rebinding is private until publish. */
static Outcome propose(Snapshot old, Body b, Replacements edits,
                       int trace, Work *work, Snapshot *out) {
  Snapshot tmp = old;
  tmp.generation++;
  tmp.price = b;
  tmp.inferred = infer(b);
  if (tmp.inferred != old.inferred) {
    if (edits.mask != 15) return MISSING_EDIT;
    work->checks++;
    if (edits.caller != tmp.inferred) return WRONG_TYPE;
    work->checks++;
    if (edits.indirect != edits.caller) return WRONG_TYPE;
    tmp.caller = edits.caller;
    tmp.transitive = edits.indirect;
  } else if (!trace) return NO_TRACE;
  tmp.ordinary_ref = tmp.conversion_ref = tmp.proof_ref = tmp.generation;
  tmp.indirect_ref = tmp.generation;
  work->rewrites += 4;
  int value = reduce(tmp.price);
  work->conversions++;
  if (tmp.inferred != old.inferred) {
    work->checks++;
    tmp.required_value = edits.expected_index;
  }
  if (tmp.required_value != index_of(tmp.price)) return BAD_CONVERSION;
  work->tests++;
  if (value == 42) return BAD_TEST;
  work->contracts++;
  if (value > 99) return BAD_CONTRACT;
  work->proofs++;
  if (tmp.inferred != old.inferred) {
    work->checks++;
    tmp.proof_value = edits.claim;
  }
  if (tmp.proof_value != value) return BAD_PROOF;
  *out = tmp;
  return ACCEPTED;
}

static Outcome publish(Snapshot *head, Snapshot old, Snapshot candidate) {
  if (head->generation != old.generation) return STALE;
  CHECK(candidate.generation == old.generation + 1);
  CHECK(consistent(candidate));
  *head = candidate;
  return ACCEPTED;
}

static int transaction_tests(void) {
  Snapshot head = {1,{LITERAL,19,0}, NAT,NAT,NAT, 1,1,1,1,19,19};
  Snapshot held = head, out = head, next = head;
  Work w = {0};
  Replacements none = {0}, all = {15, FLAG, FLAG, 1, 1};
  CHECK(consistent(held));
  CHECK(propose(head,(Body){LITERAL,20,0},none,1,&w,&out) == BAD_PROOF);
  CHECK(w.checks == 0 && w.rewrites == 4 && w.conversions == 1);
  CHECK(w.tests == 1 && w.contracts == 1 && w.proofs == 1);
  CHECK(out.generation == 1 && consistent(out));
  CHECK(propose(head,(Body){LITERAL,18,0},none,1,&w,&out) == BAD_CONVERSION);
  CHECK(propose(head,(Body){LITERAL,42,0},none,1,&w,&out) == BAD_TEST);
  CHECK(propose(head,(Body){LITERAL,100,0},none,1,&w,&out) == BAD_CONTRACT);
  CHECK(propose(head,(Body){SUM,10,9},none,0,&w,&out) == NO_TRACE);
  CHECK(w.checks == 0 && out.generation == 1 && consistent(out));

  w = (Work){0};
  CHECK(propose(head,(Body){SUM,10,9},none,1,&w,&out) == ACCEPTED);
  CHECK(w.checks == 0 && w.rewrites == 4 && w.proofs == 1 && w.conversions == 1);
  CHECK(out.price.tag == SUM && head.price.tag == LITERAL && consistent(out));
  Body changed = {BOOLEAN,1,0};
  /* Replacing all four terms must not silently change a bad claim. */
  Replacements repl = all;
  repl.expected_index = 0;
  CHECK(propose(head,changed,repl,1,&w,&next) == BAD_CONVERSION);
  repl = all;
  repl.claim = 0;
  CHECK(propose(head,changed,repl,1,&w,&next) == BAD_PROOF);
  repl.expected_index = 0;
  CHECK(propose(head,(Body){BOOLEAN,0,0},repl,1,&w,&next) == ACCEPTED);
  CHECK(next.required_value == 0 && next.proof_value == 0 && consistent(next));
  next = head;
  for (int mask = 0; mask < 15; mask++) {
    repl = all;
    repl.mask = mask;
    CHECK(propose(head,changed,repl,1,&w,&next) == MISSING_EDIT);
  }
  repl = all;
  repl.indirect = NAT;
  CHECK(propose(head,changed,repl,1,&w,&next) == WRONG_TYPE);
  CHECK(next.generation == 1 && consistent(next));
  w = (Work){0};
  CHECK(propose(head,changed,all,1,&w,&next) == ACCEPTED);
  CHECK(w.checks == 4 && w.conversions == 1 && w.proofs == 1);
  CHECK(publish(&head,held,out) == ACCEPTED);
  CHECK(publish(&head,held,next) == STALE && head.inferred == NAT);
  Snapshot before = head;
  CHECK(propose(before,changed,all,1,&w,&next) == ACCEPTED);
  CHECK(publish(&head,before,next) == ACCEPTED && head.inferred == FLAG);
  CHECK(consistent(head) && consistent(before) && consistent(held));
  CHECK(held.generation == 1 && before.generation == 2 && head.generation == 3);
  puts("updates: same type checks=0 rewrites=4, replay blocks 20, inferred change checks=4");
  puts("updates: 15 incomplete closures, wrong type, missing evidence and stale publish refused");
  return head.generation;
}
