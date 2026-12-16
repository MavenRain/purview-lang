/* The compiler checks the fixed primitive library and emits only the
   selected literal plus a custom section binding this exact instance. */
#include <string.h>
#include "target/byte-machine.h"
#include "target/byte-memory.h"
#define domain_source byte_library
#define domain_source_len byte_library_len
#include "../../build/bytes.inc"
#undef domain_source_len
#undef domain_source
#define domain_source page_library
#define domain_source_len page_library_len
#include "../../build/pages.inc"
#undef domain_source_len
#undef domain_source

static void word(ByteFile *a,uint64_t n) {
  for (int i=7;i>=0;i--) a->bytes[a->len++]=(uint8_t)(n>>(8*i));
}
static int measure(const ByteIR *ir,Budget *b) {
  if (sizeof(ByteMachine)>BYTE_WASM_SPACE || sizeof(ByteIR)>IR_MAX_BYTES ||
      BC_FUNCTIONS>32 || PAGE_CODE<BC_CODE || PAGE_FUNCTIONS<BC_FUNCTIONS ||
      PAGE_TEMPLATE!=page_library_len || BYTE_RESULT+BYTE_OUT>BC_PAGE ||
      BYTE_AT+BYTE_IN>BYTE_RESULT) return 0;
  *b=ir->cost;
  /* The IR reference runs once in the loading phase. Both passes
     reserve their complete instruction and byte-copy allowances. */
  return add_charge(&b->steps,2,BC_STEPS) &&
         add_charge(&b->steps,2,BC_PAGE+BYTE_AT-BYTE_STACK+BYTE_IN+BYTE_OUT+1) &&
         add_charge(&b->steps,1,BYTE_OUT+1) &&
         add_charge(&b->frames,1,BC_FUNCTIONS) &&
         add_charge(&b->stack,BC_FUNCTIONS,BC_LOCALS+BC_STACK+3) &&
         add_charge(&b->bytes,1,BYTE_WASM_SPACE+module_bound(ir)+IR_MAX_BYTES);
}

static const char *emit(const ByteIR *ir,ByteFile *file,Budget *cost) {
  IRImage image;
  static const uint8_t stub[]={8,0,32,0,65,47,16,1,11};
  const char *e=byte_ir_encode(ir,&image);
  if (e) return e;
  const char *custom=ir->pages?"purview.pages":"purview.bytes";
  const uint8_t *library=ir->pages?page_library:byte_library;
  size_t start=ir->pages?203:150;
  if (!file || !cost || !measure(ir,cost)) return "REFUSE_BOUND";
  size_t n=ir->pages?page_library_len:byte_library_len;
  size_t payload=14+1+4*8+image.len;
  if (n<start+sizeof stub || n>sizeof file->bytes || n+3+payload>module_bound(ir) ||
      payload<128 || payload>=16384 || memcmp(library+start,stub,sizeof stub))
    return "REFUSE_MODULE";
  memcpy(file->bytes,library,n);
  file->bytes[start+5]=(uint8_t)ir->op;
  file->bytes[n++]=0;
  file->bytes[n++]=(uint8_t)(128|(payload&127));
  file->bytes[n++]=(uint8_t)(payload>>7);
  file->bytes[n++]=13;
  memcpy(file->bytes+n,custom,13);
  n+=13;
  file->bytes[n++]=1;
  file->len=n;
  word(file,cost->steps); word(file,cost->frames);
  word(file,cost->stack); word(file,cost->bytes);
  memcpy(file->bytes+file->len,image.bytes,image.len);
  file->len+=image.len;
  return NULL;
}

static int library_check(void *space,const ByteIR *ir,const uint8_t *data) {
  return ir->pages?page_decode(space,data,page_library_len,ir->op):
                   byte_decode(space,data,byte_library_len,ir->op);
}
static int machine_space(void *space,size_t cap) {
  return space && cap>=BYTE_WASM_SPACE && !((uintptr_t)space&7u);
}

const char *byte_build(const ByteIR *ir,ByteFile *file,void *space,size_t cap,Budget *cost) {
  if (!machine_space(space,cap) || !file || !cost ||
      !disjoint(space,BYTE_WASM_SPACE,file,sizeof *file) ||
      !disjoint(space,BYTE_WASM_SPACE,cost,sizeof *cost))
    return "REFUSE_MEMORY";
  ByteFile built;
  Budget measured;
  const char *e=emit(ir,&built,&measured);
  if (e) return e;
  if (!library_check(space,ir,built.bytes)) return "REFUSE_MODULE";
  file->len=built.len;
  memcpy(file->bytes,built.bytes,built.len);
  *cost=measured;
  return NULL;
}
const char *byte_validate(const ByteIR *ir,const uint8_t *data,size_t n,
                          void *space,size_t cap,Budget *cost) {
  if (!machine_space(space,cap) || !cost ||
      !disjoint(space,BYTE_WASM_SPACE,cost,sizeof *cost)) return "REFUSE_MEMORY";
  if (!data || n>module_bound(ir)) return "REFUSE_MODULE";
  if (!disjoint(space,BYTE_WASM_SPACE,data,n)) return "REFUSE_MEMORY";
  ByteFile canonical;
  Budget measured;
  const char *e=emit(ir,&canonical,&measured);
  if (e) return e;
  if (n!=canonical.len || memcmp(canonical.bytes,data,n) ||
      !library_check(space,ir,data)) return "REFUSE_MODULE";
  *cost=measured;
  return NULL;
}
const char *byte_launch(const ByteIR *ir,const uint8_t *data,size_t size,const Budget *b,
                        void *space,size_t cap,const uint8_t *input,size_t n,
                        uint8_t *out,size_t outcap,size_t *written) {
  if (cap<BYTE_WASM_SPACE) return "REFUSE_MEMORY";
  const char *e=buffers(space,BYTE_WASM_SPACE,input,n,out,outcap,written);
  if (e) return e;
  if (size>module_bound(ir)) return "REFUSE_MODULE";
  if (!disjoint(data,size,out,BYTE_OUT) || !disjoint(data,size,written,sizeof *written))
    return "REFUSE_MEMORY";
  Budget cost;
  e=byte_validate(ir,data,size,space,cap,&cost);
  if (e) return e;
  e=reserve_budget(&cost,b);
  if (e) return e;
  if (!input_ok(input,(unsigned)n)) return "REFUSE_ENCODING";
  ByteMachine *m=space;
  unsigned expected=packet(ir->pages,ir->op,input,(unsigned)n,m->reference);
  unsigned count=byte_execute(m,input,(unsigned)n);
  if (!count) return "REFUSE_BOUND";
  if (count!=expected || memcmp(m->reference,m->page+BYTE_RESULT,count))
    return "REFUSE_MODULE";

  /* Entry. The decoded code, data and input are immutable. The page,
     global, control state and live locals are initialized on each pass.
     The deterministic preflight already witnessed this exact run. */
  (void)byte_execute(m,input,(unsigned)n);
  memcpy(out,m->page+BYTE_RESULT,count);
  *written=count;
  return NULL;
}
