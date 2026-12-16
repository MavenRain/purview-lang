/* Check both loaders with their actual reservations and with each one short.
   The trusted identity here is a test value. compare.c uses checked sources. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "target/wasm.h"

static unsigned checks;
#define TEST(x) do { if (!(x)) { fprintf(stderr,"limits:%d: %s\n",__LINE__,#x); exit(1); } checks++; } while (0)
static int is(const char *e, const char *s) { return e && !strcmp(e,s); }
static EntryId id = {.name="add",.rules={{1}},.definition={{2}},.type={{3}}};
static const MType word = {M_WORD,UINT64_MAX}, maybe = {M_MAYBE,UINT64_MAX};
static IR ir, opened;
static IRImage image;
static WasmFile file, other;
static WasmFrame vm;
static WasmCert cert;
static Frame reference;
static uint8_t in[M_BYTES+1], out[12];
static size_t written;

static Plan addition(void) {
  Plan p = {0};
  p.arg[0]=p.arg[1]=word;
  p.inputs=2;
  p.result=maybe;
  p.code[0]=(Step){M_ARG,0,0,0,0};
  p.code[1]=(Step){M_ARG,1,0,0,0};
  p.code[2]=(Step){M_TRY_ADD,0,1,0,0};
  p.count=3;
  return p;
}

static void invalid_plans(void) {
  uint64_t n=4;
  TEST(add_charge(&n,3,7) && n==25);
  TEST(add_charge(&n,0,UINT64_MAX) && n==25);
  TEST(!add_charge(&n,UINT64_MAX,2) && n==25);
  TEST(!add_charge(&n,1,UINT64_MAX) && n==25);
  TEST(add_charge(&n,1,UINT64_MAX-25) && n==UINT64_MAX);
  TEST(!add_charge(&n,1,1) && n==UINT64_MAX);
  Plan p=addition();
  TEST(is(ir_init(&ir,NULL,&p),"REFUSE_IR"));
  TEST(is(ir_init(&ir,&id,NULL),"REFUSE_PLAN"));
  p.code[2].op=M_ADD;
  p.result=word;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_TRAP"));
  p.code[2].op=M_MUL;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_TRAP"));
  /* Even a provably unselected branch needs a safe instruction. */
  p.code[3]=(Step){M_FLAG,0,0,0,1};
  p.code[4]=(Step){M_IF,3,1,2,0};
  p.count=5;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_TRAP"));
  p.code[2].op=M_SUB;
  p.code[4].z=4;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_PLAN"));
  p.code[4].z=3;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_TYPE"));
  p=addition();
  p.code[2].imm=UINT64_MAX;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_IR"));
  p=addition();
  p.code[1].z=256;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_IR"));
  p=addition();
  p.code[2].op=256+M_TRY_ADD;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_PLAN"));
  p=addition();
  p.code[2].x=256;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_PLAN"));
  p=addition();
  p.code[0].x=M_INPUTS;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_PLAN"));
  p=addition();
  p.count=M_STEPS+1;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_STEPS"));
  p.count=1;
  p.inputs=M_INPUTS+1;
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_ARGS"));
  p.inputs=0;
  p.result=(MType){M_INDEX,2};
  p.code[0]=(Step){M_INDEX_LIT,0,0,0,3};
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_INDEX"));
  p.code[0]=(Step){M_FLAG,0,0,0,2};
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_TAG"));
  p.code[0]=(Step){M_STAR,0,1,0,0};
  p.result=(MType){M_UNIT,0};
  TEST(is(ir_init(&ir,&id,&p),"REFUSE_IR"));
}

