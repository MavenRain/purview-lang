/* Canonical ES module. All variable text is decimal or lowercase hex.
   In particular no source name is ever a JS identifier or literal. */
#include <stdio.h>
#include <string.h>
#include "target/js.h"
#define domain_source common_js
#define domain_source_len common_js_len
#include "../../build/js-common.inc"
#undef domain_source
#undef domain_source_len
#define domain_source scalar_js
#define domain_source_len scalar_js_len
#include "../../build/js-scalar.inc"
#undef domain_source
#undef domain_source_len
#define domain_source bytes_js
#define domain_source_len bytes_js_len
#include "../../build/js-bytes.inc"
#undef domain_source
#undef domain_source_len

#define SAFE_INTEGER UINT64_C(9007199254740991)

static int measure(Js *js) {
  const IR *s=js->scalar;
  js->input=s?s->layout.input_bytes:BYTE_IN;
  js->output=s?s->layout.output_bytes:BYTE_OUT;
  Budget *b=&js->cost;
  *b=s?s->cost:js->packet->cost;
  /* See docs/JS-TARGETS.md. Includes the reference, target machine,
     conversion, framing, comparisons, and output reservation. */
  return add_charge(&b->steps,128,JS_MAX+BC_PAGE+IR_MAX_BYTES+4*js->input+6*js->output+1) &&
         (s?add_charge(&b->steps,16384,s->plan.count):add_charge(&b->steps,512,BC_STEPS)) &&
         add_charge(&b->frames,1,8+(s?0:BC_FUNCTIONS)) &&
         add_charge(&b->stack,1,1024+(s?0:BC_FUNCTIONS*(BC_LOCALS+BC_STACK+3))) &&
         add_charge(&b->bytes,1,4194304+(s?0:BYTE_WASM_SPACE)) &&
         b->steps<=SAFE_INTEGER && b->frames<=SAFE_INTEGER &&
         b->stack<=SAFE_INTEGER && b->bytes<=SAFE_INTEGER;
}

static void put(Js *j,const void *data,size_t n) {
  if (j->len>JS_MAX || n>JS_MAX-j->len) { j->len=JS_MAX+1; return; }
  memcpy(j->source+j->len,data,n);
  j->len+=n;
}
static void text(Js *j,const char *s) { put(j,s,strlen(s)); }
static void number(Js *j,const char *name,uint64_t value) {
  char buf[64];
  int n=snprintf(buf,sizeof buf,"export const %s = %llu;\n",name,(unsigned long long)value);
  if (n<=0 || n>=(int)sizeof buf) j->len=JS_MAX+1;
  else put(j,buf,(size_t)n);
}
static void hex(Js *j,const uint8_t *data,size_t n) {
  static const char alphabet[]="0123456789abcdef";
  if (j->len>JS_MAX || n>(JS_MAX-j->len)/2) { j->len=JS_MAX+1; return; }
  for (size_t i=0;i<n;i++) {
    j->source[j->len++]=alphabet[data[i]>>4];
    j->source[j->len++]=alphabet[data[i]&15];
  }
}
static void u32(Js *j,uint32_t x) {
  uint8_t b[4]={(uint8_t)(x>>24),(uint8_t)(x>>16),(uint8_t)(x>>8),(uint8_t)x};
  hex(j,b,4);
}

static void emit(Js *j,const IRImage *a) {
  text(j,"export const ir = '");
  hex(j,a->bytes,a->len);
  text(j,"';\n");
  number(j,"steps",j->cost.steps);
  number(j,"frames",j->cost.frames);
  number(j,"stack",j->cost.stack);
  number(j,"bytes",j->cost.bytes);
  number(j,"inputMax",j->input);
  number(j,"outputMax",j->output);
  put(j,common_js,common_js_len);
  if (j->scalar) {
    put(j,scalar_js,scalar_js_len);
    return;
  }
  const ByteMachine *m=j->machine;
  text(j,"const functions = '");
  for (unsigned i=0;i<m->functions;i++) {
    const BCFunction *f=m->fn+i;
    u32(j,f->pc); u32(j,f->args); u32(j,f->result); u32(j,f->locals);
  }
  text(j,"';\nconst tape = '");
  for (unsigned i=0;i<m->count;i++) {
    const BCOp *p=m->code+i;
    u32(j,p->op); u32(j,p->arg);
    u32(j,(uint32_t)(p->value>>32)); u32(j,(uint32_t)p->value);
  }
  text(j,"';\nconst initial = '");
  hex(j,m->data,m->size);
  text(j,"';\n");
  put(j,bytes_js,bytes_js_len);
}

/* Read the emitted grammar independently, including every operand,
   the two pinned fragments and the complete, source-bound IR. */
