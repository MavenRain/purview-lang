/* Compute each answer from data written by the independent C cases,
   the checked source term, the evaluator, the IR and two Wasm runners. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include "checks.h"
#include <unistd.h>
#include <sys/wait.h>
#include <wasm.h>
#include "front/front.h"
#include "target/byte.h"
#include "../js/vectors.h"
#ifdef TEST_PAGES
#include "../s8/model.h"
#define OPERATIONS PAGE_COUNT
#define INITIALIZE page_init
#else
#define INITIALIZE byte_init
#endif

typedef struct {
  size_t slot;
  ByteIR ir;
  IRImage image;
  ByteFile module;
  Budget cost;
  wasm_store_t *store;
  wasm_module_t *compiled;
  wasm_instance_t *instance;
  wasm_extern_vec_t exports;
  wasm_memory_t *memory;
  wasm_func_t *run;
  unsigned some,none;
} Program;

static Program programs[OPERATIONS];
static Kernel source;
static wasm_engine_t *engine;
static void *scratch;
static unsigned checks,refusals,negative;
static uint8_t input[DATA_MAX+9],output[9300],answer[9300];
static const char *const names[]={
#ifdef TEST_PAGES
  "provePoint","checkPoint","ethGetProof","proveRange","checkRange","proveChanges",
  "changeStructure","checkChanges","collectItems","checkEnvelope","completedCalls"
#else
  "sha256","keccak256","forgetRows","publishRows","canonicalRows","rootRows",
  "logicalDelta","publishedChanges","rebaseRows","replaceRows","applyChanges",
  "maskDelta","applyLogical","storageRoot","rootExterior","erasePrefix","lookupRows"
#endif
};

static void external(Program *p,int32_t size,size_t n) {
  uint8_t *m=(uint8_t *)wasm_memory_data(p->memory);
  /* Keep the constants. Vary the stack and all I/O scratch before reuse. */
  memset(m,0x57,40960);
  memset(m+45056,0x93,65536-45056);
  if (size>=0 && size<=8201) memcpy(m+45056,input,(unsigned)size);
  wasm_val_t len=WASM_I32_VAL(size),res=WASM_I32_VAL(-1);
  wasm_val_vec_t args={1,&len},result={1,&res};
  CHECK(!wasm_func_call(p->run,&args,&result));
  CHECK(res.kind==WASM_I32 && res.of.i32==(int32_t)n);
  CHECK(wasm_memory_size(p->memory)==1);
  if (size>=0 && size<=8201) CHECK(!memcmp(m+45056,input,(unsigned)size));
  CHECK(m[53263]==0x93 && m[53264+9226]==0x93 && m[65535]==0x93);
  if (n) {
    CHECK(!memcmp(m+53264,answer,n));
    for (size_t i=n;i<9226;i++) CHECK(m[53264+i]==0x93);
  }
  else {
    for (unsigned i=0;i<9226;i++) CHECK(m[53264+i]==0x93);
    negative++;
  }
}

