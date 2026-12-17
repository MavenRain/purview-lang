/* Arithmetic and admission use different oracles. Never infer an
   intrinsic or a deposit from the success of a local VM command. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "target/evm.h"
#include "samples.h"

static unsigned checks,denied;
#define CHECK(x) do { checks++; if (!(x)) { \
  fprintf(stderr,"evm limits:%d: %s\n",__LINE__,#x); exit(1); } } while (0)

static void refusal(const char *got,const char *want) {
  CHECK(got && !strcmp(got,want));
  denied++;
}

static void arithmetic(void) {
  uint64_t g=999;
  CHECK(evm_sizes(24576,49152));
  CHECK(!evm_sizes(24577,49152) && !evm_sizes(24576,49153));
  CHECK(!evm_sizes(0,10) && !evm_sizes(SIZE_MAX,1) && !evm_sizes(1,SIZE_MAX));
  CHECK(evm_memory(UINT64_MAX,0,&g) && g==0);
  CHECK(evm_memory(0,32,&g) && g==3);
  CHECK(evm_memory(1,32,&g) && g==6);
  CHECK(evm_memory(672,32,&g) && g==66);
  CHECK(evm_memory(704,32,&g) && g==70);
  CHECK(!evm_memory(UINT64_MAX,1,&g) && !evm_memory(0,UINT64_MAX,&g));
  CHECK(!evm_memory(0,1,NULL));
  uint64_t last=UINT32_MAX;
  CHECK(evm_memory(0,32*last,&g) && g==3*last+last*last/512);
  CHECK(!evm_memory(0,32*last+1,&g));
  /* A frame requiring 72 gas needs 73 after fees. At exactly 63
     a single unit is saved by the floor in the forwarding cap. */
  EvmCaller c={0};
  c.warm=1; c.prefix=16; c.inSize=1; c.available=192; c.depth=1;
  CHECK(evm_forward(72,1,&c));
  c.available--;
  CHECK(!evm_forward(72,1,&c));
  c.warm=0; c.available=2692; c.tail=1;
  CHECK(evm_forward(72,1,&c));
  c.tail++;
  CHECK(!evm_forward(72,1,&c));
  c.tail=0; c.outAt=1; c.outSize=32;
  CHECK(!evm_forward(72,1,&c));
  c.available+=3;
  CHECK(evm_forward(72,1,&c));
  c.paid=64; c.available-=6;
  CHECK(evm_forward(72,1,&c) && !evm_forward(72,2,&c));
  c.outAt=UINT64_MAX;
  CHECK(!evm_forward(72,1,&c));
  c.outSize=0; c.prefix=UINT64_MAX; c.available=UINT64_MAX;
  CHECK(!evm_forward(72,1,&c));
  c.prefix=0; c.warm=1;
  CHECK(!evm_forward(0,1,&c) && !evm_forward(UINT64_MAX,1,&c));
  CHECK(!evm_forward(1,1,NULL));
  c.warm=2;
  CHECK(!evm_forward(1,1,&c));
  c.warm=1; c.depth=0;
  CHECK(!evm_forward(1,1,&c));
  c.depth=1;
  for (unsigned i=1;i<=4096;i++) {
    c.available=100+i+(i-1)/63;
    CHECK(evm_forward(i,1,&c));
    c.available--;
    CHECK(!evm_forward(i,1,&c));
  }
}

static uint8_t init[49153];
static void creation(unsigned n) {
  const uint8_t prefix[]={0x61,0,0,0x80,0x60,10,0x5f,0x39,0x5f,0xf3};
  memcpy(init,prefix,10);
  init[1]=(uint8_t)(n>>8); init[2]=(uint8_t)n;
  for (unsigned i=0;i<n;i++) init[10+i]=(uint8_t)i;
  init[10]=0x60;
  uint64_t frame,tx,words=(n+31)/32,expected=16+6*words+words*words/512+200*n;
  uint64_t intrinsic=53000+2*((10+n+31)/32);
  for (unsigned i=0;i<n+10;i++) intrinsic+=init[i]?16:4;
  if (n>24576) { CHECK(!evm_creation(init,n+10,&frame,&tx)); return; }
  CHECK(evm_creation(init,n+10,&frame,&tx));
  CHECK(frame==expected && tx==expected+intrinsic);
  CHECK(evm_affords(tx,tx,tx) && !evm_affords(tx,tx-1,tx) && !evm_affords(tx,tx,tx-1));
  CHECK(!evm_creation(init,n+9,&frame,&tx) && !evm_creation(init,n+11,&frame,&tx));
  for (unsigned i=0;i<10;i++) {
    init[i]^=1;
    CHECK(!evm_creation(init,n+10,&frame,&tx));
    init[i]^=1;
  }
  init[10]=0xef;
  CHECK(!evm_creation(init,n+10,&frame,&tx));
  CHECK(!evm_creation(init,49153,&frame,&tx));
}

