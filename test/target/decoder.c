/* Exercise the safety pass apart from full byte-for-byte binding.
   The small bodies need to be safe, not translations of the entry. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "target/binary.h"

static unsigned checks;
static IR ir;
static WasmFrame vm;
static WasmCert cert;
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"decoder:%d: %s\n",__LINE__,#x); exit(1); } checks++; } while (0)
#define LOCALS 1,4,0x7e
#define END 0x41,9,0x0b
#define OK(...) do { const uint8_t b[]={__VA_ARGS__}; CHECK(decode_body(&ir,b,sizeof b,&vm,&cert)); } while (0)
#define BAD(...) do { const uint8_t b[]={__VA_ARGS__}; CHECK(!decode_body(&ir,b,sizeof b,&vm,&cert)); } while (0)
#define GET(i) 0x20,i
#define SET(i) 0x21,i
#define I64(n) 0x42,n
#define I32(n) 0x41,n

static void structure(void) {
  OK(LOCALS,END);
  CHECK(cert.ops==2 && cert.locals==5 && cert.peak==1);
  OK(LOCALS,GET(0),0x04,0x40,I32(0),0x0f,0x0b,END);
  CHECK(cert.ops==7);
  BAD(0,END);
  BAD(1,3,0x7e,END);
  BAD(1,4,0x7f,END);
  BAD(1,0x84,0,0x7e,END);
  BAD(1,0x84,0x80,0x80,0x80,0x10,0x7e,END);
  BAD(LOCALS);
  BAD(LOCALS,I32(9));
  BAD(LOCALS,END,0);
  BAD(LOCALS,I32(8),0x0b);
  BAD(LOCALS,I64(9),0x0b);
  BAD(LOCALS,GET(1),END);
  BAD(LOCALS,GET(0),SET(1),END);
  BAD(LOCALS,GET(5),SET(1),END);
  BAD(LOCALS,I64(1),SET(0),END);
  BAD(LOCALS,SET(1),END);
  BAD(LOCALS,0x7c,END);
  BAD(LOCALS,GET(1),0x04,0x40,I32(0),0x0f,0x0b,END);
  BAD(LOCALS,GET(0),0x04,0x40,I32(10),0x0f,0x0b,END);
  BAD(LOCALS,GET(0),0x04,0x40,I32(0),0x0b,END);
  BAD(LOCALS,0x10,0,END);
  BAD(LOCALS,0x03,0x40,0x0c,0,0x0b,END);
  BAD(LOCALS,0x40,0,END);
  BAD(LOCALS,0,END);
  BAD(LOCALS,I64(0x80),0,SET(1),END);
  BAD(LOCALS,I64(0xff),0x7f,SET(1),END);
  BAD(LOCALS,I64(0xff),0xff,0xff,0xff,0xff,0xff,0xff,0xff,0xff,1,SET(1),END);
  BAD(LOCALS,I64(0x80));
  BAD(LOCALS,I32(0x89),0,0x0b);
}

static void safety(void) {
  OK(LOCALS,I32(0),0x31,0,15,SET(1),END);
  BAD(LOCALS,I32(0),0x31,0,16,SET(1),END);
  BAD(LOCALS,I32(1),0x31,0,0,SET(1),END);
  BAD(LOCALS,GET(0),0x31,0,0,SET(1),END);
  BAD(LOCALS,I32(0),0x31,1,0,SET(1),END);
  OK(LOCALS,I32(0),GET(4),0x3c,0,72,END);
  BAD(LOCALS,I32(0),GET(4),0x3c,0,73,END);
  BAD(LOCALS,I32(0),GET(4),0x3c,0,63,END);
  BAD(LOCALS,I32(0),GET(4),0x3c,0,0xff,0xff,0xff,0xff,15,END);
  OK(LOCALS,GET(1),I64(1),GET(2),GET(2),0x50,0x1b,0x80,SET(4),END);
  BAD(LOCALS,GET(1),I64(0),GET(2),GET(2),0x50,0x1b,0x80,SET(4),END);
  BAD(LOCALS,GET(1),I64(1),GET(2),GET(1),0x50,0x1b,0x80,SET(4),END);
  BAD(LOCALS,GET(1),GET(2),0x80,SET(4),END);
  BAD(LOCALS,GET(1),I64(0),0x82,SET(4),END);
  /* A local assignment must invalidate any outstanding origin facts. */
  BAD(LOCALS,GET(1),I64(1),GET(2),I64(1),SET(2),GET(2),0x50,0x1b,0x80,SET(4),END);
  BAD(LOCALS,GET(1),GET(1),GET(1),GET(1),GET(1),GET(1),GET(1),GET(1),GET(1),
      SET(2),SET(2),SET(2),SET(2),SET(2),SET(2),SET(2),SET(2),SET(2),END);
  static uint8_t b[WASM_MAX_BYTES];
  memcpy(b,(uint8_t[]){LOCALS},3);
  size_t n=3;
  for (unsigned i=0;i<WASM_OPS/2;i++) {
    memcpy(b+n,(uint8_t[]){I64(0),SET(3)},4);
    n+=4;
  }
  memcpy(b+n,(uint8_t[]){END},3);
  CHECK(!decode_body(&ir,b,n+3,&vm,&cert));
  CHECK(!decode_body(&ir,b,SIZE_MAX,&vm,&cert));
}