typedef struct { const uint8_t *p; size_t n; } Reader;
static int take(Reader *r,const void *p,size_t n) {
  if (n>r->n || memcmp(r->p,p,n)) return 0;
  r->p+=n;
  r->n-=n;
  return 1;
}
static int consume(Reader *r,const char *s) { return take(r,s,strlen(s)); }
static int decimal(Reader *r,const char *key,uint64_t expected) {
  if (!consume(r,key) || !r->n) return 0;
  uint64_t value=0;
  size_t digits=0;
  while (r->n && *r->p>='0' && *r->p<='9') {
    unsigned d=*r->p-'0';
    if ((digits && !value) || value>(SAFE_INTEGER-d)/10) return 0;
    value=10*value+d;
    digits++;
    r->p++; r->n--;
  }
  return digits && value==expected && consume(r,";\n");
}
static int field(Reader *r,unsigned width,uint64_t expected) {
  if (width>16 || r->n<width) return 0;
  uint64_t n=0;
  for (unsigned i=0;i<width;i++) {
    unsigned c=r->p[i];
    if (c>='0' && c<='9') c-='0';
    else if (c>='a' && c<='f') c=c-'a'+10;
    else return 0;
    n=16*n+c;
  }
  r->p+=width;
  r->n-=width;
  return n==expected;
}

static int validate(const Js *j,const IRImage *image) {
  if (j->len>JS_MAX) return 0;
  Reader r={j->source,j->len};
  if (!consume(&r,"export const ir = '")) return 0;
  for (size_t i=0;i<image->len;i++) if (!field(&r,2,image->bytes[i])) return 0;
  if (!consume(&r,"';\n") ||
      !decimal(&r,"export const steps = ",j->cost.steps) ||
      !decimal(&r,"export const frames = ",j->cost.frames) ||
      !decimal(&r,"export const stack = ",j->cost.stack) ||
      !decimal(&r,"export const bytes = ",j->cost.bytes) ||
      !decimal(&r,"export const inputMax = ",j->input) ||
      !decimal(&r,"export const outputMax = ",j->output) ||
      !take(&r,common_js,common_js_len)) return 0;
  if (j->scalar) return take(&r,scalar_js,scalar_js_len) && !r.n;
  const ByteMachine *m=j->machine;
  if (!consume(&r,"const functions = '")) return 0;
  for (unsigned i=0;i<m->functions;i++) {
    const BCFunction *f=m->fn+i;
    if (!field(&r,8,f->pc) || !field(&r,8,f->args) ||
        !field(&r,8,f->result) || !field(&r,8,f->locals)) return 0;
  }
  if (!consume(&r,"';\nconst tape = '")) return 0;
  for (unsigned i=0;i<m->count;i++) {
    const BCOp *p=m->code+i;
    if (!field(&r,8,p->op) || !field(&r,8,p->arg) || !field(&r,16,p->value)) return 0;
  }
  if (!consume(&r,"';\nconst initial = '")) return 0;
  for (unsigned i=0;i<m->size;i++) if (!field(&r,2,m->data[i])) return 0;
  return consume(&r,"';\n") && take(&r,bytes_js,bytes_js_len) && !r.n;
}

const Js *checked_js(Kernel *k,size_t slot) {
  Js *j=allocate(k,sizeof *j);
  IRImage *image=allocate(k,sizeof *image);
  const char *e;
  if (byte_candidate(k->defs[slot].value)) {
    const ByteIR *ir=checked_bytes(k,slot);
    ByteIR *decoded=allocate(k,sizeof *decoded);
    e=byte_ir_encode(ir,image);
    if (!e) e=byte_ir_decode(ir,image->bytes,image->len,decoded);
    if (e) refuse(k,e,"cannot bind byte IR");
    j->packet=decoded;
    j->scalar=NULL;
    /* Reuse T1's checked primitive expansion. The JS machine consumes
       resolved tables, with no external executable or module dependency. */
    ByteFile *file=allocate(k,sizeof *file);
    j->machine=allocate(k,BYTE_WASM_SPACE);
    Budget cost;
    e=byte_build(decoded,file,j->machine,BYTE_WASM_SPACE,&cost);
    if (e) refuse(k,e,"cannot check the selected primitive");
  } else {
    const IR *ir=checked_entry(k,slot);
    IR *decoded=allocate(k,sizeof *decoded);
    e=ir_encode(ir,image);
    if (!e) e=ir_decode(ir,image->bytes,image->len,decoded);
    if (e) refuse(k,e,"cannot bind scalar IR");
    j->scalar=decoded;
    j->packet=NULL;
    j->machine=NULL;
  }
  if (!measure(j)) refuse(k,"REFUSE_BOUND","cannot charge JS execution");
  j->len=0;
  emit(j,image);
  if (!validate(j,image)) refuse(k,"REFUSE_MODULE","cannot validate JS lowering");
  return j;
}
