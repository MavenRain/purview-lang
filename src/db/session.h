#ifndef PURVIEW_SESSION_H
#define PURVIEW_SESSION_H

#include "db/program.h"
#include "front/front.h"

typedef struct {
  const char *file;
  unsigned flags;
  Proof proof;
  Record def, type;
  Buffer trace;
  Hash state;
  int order, affected, ready, formed, type_changed;
  unsigned char old_edges[MAX_BINDINGS];
  unsigned char edges[MAX_BINDINGS];
} Binding;

typedef struct {
  Db db;
  Kernel kernel;
  Library *lib;
  const Request *request;
  Report *report;
  FILE *out;
  size_t prelude, previous, count;
  Snapshot base, next;
  Hash old[MAX_BINDINGS], hashes[MAX_BINDINGS];
  Binding slot[MAX_BINDINGS];
  int current, committing, change_origin;
  char chain[MAX_CHAIN];
} Session;

void parse_block(Kernel *k, DeclList *list, Origin origin, const char *text, size_t len);
int valid_name(Kernel *k, const char *name);
int resolve(Session *s, const char *name);
void focus(Session *s, int i);
void load_snapshot(Session *s);
void check_candidate(Session *s);
void publish(Session *s);
void rename_binding(Session *s);
void query_snapshot(Session *s);
void export_snapshot(Session *s);
void verify_snapshot(Session *s);
void check_obligations(Session *s, Binding *v, Judgement j);
Hash binding_state(Session *s, int slot, const char *name, Hash hash, unsigned flags,
                   const char *file, const unsigned char *seal);
void combine(Hash *root, Hash state);
int resolve_transaction(Session *s, const char *tx, Snapshot *published);
void check_prelude(Session *s);
void trace_chain(Session *s, int target);

#endif
