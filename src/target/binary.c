/* The compiler and the loader use the same deterministic translation.
   The loader also decodes and verifies the proposed function body. */
#include <string.h>
#include "target/binary.h"

/* Exactly one of out and expected is present. Check every span, even
   when measuring a module supplied by the caller. */
typedef struct {
  uint8_t *out;
  const uint8_t *expected;
  size_t cap, n;
  int failed;
} Writer;

static void emit_bytes(Writer *w, const uint8_t *p, size_t n) {
  if (w->failed || n>w->cap-w->n) {
    w->failed=1;
    return;
  }
  if (w->out) memcpy(w->out+w->n,p,n);
  else if (memcmp(w->expected+w->n,p,n)) w->failed=1;
  w->n+=n;
}

static void byte(Writer *w, uint8_t b) { emit_bytes(w,&b,1); }

static void uleb(Writer *w, size_t v) {
  do {
    unsigned b=v&127;
    v>>=7;
    byte(w,(uint8_t)(v ? b|128 : b));
  } while (v);
}

static size_t groups(size_t v) {
  size_t n=1;
  while ((v>>=7)) n++;
  return n;
}

static void constant(Writer *w, uint8_t tag, uint64_t v) {
  byte(w,tag);
  /* Shift in copies of the sign bit without a signed C conversion.
     All i32 constants used here are nonnegative and below 128. */
  uint64_t fill=(v>>63) ? UINT64_MAX<<57 : 0;
  for (;;) {
    uint8_t b=(uint8_t)(v&127);
    v=(v>>7)|fill;
    if ((!v && !(b&64)) || (v==UINT64_MAX && (b&64))) {
      byte(w,b);
      return;
    }
    byte(w,b|128);
  }
}

static void local(Writer *w, uint8_t op, unsigned i) {
  byte(w,op);
  uleb(w,i);
}

static void early_return(Writer *w, unsigned len) {
  byte(w,W_IF);
  byte(w,0x40);
  constant(w,W_I32,len);
  byte(w,W_RETURN);
  byte(w,W_END);
}

static void parameters(Writer *w, const IR *ir) {
  const Plan *p=&ir->plan;
  byte(w,1);
  uleb(w,p->inputs+2*p->count);
  byte(w,0x7e);
  local(w,W_GET,0);
  constant(w,W_I32,ir->layout.input_bytes);
  byte(w,W_NE32);
  early_return(w,0);
  unsigned pos=0;
  for (unsigned i=0;i<p->inputs;i++) {
    MType t=p->arg[i];
    unsigned width=t.kind==M_UNIT ? 0 : t.kind==M_BOOL ? 1 : 8;
    constant(w,W_I64,0);
    for (unsigned j=0;j<width;j++) {
      constant(w,W_I64,8);
      byte(w,W_SHL);
      constant(w,W_I32,0);
      byte(w,W_LOAD);
      byte(w,0);
      uleb(w,pos++);
      byte(w,W_OR);
    }
    local(w,W_SET,i+1);
    if (t.kind==M_BOOL || t.kind==M_INDEX) {
      local(w,W_GET,i+1);
      constant(w,W_I64,t.hi);
      byte(w,W_GT);
      early_return(w,0);
    }
  }
}

/* Locals after the arguments are pairs of (payload, presence).
   No consumer may observe the payload of an absent option. */
static unsigned reg(const Plan *p, unsigned i) { return 1+p->inputs+2*i; }

static void divisor(Writer *w, unsigned b) {
  constant(w,W_I64,1);
  local(w,W_GET,b);
  local(w,W_GET,b);
  byte(w,W_ZERO);
  byte(w,W_SELECT);
}

static void compile_step(Writer *w, const Plan *p, unsigned i) {
  Step s=p->code[i];
  unsigned dst=reg(p,i), a=reg(p,s.x), b=reg(p,s.y);
  switch (s.op) {
  case M_ARG: local(w,W_GET,s.x+1); break;
  case M_NUM: case M_FLAG: case M_INDEX_LIT: constant(w,W_I64,s.imm); break;
  case M_STAR: case M_NONE: constant(w,W_I64,0); break;
  case M_SOME:
    constant(w,W_I64,1);
    local(w,W_SET,dst+1);
    local(w,W_GET,a);
    break;
  case M_VALUE: local(w,W_GET,a); break;
  case M_IF:
    for (unsigned j=0;j<2;j++) {
      local(w,W_GET,reg(p,s.z)+j);
      local(w,W_GET,b+j);
      local(w,W_GET,a);
      byte(w,W_ZERO);
      byte(w,W_SELECT);
      local(w,W_SET,dst+j);
    }
    return;
  case M_ADD: case M_MUL: case M_TRY_ADD: case M_TRY_MUL:
    if (s.op==M_TRY_ADD || s.op==M_TRY_MUL) {
      local(w,W_GET,a);
      constant(w,W_I64,UINT64_MAX);
      if (s.op==M_TRY_ADD) {
        local(w,W_GET,b);
        byte(w,W_SUB);
      } else {
        divisor(w,b);
        byte(w,W_DIV);
      }
      byte(w,W_LE);
      byte(w,W_EXTEND);
      local(w,W_SET,dst+1);
    }
    local(w,W_GET,a);
    local(w,W_GET,b);
    byte(w,s.op==M_ADD || s.op==M_TRY_ADD ? W_ADD : W_MUL);
    break;
  case M_SUB:
    local(w,W_GET,a);
    local(w,W_GET,b);
    byte(w,W_SUB);
    constant(w,W_I64,0);
    local(w,W_GET,a);
    local(w,W_GET,b);
    byte(w,W_GE);
    byte(w,W_SELECT);
    break;
  case M_LE: case M_EQ:
    local(w,W_GET,a);
    local(w,W_GET,b);
    byte(w,s.op==M_LE ? W_LE : W_EQ);
    byte(w,W_EXTEND);
    break;
  case M_DIV: case M_MOD:
    local(w,W_GET,b);
    constant(w,W_I64,0);
    byte(w,W_NE);
    byte(w,W_EXTEND);
    local(w,W_SET,dst+1);
    local(w,W_GET,a);
    divisor(w,b);
    byte(w,s.op==M_DIV ? W_DIV : W_REM);
    break;
  default: w->failed=1; return;
  }
  local(w,W_SET,dst);
}