static void validate(const ByteFile *m) {
  char path[1200];
  const char *d=getenv("TMPDIR");
  CHECK(snprintf(path,sizeof path,"%s/pv-bytes.XXXXXX",d?d:"/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  CHECK(fd>=0 && write(fd,m->bytes,m->len)==(ssize_t)m->len && !close(fd));
  pid_t pid=fork();
  CHECK(pid>=0);
  if (!pid) {
    execlp("wasm-validate","wasm-validate",path,(char *)NULL);
    _exit(127);
  }
  int status;
  CHECK(waitpid(pid,&status,0)==pid && WIFEXITED(status) && !WEXITSTATUS(status));
  CHECK(!unlink(path));
}

static void instantiate(Program *p) {
  validate(&p->module);
  wasm_byte_vec_t bytes={p->module.len,(char *)p->module.bytes};
  p->store=wasm_store_new(engine);
  CHECK(p->store && wasm_module_validate(p->store,&bytes));
  p->compiled=wasm_module_new(p->store,&bytes);
  CHECK(p->compiled);
  wasm_importtype_vec_t imports;
  wasm_module_imports(p->compiled,&imports);
  CHECK(imports.size==0);
  wasm_importtype_vec_delete(&imports);
  wasm_extern_vec_t empty=WASM_EMPTY_VEC;
  wasm_trap_t *trap=NULL;
  p->instance=wasm_instance_new(p->store,p->compiled,&empty,&trap);
  CHECK(!trap && p->instance);
  wasm_instance_exports(p->instance,&p->exports);
  CHECK(p->exports.size==2);
  p->memory=wasm_extern_as_memory(p->exports.data[0]);
  p->run=wasm_extern_as_func(p->exports.data[1]);
  CHECK(p->memory && p->run && wasm_memory_data_size(p->memory)==65536);
  wasm_memorytype_t *mt=wasm_memory_type(p->memory);
  const wasm_limits_t *limits=wasm_memorytype_limits(mt);
  CHECK(limits->min==1 && limits->max==1);
  wasm_memorytype_delete(mt);
  CHECK(wasm_func_param_arity(p->run)==1 && wasm_func_result_arity(p->run)==1);
}

static void word(uint8_t *p,uint64_t x) {
  for (int i=7;i>=0;i--) { p[i]=(uint8_t)x; x>>=8; }
}
static void interpret(Program *p,const V *in,const V *want) {
  Kernel k=source;
  arena_init(&k.arena,64u<<20);
  k.trace=NULL;
  k.owner=p->slot;
  Judgement j=k.defs[k.owner].value;
  N *xs=node(&k,NIL,0);
  for (unsigned i=in->n;i>0;i--)
    xs=node(&k,CONS,2,literal(&k,FIN_LIT,in->p[i-1]),xs);
  N *x=whnf(&k,app_typed(&k,j.x,xs,whnf(&k,j.ty)->a[0]));
  CHECK(x->tag==(want?SOME:NONE));
  if (want) {
    x=whnf(&k,x->a[0]);
    for (unsigned i=0;i<want->n;i++) {
      CHECK(x->tag==CONS);
      N *b=whnf(&k,x->a[0]);
      CHECK(b->tag==FIN_LIT && b->val==want->p[i]);
      x=whnf(&k,x->a[1]);
    }
    CHECK(x->tag==NIL);
  }
  arena_release(&k.arena);
}

void compare(unsigned op,const V *in,const V *want,int line) {
  CHECK(op<OPERATIONS && in->n<=DATA_MAX);
  Program *p=programs+op;
  size_t m=in->n+8,n=want?want->n+10:2,z=0;
  word(input,in->n);
  memcpy(input+8,in->p,in->n);
  answer[0]=0;
  answer[1]=want!=NULL;
  if (want) {
    CHECK(n<=sizeof answer);
    word(answer+2,want->n); memcpy(answer+10,want->p,want->n); p->some++;
  } else p->none++;
  interpret(p,in,want);
  z=0;
  memset(output,0x39,sizeof output);
  CHECK(!byte_eval(&p->ir,&p->ir.cost,input,m,output,sizeof output,&z));
  CHECK(z==n && !memcmp(answer,output,n));
  z=0;
  memset(output,0x39,sizeof output);
  CHECK(!byte_ir_run(&p->ir,&p->ir.cost,scratch,BYTE_IR_SPACE,input,m,output,sizeof output,&z));
  CHECK(z==n && !memcmp(answer,output,n));
  z=0;
  memset(output,0x39,sizeof output);
  const char *err=byte_launch(&p->ir,p->module.bytes,p->module.len,&p->cost,
                               scratch,BYTE_WASM_SPACE,input,m,output,sizeof output,&z);
  if (err) fprintf(stderr,"op %u case %d refused with %s\n",op,line,err);
  CHECK(!err && z==n && !memcmp(answer,output,n) && output[n]==0x39);
  external(p,(int32_t)m,n);
  vector_case(op,input,m,answer,n,NULL);
  checks++;
}

static void rejected(const char *code,const char *actual) {
  CHECK(actual && !strcmp(actual,code));
  refusals++;
}
static void deny(Program *p,int wasm,const Budget *b,void *s,size_t cap,
                 size_t n,size_t outcap,const char *code) {
  size_t written=4321;
  memset(output,0x41,sizeof output);
  if (!wasm && s && cap==BYTE_IR_SPACE) {
    rejected(code,byte_eval(&p->ir,b,input,n,output,outcap,&written));
    CHECK(written==4321);
    for (unsigned i=0;i<sizeof output;i++) CHECK(output[i]==0x41);
  }
  const char *e=wasm?
      byte_launch(&p->ir,p->module.bytes,p->module.len,b,s,cap,input,n,output,outcap,&written):
      byte_ir_run(&p->ir,b,s,cap,input,n,output,outcap,&written);
  rejected(code,e);
  if (wasm && n<=sizeof input && (!strcmp(code,"REFUSE_ENCODING") ||
                                  (b && !strcmp(code,"REFUSE_BOUND"))))
    vector_case(p->ir.op,input,n,NULL,0,code);
  CHECK(written==4321);
  for (unsigned i=0;i<sizeof output;i++) CHECK(output[i]==0x41);
}

static void limits(Program *p) {
  memset(input,0,sizeof input);
  /* A writable range must not alias any input or another output.
     Pass large enough allocations even for the refusal cases. */
  size_t z=437;
  memset(output,0,sizeof output);
  rejected("REFUSE_MEMORY",byte_eval(&p->ir,&p->ir.cost,output,8,output,sizeof output,&z));
  rejected("REFUSE_MEMORY",byte_ir_run(&p->ir,&p->ir.cost,scratch,BYTE_IR_SPACE,
            output,8,output,sizeof output,&z));
  rejected("REFUSE_MEMORY",byte_launch(&p->ir,p->module.bytes,p->module.len,&p->cost,
            scratch,BYTE_WASM_SPACE,output,8,output,sizeof output,&z));
  CHECK(z==437);
  for (unsigned i=0;i<sizeof output;i++) CHECK(!output[i]);
  deny(p,1,&p->cost,(uint8_t *)scratch+1,BYTE_WASM_SPACE,8,9226,"REFUSE_MEMORY");
  rejected("REFUSE_MEMORY",byte_ir_run(&p->ir,&p->ir.cost,scratch,BYTE_IR_SPACE,
            input,8,(uint8_t *)scratch+1,9226,&z));
  rejected("REFUSE_MEMORY",byte_launch(&p->ir,p->module.bytes,p->module.len,&p->cost,
            scratch,BYTE_WASM_SPACE,input,8,(uint8_t *)scratch+1,9226,&z));
  Budget unused;
  rejected("REFUSE_MEMORY",byte_validate(&p->ir,p->module.bytes,p->module.len,
            (uint8_t *)scratch+1,BYTE_WASM_SPACE,&unused));
  rejected("REFUSE_MEMORY",byte_build(&p->ir,&p->module,(uint8_t *)scratch+1,
            BYTE_WASM_SPACE,&unused));
  /* A direct loader call must check the stated capacity even if the
     underlying allocation would be large enough for the decode. */
  for (int short_by_one=0;short_by_one<2;short_by_one++) {
    size_t cap=short_by_one?BYTE_WASM_SPACE-1:0;
    Budget result={1,2,3,4};
    rejected("REFUSE_MEMORY",byte_build(&p->ir,&p->module,scratch,cap,&result));
    rejected("REFUSE_MEMORY",byte_validate(&p->ir,p->module.bytes,p->module.len,
              scratch,cap,&result));
    CHECK(result.steps==1 && result.frames==2 && result.stack==3 && result.bytes==4);
  }
  CHECK(z==437);
  for (int w=0;w<=1;w++) {
    Budget want=w?p->cost:p->ir.cost;
    size_t cap=w?BYTE_WASM_SPACE:BYTE_IR_SPACE;
    CHECK(want.steps && want.frames && want.stack && want.bytes>=cap+8200+9226);
    deny(p,w,NULL,scratch,cap,8,9226,"REFUSE_BOUND");
    deny(p,w,&want,NULL,cap,8,9226,"REFUSE_MEMORY");
    deny(p,w,&want,scratch,cap-1,8,9226,"REFUSE_MEMORY");
    deny(p,w,&want,scratch,cap,8,9225,"REFUSE_MEMORY");
    Budget low=want; --low.steps;
    deny(p,w,&low,scratch,cap,8,9226,"REFUSE_STEPS");
    low=want; --low.frames;
    deny(p,w,&low,scratch,cap,8,9226,"REFUSE_STACK");
    low=want; --low.stack;
    deny(p,w,&low,scratch,cap,8,9226,"REFUSE_STACK");
    low=want; --low.bytes;
    deny(p,w,&low,scratch,cap,8,9226,"REFUSE_MEMORY");
    deny(p,w,&want,scratch,cap,0,9226,"REFUSE_ENCODING");
    deny(p,w,&want,scratch,cap,7,9226,"REFUSE_ENCODING");
    deny(p,w,&want,scratch,cap,9,9226,"REFUSE_ENCODING");
    word(input,8193);
    deny(p,w,&want,scratch,cap,8201,9226,"REFUSE_ENCODING");
    if (w) external(p,8201,0);
    word(input,UINT64_MAX);
    deny(p,w,&want,scratch,cap,8,9226,"REFUSE_ENCODING");
    if (w) external(p,8,0);
    word(input,0);
    deny(p,w,&want,scratch,cap,SIZE_MAX,9226,"REFUSE_ENCODING");
  }
  external(p,-1,0);
  external(p,7,0);
  external(p,9,0);
  ByteIR decoded;
  IRImage *a=&p->image;
  for (size_t i=0;i<a->len;i++) {
    rejected("REFUSE_IR",byte_ir_decode(&p->ir,a->bytes,i,&decoded));
    a->bytes[i]^=1;
    rejected("REFUSE_IR",byte_ir_decode(&p->ir,a->bytes,a->len,&decoded));
    a->bytes[i]^=1;
  }
  rejected("REFUSE_IR",byte_ir_decode(&p->ir,a->bytes,a->len+1,&decoded));
  rejected("REFUSE_IR",byte_ir_decode(&p->ir,a->bytes,SIZE_MAX,&decoded));
  ByteFile *m=&p->module;
  Budget keep={1,2,3,4}, c=keep;
  rejected("REFUSE_MEMORY",byte_build(&p->ir,NULL,scratch,BYTE_WASM_SPACE,&c));
  rejected("REFUSE_MEMORY",byte_build(&p->ir,m,scratch,BYTE_WASM_SPACE,NULL));
  rejected("REFUSE_MEMORY",byte_validate(&p->ir,m->bytes,m->len,scratch,BYTE_WASM_SPACE,NULL));
  rejected("REFUSE_MODULE",byte_validate(&p->ir,NULL,0,scratch,BYTE_WASM_SPACE,&c));
  rejected("REFUSE_MODULE",byte_validate(&p->ir,m->bytes,m->len-1,scratch,BYTE_WASM_SPACE,&c));
  rejected("REFUSE_MODULE",byte_validate(&p->ir,m->bytes,m->len+1,scratch,BYTE_WASM_SPACE,&c));
  rejected("REFUSE_MODULE",byte_validate(&p->ir,m->bytes,SIZE_MAX,scratch,BYTE_WASM_SPACE,&c));
  for (size_t i=0;i<m->len;i+=53) {
    m->bytes[i]^=1;
    rejected("REFUSE_MODULE",byte_validate(&p->ir,m->bytes,m->len,scratch,BYTE_WASM_SPACE,&c));
    m->bytes[i]^=1;
  }
  CHECK(!memcmp(&c,&keep,sizeof c));
  m->bytes[m->len-1]^=128;
  deny(p,1,&p->cost,scratch,BYTE_WASM_SPACE,8,9226,"REFUSE_MODULE");
  m->bytes[m->len-1]^=128;
  ByteIR bad=p->ir;
  rejected("REFUSE_IR",INITIALIZE(NULL,p->ir.entry,0));
  rejected("REFUSE_IR",INITIALIZE(&bad,p->ir.entry,OPERATIONS));
  CHECK(!memcmp(&bad,&p->ir,sizeof bad));
  bad.op=OPERATIONS;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  rejected("REFUSE_IR",byte_eval(&bad,&bad.cost,input,8,output,sizeof output,NULL));
  bad=p->ir; bad.cost.steps--;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  bad=p->ir; bad.cost.stack++;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  bad=p->ir; bad.cost.frames=0;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  bad=p->ir; bad.cost.bytes--;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  bad=p->ir; bad.entry.name[0]=0;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
#ifdef TEST_PAGES
  bad=p->ir; bad.pages=0;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  bad=p->ir; bad.pages=2;
  rejected("REFUSE_IR",byte_ir_encode(&bad,a));
  CHECK(!byte_init(&bad,p->ir.entry,p->ir.op));
  rejected("REFUSE_IR",byte_ir_decode(&bad,a->bytes,a->len,&decoded));
  rejected("REFUSE_MODULE",byte_validate(&bad,m->bytes,m->len,scratch,BYTE_WASM_SPACE,&c));
#endif
}

#ifdef TEST_PAGES
/* All three value calculations and the external engine agree. The
   bounded launcher has to refuse during preflight, before entry. */
static void limited_trace(void) {
  V in,want;
  scan_trace(&in,&want);
  Program *p=programs+WORLD_TRACE;
  CHECK(in.n==8192 && want.n==8521);
  interpret(p,&in,&want);
  word(input,in.n);
  memcpy(input+8,in.p,in.n);
  answer[0]=0; answer[1]=1;
  word(answer+2,want.n);
  memcpy(answer+10,want.p,want.n);
  size_t z=0,n=in.n+8,len=want.n+10;
  memset(output,0x39,sizeof output);
  CHECK(!byte_eval(&p->ir,&p->ir.cost,input,n,output,sizeof output,&z));
  CHECK(z==len && !memcmp(answer,output,len) && output[len]==0x39);
  z=0;
  memset(output,0x39,sizeof output);
  CHECK(!byte_ir_run(&p->ir,&p->ir.cost,scratch,BYTE_IR_SPACE,input,n,output,sizeof output,&z));
  CHECK(z==len && !memcmp(answer,output,len) && output[len]==0x39);
  external(p,(int32_t)n,len);
  deny(p,1,&p->cost,scratch,BYTE_WASM_SPACE,n,sizeof output,"REFUSE_BOUND");
  puts("S8 trace: 64 partial reads agree, checked Wasm preflight refused");
}
#endif

static void compile(unsigned op) {
  Program *p=programs+op;
  Kernel k=source;
  arena_init(&k.arena,256u<<20);
  for (size_t i=0;i<k.done;i++)
    if (!strcmp(names[op],k.defs[i].name)) p->slot=i;
  CHECK(p->slot && byte_candidate(k.defs[p->slot].value));
  k.owner=p->slot;
  ByteIR *ir=checked_bytes(&k,p->slot);
  CHECK(ir && ir->op==op && !strcmp(ir->entry.name,names[op]));
  CHECK(!byte_ir_encode(ir,&p->image));
#ifdef TEST_PAGES
  CHECK(p->image.len==154+strlen(names[op]) && !memcmp(p->image.bytes,"pvir\3",5));
  CHECK(p->image.bytes[p->image.len-2]==96 && p->image.bytes[p->image.len-1]==op);
  CHECK(p->image.bytes[102+strlen(names[op])]==2);
#else
  CHECK(p->image.len<=4096 && !memcmp(p->image.bytes,"pvir\2",5));
#endif
  CHECK(!byte_ir_decode(ir,p->image.bytes,p->image.len,&p->ir));
  CHECK(!byte_build(&p->ir,&p->module,scratch,BYTE_WASM_SPACE,&p->cost));
  Budget b;
  CHECK(!byte_validate(&p->ir,p->module.bytes,p->module.len,scratch,BYTE_WASM_SPACE,&b));
  CHECK(b.steps==p->cost.steps && b.frames==p->cost.frames &&
        b.stack==p->cost.stack && b.bytes==p->cost.bytes);
#ifdef TEST_PAGES
  CHECK(ir->cost.steps==UINT64_C(135291505704) && ir->cost.frames==32 &&
        ir->cost.stack==16384 && ir->cost.bytes==295954);
  CHECK(b.steps==UINT64_C(135560124505) && b.frames==64 &&
        b.stack==22624 && b.bytes==851334);
#endif
  instantiate(p);
  oracle_entry(op,NULL,&p->ir,&p->image);
  vector_entry(op,source.file,names[op],&p->image);
  limits(p);
  arena_release(&k.arena);
}

static void load(void) {
  static char text[16384];
  source.fuel=4000000;
#ifdef TEST_PAGES
  source.file="lib/d6/entries.lang";
#else
  source.file="lib/d4/entries.lang";
#endif
  arena_init(&source.arena,256u<<20);
  FILE *f=fopen(source.file,"rb");
  CHECK(f);
  size_t n=fread(text,1,sizeof text,f);
  CHECK(n<sizeof text && !ferror(f) && !fclose(f));
  TokenList tokens;
  const char *pre="kernel/prelude.lang";
  CHECK(lex_source(&source.arena,pre,(const char *)domain_source,domain_source_len,&tokens,&source.diag));
  CHECK(parse_source(&source.arena,pre,ORIGIN_DOMAIN,&tokens,&source.decls,&source.diag));
  CHECK(lex_source(&source.arena,source.file,text,n,&tokens,&source.diag));
  CHECK(parse_source(&source.arena,source.file,ORIGIN_PROGRAM,&tokens,&source.decls,&source.diag));
  program(&source);
}

int main(void) {
  jmp_buf stop;
  if (setjmp(stop)) { fputs("unexpected kernel refusal\n",stderr); return 1; }
  source.abort=&stop;
  load();
  engine=wasm_engine_new();
  scratch=malloc(BYTE_WASM_SPACE+8);
  CHECK(scratch && engine && BYTE_IR_SPACE<=BYTE_WASM_SPACE);
  for (unsigned op=0;op<OPERATIONS;op++) compile(op);
  for (unsigned op=0;op<OPERATIONS;op++) {
    Program *p=programs+op,*q=programs+(op+1)%OPERATIONS;
    ByteIR other;
    Budget c;
    rejected("REFUSE_IR",byte_ir_decode(&p->ir,q->image.bytes,q->image.len,&other));
    rejected("REFUSE_MODULE",byte_validate(&p->ir,q->module.bytes,q->module.len,
              scratch,BYTE_WASM_SPACE,&c));
  }
#ifdef TEST_PAGES
  for (unsigned i=0;i<PAGE_COUNT;i++) {
    V empty={{0},0};
    BAD(i,empty);
  }
  limit_cases(); point_cases(); page_cases(); storage_cases(); product_cases(); world_cases();
  CHECK(checks==4776 && refusals==10092 && negative==55);
  world_products();
  CHECK(checks==6920 && refusals==10092 && negative==55);
  output_edges();
  CHECK(checks==6932 && refusals==10092 && negative==55);
  limit_products();
  CHECK(checks==15064 && refusals==10092 && negative==55);
  CHECK(programs[COLLECT_ITEMS].some==7918 && programs[COLLECT_ITEMS].none==15);
  CHECK(programs[FRAME_INFO].some==233 && programs[FRAME_INFO].none==10);
  limited_trace();
  CHECK(refusals==10093);
#else
  data_cases();
  unsigned cases=checks;
  CHECK(cases==836);
  model_cases();
  CHECK(checks-cases==38637);
  unsigned prior=checks;
  ethereum_cases();
  CHECK(checks-prior==2871);
  CHECK(refusals==10479 && negative==85);
#endif
  for (unsigned op=0;op<OPERATIONS;op++) {
    Program *p=programs+op;
#ifdef TEST_PAGES
    CHECK(p->some && p->none);
#else
    CHECK(p->some && (op<FORGET || p->none));
#endif
    printf("bytes %s ir=%zu wasm=%zu some=%u none=%u\n",
           names[op],p->image.len,p->module.len,p->some,p->none);
    wasm_extern_vec_delete(&p->exports);
    wasm_instance_delete(p->instance);
    wasm_module_delete(p->compiled);
    wasm_store_delete(p->store);
  }
  wasm_engine_delete(engine);
  arena_release(&source.arena);
  free(scratch);
#ifdef TEST_PAGES
  oracle_end(11,15064,56);
  printf("S8 target %d modules, %u cases, %u refusals, %u bad exports\n",
         OPERATIONS,checks,refusals,negative);
#else
  oracle_end(17,42344,85);
  printf("S7 target %d modules, %u cases, %u MerkleDB and %u Ethereum model comparisons, "
         "%u refusals, %u bad exports\n",
         OPERATIONS,cases,prior-cases,checks-prior,refusals,negative);
#endif
  return 0;
}
