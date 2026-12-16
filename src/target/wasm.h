#ifndef PURVIEW_TARGET_WASM_H
#define PURVIEW_TARGET_WASM_H

#include "target/ir.h"

/* One memory, one fixed signature run(i32 length) -> i32 written.
   All sizes here are profile limits, independent of the native ABI. */
enum {
  WASM_MAX_BYTES=32768, WASM_PAGE=65536, WASM_OUT=M_BYTES,
  WASM_LOCALS=1+M_INPUTS+2*M_STEPS, WASM_STACK=8, WASM_OPS=8192,
  WASM_LABELS=2
};
typedef struct { size_t len; uint8_t bytes[WASM_MAX_BYTES]; } WasmFile;
typedef struct { Budget cost; unsigned ops, locals, peak; } WasmCert;
typedef struct { uint64_t imm; unsigned op; } Instruction;
typedef struct {
  uint8_t memory[WASM_PAGE];
  uint64_t local[WASM_LOCALS], stack[WASM_STACK];
  Instruction code[WASM_OPS];
} WasmFrame;

/* Internal APIs. The caller owns distinct aligned objects of the stated
   capacities. Only the fresh checked IR is trusted. Scratch is written
   during validation. The result and its length change only on success. */
const char *wasm_build(const IR *ir, WasmFile *file, WasmFrame *scratch, WasmCert *cert);
const char *wasm_validate(const IR *ir, const uint8_t *bytes, size_t len,
                          WasmFrame *scratch, WasmCert *cert);
const char *wasm_launch(const IR *ir, const uint8_t *bytes, size_t len,
                        const Budget *budget, WasmFrame *frame, size_t capacity,
                        const uint8_t *input, size_t n, uint8_t *result,
                        size_t space, size_t *written);

#endif
