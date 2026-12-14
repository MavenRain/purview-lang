#ifndef PURVIEW_PROOF_H
#define PURVIEW_PROOF_H

#include "db/record.h"

enum { CALLS=1, SUPPORT=2, UNFOLDS=4, IN_TYPE=8, ALL_EDGES=15 };
enum { TEST=1, CONTRACT=2, PROOF=4 };
typedef struct {
  unsigned ordinary, dependent, rebindings, replays, heads, indexes, fits;
  unsigned tests, contracts, proofs;
} Stats;

typedef struct { Event **step; size_t count; } Proof;
Proof collect_proof(Kernel *k, size_t owner);
Judgement proof_value(Proof p);
void reuse_steps(Kernel *k, Proof p);
void proof_links(Catalog *cat, size_t owner, Proof proof, unsigned char *edges);
Buffer save_proof(Catalog *cat, size_t owner, Proof proof, Hash def, unsigned char *edges);
Proof load_proof(Catalog *cat, size_t owner, Hash def, const void *bytes, size_t len,
                 unsigned char *edges);
void replay(Kernel *k, Proof proof, Stats *stats);

#endif
