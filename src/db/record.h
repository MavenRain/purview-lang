#ifndef PURVIEW_RECORD_H
#define PURVIEW_RECORD_H

#include "kernel/kernel.h"
#include "db/poseidon2.h"

enum { REC_PRIMITIVE, REC_TYPE, REC_DEFINITION, MAX_RECORD = 8 << 20 };
typedef struct { unsigned char v[32]; } Hash;
typedef struct { unsigned char *bytes; size_t len; Hash hash; } Record;
typedef struct {
  P2Params params;
  Hash rules;
  Record prim[TAG_COUNT];
} Profile;
typedef struct {
  Kernel *k;
  Profile *profile;
  const Hash *names;
  size_t count;
} Catalog;

/* All buffers and returned records belong to the kernel arena. */
typedef struct { Kernel *k; unsigned char *p; size_t n, cap; } Buffer;
void put_bytes(Buffer *b, const void *v, size_t n);
void put_word(Buffer *b, uint64_t v, int width);
void set_word(unsigned char *p, uint64_t v, int width);
uint64_t get_word(const unsigned char *p, int width);
void hash_hex(Hash h, char out[65]);
int hash_equal(Hash a, Hash b);
void init_profile(Kernel *k, Profile *p);
Record type_record(Catalog *cat, N *type);
Record definition_record(Catalog *cat, size_t owner, Hash type);
int record_valid(Profile *p, const unsigned char *bytes, size_t n);
typedef int (*ReferenceCheck)(void *, const unsigned char *);
int validate_links(Profile *p, const unsigned char *bytes, size_t n, ReferenceCheck check, void *ctx);
int node_valid(int tag, int count, uint64_t val, const Dir *map);

#endif
