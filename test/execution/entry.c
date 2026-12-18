/* Independent observations on the checked source and actual artifacts. */
#include <setjmp.h>
#include "test.h"
#include "execution/bind.h"
#include "front/front.h"
#include "kernel/profile.h"
#include "target/wasm.h"
#include "target/js.h"
#include "target/evm.h"
#include "bytes/internal.h"

static WasmFrame wasm_space;
static WasmFile wasm;
static EvmFile evm;
static uint64_t evm_space[EVM_SPACE/8];

static void source(Kernel *k,const char *path) {
  char text[4096];
  FILE *f=fopen(path,"rb");
  REQUIRE(f);
  size_t n=fread(text,1,sizeof text,f);
  REQUIRE(n<sizeof text && !ferror(f) && !fclose(f));
  k->file=path;
  k->fuel=4000000;
  arena_init(&k->arena,256u<<20);
  const char *pre="kernel/prelude.lang";
  TokenList tokens;
  REQUIRE(lex_source(&k->arena,pre,(const char *)domain_source,domain_source_len,&tokens,&k->diag));
  REQUIRE(parse_source(&k->arena,pre,ORIGIN_DOMAIN,&tokens,&k->decls,&k->diag));
  REQUIRE(lex_source(&k->arena,path,text,n,&tokens,&k->diag));
  REQUIRE(parse_source(&k->arena,path,ORIGIN_PROGRAM,&tokens,&k->decls,&k->diag));
  program(k);
  REQUIRE(k->done>=4);
  k->owner=k->done-3;
  k->site=k->decls.items[k->owner].body;
  k->name=k->defs[k->owner].name;
  REQUIRE(!strcmp(k->name,"plus") && !strcmp(k->defs[k->owner-1].name,"Word"));
}

static void compare_source(Kernel *k,const XClaim *c,uint64_t y) {
  Judgement j=k->defs[k->owner].value;
  N *v=j.x,*t=whnf(k,j.ty);
  for (unsigned i=0;i<2;i++) {
    REQUIRE(t->tag==PI && whnf(k,t->a[0])->tag==NAT);
    v=app_typed(k,v,literal(k,NUM,i?y:c->x),whnf(k,t->a[0]));
    t=whnf(k,t->a[2]);
  }
  v=whnf(k,v);
  REQUIRE(t->tag==OPTION && (v->tag==SOME || v->tag==NONE));
  uint8_t out[10]={0};
  if (v->tag==SOME) {
    N *n=whnf(k,v->a[0]);
    REQUIRE(n->tag==NUM);
    out[1]=1;
    integer(out+2,n->val);
  }
  REQUIRE(c->written==(v->tag==NONE?2u:10u) && !memcmp(out,c->answer,c->written));
}

static uint64_t read_value(const uint8_t *p,unsigned n) {
  uint64_t v=0;
  while (n--) v=v*256+*p++;
  return v;
}

static void target(const uint8_t *p,const uint8_t *image,size_t n,Budget b) {
  uint8_t hash[32];
  pv_keccak256(image,(unsigned)n,hash);
  REQUIRE(!memcmp(p,hash,32) && read_value(p+32,4)==n);
  REQUIRE(read_value(p+36,8)==b.steps && read_value(p+44,8)==b.frames);
  REQUIRE(read_value(p+52,8)==b.stack && read_value(p+60,8)==b.bytes);
}

