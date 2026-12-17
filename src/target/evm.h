#ifndef PURVIEW_TARGET_EVM_H
#define PURVIEW_TARGET_EVM_H

#include "target/byte.h"

/* One checked entry and one versioned, legacy Cancun creation image.
   Only freshly checked source may supply the expected entry. */
enum { EVM_CODE=24576, EVM_INIT=49152, EVM_HEAD=10, EVM_META=64,
       EVM_WORDS=1024, EVM_DEPTH=1024, EVM_MEMORY=16384, EVM_SPACE=131072,
       EVM_HOST_STACK=262144, EVM_HOST_CODE=262144 };
typedef struct { const IR *scalar; const ByteIR *packet; } EvmEntry;
typedef struct { uint64_t gas; unsigned peak,memory,ops; } EvmMeasure;
typedef struct {
  EvmMeasure vm;
  Budget host;
  unsigned input,output,depth,body,runtime;
  uint64_t call,create,deploy;
} EvmCert;
typedef struct { EvmCert cert; size_t len; uint8_t bytes[EVM_HEAD+EVM_CODE]; } EvmFile;
typedef struct { Budget host; uint64_t gas; unsigned depth; } EvmPermit;

/* Creation suffix after PUSH2 length: DUP1, PUSH1 10, PUSH0, CODECOPY,
   PUSH0, RETURN. evm_build writes it and evm_creation checks it. */
extern const uint8_t evm_creation_tail[7];

/* Zero-value STATICCALL. Prefix excludes the access and incremental
   memory charges. Paid is the byte extent already paid for. Depth is
   the number of available frames starting with the child. */
typedef struct {
  uint64_t available,prefix,paid,inAt,inSize,outAt,outSize,tail;
  unsigned warm,depth;
} EvmCaller;
int evm_sizes(size_t runtime,size_t init);
int evm_affords(uint64_t need,uint64_t supplied,uint64_t remaining);
int evm_memory(uint64_t at,uint64_t n,uint64_t *cost);
int evm_forward(uint64_t gas,unsigned depth,const EvmCaller *caller);
int evm_creation(const uint8_t *init,size_t n,uint64_t *frame,uint64_t *total);
int evm_analyze(const uint8_t *body,size_t n,EvmMeasure *measured);
const char *evm_build(EvmEntry entry,EvmFile *out);
const char *evm_validate(EvmEntry entry,const uint8_t *data,size_t n,EvmCert *cert);

/* Disjoint live objects. Reserve EVM_SPACE bytes of eight-byte aligned
   private scratch and the complete output bound, even for none. */
const char *evm_launch(EvmEntry entry,const uint8_t *data,size_t n,const EvmPermit *given,
                       void *work,size_t capacity,const uint8_t *input,size_t size,
                       uint8_t *output,size_t room,size_t *written);
uint64_t evm_spent(const void *work);
#endif
