/* Range checking and execution for the closed, straight-line profile.
   This file has no kernel reduction, system calls, allocation or imports. */
#include "kernel/machine.h"

static int width(MType t, int output) {
  switch (t.kind) {
  case M_WORD: return t.hi == UINT64_MAX ? 8 : -1;
  case M_BOOL: return t.hi == 1 ? 1 : -1;
  case M_UNIT: return t.hi == 0 ? 0 : -1;
  case M_INDEX: return t.hi < UINT64_MAX ? 8 : -1;
  case M_MAYBE: return output && t.hi == UINT64_MAX ? 9 : -1;
  default: return -1;
  }
}

/* The range describes every possible value, including intermediate
   operands of a branch that the final select does not choose. */
static const char *inspect_step(const Plan *p, unsigned i, MType *r) {
  const Step s = p->code[i];
  const MType nat = {M_WORD,UINT64_MAX}, opt = {M_MAYBE,UINT64_MAX};
  switch (s.op) {
  case M_ARG:
    if (s.x >= p->inputs) return "REFUSE_PLAN";
    r[i] = p->arg[s.x];
    return NULL;
  case M_NUM: r[i] = (MType){M_WORD,s.imm}; return NULL;
  case M_STAR: r[i] = (MType){M_UNIT,0}; return NULL;
  case M_FLAG:
    if (s.imm > 1) return "REFUSE_TAG";
    r[i] = (MType){M_BOOL,s.imm};
    return NULL;
  case M_INDEX_LIT:
    if (s.imm == UINT64_MAX) return "REFUSE_INDEX";
    r[i] = (MType){M_INDEX,s.imm};
    return NULL;
  case M_NONE: r[i] = opt; return NULL;
  case M_SOME: case M_VALUE:
    if (s.x >= i) return "REFUSE_PLAN";
    if (r[s.x].kind != (s.op == M_SOME ? M_WORD : M_INDEX)) return "REFUSE_TYPE";
    r[i] = (MType){s.op == M_SOME ? M_MAYBE : M_WORD,r[s.x].hi};
    return NULL;
  case M_IF:
    if (s.x >= i || s.y >= i || s.z >= i) return "REFUSE_PLAN";
    if (r[s.x].kind != M_BOOL || r[s.y].kind != r[s.z].kind) return "REFUSE_TYPE";
    r[i] = r[r[s.y].hi >= r[s.z].hi ? s.y : s.z];
    return NULL;
  case M_ADD: case M_MUL: case M_SUB: case M_LE: case M_EQ:
  case M_TRY_ADD: case M_TRY_MUL: case M_DIV: case M_MOD:
    break;
  default: return "REFUSE_PLAN";
  }
  if (s.x >= i || s.y >= i) return "REFUSE_PLAN";
  if (r[s.x].kind != M_WORD || r[s.y].kind != M_WORD) return "REFUSE_TYPE";
  uint64_t a = r[s.x].hi, b = r[s.y].hi;
  r[i] = nat;
  switch (s.op) {
  case M_ADD:
    if (a > UINT64_MAX - b) return "REFUSE_TRAP";
    r[i].hi = a + b;
    break;
  case M_MUL:
    if (b && a > UINT64_MAX / b) return "REFUSE_TRAP";
    r[i].hi = a * b;
    break;
  case M_SUB: r[i].hi = a; break;
  case M_EQ: case M_LE: r[i] = (MType){M_BOOL,1}; break;
  case M_TRY_ADD: case M_TRY_MUL: case M_DIV: case M_MOD: r[i] = opt; break;
  default: return "REFUSE_PLAN";
  }
  return NULL;
}

const char *inspect_plan(const Plan *p, Certificate *cert) {
  MType r[M_STEPS];
  if (!p || !cert) return "REFUSE_PLAN";
  if (p->inputs > M_INPUTS) return "REFUSE_ARGS";
  if (p->count > M_STEPS) return "REFUSE_STEPS";
  if (!p->count) return "REFUSE_PLAN";
  unsigned bytes = 0;
  for (unsigned i = 0; i < p->inputs; i++) {
    int w = width(p->arg[i],0);
    if (w < 0) return "REFUSE_TYPE";
    bytes += (unsigned)w;
  }
  for (unsigned i = 0; i < p->count; i++) {
    const char *e = inspect_step(p,i,r);
    if (e) return e;
  }
  int out = width(p->result,1);
  MType last = r[p->count-1];
  if (out < 0 || last.kind != p->result.kind) return "REFUSE_TYPE";
  if (last.hi > p->result.hi) return "REFUSE_INDEX";
  *cert = (Certificate){p->count,bytes,1u+(unsigned)out,sizeof(Frame)};
  return NULL;
}