static void analysis(void) {
  EvmMeasure m;
  const uint8_t code[]={0x60,42,0x5f,0x52,0x60,32,0x5f,0xf3};
  CHECK(evm_analyze(code,sizeof code,&m));
  CHECK(m.peak==2 && m.memory==32 && m.gas==16 && m.ops==6);
  uint8_t deep[2200];
  for (unsigned k=1024;k<=1025;k++) {
    memset(deep,0x5f,k);
    memset(deep+k,0x50,k);
    memcpy(deep+2*k,code,sizeof code);
    CHECK(evm_analyze(deep,2*k+sizeof code,&m)==(k==1024));
    if (k==1024) CHECK(m.peak==1024 && m.gas==4112);
  }
  CHECK(!evm_analyze(code,SIZE_MAX,&m) && !evm_analyze(NULL,0,&m));
#define BAD(...) do { const uint8_t bad[]={__VA_ARGS__}; \
  CHECK(!evm_analyze(bad,sizeof bad,&m)); } while (0)
  BAD(0x60); BAD(0x61,1); BAD(0x7f,0); BAD(0x51); BAD(0x80); BAD(0x90);
  BAD(0x5f,0x5f,0xfd); BAD(0x5f,0x5f,0x55,0x5f,0x5f,0xf3);
  BAD(0xfe); BAD(0x5f,0x5f); BAD(0x5f,0xf3); BAD(0x5f,0x5f,0x5f,0xf3);
  BAD(0x5f,0x5f,0xf3,0x00);
  BAD(0x5f,0x35,0x56);
  BAD(0x5b,0x60,1,0x61,0,0,0x57,0x5f,0x5f,0xf3);
  BAD(0x5f,0x61,0,6,0x57,0x60,0x5b,0x50,0x5f,0x5f,0xf3);
  BAD(0x5f,0x61,0,9,0x57,0x5f,0x5f,0xf3);
  BAD(0x5f,0x61,0xff,0xff,0x52,0x5f,0x5f,0xf3);
  BAD(0x5f,0x36,0x52,0x5f,0x5f,0xf3);
  BAD(0x36,0x5f,0xf3);
  BAD(0x36,0x5f,0x5f,0x37,0x5f,0x5f,0xf3);
  BAD(0x36,0x5f,0x20,0x50,0x5f,0x5f,0xf3);
  BAD(0x5f,0x5f,0x5f,0x5f,0x60,3,0x60,72,0xfa,0x50,0x5f,0x5f,0xf3);
#undef BAD
  /* A complete empty-stack loop. Check the count and memory charge
     without using any decisions from the emitter. */
  uint8_t loop[sizeof counted];
  memcpy(loop,counted,sizeof loop);
  CHECK(evm_analyze(loop,sizeof loop,&m));
  CHECK(m.gas==9+511*43+4+48 && m.ops==3+511*13+3 && m.memory==512 && m.peak==3);
  unsigned positions[]={2,5,14,17,19,23,27};
  for (unsigned i=0;i<sizeof positions/sizeof *positions;i++) {
    loop[positions[i]]^=1;
    CHECK(!evm_analyze(loop,sizeof loop,&m));
    loop[positions[i]]^=1;
  }
  loop[11]=193; /* overlap by one byte */
  CHECK(!evm_analyze(loop,sizeof loop,&m));
  loop[11]=192;
  CHECK(evm_analyze(loop,sizeof loop,&m));
  uint8_t bypass[5+sizeof loop]={0x5f,0x61,0,12,0x57};
  memcpy(bypass+5,loop,sizeof loop);
  bypass[5+27]=12;
  CHECK(!evm_analyze(bypass,sizeof bypass,&m));
  uint8_t sha[]={
    0x60,32,0x60,32,0x61,32,1,0x5f,6,0x60,64,0x60,2,0x61,12,60,0xfa,
    0x50,0x5f,0x5f,0xf3};
  CHECK(evm_analyze(sha,sizeof sha,&m) && m.peak==6 && m.memory==8256);
  const unsigned fields[]={1,3,6,8,10,12,15};
  for (unsigned i=0;i<sizeof fields/sizeof *fields;i++) {
    sha[fields[i]]^=1;
    CHECK(!evm_analyze(sha,sizeof sha,&m));
    sha[fields[i]]^=1;
  }
}

