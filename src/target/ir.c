/* The common IR is the checked scalar instruction language with a
   portable identity, layout and cost. Its wire form has no C padding. */
#include <string.h>
#include "target/ir.h"

int add_charge(uint64_t *total, uint64_t count, uint64_t unit) {
  if (count && unit>(UINT64_MAX-*total)/count) return 0;
  *total+=count*unit;
  return 1;
}

const char *reserve_budget(const Budget *need, const Budget *given) {
  if (!given) return "REFUSE_BOUND";
  if (given->frames<need->frames || given->stack<need->stack) return "REFUSE_STACK";
  if (given->bytes<need->bytes) return "REFUSE_MEMORY";
  if (given->steps<need->steps) return "REFUSE_STEPS";
  return NULL;
}

/* inspect_plan checks every used operand, even in a discarded arm.
   Force a unique encoding of the remaining fields before narrowing. */
static int canonical(Step s) {
  switch (s.op) {
  case M_STAR: case M_NONE: return !s.x && !s.y && !s.z && !s.imm;
  case M_NUM: case M_FLAG: case M_INDEX_LIT: return !s.x && !s.y && !s.z;
  case M_ARG: case M_VALUE: case M_SOME: return !s.y && !s.z && !s.imm;
  case M_IF: return !s.imm;
  default: return !s.z && !s.imm;
  }
}

/* Two fixed 8 KiB reservations cover code and the evaluator frame.
   Charge each input field, input byte, instruction, result byte and halt.
   A register takes two words, including its possible presence bit. */
static const char *measure(const EntryId *id, const Plan *p, Certificate *c, Budget *b) {
  if (!id || !id->name[0] || !memchr(id->name,0,sizeof id->name)) return "REFUSE_IR";
  const char *e=inspect_plan(p,c);
  if (e) return e;
  if (sizeof(IR)>8192 || c->frame_bytes>8192-EXECUTION_HEADROOM || c->input_bytes>M_BYTES ||
      c->output_bytes>IR_MAX_OUTPUT) return "REFUSE_MEMORY";
  for (unsigned i=0;i<p->count;i++)
    if (!canonical(p->code[i])) return "REFUSE_IR";
  *b=(Budget){1,1,p->inputs,16384};
  if (!add_charge(&b->stack,p->count,2) ||
      !add_charge(&b->bytes,c->input_bytes,1) ||
      !add_charge(&b->bytes,c->output_bytes,1) ||
      !add_charge(&b->steps,p->inputs,1) ||
      !add_charge(&b->steps,c->input_bytes,1) ||
      !add_charge(&b->steps,p->count,1) ||
      !add_charge(&b->steps,c->output_bytes,1)) return "REFUSE_BOUND";
  return NULL;
}

const char *ir_init(IR *ir, const EntryId *id, const Plan *p) {
  if (!ir) return "REFUSE_IR";
  const char *e=measure(id,p,&ir->layout,&ir->cost);
  if (e) return e;
  ir->entry=*id;
  ir->plan=*p;
  return NULL;
}

const char *ir_check(const IR *ir) {
  if (!ir) return "REFUSE_IR";
  Certificate c;
  Budget b;
  const char *e=measure(&ir->entry,&ir->plan,&c,&b);
  if (e) return e;
  if (c.instructions!=ir->layout.instructions || c.frame_bytes!=ir->layout.frame_bytes ||
      c.input_bytes!=ir->layout.input_bytes || c.output_bytes!=ir->layout.output_bytes ||
      b.steps!=ir->cost.steps || b.bytes!=ir->cost.bytes || b.stack!=ir->cost.stack ||
      b.frames!=ir->cost.frames) return "REFUSE_BOUND";
  return NULL;
}

const char *ir_run(const IR *ir, const Budget *budget, Frame *space, size_t cap,
                   const uint8_t *input, size_t len) {
  const char *e=ir_check(ir);
  if (!e) e=reserve_budget(&ir->cost,budget);
  if (e) return e;
  return machine_run(&ir->plan,space,cap,1,ir->layout.instructions,input,len);
}

