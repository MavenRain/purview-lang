#ifndef PURVIEW_TARGET_BINARY_H
#define PURVIEW_TARGET_BINARY_H

#include "target/wasm.h"

/* The complete instruction alphabet for the Wasm v1 profile. */
enum {
  W_IF=0x04, W_END=0x0b, W_RETURN=0x0f, W_SELECT=0x1b,
  W_GET=0x20, W_SET=0x21, W_LOAD=0x31, W_STORE=0x3c,
  W_I32=0x41, W_I64=0x42, W_NE32=0x47, W_ZERO=0x50, W_EQ=0x51,
  W_NE=0x52, W_GT=0x56, W_LE=0x58, W_GE=0x5a, W_ADD=0x7c,
  W_SUB=0x7d, W_MUL=0x7e, W_DIV=0x80, W_REM=0x82, W_OR=0x84,
  W_SHL=0x86, W_SHR=0x88, W_EXTEND=0xad
};

/* Internal safety pass on the complete function body, including locals.
   Full module admission additionally requires the specified translation. */
int decode_body(const IR *ir, const uint8_t *bytes, size_t n,
                WasmFrame *frame, WasmCert *cert);

#endif