static EvmFile file;
static uint64_t scratch[EVM_SPACE/8+1];
static uint8_t in[BYTE_IN+1],out[BYTE_OUT+1];
static void invoke(EvmEntry entry,EvmPermit *allow,size_t cap,size_t n,
                   size_t room,const char *error,const uint8_t *want,size_t count) {
  memset(out,0x89,sizeof out);
  size_t written=SIZE_MAX;
  const char *e=evm_launch(entry,file.bytes,file.len,allow,scratch,cap,
                           in,n,out,room,&written);
  if (error) {
    refusal(e,error);
    CHECK(written==SIZE_MAX);
  } else {
    CHECK(!e && written==count && !memcmp(out,want,count));
  }
  for (size_t i=error?0:count;i<sizeof out;i++) CHECK(out[i]==0x89);
}

static void exercise(EvmEntry entry,size_t n,const uint8_t *want,size_t count) {
  CHECK(!evm_build(entry,&file));
  EvmCert cert=file.cert,readback;
  CHECK(file.len==cert.runtime+10 && cert.runtime<=24576 && cert.body<cert.runtime);
  CHECK(!evm_validate(entry,file.bytes,file.len,&readback));
  CHECK(readback.vm.gas==cert.vm.gas && cert.vm.peak>0 && cert.vm.peak<=1024);
  uint64_t f,t;
  CHECK(evm_creation(file.bytes,file.len,&f,&t) && f==cert.create && t==cert.deploy);
  CHECK(cert.call==21000+16*cert.input+cert.vm.gas);
  CHECK(evm_affords(cert.call,cert.call,cert.call));
  CHECK(!evm_affords(cert.call,cert.call-1,cert.call));
  CHECK(!evm_affords(cert.call,cert.call,cert.call-1));
  EvmPermit ok={cert.host,cert.vm.gas,cert.depth},b=ok;
  invoke(entry,&ok,EVM_SPACE,n,cert.output,NULL,want,count);
#define DENY(p,c,z,r,msg) invoke(entry,p,c,z,r,msg,NULL,0)
  DENY(NULL,EVM_SPACE,n,cert.output,"REFUSE_GAS");
  b.gas--; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_GAS");
  b.gas=0; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_GAS");
  b=ok; b.depth--; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_STACK");
  b=ok; b.depth=1025; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_STACK");
  b=ok; b.host.steps--; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_STEPS");
  b=ok; b.host.stack--; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_STACK");
  b=ok; b.host.frames--; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_STACK");
  b=ok; b.host.bytes--; DENY(&b,EVM_SPACE,n,cert.output,"REFUSE_MEMORY");
  DENY(&ok,EVM_SPACE-1,n,cert.output,"REFUSE_MEMORY");
  DENY(&ok,EVM_SPACE,n,cert.output-1,"REFUSE_MEMORY");
  DENY(&ok,EVM_SPACE,SIZE_MAX,cert.output,"REFUSE_ENCODING");
  DENY(&ok,EVM_SPACE,n-1,cert.output,"REFUSE_ENCODING");
  DENY(&ok,EVM_SPACE,n+1,cert.output,"REFUSE_ENCODING");
  size_t written=13;
#define ALIAS(work,input,answer,w) \
  refusal(evm_launch(entry,file.bytes,file.len,&ok,work,EVM_SPACE,input,n, \
                     answer,cert.output,w),"REFUSE_MEMORY")
  ALIAS(NULL,in,out,&written);
  ALIAS((uint8_t *)scratch+1,in,out,&written);
  ALIAS(scratch,in,in,&written);
  ALIAS(scratch,in,(uint8_t *)scratch,&written);
  ALIAS(scratch,(uint8_t *)scratch,out,&written);
  ALIAS(scratch,in,out,(size_t *)scratch);
  ALIAS(scratch,in,out,NULL);
  ALIAS(scratch,in,file.bytes,&written);
  ALIAS(scratch,in,(uint8_t *)&ok,&written);
  ALIAS(scratch,in,(uint8_t *)(entry.scalar?(const void *)entry.scalar:
                                            (const void *)entry.packet),&written);
  ALIAS(scratch,in,out,(size_t *)out);
  ALIAS(scratch,in,out,(size_t *)in);
  ALIAS(scratch,in,out,(size_t *)file.bytes);
  CHECK(written==13);
#undef ALIAS
  for (size_t i=0;i<file.len;i++) {
    file.bytes[i]^=1;
    refusal(evm_validate(entry,file.bytes,file.len,&readback),"REFUSE_MODULE");
    file.bytes[i]^=1;
    refusal(evm_validate(entry,file.bytes,i,&readback),"REFUSE_MODULE");
  }
  refusal(evm_validate(entry,file.bytes,SIZE_MAX,&readback),"REFUSE_MODULE");
  refusal(evm_validate(entry,file.bytes,file.len+1,&readback),"REFUSE_MODULE");
  file.bytes[10]^=1;
  DENY(&ok,EVM_SPACE,n,cert.output,"REFUSE_MODULE");
  file.bytes[10]^=1;
#undef DENY
}