/* IR v1 uses the scalar tags in machine.h in their original order. */
static const uint8_t magic[]={'p','v','i','r',1};
static void word(IRImage *out, uint64_t x) {
  for (unsigned i=8;i;i--) out->bytes[out->len++]=(uint8_t)(x>>(8*(i-1)));
}

static void put(IRImage *out, const void *bytes, size_t n) {
  memcpy(out->bytes+out->len,bytes,n);
  out->len+=n;
}

const char *ir_encode(const IR *ir, IRImage *out) {
  const char *e=ir_check(ir);
  if (e) return e;
  const Plan *p=&ir->plan;
  const EntryId *id=&ir->entry;
  size_t name=strlen(id->name);
  /* Magic, three digests, name length, argument count, two byte
     capacities, four resource fields and the two-byte program length. */
  uint64_t size=sizeof magic+96+1+1+2+32+2;
  if (!out || !add_charge(&size,name,1) || !add_charge(&size,p->inputs+1,9) ||
      !add_charge(&size,p->count,12) || size>sizeof out->bytes ||
      p->inputs>255 || p->count>256) return "REFUSE_IR";
  out->len=0;
  put(out,magic,sizeof magic);
  put(out,id->rules.v,32);
  put(out,id->definition.v,32);
  put(out,id->type.v,32);
  out->bytes[out->len++]=(uint8_t)name;
  put(out,id->name,name);
  out->bytes[out->len++]=(uint8_t)p->inputs;
  for (unsigned i=0;i<=p->inputs;i++) {
    MType t=i==p->inputs ? p->result : p->arg[i];
    out->bytes[out->len++]=(uint8_t)t.kind;
    word(out,t.hi);
  }
  out->bytes[out->len++]=(uint8_t)ir->layout.input_bytes;
  out->bytes[out->len++]=(uint8_t)ir->layout.output_bytes;
  word(out,ir->cost.steps);
  word(out,ir->cost.frames);
  word(out,ir->cost.stack);
  word(out,ir->cost.bytes);
  out->bytes[out->len++]=(uint8_t)(p->count>>8);
  out->bytes[out->len++]=(uint8_t)p->count;
  for (unsigned i=0;i<p->count;i++) {
    Step s=p->code[i];
    out->bytes[out->len++]=(uint8_t)s.op;
    out->bytes[out->len++]=(uint8_t)s.x;
    out->bytes[out->len++]=(uint8_t)s.y;
    out->bytes[out->len++]=(uint8_t)s.z;
    word(out,s.imm);
  }
  return out->len==size ? NULL : "REFUSE_IR";
}

static uint64_t read_word(const uint8_t *p) {
  uint64_t x=0;
  for (unsigned i=0;i<8;i++) x=x*256+p[i];
  return x;
}

/* Bind every byte before using even one length or index. The unique
   encoding of the trusted plan determines every slice below. Recover the
   program from the wire and check its types, layout and cost again. */
const char *ir_decode(const IR *expected, const uint8_t *bytes, size_t len, IR *out) {
  IRImage image;
  const char *e=ir_encode(expected,&image);
  if (e) return e;
  if (!bytes || !out || len!=image.len || memcmp(bytes,image.bytes,len)) return "REFUSE_IR";
  size_t at=sizeof magic+96+1+strlen(expected->entry.name);
  Plan p={0};
  p.inputs=bytes[at++];
  for (unsigned i=0;i<=p.inputs;i++) {
    MType t={bytes[at],read_word(bytes+at+1)};
    if (i==p.inputs) p.result=t;
    else p.arg[i]=t;
    at+=9;
  }
  at+=2+32;
  p.count=bytes[at]*256u+bytes[at+1];
  at+=2;
  for (unsigned i=0;i<p.count;i++) {
    const uint8_t *s=bytes+at;
    p.code[i]=(Step){s[0],s[1],s[2],s[3],read_word(s+4)};
    at+=12;
  }
  if (at!=len) return "REFUSE_IR";
  return ir_init(out,&expected->entry,&p);
}
