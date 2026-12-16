#ifndef PURVIEW_BYTE_TARGET_H
#define PURVIEW_BYTE_TARGET_H

#include "target/ir.h"
#include "bytes/abi.h"

/* One fully applied byte primitive with one argument and no other
   demanded code. The static selector belongs to the checked definition. */
enum { BYTE_IR_SPACE=16384, BYTE_WASM_SPACE=524288, BYTE_MODULE=16384,
       PAGE_TEMPLATE=26729, PAGE_MODULE=PAGE_TEMPLATE+50+154+IR_MAX_NAME,
       BYTE_HOST_STACK=131072, BYTE_HOST_CODE=131072 };
typedef struct { EntryId entry; unsigned op,pages; Budget cost; } ByteIR;
typedef struct { size_t len; uint8_t bytes[PAGE_MODULE]; } ByteFile;
static inline size_t module_bound(const ByteIR *ir) {
  return ir && ir->pages==1?PAGE_MODULE:BYTE_MODULE;
}
int byte_candidate(Judgement j);
ByteIR *checked_bytes(Kernel *k,size_t slot);
const char *byte_init(ByteIR *ir,EntryId id,unsigned op);
const char *page_init(ByteIR *ir,EntryId id,unsigned op);
const char *byte_ir_encode(const ByteIR *ir,IRImage *image);
const char *byte_ir_decode(const ByteIR *expected,const uint8_t *data,size_t n,ByteIR *decoded);
const char *byte_eval(const ByteIR *ir,const Budget *b,const uint8_t *input,size_t n,
                      uint8_t *out,size_t cap,size_t *written);
const char *byte_ir_run(const ByteIR *ir,const Budget *b,void *space,size_t cap,
                        const uint8_t *input,size_t n,uint8_t *out,size_t outcap,size_t *written);

/* Supply BYTE_WASM_SPACE scratch bytes aligned to eight. Keep all
   typed metadata, data buffers and scratch in distinct live objects.
   Each call checks the scratch reservation before access. */
const char *byte_build(const ByteIR *ir,ByteFile *file,void *space,size_t cap,Budget *cost);
const char *byte_validate(const ByteIR *ir,const uint8_t *data,size_t n,
                          void *space,size_t cap,Budget *cost);
const char *byte_launch(const ByteIR *ir,const uint8_t *data,size_t size,const Budget *b,
                        void *space,size_t cap,const uint8_t *input,size_t n,
                        uint8_t *out,size_t outcap,size_t *written);
#endif
