#ifndef PURVIEW_BYTE_MACHINE_H
#define PURVIEW_BYTE_MACHINE_H

#include "target/byte.h"

/* The fixed Wasm profile has i32 parameters and at most one i32 result.
   Locals and the operand stack can also carry i64. Branches target void
   blocks and zero-input loops. A page loop can leave one i32 at its
   end. Each direct call gets its own bounded frame. */
enum { BC_FUNCTIONS=32, BC_TYPES=16, BC_LOCALS=128, BC_STACK=64,
       BC_LABELS=64, BC_CODE=8192, BC_PAGE=65536, BC_STEPS=134217728,
       PAGE_FUNCTIONS=84, PAGE_CODE=12700, CALL_WORDS=(PAGE_FUNCTIONS+31)/32 };
typedef struct { unsigned pc, args, result, locals; uint32_t calls[CALL_WORDS]; } BCFunction;
typedef struct { unsigned op, arg; uint64_t value; } BCOp;
typedef struct {
  unsigned pc, sp, fn;
  uint64_t local[BC_LOCALS], stack[BC_STACK];
} BCFrame;
typedef struct {
  BCFunction fn[PAGE_FUNCTIONS];
  BCOp code[PAGE_CODE];
  unsigned count, size, functions;
  uint8_t data[BYTE_AT-BYTE_STACK];
  BCFrame frame[BC_FUNCTIONS];
  unsigned global;
  uint8_t page[BC_PAGE], reference[BYTE_OUT];
} ByteMachine;

int byte_decode(ByteMachine *m,const uint8_t *data,size_t n,unsigned selector);
int page_decode(ByteMachine *m,const uint8_t *data,size_t n,unsigned selector);
unsigned byte_execute(ByteMachine *m,const uint8_t *input,unsigned n);

#endif