static void compare(Kernel *k,XProgram *out) {
  const IR *ir=checked_entry(k,k->owner);
  IRImage image;
  REQUIRE(!ir_encode(ir,&image) && image.len==206);
  REQUIRE(!memcmp(out->bytes,"pv11plus",8) && !memcmp(out->bytes+8,image.bytes,206));
  EntryId dep=entry_identity(k,k->owner-1);
  REQUIRE(!memcmp(out->bytes+214,dep.definition.v,32));
  REQUIRE(ir->plan.count==3 && ir->plan.code[0].op==M_ARG && ir->plan.code[0].x==0);
  REQUIRE(ir->plan.code[1].op==M_ARG && ir->plan.code[1].x==1);
  REQUIRE(ir->plan.code[2].op==M_TRY_ADD && !ir->plan.code[2].x && ir->plan.code[2].y==1);
  WasmCert wc;
  REQUIRE(!wasm_build(ir,&wasm,&wasm_space,&wc) && wasm.len==613);
  target(out->bytes+246,wasm.bytes,wasm.len,wc.cost);
  const Js *js=checked_js(k,k->owner);
  REQUIRE(js && js->scalar && js->len==6994);
  target(out->bytes+314,js->source,js->len,js->cost);
  EvmEntry entry={ir,NULL};
  REQUIRE(!evm_build(entry,&evm) && evm.len==368);
  EvmCert ec;
  REQUIRE(!evm_validate(entry,evm.bytes,evm.len,&ec));
  target(out->bytes+382,evm.bytes,evm.len,ec.host);
  REQUIRE(read_value(out->bytes+450,8)==ec.vm.gas && read_value(out->bytes+458,4)==ec.depth);
  REQUIRE(read_value(out->bytes+462,8)==ec.call && read_value(out->bytes+470,8)==ec.create);
  REQUIRE(read_value(out->bytes+478,8)==ec.deploy);
  EvmPermit permit={ec.host,ec.vm.gas,ec.depth};
  const uint64_t words[][2]={
    {0,0},{19,23},{UINT64_MAX-1,1},{UINT64_MAX,1},
    {UINT64_MAX,UINT64_MAX},{0xffffffffULL,1},{0xffffffffffffULL,0x10002}
  };
  for (unsigned i=0;i<sizeof words/sizeof *words;i++) {
    uint8_t input[16],got[10];
    XClaim c;
    XOpening w;
    example(&c,&w,words[i][0],words[i][1]);
    integer(input,c.x);
    integer(input+8,w.y);
    compare_source(k,&c,w.y);
    Frame frame;
    REQUIRE(!ir_run(ir,&ir->cost,&frame,sizeof frame,input,16));
    REQUIRE(frame.written==c.written && !memcmp(frame.output,c.answer,c.written));
    size_t n;
    REQUIRE(!wasm_launch(ir,wasm.bytes,wasm.len,&wc.cost,&wasm_space,sizeof wasm_space,
                         input,16,got,sizeof got,&n));
    REQUIRE(n==c.written && !memcmp(got,c.answer,n));
    /* js_run compares received length and all bytes before delivery. */
    js_run(k,js,&js->cost,input,16);
    REQUIRE(!evm_launch(entry,evm.bytes,evm.len,&permit,evm_space,sizeof evm_space,
                        input,16,got,sizeof got,&n));
    REQUIRE(n==c.written && !memcmp(got,c.answer,n));
  }
  uint8_t input[17]={0},got[10];
  Frame frame;
  for (unsigned len=0;len<=17;len++) if (len!=16) {
    size_t n=99;
    REQUIRE(ir_run(ir,&ir->cost,&frame,sizeof frame,input,len));
    REQUIRE(wasm_launch(ir,wasm.bytes,wasm.len,&wc.cost,&wasm_space,sizeof wasm_space,
                        input,len,got,sizeof got,&n) && n==99);
    REQUIRE(evm_launch(entry,evm.bytes,evm.len,&permit,evm_space,sizeof evm_space,
                       input,len,got,sizeof got,&n) && n==99);
  }
}

void vector_entry(XProgram *out) {
  jmp_buf stop;
  if (setjmp(stop)) exit(1);
  Kernel k={0};
  k.abort=&stop;
  source(&k,"test/execution/addition.lang");
  REQUIRE(xp_record(&k,k.owner,out));
  arena_release(&k.arena);
}

void test_entry(XProgram *out) {
  jmp_buf stop;
  if (setjmp(stop)) {
    fputs("unexpected kernel refusal in execution test\n",stderr);
    exit(1);
  }
  Kernel k={0};
  k.abort=&stop;
  source(&k,"test/execution/addition.lang");
  REQUIRE(xp_record(&k,k.owner,out));
  REQUIRE(k.admitted);
  XProgram bad;
  REQUIRE(!xp_record(&k,k.done,&bad) && !xp_record(&k,k.owner-1,&bad));
  compare(&k,out);
  arena_release(&k.arena);
  Kernel other={0};
  other.abort=&stop;
  source(&other,"test/execution/changed.lang");
  const IR *other_ir=checked_entry(&other,other.owner);
  IRImage other_image;
  REQUIRE(!ir_encode(other_ir,&other_image) && other_image.len==206);
  REQUIRE(memcmp(other_image.bytes+37,out->bytes+8+37,32));
  REQUIRE(!memcmp(other_image.bytes+170,out->bytes+8+170,36));
  XClaim c;
  XOpening w;
  example(&c,&w,19,23);
  uint8_t statement[XP_STATEMENT];
  REQUIRE(!xp_record(&other,other.owner,&bad) || !xp_statement(&bad,&c,statement,sizeof statement));
  arena_release(&other.arena);
  puts("execution: changed dependency refused, 7 complete source/IR/Wasm/JS/EVM frames");
}
