#ifndef PURVIEW_KERNEL_H
#define PURVIEW_KERNEL_H

#define PURVIEW_KERNEL_VERSION "s8-v6"

#include <setjmp.h>
#include "front/parser.h"
#include "kernel/dim.h"

enum {
  VAR, PVAR, DVAR, REF, UNIV, PI, SIG, LAM, APP, PATH, ABS, AT,
  INTERVAL, SHAPE, END, MEET, JOIN, GRAPH,
  NAT, NUM, UNIT, STAR, FLAG, BIT, PROD, SUM, OPTION, PAIR, PACK,
  FST, SND, WIT, PAY, INL, INR, NONE, SOME, IF, EITHER, OPT,
  FIN, FIN_LIT, FIN_VAL, MAP, NONZERO, FIT_ADD, FIT_MUL, FIT,
  ADD, MUL, SUB, LE, EQ, TRY_ADD, TRY_MUL, TRY_DIV, TRY_MOD,
  BOTTOM, TOP, P0, P1, D0, D1, AND, OR, NO_ARMS, ARM, HCOMP, TRANSP,
  GLUE, VIA, INTRO, UNGLUE,
  COEQ, CLASS_OF, LINK, COEQ_IND, TRUNC, INC, SQUASH, TRUNC_IND,
  SET_TRUNC, SET_INC, SQUASH2, SET_IND,
  LIST, NIL, CONS, LIST_IND,
  CASE_IND,
  FREE_TREE, LEAF, FORK, FREE_IND,
  BYTE_RUN, PAGE_RUN,
  TAG_COUNT
};

typedef struct Node N;
struct Node {
  int tag, count;
  unsigned id, external;
  uint64_t val, fp;
  const Dir *map;
  N *a[];
};
typedef struct Local Local;
struct Local {
  const char *name;
  N *var, *dom;
  Local *prev;
  int hidden;
};

enum { DIR_MAX_STACK = 8 };
typedef struct { N *var; int dim, shift; } DirBlock;

typedef struct {
  Local *locals;
  Cell face;
  int paths, directed; /* -1 means no directed block */
  int dir_depth, dir_bits; /* conversion-only stacked directed blocks */
  DirBlock dirs[DIR_MAX_STACK];
} Context;
typedef struct { N *x, *ty; } Judgement;
typedef struct { const char *name; Judgement value; } Definition;

/* Immutable premises for one checked environment. Node addresses and
   definition slots are local to this run. They are not durable hashes. */
enum {
  EV_TYPED, EV_REF, EV_LOCAL, EV_DECLARE, EV_HEAD, EV_STEP, EV_COMPARE,
  EV_REQUIRE, EV_SUBST, EV_BIND, EV_UNIVERSE, EV_INDEX, EV_FIT, EV_ERASE,
  EV_FACE, EV_FORCE, EV_FALLBACK, EV_PROFILE, EV_BATCH, EV_THIN,
  EV_OVERLAP, EV_COVER, EV_KINDS
};
/* Include the unreduced subject of a type formation judgement. */
enum { TYPE_INPUT = 256 };
typedef struct Event Event;
struct Event {
  Event *prev;
  size_t owner;
  const Term *site;
  const char *rule;
  Context ctx;
  N *ty, *a, *b;
  unsigned depth, kind, mode, speculative, computed;
};

typedef struct {
  Arena arena;
  Diag diag;
  jmp_buf *abort;
  const char *file, *name;
  const Term *site;
  Context ctx;
  char different[100];
  unsigned fuel, depth, serial;
  /* Arena scratch for one proof graph at a time. */
  unsigned *proof_index;
  size_t proof_capacity;
  unsigned computing, ordinary;
  DeclList decls;
  Definition *defs;
  size_t done;
  size_t owner;
  Event *trace;
  const struct Plan *admitted;
} Kernel;

/* The upper sort classifies external judgements over dimensions.
   No term in the language denotes it. */
enum { EXTERNAL = 3, MAX_DEPTH = 384, MAX_ARGS = 12 };
void refuse(Kernel *k, const char *code, const char *why);
void enter_kernel(Kernel *k);
void leave_kernel(Kernel *k);
void *allocate(Kernel *k, size_t bytes);
N *node(Kernel *k, int tag, int count, ...);
N *reserve_node(Kernel *k, int tag, int count);
N *literal(Kernel *k, int tag, uint64_t val);
N *universe(Kernel *k, int level);
N *bind(Kernel *k, int tag, N *dom, N *x, N *body);
int variable_sort(int domain);
N *arrow(Kernel *k, N *dom, N *cod);
N *app_typed(Kernel *k, N *f, N *a, N *dom);
N *open_body(Kernel *k, N *binder, N *a);
N *open_many(Kernel *k, N *fn, N *const *args, int n);
int enter_independent(Kernel *k, N *type, N *left, N *right);
void independent_block(Kernel *k, N *type, N *left, N *right);
int mentions(Kernel *k, N *term, N *v);
int same_structure(Kernel *k, N *x, N *y);
N *push(Kernel *k, const char *name, N *dom);
Local *lookup(Kernel *k, const char *name);
const char *tag_name(int tag);
N *whnf(Kernel *k, N *x);
N *presentation(Kernel *k, N *x);
int same(Kernel *k, N *ty, N *a, N *b);
void demand(Kernel *k, N *ty, N *a, N *b, const char *code);
Cover *path_nf(Kernel *k, N *x);
Dir *dir_nf_in(Kernel *k, N *x, N **owner, int *shift);
int path_end(Kernel *k, N *x);
N *at_path(Kernel *k, N *p, N *i, N *type);
N *constant_line(Kernel *k, N *x);
Cover *face_nf(Kernel *k, N *f);
N *cell_guard(Kernel *k, Cell cell);
Cover *extent(Kernel *k, N *sys);
N *forced_arm(Kernel *k, N *sys);
int compatible(Kernel *k, N *a, N *b);
N *kan_step(Kernel *k, N *x);
N *equiv_type(Kernel *k, N *a, N *b);
int glue_equal(Kernel *k, N *type, N *x, N *y);
N *hit_step(Kernel *k, N *call);
int hit_equal(Kernel *k, N *a, N *b);
Judgement hit(Kernel *k, int op, const Term **a);
N *motive(Kernel *k, const Term *t, N *dom);
N *case_branch(Kernel *k, N *type, N *family, int right);
N *free_branch(Kernel *k, N *tree, N *family, int fork);
N *check(Kernel *k, const Term *t, N *ty);
Judgement infer(Kernel *k, const Term *t);
N *type_term(Kernel *k, const Term *t, int *level);
void program(Kernel *k);
void check_declaration(Kernel *k, size_t index);
int protected_name(const char *name);
Event *record(Kernel *k, unsigned kind, N *ty, N *a, N *b, unsigned mode);
void report_evidence(Kernel *k, size_t owner);
void profile(Kernel *k, Judgement entry, const char *cmd, int argc, char **argv);

#endif
