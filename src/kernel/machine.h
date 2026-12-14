#ifndef PURVIEW_MACHINE_H
#define PURVIEW_MACHINE_H

#include <stddef.h>
#include <stdint.h>

/* Scalar evaluator only. No external plan loader. */
enum { M_STEPS = 256, M_INPUTS = 8, M_BYTES = 8*M_INPUTS };
enum { M_WORD, M_BOOL, M_UNIT, M_INDEX, M_MAYBE };
enum {
  M_ARG, M_NUM, M_FLAG, M_STAR, M_INDEX_LIT, M_VALUE, M_NONE, M_SOME, M_IF,
  M_ADD, M_MUL, M_SUB, M_LE, M_EQ, M_TRY_ADD, M_TRY_MUL, M_DIV, M_MOD
};
typedef struct { unsigned kind; uint64_t hi; } MType;
typedef struct { unsigned op, x, y, z; uint64_t imm; } Step;
typedef struct Plan {
  unsigned inputs, count;
  MType arg[M_INPUTS], result;
  Step code[M_STEPS];
} Plan;

typedef struct { uint64_t n; unsigned some; } Value;
typedef struct {
  uint64_t arg[M_INPUTS];
  Value reg[M_STEPS];
  uint8_t output[10];
  unsigned written;
} Frame;
typedef struct {
  unsigned instructions, input_bytes, output_bytes;
  size_t frame_bytes;
} Certificate;

/* NULL means success. The caller owns distinct, correctly aligned buffers.
   machine_run always validates the current plan before executing it. */
const char *inspect_plan(const Plan *p, Certificate *cert);
const char *machine_run(const Plan *p, Frame *f, size_t capacity,
                        unsigned frames, unsigned steps,
                        const uint8_t *input, size_t len);
#endif
