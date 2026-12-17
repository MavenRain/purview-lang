#ifndef PURVIEW_TEST_EVM_ENGINE_H
#define PURVIEW_TEST_EVM_ENGINE_H
#include <stddef.h>
#include <stdint.h>

/* Run geth locally. No JSON-RPC, account keys or transactions. */
typedef struct Geth Geth;
Geth *geth_open(const char *name,const uint8_t *image,size_t len,uint64_t create,uint64_t gas);
void geth_compare(Geth *g,const uint8_t *in,size_t n,const uint8_t *out,size_t m,uint64_t used);
void geth_close(Geth *g);
void geth_controls(void);
#endif
