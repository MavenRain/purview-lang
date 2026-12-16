/* Validate the bytes of the function body independently of instruction
   selection. Decode only this straight-line subset with early exits.
   Other legal Wasm programs are outside the profile. */
#include "target/binary.h"

typedef struct { const uint8_t *p; size_t left; } Reader;

static int take(Reader *r, unsigned expected) {
  if (!r->left || *r->p!=expected) return 0;
  r->p++;
  r->left--;
  return 1;
}

/* A width check before the shift, proper extension in the last group
   and no redundant group. The signed result is a word of bits. */
static int number(Reader *r, unsigned width, int sign, uint64_t *out) {
  uint64_t x=0;
  unsigned prior=0;
  for (unsigned shift=0;shift<width;shift+=7) {
    if (!r->left) return 0;
    unsigned byte=*r->p++, group=byte&127, bits=width-shift;
    r->left--;
    int negative=sign && (group&64);
    if (bits<7) {
      unsigned extra=127u<<bits & 127u;
      if ((group&extra)!=(negative ? extra : 0)) return 0;
      if (sign && !!(group&(1u<<(bits-1)))!=negative) return 0;
    }
    x|=(uint64_t)group<<shift;
    if (!(byte&128)) {
      if (shift && ((!group && (!sign || !(prior&64))) ||
                    (sign && group==127 && (prior&64)))) return 0;
      if (negative && shift+7<64) x|=UINT64_MAX<<(shift+7);
      *out=width==32 ? (uint32_t)x : x;
      return 1;
    }
    prior=group;
  }
  return 0;
}

/* loc identifies a direct read of an i64 local. test identifies the
   local tested by i64.eqz. All writes must start a fresh stack. */
typedef struct { unsigned width, loc, test, zero, nonzero; } Fact;
typedef struct {
  Fact item[WASM_STACK];
  unsigned height, peak;
} Stack;

static int push_fact(Stack *s, Fact v) {
  if (s->height==WASM_STACK) return 0;
  s->item[s->height++]=v;
  if (s->peak<s->height) s->peak=s->height;
  return 1;
}

static int pop_fact(Stack *s, unsigned width, Fact *v) {
  if (!s->height) return 0;
  *v=s->item[--s->height];
  return v->width==width;
}

static int space(const IR *ir, WasmCert *c) {
  /* 208 KiB covers one entire decoded program, the page, locals,
     operands and fixed interpreter state. A fresh instance can zero
     the whole page. Count input validation and the two host copies. */
  Budget b={1,1,c->locals,208*1024};
  if (sizeof(WasmFrame)>b.bytes-EXECUTION_HEADROOM ||
      !add_charge(&b.stack,c->peak,1) ||
      !add_charge(&b.stack,WASM_LABELS,1) ||
      !add_charge(&b.bytes,ir->layout.input_bytes,1) ||
      !add_charge(&b.bytes,ir->layout.output_bytes,1) ||
      !add_charge(&b.steps,WASM_PAGE,1) ||
      !add_charge(&b.steps,ir->plan.inputs,1) ||
      !add_charge(&b.steps,ir->layout.input_bytes,2) ||
      !add_charge(&b.steps,ir->layout.output_bytes,1) ||
      !add_charge(&b.steps,c->locals,1) ||
      !add_charge(&b.steps,c->ops,1)) return 0;
  c->cost=b;
  return 1;
}

