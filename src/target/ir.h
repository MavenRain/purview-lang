#ifndef PURVIEW_TARGET_IR_H
#define PURVIEW_TARGET_IR_H

#include "db/record.h"
#include "kernel/machine.h"

/* The trust root is the entry selected after program(). No artifact
   supplies its own expected identity, plan or allowance. */
enum { IR_MAX_NAME=63, IR_MAX_BYTES=4096, IR_MAX_OUTPUT=10 };
/* Leave this much of either fixed reservation for the native execution
   loop. The host must establish the stack guarantee for its build. */
enum { EXECUTION_HEADROOM=1024 };
typedef struct {
  char name[IR_MAX_NAME+1];
  Hash rules, definition, type;
} EntryId;
typedef struct { uint64_t steps, frames, stack, bytes; } Budget;
typedef struct {
  EntryId entry;
  Plan plan;
  Certificate layout;
  Budget cost;
} IR;
typedef struct { size_t len; uint8_t bytes[IR_MAX_BYTES]; } IRImage;

IR *checked_entry(Kernel *k, size_t slot);
EntryId entry_identity(Kernel *k,size_t slot);
int add_charge(uint64_t *total, uint64_t count, uint64_t unit);
const char *reserve_budget(const Budget *need, const Budget *given);
const char *ir_init(IR *ir, const EntryId *id, const Plan *p);
const char *ir_check(const IR *ir);
const char *ir_encode(const IR *ir, IRImage *out);
const char *ir_decode(const IR *expected, const uint8_t *bytes, size_t len, IR *out);
const char *ir_run(const IR *ir, const Budget *budget, Frame *space, size_t cap,
                   const uint8_t *input, size_t len);

#endif
