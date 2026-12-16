/* Checked launcher for the exact Wasm profile. All allocation and all
   possible refusals precede the call. The private instruction array is
   a decoding of the supplied module, never a public invocation handle. */
#include <string.h>
#include "target/binary.h"

static const char *admit_input(const IR *ir, const uint8_t *p, size_t n) {
  if (n!=ir->layout.input_bytes || (n && !p)) return "REFUSE_ENCODING";
  size_t pos=0;
  for (unsigned i=0;i<ir->plan.inputs;i++) {
    MType t=ir->plan.arg[i];
    if (t.kind==M_UNIT) continue;
    if (t.kind==M_BOOL) {
      if (p[pos++]>1) return "REFUSE_TAG";
    } else {
      uint64_t x=0;
      for (unsigned j=0;j<8;j++) x=(x<<8)|p[pos++];
      if (x>t.hi) return "REFUSE_INDEX";
    }
  }
  return pos==n ? NULL : "REFUSE_ENCODING";
}

/* decode_body checked every pop, push, byte address and local. The
   only branches are returns. i32 values here are length, zero base or
   predicates. All comparisons, shifts and division on i64 are unsigned. */
static size_t run_export(WasmFrame *f, const WasmCert *c, uint32_t n) {
  uint64_t *s=f->stack;
  unsigned sp=0;
  f->local[0]=n;
  for (unsigned i=1;i<c->locals;i++) f->local[i]=0;
  for (unsigned pc=0;pc<c->ops;pc++) {
    unsigned op=f->code[pc].op;
    uint64_t imm=f->code[pc].imm;
    uint64_t a,b;
    switch (op) {
    case W_GET: s[sp++]=f->local[imm]; break;
    case W_SET: f->local[imm]=s[--sp]; break;
    case W_I32: case W_I64: s[sp++]=imm; break;
    case W_LOAD: s[sp-1]=f->memory[s[sp-1]+imm]; break;
    case W_STORE:
      b=s[--sp];
      a=s[--sp];
      f->memory[a+imm]=(uint8_t)b;
      break;
    case W_ZERO: s[sp-1]=!s[sp-1]; break;
    case W_EXTEND: s[sp-1]=(uint32_t)s[sp-1]; break;
    case W_SELECT: {
      uint64_t test=s[--sp];
      b=s[--sp];
      if (!test) s[sp-1]=b;
      break;
    }
    case W_IF: if (s[--sp]) return (size_t)imm; break;
    case W_END: return (size_t)s[sp-1];
    case W_NE32: case W_EQ: case W_NE: case W_GT: case W_LE: case W_GE:
    case W_ADD: case W_SUB: case W_MUL: case W_DIV: case W_REM:
    case W_OR: case W_SHL: case W_SHR:
      b=s[--sp];
      a=s[sp-1];
      switch (op) {
      case W_NE32: s[sp-1]=(uint32_t)a!=(uint32_t)b; break;
      case W_NE: s[sp-1]=a!=b; break;
      case W_EQ: s[sp-1]=a==b; break;
      case W_GT: s[sp-1]=a>b; break;
      case W_LE: s[sp-1]=a<=b; break;
      case W_GE: s[sp-1]=a>=b; break;
      case W_ADD: s[sp-1]=a+b; break;
      case W_SUB: s[sp-1]=a-b; break;
      case W_MUL: s[sp-1]=a*b; break;
      case W_DIV: s[sp-1]=a/b; break;
      case W_REM: s[sp-1]=a%b; break;
      case W_OR: s[sp-1]=a|b; break;
      case W_SHL: s[sp-1]=a<<(b&63); break;
      case W_SHR: s[sp-1]=a>>(b&63); break;
      }
      break;
    }
  }
  return 0; /* Unreachable. The checked final instruction is end. */
}

const char *wasm_launch(const IR *ir, const uint8_t *bytes, size_t len,
                        const Budget *budget, WasmFrame *frame, size_t capacity,
                        const uint8_t *input, size_t n, uint8_t *result,
                        size_t space, size_t *written) {
  if (!frame || capacity<sizeof *frame || !written || !result) return "REFUSE_MEMORY";
  WasmCert cert;
  const char *error=wasm_validate(ir,bytes,len,frame,&cert);
  if (!error) error=reserve_budget(&cert.cost,budget);
  if (!error && space<ir->layout.output_bytes) return "REFUSE_MEMORY";
  if (!error) error=admit_input(ir,input,n);
  if (error) return error;
  /* Instantiate a zero page even in a recycled reservation. The
     export reads only the input span and overwrites its result. */
  memset(frame->memory,0,sizeof frame->memory);
  for (size_t i=0;i<n;i++) frame->memory[i]=input[i];
  size_t used=run_export(frame,&cert,(uint32_t)n);
  for (size_t i=0;i<used;i++) result[i]=frame->memory[WASM_OUT+i];
  *written=used;
  return NULL;
}
