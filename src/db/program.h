#ifndef PURVIEW_PROGRAM_H
#define PURVIEW_PROGRAM_H

#include "db/store.h"

int checked_law(Kernel *k, N *head);

enum { MAX_BINDINGS=512, MAX_NAME=63, MAX_FILE=1023, MAX_TX=64 };
enum { MAX_CHAIN=MAX_BINDINGS*(MAX_NAME+4)+1 };
enum { READY, RECORDS_WRITTEN, NAMES_WRITTEN, EVIDENCE_WRITTEN, EDGES_WRITTEN,
       HISTORY_WRITTEN, ROOT_WRITTEN, COMMITTED };

typedef struct {
  Kernel kernel;
  Profile profile;
  Record *types, *defs;
  Proof *proofs;
  unsigned char *edges;
  Hash stamp;
} Library;

typedef struct {
  const char *path, *verb, *a, *b;
  const char *tx;       /* Optional caller-chosen transaction ID. */
  const char *text;     /* An in-memory submission, or read file a. */
  int argc;
  const char **args;
  void (*observe)(void *, Db *, int);
  void *context;
} Request;

typedef struct {
  Snapshot snapshot;
  Stats stats;
  char tx[MAX_TX+1], code[64], message[MAX_CHAIN+MAX_FILE+2048];
  unsigned long long vm_steps;
} Report;

int library_init(Library *lib, FILE *err);
void library_release(Library *lib);
int db_execute(Library *lib, const Request *request, Report *report, FILE *out);
int database_cli(int argc, char **argv);

#endif