static void pack(void) {
  Plan p=addition();
  TEST(!ir_init(&ir,&id,&p));
  TEST(ir.layout.instructions==3 && ir.layout.input_bytes==16 && ir.layout.output_bytes==10);
  TEST(ir.cost.frames==1 && ir.cost.stack>=p.count && ir.cost.bytes>=sizeof(Frame));
  TEST(ir.cost.steps>=16+10+3);
  TEST(ir.cost.steps==1+2+16+3+10 && ir.cost.stack==2+2*3);
  TEST(ir.cost.bytes==16384+16+10);
  TEST(!ir_encode(&ir,&image));
  TEST(!ir_decode(&ir,image.bytes,image.len,&opened));
  IRImage again;
  TEST(!ir_encode(&opened,&again));
  TEST(again.len==image.len && !memcmp(image.bytes,again.bytes,image.len));
  TEST(!wasm_build(&ir,&file,&vm,&cert));
  TEST(!wasm_build(&opened,&other,&vm,&cert));
  TEST(file.len==other.len && !memcmp(file.bytes,other.bytes,file.len));
  TEST(cert.cost.frames==1 && cert.cost.bytes>=sizeof vm);
  TEST(cert.locals>=1+p.inputs+p.count && cert.peak>0);
  TEST(cert.cost.stack>=cert.locals+cert.peak && cert.ops>p.count);
  TEST(cert.cost.steps>=cert.ops+16+10);
  /* Reserve both the implicit function label and the innermost if. */
  TEST(cert.cost.stack==cert.locals+cert.peak+2);
  TEST(cert.cost.steps==1+65536+2+2*16+10+cert.locals+cert.ops);
  TEST(cert.cost.bytes==208*1024+16+10);
  TEST(!wasm_validate(&ir,file.bytes,file.len,&vm,&cert));
  TEST(!memcmp(file.bytes,"\0asm\1\0\0\0",8));
  TEST(image.len<sizeof image.bytes && file.len<sizeof file.bytes);
}

static void artifacts(void) {
  /* Every prefix, one surplus byte and a change at every byte, including
     custom sections, opcodes, operands, memory and export descriptors. */
  for (size_t i=0;i<image.len;i++) {
    TEST(ir_decode(&ir,image.bytes,i,&opened));
    image.bytes[i]^=1;
    TEST(ir_decode(&ir,image.bytes,image.len,&opened));
    image.bytes[i]^=1;
  }
  TEST(ir_decode(&ir,image.bytes,image.len+1,&opened));
  TEST(ir_decode(&ir,image.bytes,SIZE_MAX,&opened));
  TEST(ir_decode(&ir,NULL,image.len,&opened));
  WasmCert sink;
  for (size_t i=0;i<file.len;i++) {
    TEST(wasm_validate(&ir,file.bytes,i,&vm,&sink));
    file.bytes[i]^=1;
    TEST(wasm_validate(&ir,file.bytes,file.len,&vm,&sink));
    file.bytes[i]^=1;
  }
  TEST(wasm_validate(&ir,file.bytes,file.len+1,&vm,&sink));
  TEST(wasm_validate(&ir,file.bytes,SIZE_MAX,&vm,&sink));
  TEST(wasm_validate(&ir,NULL,file.len,&vm,&sink));
  IR changed=ir;
  changed.entry.rules.v[31]^=1;
  TEST(wasm_validate(&changed,file.bytes,file.len,&vm,&sink));
  changed=ir;
  changed.entry.definition.v[0]^=1;
  TEST(ir_decode(&changed,image.bytes,image.len,&opened));
  TEST(wasm_validate(&changed,file.bytes,file.len,&vm,&sink));
  changed=ir;
  changed.entry.type.v[31]^=1;
  TEST(wasm_validate(&changed,file.bytes,file.len,&vm,&sink));
  changed=ir;
  changed.entry.name[1]='x';
  TEST(wasm_validate(&changed,file.bytes,file.len,&vm,&sink));
  changed=ir;
  changed.plan.code[2].op=M_TRY_MUL;
  TEST(wasm_validate(&changed,file.bytes,file.len,&vm,&sink));
  changed=ir;
  changed.cost.steps--;
  TEST(ir_encode(&changed,&image));
  TEST(wasm_build(&changed,&other,&vm,&sink));
  changed=ir;
  changed.layout.output_bytes=1;
  TEST(ir_encode(&changed,&image));
  TEST(wasm_build(&changed,&other,&vm,&sink));
  printf("target: %zu IR and %zu Wasm single-byte changes and as many truncations refused\n",
         image.len,file.len);
}

static const char *launch(const Budget *b, size_t cap, size_t len) {
  return wasm_launch(&ir,file.bytes,file.len,b,&vm,cap,in,len,out+1,10,&written);
}

static void shortage(Budget irb, Budget wb, const char *error) {
  TEST(is(ir_run(&ir,&irb,&reference,sizeof reference,in,16),error));
  TEST(is(launch(&wb,sizeof vm,16),error));
}