static void store_byte(Writer *w, unsigned pos, unsigned src, unsigned shift) {
  constant(w,W_I32,0);
  if (src) local(w,W_GET,src);
  else constant(w,W_I64,0);
  if (shift) {
    constant(w,W_I64,shift);
    byte(w,W_SHR);
  }
  byte(w,W_STORE);
  byte(w,0);
  uleb(w,WASM_OUT+pos);
}

static void result(Writer *w, const Plan *p) {
  unsigned last=reg(p,p->count-1), pos=0;
  store_byte(w,pos++,0,0);
  if (p->result.kind==M_MAYBE) {
    store_byte(w,pos++,last+1,0);
    local(w,W_GET,last+1);
    byte(w,W_ZERO);
    early_return(w,pos);
  }
  if (p->result.kind==M_BOOL) store_byte(w,pos++,last,0);
  else if (p->result.kind!=M_UNIT)
    for (unsigned i=8;i;i--) store_byte(w,pos++,last,8*(i-1));
  constant(w,W_I32,pos);
  byte(w,W_END);
}

/* Wasm header, one function (i32) -> i32, one fixed memory, and
   exactly memory[0] and function[0] exported as memory and run. */
static const uint8_t prefix[]={
  0,'a','s','m',1,0,0,0,
  1,6,1,0x60,1,0x7f,1,0x7f,
  3,2,1,0,
  5,4,1,1,1,1,
  7,16,2,6,'m','e','m','o','r','y',2,0,3,'r','u','n',0,0
};

static void fixed(Writer *w, uint64_t value, unsigned width) {
  while (width) byte(w,(uint8_t)(value>>(8*--width)));
}

static void metadata(Writer *w, const IRImage *image, const WasmCert *c) {
  static const uint8_t name[]={10,'p','u','r','v','i','e','w','.','v','1'};
  byte(w,0);
  uleb(w,sizeof name+4+image->len+12+32);
  emit_bytes(w,name,sizeof name);
  fixed(w,image->len,4);
  emit_bytes(w,image->bytes,image->len);
  fixed(w,c->ops,4);
  fixed(w,c->locals,4);
  fixed(w,c->peak,4);
  fixed(w,c->cost.steps,8);
  fixed(w,c->cost.frames,8);
  fixed(w,c->cost.stack,8);
  fixed(w,c->cost.bytes,8);
}

static const char *module(const IR *ir, Writer *w, WasmFrame *frame, WasmCert *cert) {
  IRImage image;
  const char *error=ir_encode(ir,&image);
  if (error) return error;
  if (!frame || !cert) return "REFUSE_MEMORY";
  uint8_t bytes[WASM_MAX_BYTES];
  Writer body={.out=bytes,.cap=sizeof bytes};
  parameters(&body,ir);
  for (unsigned i=0;i<ir->plan.count;i++) compile_step(&body,&ir->plan,i);
  result(&body,&ir->plan);
  if (body.failed) return "REFUSE_MODULE";
  /* Length sums are over the 32 KiB body and 4 KiB image caps. */
  emit_bytes(w,prefix,sizeof prefix);
  byte(w,10);
  uleb(w,1+groups(body.n)+body.n);
  byte(w,1);
  uleb(w,body.n);
  size_t start=w->n;
  emit_bytes(w,bytes,body.n);
  if (w->failed) return "REFUSE_MODULE";
  const uint8_t *data=w->expected ? w->expected : w->out;
  WasmCert measured;
  if (!decode_body(ir,data+start,body.n,frame,&measured)) return "REFUSE_MODULE";
  metadata(w,&image,&measured);
  if (w->failed || (w->expected && w->n!=w->cap)) return "REFUSE_MODULE";
  *cert=measured;
  return NULL;
}

const char *wasm_build(const IR *ir, WasmFile *file, WasmFrame *scratch, WasmCert *cert) {
  if (!file) return "REFUSE_MEMORY";
  Writer w={.out=file->bytes,.cap=sizeof file->bytes};
  const char *error=module(ir,&w,scratch,cert);
  if (!error) file->len=w.n;
  return error;
}

const char *wasm_validate(const IR *ir, const uint8_t *bytes, size_t len,
                          WasmFrame *scratch, WasmCert *cert) {
  if (!bytes || len>WASM_MAX_BYTES) return "REFUSE_MODULE";
  Writer w={.expected=bytes,.cap=len};
  return module(ir,&w,scratch,cert);
}
