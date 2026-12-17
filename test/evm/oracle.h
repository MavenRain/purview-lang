#ifndef PURVIEW_TEST_EVM_ORACLE_H
#define PURVIEW_TEST_EVM_ORACLE_H
/* Keep the stand-alone Wasm and JS comparisons independent of geth. */
#ifdef TEST_EVM
#include "target/evm.h"
void oracle_entry(unsigned id,const IR *scalar,const ByteIR *packet,const IRImage *ir);
void oracle_case(unsigned id,const uint8_t *in,size_t n,const uint8_t *out,size_t m,
                 const char *refusal);
void oracle_end(unsigned entries,unsigned answers,unsigned errors);
#else
#define oracle_entry(id,s,p,i) ((void)0)
#define oracle_case(id,in,n,out,m,err) ((void)0)
#define oracle_end(e,n,r) ((void)0)
#endif
#endif