int decode_body(const IR *ir, const uint8_t *bytes, size_t n,
                WasmFrame *frame, WasmCert *cert) {
  if (!bytes || n>WASM_MAX_BYTES || !frame || !cert || ir_check(ir)) return 0;
  Reader r={bytes,n};
  WasmCert c={0};
  Stack s={0};
  uint64_t locals=ir->plan.inputs, count;
  if (!add_charge(&locals,ir->plan.count,2) || locals>=WASM_LOCALS ||
      !take(&r,1) || !number(&r,32,0,&count) || count!=locals ||
      !take(&r,0x7e)) return 0;
  c.locals=1+(unsigned)locals;
  unsigned pc=0;
  while (r.left && c.ops<WASM_OPS) {
    Instruction *ins=&frame->code[pc++];
    unsigned op=*r.p++;
    r.left--;
    c.ops++;
    uint64_t x=0;
    Fact a,b,cond,v={.width=64};
    switch (op) {
    case W_I32: case W_I64:
      v.width=op==W_I32 ? 32 : 64;
      if (!number(&r,v.width,1,&x)) return 0;
      v.zero=x==0;
      v.nonzero=x!=0;
      if (!push_fact(&s,v)) return 0;
      break;
    case W_GET:
      if (!number(&r,32,0,&x) || x>=c.locals) return 0;
      v.width=x ? 64 : 32;
      v.loc=(unsigned)x;
      if (!push_fact(&s,v)) return 0;
      break;
    case W_SET:
      if (!number(&r,32,0,&x) || !x || x>=c.locals ||
          !pop_fact(&s,64,&a) || s.height) return 0;
      break;
    case W_LOAD: case W_STORE:
      if (!take(&r,0) || !number(&r,32,0,&x)) return 0;
      if (op==W_STORE && !pop_fact(&s,64,&b)) return 0;
      if (!pop_fact(&s,32,&a) || !a.zero || x>=WASM_PAGE) return 0;
      if (op==W_LOAD) {
        if (x>=ir->layout.input_bytes || !push_fact(&s,v)) return 0;
      } else if (x<WASM_OUT || x-WASM_OUT>=ir->layout.output_bytes) return 0;
      break;
    case W_ZERO:
      if (!pop_fact(&s,64,&a)) return 0;
      v.width=32;
      v.test=a.loc;
      if (!push_fact(&s,v)) return 0;
      break;
    case W_EXTEND:
      if (!pop_fact(&s,32,&a) || !push_fact(&s,v)) return 0;
      break;
    case W_SELECT:
      if (!pop_fact(&s,32,&cond) || !pop_fact(&s,64,&b) || !pop_fact(&s,64,&a)) return 0;
      /* select(1, b, eqz(b)) is nonzero on both arms. */
      v.nonzero=a.nonzero && (b.nonzero || (b.loc && b.loc==cond.test));
      if (!push_fact(&s,v)) return 0;
      break;
    case W_NE32: case W_EQ: case W_NE: case W_GT: case W_LE: case W_GE:
    case W_ADD: case W_SUB: case W_MUL: case W_DIV: case W_REM:
    case W_OR: case W_SHL: case W_SHR: {
      unsigned w=op==W_NE32 ? 32 : 64;
      if (!pop_fact(&s,w,&b) || !pop_fact(&s,w,&a)) return 0;
      if ((op==W_DIV || op==W_REM) && !b.nonzero) return 0;
      if (op<=W_GE) v.width=32;
      if (!push_fact(&s,v)) return 0;
      break;
    }
    case W_IF:
      /* Only a constant return is allowed inside a conditional.
         Save the return length in the decoded instruction. */
      if (!pop_fact(&s,32,&cond) || s.height || !take(&r,0x40) || !take(&r,W_I32) ||
          !number(&r,32,1,&x) || (x && (x!=2 || ir->plan.result.kind!=M_MAYBE)) ||
          !take(&r,W_RETURN) || !take(&r,W_END) || c.ops>WASM_OPS-3) return 0;
      c.ops+=3;
      break;
    case W_END:
      if (r.left || !pop_fact(&s,32,&a) || s.height || pc<2 ||
          frame->code[pc-2].op!=W_I32 ||
          frame->code[pc-2].imm!=ir->layout.output_bytes) return 0;
      *ins=(Instruction){0,W_END};
      c.peak=s.peak;
      if (!space(ir,&c)) return 0;
      *cert=c;
      return 1;
    default: return 0;
    }
    *ins=(Instruction){x,op};
  }
  return 0;
}