static void reservations(void) {
  const uint8_t answer[]={0,1,0,0,0,0,0,0,0,42};
  in[7]=19;
  in[15]=23;
  memset(out,0xad,sizeof out);
  TEST(!ir_run(&ir,&ir.cost,&reference,sizeof reference,in,16));
  TEST(reference.written==10 && !memcmp(answer,reference.output,10));
  /* Launching a new instance must not expose an old linear memory. */
  memset(vm.memory,0x59,sizeof vm.memory);
  TEST(!launch(&cert.cost,sizeof vm,16));
  TEST(written==10 && !memcmp(answer,out+1,10) && out[0]==0xad && out[11]==0xad);
  TEST(!memcmp(vm.memory,in,16) && !memcmp(vm.memory+WASM_OUT,answer,10));
  TEST(!vm.memory[16] && !vm.memory[WASM_OUT-1] && !vm.memory[WASM_PAGE-1]);
  written=777;
  reference.written=888;
  memset(out,0xad,sizeof out);
  Budget a=ir.cost, b=cert.cost;
  a.steps--;
  b.steps--;
  shortage(a,b,"REFUSE_STEPS");
  a=ir.cost;
  b=cert.cost;
  a.stack--;
  b.stack--;
  shortage(a,b,"REFUSE_STACK");
  a=ir.cost;
  b=cert.cost;
  a.frames=0;
  b.frames=0;
  shortage(a,b,"REFUSE_STACK");
  a=ir.cost;
  b=cert.cost;
  a.bytes--;
  b.bytes--;
  shortage(a,b,"REFUSE_MEMORY");
  TEST(is(ir_run(&ir,NULL,&reference,sizeof reference,in,16),"REFUSE_BOUND"));
  TEST(is(launch(NULL,sizeof vm,16),"REFUSE_BOUND"));
  TEST(is(ir_run(&ir,&ir.cost,&reference,sizeof reference-1,in,16),"REFUSE_MEMORY"));
  TEST(is(launch(&cert.cost,sizeof vm-1,16),"REFUSE_MEMORY"));
  TEST(is(wasm_launch(&ir,file.bytes,file.len,&cert.cost,NULL,0,in,16,out,10,&written),"REFUSE_MEMORY"));
  TEST(is(wasm_launch(&ir,file.bytes,file.len,&cert.cost,&vm,sizeof vm,in,16,out,9,&written),"REFUSE_MEMORY"));
  TEST(is(wasm_launch(&ir,file.bytes,file.len,&cert.cost,&vm,sizeof vm,in,16,NULL,10,&written),"REFUSE_MEMORY"));
  TEST(is(wasm_launch(&ir,file.bytes,file.len,&cert.cost,&vm,sizeof vm,in,16,out,10,NULL),"REFUSE_MEMORY"));
  TEST(is(wasm_launch(&ir,file.bytes,file.len,&cert.cost,&vm,sizeof vm,NULL,16,out,10,&written),"REFUSE_ENCODING"));
  TEST(is(launch(&cert.cost,sizeof vm,15),"REFUSE_ENCODING"));
  TEST(is(launch(&cert.cost,sizeof vm,17),"REFUSE_ENCODING"));
  TEST(is(launch(&cert.cost,sizeof vm,SIZE_MAX),"REFUSE_ENCODING"));
  file.bytes[file.len-1]^=1;
  TEST(is(launch(&cert.cost,sizeof vm,16),"REFUSE_MODULE"));
  file.bytes[file.len-1]^=1;
  TEST(written==777 && reference.written==888);
  TEST(!memcmp(vm.memory+WASM_OUT,answer,10));
  for (unsigned i=0;i<sizeof out;i++) TEST(out[i]==0xad);
  memset(in,0xff,8);
  TEST(!launch(&cert.cost,sizeof vm,16));
  TEST(written==2 && out[1]==0 && out[2]==0 && out[3]==0xad);
  TEST(!vm.memory[WASM_OUT+1] && !vm.memory[WASM_OUT+9]);
}

int main(void) {
  TEST(EXECUTION_HEADROOM==1024);
  TEST(sizeof(IR)<=8192);
  TEST(sizeof(Frame)<=8192-EXECUTION_HEADROOM);
  TEST(sizeof(WasmFrame)<=208*1024-EXECUTION_HEADROOM);
  printf("target native bytes: IR=%zu Frame=%zu WasmFrame=%zu headroom=%u\n",
         sizeof(IR),sizeof(Frame),sizeof(WasmFrame),EXECUTION_HEADROOM);
  invalid_plans();
  pack();
  artifacts();
  pack();
  reservations();
  printf("target: %u IR, binding, resource and refusal checks passed\n",checks);
  return 0;
}