/* The loop starts after validation. Every instruction writes one register
   and refers only to the reserved input or earlier registers. */
static void execute(const Plan *p, Frame *f) {
  /* Use scalar writes so the TinyCC loop needs no implicit calls to
     library routines to initialize or copy aggregate values. */
  for (unsigned i = 0; i < p->count; i++) {
    const Step *s = &p->code[i];
    uint64_t n = 0;
    unsigned some = 0;
    switch (s->op) {
    case M_ARG: n = f->arg[s->x]; break;
    case M_NUM: case M_FLAG: case M_INDEX_LIT: n = s->imm; break;
    case M_STAR: case M_NONE: break;
    case M_VALUE: n = f->reg[s->x].n; break;
    case M_SOME: n = f->reg[s->x].n; some = 1; break;
    case M_IF: {
      const Value *arm = &f->reg[f->reg[s->x].n ? s->y : s->z];
      n = arm->n;
      some = arm->some;
      break;
    }
    case M_ADD: case M_MUL: case M_SUB: case M_LE: case M_EQ:
    case M_TRY_ADD: case M_TRY_MUL: case M_DIV: case M_MOD: {
      uint64_t a = f->reg[s->x].n, b = f->reg[s->y].n;
      switch (s->op) {
      case M_LE: n = a <= b; break;
      case M_EQ: n = a == b; break;
      case M_SUB: n = a < b ? 0 : a-b; break;
      case M_ADD: n = a + b; break;
      case M_MUL: n = a * b; break;
      case M_TRY_ADD:
        if (a <= UINT64_MAX-b) { n = a+b; some = 1; }
        break;
      case M_TRY_MUL:
        if (!b || a <= UINT64_MAX/b) { n = a*b; some = 1; }
        break;
      case M_DIV: if (b) { n = a/b; some = 1; } break;
      case M_MOD: if (b) { n = a%b; some = 1; } break;
      }
      break;
    }
    }
    f->reg[i].n = n;
    f->reg[i].some = some;
  }
  /* The success envelope, followed by one complete result. */
  const Value *v = &f->reg[p->count-1];
  f->written = 1;
  f->output[0] = 0;
  if (p->result.kind == M_UNIT) return;
  if (p->result.kind == M_BOOL) {
    f->output[f->written++] = (uint8_t)v->n;
    return;
  }
  if (p->result.kind == M_MAYBE) {
    f->output[f->written++] = (uint8_t)v->some;
    if (!v->some) return;
  }
  for (unsigned i = 8; i; i--)
    f->output[f->written++] = (uint8_t)(v->n >> (8*(i-1)));
}

const char *machine_run(const Plan *p, Frame *f, size_t capacity,
                        unsigned frames, unsigned steps,
                        const uint8_t *input, size_t len) {
  Certificate cert;
  const char *error = inspect_plan(p,&cert);
  if (error) return error;
  if (!frames) return "REFUSE_STACK";
  if (steps < cert.instructions) return "REFUSE_STEPS";
  if (!f || capacity < cert.frame_bytes) return "REFUSE_MEMORY";
  if (len != cert.input_bytes || (len && !input)) return "REFUSE_ENCODING";
  unsigned pos = 0;
  for (unsigned i = 0; i < p->inputs; i++) {
    MType arg = p->arg[i];
    uint64_t n = 0;
    int w = width(arg,0);
    for (int j = 0; j < w; j++) n = (n << 8) | input[pos++];
    if (n > arg.hi) return arg.kind == M_BOOL ? "REFUSE_TAG" : "REFUSE_INDEX";
    f->arg[i] = n;
  }
  execute(p,f);
  return NULL;
}