/* Both sums drain the entire stack before their single local write.
   Only peak height distinguishes the two cases. */
static int sum_body(unsigned terms) {
  uint8_t b[40]={LOCALS};
  size_t n=3;
  if (terms!=8 && terms!=9) exit(1);
  for (unsigned i=0;i<terms;i++) {
    b[n++]=0x20;
    b[n++]=1;
  }
  for (unsigned i=1;i<terms;i++) b[n++]=0x7c;
  memcpy(b+n,(uint8_t[]){SET(1),END},5);
  return decode_body(&ir,b,n+5,&vm,&cert);
}

/* One store of an extended i32 adds exactly one instruction to the
   4095 pairs of constant and local.set, before the final two ops. */
static int long_body(unsigned ops) {
  static uint8_t b[16392]={LOCALS};
  size_t n=3;
  if (ops!=8192 && ops!=8193) exit(1);
  for (unsigned i=0;i<4095;i++) {
    int extend=i==0 && ops==8193;
    b[n++]=extend ? 0x41 : 0x42;
    b[n++]=0;
    if (extend) b[n++]=0xad;
    b[n++]=0x21;
    b[n++]=1;
  }
  memcpy(b+n,(uint8_t[]){END},3);
  return decode_body(&ir,b,n+3,&vm,&cert);
}

int main(void) {
  EntryId id={.name="test"};
  Plan p={0};
  p.inputs=2;
  p.arg[0]=p.arg[1]=p.result=(MType){M_WORD,UINT64_MAX};
  p.count=1;
  p.code[0]=(Step){M_ARG,0,0,0,0};
  CHECK(!ir_init(&ir,&id,&p));
  structure();
  safety();
  CHECK(sum_body(8));
  CHECK(cert.peak==8);
  CHECK(!sum_body(9));
  CHECK(long_body(8192));
  CHECK(cert.ops==8192 && cert.peak==1);
  CHECK(!long_body(8193));
  OK(LOCALS,GET(0),I32(0x7f),0x47,0x04,0x40,I32(0),0x0f,0x0b,END);
  CHECK(vm.code[1].imm==0xffffffffu);
  OK(LOCALS,GET(0),0x41,0x80,0x80,0x80,0x80,0x78,0x47,0x04,0x40,I32(0),0x0f,0x0b,END);
  CHECK(vm.code[1].imm==0x80000000u);
  printf("target: %u independent body decoding and safety checks passed\n",checks);
  return 0;
}