static void contracts(void) {
  IR s;
  EntryId id={.name="two"};
  Plan p={.inputs=2,.count=3,.arg={{M_WORD,UINT64_MAX},{M_WORD,UINT64_MAX}},
          .result={M_MAYBE,UINT64_MAX},
          .code={{.op=M_ARG,.x=0},{.op=M_ARG,.x=1},{.op=M_TRY_ADD,.x=0,.y=1}}};
  EvmEntry e={&s,NULL};
  CHECK(!ir_init(&s,&id,&p));
  in[7]=19; in[15]=23;
  const uint8_t answer[]={0,1,0,0,0,0,0,0,0,42};
  exercise(e,16,answer,10);
  EvmCert proof;
  uint8_t *fields[]={s.entry.rules.v,s.entry.definition.v,s.entry.type.v};
  for (unsigned i=0;i<3;i++) {
    fields[i][0]^=1;
    refusal(evm_validate(e,file.bytes,file.len,&proof),"REFUSE_MODULE");
    fields[i][0]^=1;
  }
  s.entry.name[0]='T';
  refusal(evm_validate(e,file.bytes,file.len,&proof),"REFUSE_MODULE");
  s.entry.name[0]='t';
  s.plan.code[2].op=M_TRY_MUL;
  refusal(evm_validate(e,file.bytes,file.len,&proof),"REFUSE_MODULE");
  /* Operand 2 names the instruction's own result, which is not yet
     defined. The IR check refuses it and evm_build reports that code. */
  s.plan.code[2].x=2;
  IRImage bad;
  IR back;
  const char *why=ir_encode(&s,&bad);
  if (!why) why=ir_decode(&s,bad.bytes,bad.len,&back);
  CHECK(why);
  refusal(evm_build(e,&file),why);
  ByteIR packet;
  e=(EvmEntry){NULL,&packet};
  for (unsigned pages=0;pages<2;pages++) {
    for (unsigned op=0;op<(pages?PV_PAGE_OPS:PV_OPERATIONS);op++) {
      CHECK(!(pages?page_init(&packet,id,op):byte_init(&packet,id,op)));
      if (pages?(op!=8 && op!=9):op>1) {
        refusal(evm_build(e,&file),"REFUSE_TARGET");
        continue;
      }
      uint8_t expected[BYTE_OUT];
      size_t z=0;
      memset(in,0,sizeof in);
      CHECK(!byte_eval(&packet,&packet.cost,in,8,expected,sizeof expected,&z));
      exercise(e,8,expected,z);
      CHECK(file.cert.depth==(!pages && !op?2u:1u));
    }
  }
}

int main(void) {
  arithmetic(); analysis();
  const unsigned lengths[]={1,8,22,23,31,32,33,704,705,24575,24576,24577};
  for (size_t i=0;i<sizeof lengths/sizeof *lengths;i++) creation(lengths[i]);
  contracts();
  printf("evm limits: %u assertions, %u exact refusals\n",checks,denied);
  return 0;
}
