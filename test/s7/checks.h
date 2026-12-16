#ifndef PV_CHECKS_H
#define PV_CHECKS_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Independent data writer and operation numbering. */
enum {
  SHA, KECCAK, FORGET, PUBLISH, CANONICAL, ROOT, DELTA, CHANGES, REBASE,
  REPLACE, APPLY, MASK, LOGICAL, STORAGE, EXTERIOR, PREFIX, LOOKUP, OPERATIONS
};
enum { ETH=0, MERKLE=1, DATA_MAX=8192, ROW_MAX=16, VALUE_MAX=2048 };
typedef struct { uint8_t p[10000]; unsigned n; } V;
#define CHECK(x) do { if (!(x)) { \
  fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); \
} } while (0)
void reference_sha(const uint8_t *,unsigned,uint8_t *);
void reference_keccak(const uint8_t *,unsigned,uint8_t *);
void reference_root(unsigned,const V *,const V *,unsigned,V *);
void reference_pair(unsigned,const V *,const V *,V *);
void compare(unsigned op,const V *input,const V *expected,int line);
#define OK(op,input,expected) compare(op,&(input),&(expected),__LINE__)
#define BAD(op,input) compare(op,&(input),NULL,__LINE__)
void data_cases(void);
void model_cases(void);
void ethereum_cases(void);

#endif
