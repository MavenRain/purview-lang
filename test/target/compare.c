/* The source oracle uses kernel application and head reduction. The last
   oracle calls the unmodified module with the Wasmtime C API. */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wasm.h>
#include "front/front.h"
#include "target/wasm.h"

static const char *which;
static uint8_t input[M_BYTES+1];
static unsigned size, answers, absences, refusals, modules, seen;
static const IR *entry;
static IR decoded;
static IRImage image;
static WasmFile module;
static WasmFrame vm;
static WasmCert cert;
static wasm_engine_t *engine;
static wasm_store_t *store;
static wasm_module_t *compiled;
static wasm_instance_t *instance;
static wasm_extern_vec_t exports;
static wasm_memory_t *memory;
static wasm_func_t *run;

static void fail(int line, const char *expr) {
  fprintf(stderr,"compare:%d: %s, entry %s, input 0x",line,expr,which);
  for (unsigned i=0;i<size;i++) fprintf(stderr,"%02x",(unsigned)input[i]);
  fputs("\n",stderr);
  exit(1);
}
#define CHECK(p) do { if (!(p)) fail(__LINE__,#p); } while (0)
#include "../js/vectors.h"

static void instantiate(void) {
  wasm_byte_vec_t bytes={module.len,(char *)module.bytes};
  store=wasm_store_new(engine);
  CHECK(store && wasm_module_validate(store,&bytes));
  compiled=wasm_module_new(store,&bytes);
  CHECK(compiled);
  wasm_importtype_vec_t imports;
  wasm_module_imports(compiled,&imports);
  CHECK(!imports.size);
  wasm_importtype_vec_delete(&imports);
  wasm_exporttype_vec_t types;
  wasm_module_exports(compiled,&types);
  CHECK(types.size==2);
  const wasm_name_t *m=wasm_exporttype_name(types.data[0]);
  const wasm_name_t *r=wasm_exporttype_name(types.data[1]);
  CHECK(m->size==6 && !memcmp(m->data,"memory",6));
  CHECK(r->size==3 && !memcmp(r->data,"run",3));
  wasm_exporttype_vec_delete(&types);
  wasm_extern_vec_t empty=WASM_EMPTY_VEC;
  wasm_trap_t *trap=NULL;
  instance=wasm_instance_new(store,compiled,&empty,&trap);
  CHECK(!trap && instance);
  wasm_instance_exports(instance,&exports);
  CHECK(exports.size==2);
  memory=wasm_extern_as_memory(exports.data[0]);
  run=wasm_extern_as_func(exports.data[1]);
  CHECK(memory && run && wasm_memory_size(memory)==1 && wasm_memory_data_size(memory)==65536);
  wasm_memorytype_t *mt=wasm_memory_type(memory);
  const wasm_limits_t *limits=wasm_memorytype_limits(mt);
  CHECK(limits->min==1 && limits->max==1);
  wasm_memorytype_delete(mt);
  CHECK(wasm_func_param_arity(run)==1 && wasm_func_result_arity(run)==1);
  modules++;
}

static void release(void) {
  wasm_extern_vec_delete(&exports);
  wasm_instance_delete(instance);
  wasm_module_delete(compiled);
  wasm_store_delete(store);
}

static void external(int32_t length, const uint8_t *want, size_t n) {
  uint8_t *p=(uint8_t *)wasm_memory_data(memory);
  memset(p,0xbc,80);
  p[65535]=0xab;
  memcpy(p,input,size);
  wasm_val_t x=WASM_I32_VAL(length), y=WASM_I32_VAL(-1);
  wasm_val_vec_t args={1,&x}, result={1,&y};
  CHECK(!wasm_func_call(run,&args,&result));
  CHECK(y.kind==WASM_I32 && y.of.i32==(int32_t)n);
  CHECK(!memcmp(p,input,size) && p[65535]==0xab);
  for (size_t i=size;i<64;i++) CHECK(p[i]==0xbc);
  if (n) CHECK(!memcmp(p+64,want,n));
  for (size_t i=64+n;i<80;i++) CHECK(p[i]==0xbc);
}

static void integer(uint8_t *buf, uint64_t n) {
  for (int i=7;i>=0;i--) { buf[i]=(uint8_t)n; n>>=8; }
}

/* Reconstruct the argument and result layouts from the source types,
   independently of the IR descriptors. */
static unsigned interpret(const Kernel *source, uint8_t *out) {
  Kernel k=*source;
  arena_init(&k.arena,16u<<20);
  k.trace=NULL;
  Judgement j=k.defs[k.owner].value;
  N *t=whnf(&k,j.ty), *x=j.x;
  unsigned offset=0;
  while (t->tag==PI) {
    N *a=whnf(&k,t->a[0]);
    int tag=a->tag==NAT ? NUM : a->tag==FIN ? FIN_LIT : a->tag==FLAG ? BIT : STAR;
    CHECK(tag!=STAR || a->tag==UNIT);
    unsigned len=tag==STAR ? 0 : tag==BIT ? 1 : 8;
    CHECK(offset+len<=size);
    uint64_t value=0;
    for (unsigned i=0;i<len;i++) value=value*256+input[offset++];
    if (tag==FIN_LIT) CHECK(value<whnf(&k,a->a[0])->val);
    if (tag==BIT) CHECK(value<=1);
    x=app_typed(&k,x,literal(&k,tag,value),a);
    t=whnf(&k,t->a[2]);
  }
  CHECK(offset==size);
  x=whnf(&k,x);
  out[0]=0;
  unsigned n=1;
  if (t->tag==OPTION) {
    CHECK(x->tag==SOME || x->tag==NONE);
    out[n++]=x->tag==SOME;
    if (x->tag==NONE) { arena_release(&k.arena); return n; }
    x=whnf(&k,x->a[0]);
    t=whnf(&k,t->a[0]);
  }
  if (t->tag==FLAG) {
    CHECK(x->tag==BIT && x->val<=1);
    out[n++]=(uint8_t)x->val;
  } else if (t->tag==UNIT) CHECK(x->tag==STAR);
  else {
    CHECK((t->tag==NAT && x->tag==NUM) || (t->tag==FIN && x->tag==FIN_LIT));
    if (t->tag==FIN) CHECK(x->val<whnf(&k,t->a[0])->val);
    integer(out+n,x->val);
    n+=8;
  }
  arena_release(&k.arena);
  return n;
}

static void good(Kernel *k) {
  Frame orig, common;
  uint8_t want[10], target[10];
  size_t n=0;
  unsigned len=interpret(k,want);
  CHECK(!machine_run(k->admitted,&orig,sizeof orig,1,M_STEPS,input,size));
  CHECK(orig.written==len && !memcmp(orig.output,want,len));
  CHECK(!ir_run(&decoded,&decoded.cost,&common,sizeof common,input,size));
  CHECK(common.written==len && !memcmp(common.output,want,len));
  CHECK(!wasm_launch(entry,module.bytes,module.len,&cert.cost,&vm,sizeof vm,
                     input,size,target,sizeof target,&n));
  CHECK(n==len && !memcmp(target,want,len));
  external((int32_t)size,want,len);
  vector_case(modules,input,size,want,len,NULL);
  answers++;
  if (entry->plan.result.kind==M_MAYBE && len==2) absences++;
}

static void bad(Kernel *k, unsigned length, const char *why) {
  Frame orig, common;
  uint8_t result[10];
  size_t n=17;
  orig.written=common.written=23;
  memset(result,0x14,sizeof result);
  const char *a=machine_run(k->admitted,&orig,sizeof orig,1,M_STEPS,input,length);
  const char *b=ir_run(&decoded,&decoded.cost,&common,sizeof common,input,length);
  const char *c=wasm_launch(entry,module.bytes,module.len,&cert.cost,&vm,sizeof vm,
                            input,length,result,sizeof result,&n);
  CHECK(a && b && c && !strcmp(a,why) && !strcmp(b,why) && !strcmp(c,why));
  CHECK(orig.written==23 && common.written==23 && n==17);
  for (unsigned i=0;i<sizeof result;i++) CHECK(result[i]==0x14);
  external((int32_t)length,NULL,0);
  vector_case(modules,input,length,NULL,0,why);
  refusals++;
}

static void malformed(Kernel *k) {
  memset(input,0,sizeof input);
  if (size) bad(k,size-1,"REFUSE_ENCODING");
  bad(k,size+1,"REFUSE_ENCODING");
  external(-1,NULL,0);
  unsigned pos=0;
  for (unsigned i=0;i<entry->plan.inputs;i++) {
    MType t=entry->plan.arg[i];
    if (t.kind==M_BOOL) {
      input[pos]=2;
      bad(k,size,"REFUSE_TAG");
      input[pos]=255;
      bad(k,size,"REFUSE_TAG");
      input[pos]=0;
    }
    if (t.kind==M_INDEX) {
      integer(input+pos,t.hi+1);
      bad(k,size,"REFUSE_INDEX");
      integer(input+pos,UINT64_MAX);
      bad(k,size,"REFUSE_INDEX");
      integer(input+pos,0);
    }
    pos+=t.kind==M_BOOL ? 1 : t.kind==M_UNIT ? 0 : 8;
  }
  CHECK(pos==size);
}

static const uint64_t edge[]={
  0,1,2,3,7,19,23,42,63,64,127,128,255,256,
  0xffffffff,0x100000000ULL,0x100000001ULL,UINT64_MAX/3,UINT64_MAX/3+1,
  UINT64_MAX/2,UINT64_MAX/2+1,UINT64_MAX-1,UINT64_MAX
};
enum { EDGES=sizeof edge/sizeof *edge };

/* Exhaust small cartesian products. Eight-word calls have a separate
   diagonal and rotating suite to exercise the entire input buffer. */
static void vary(Kernel *k, unsigned arg, unsigned pos) {
  if (arg==entry->plan.inputs) { CHECK(pos==size); good(k); return; }
  MType t=entry->plan.arg[arg];
  if (t.kind==M_UNIT) vary(k,arg+1,pos);
  else if (t.kind==M_BOOL) {
    for (unsigned j=0;j<2;j++) {
      input[pos]=(uint8_t)j;
      vary(k,arg+1,pos+1);
    }
  } else if (t.hi<=255) {
    for (unsigned j=0;j<=t.hi;j++) {
      integer(input+pos,j);
      vary(k,arg+1,pos+8);
    }
  } else {
    for (unsigned j=0;j<EDGES;j++) if (edge[j]<=t.hi) {
      integer(input+pos,edge[j]);
      vary(k,arg+1,pos+8);
    }
  }
}

#ifdef TEST_EVM
/* Reproduce the inputs from test/js/boundary.mjs. The independent
   BigInt driver compares each pair and the entire framed answer. */
static int full_words;
static uint64_t next_word(uint64_t *x) {
  *x^=*x<<13;
  *x^=*x>>7;
  *x^=*x<<17;
  return *x;
}
static void pair_case(Kernel *k,uint64_t a,uint64_t b) {
  integer(input,a);
  integer(input+8,b);
  good(k);
}
static void arithmetic_cases(Kernel *k) {
  CHECK(size==16);
  uint64_t x=UINT64_C(0x4312fedca765890b);
  for (unsigned j=0;j<1024;j++) {
    uint64_t a=next_word(&x);
    uint64_t b=next_word(&x);
    uint64_t d=b>>(j%64);
    if (!d) d=1;
    pair_case(k,a,b);
    pair_case(k,a,d);
    pair_case(k,a,UINT64_MAX-a);
    pair_case(k,UINT64_MAX/d,d);
    if (d>1) pair_case(k,UINT64_MAX/d+1,d);
    pair_case(k,a,a);
  }
}
#endif

static void check_one(Kernel *env, const char *name) {
  which=name;
  size=0;
  size_t slot=0;
  while (slot<env->done && strcmp(env->defs[slot].name,name)) slot++;
  CHECK(slot<env->done);
  Kernel k=*env;
  arena_init(&k.arena,256u<<20);
  k.owner=slot;
  k.site=k.decls.items[slot].body;
  k.name=name;
  entry=checked_entry(&k,slot);
  CHECK(entry && k.admitted && !strcmp(entry->entry.name,name));
  CHECK(!ir_encode(entry,&image));
  CHECK(!ir_decode(entry,image.bytes,image.len,&decoded));
  CHECK(!wasm_build(&decoded,&module,&vm,&cert));
  size=entry->layout.input_bytes;
  CHECK(size<=M_BYTES);
  for (unsigned i=0;i<entry->plan.count;i++)
    seen|=1u<<entry->plan.code[i].op;
  instantiate();
  oracle_entry(modules,entry,NULL,&image);
  vector_entry(modules,env->file,name,&image);
  unsigned before=answers, errors=refusals, empty=absences;
  malformed(&k);
#ifdef TEST_EVM
  if (full_words) arithmetic_cases(&k);
  else
#endif
  if (size==64) {
    for (unsigned i=0;i<EDGES;i++) {
      for (unsigned j=0;j<8;j++) integer(input+8*j,edge[i]);
      good(&k);
      for (unsigned j=0;j<8;j++) integer(input+8*j,edge[(i+3*j)%EDGES]);
      good(&k);
    }
  } else vary(&k,0,0);
  CHECK(answers>before);
  if (!strcmp(name,"invert")) CHECK(answers-before==2);
  if (!strcmp(name,"presenceEntry")) CHECK(answers-before==8);
  if (!strcmp(name,"wordBits")) CHECK(answers-before==8);
  if (!strcmp(name,"byteEq") || !strcmp(name,"byteLe")) CHECK(answers-before==65536);
  if (!strcmp(name,"limit"))
    CHECK(entry->plan.count==256 && size==64 && entry->layout.output_bytes==10);
  printf("target %s: answers=%u none=%u refusals=%u ir=%zu wasm=%zu ops=%u locals=%u peak=%u steps=%llu\n",
         name,answers-before,absences-empty,refusals-errors,image.len,module.len,
         cert.ops,cert.locals,cert.peak,(unsigned long long)cert.cost.steps);
  release();
  arena_release(&k.arena);
}

static void suite(const char *path, const char *const *names) {
  static char text[SOURCE_MAX_BYTES+1];
  Kernel k={0};
  which=path;
  jmp_buf stop;
  if (setjmp(stop)) fail(__LINE__,"unexpected kernel refusal");
  k.abort=&stop;
  k.fuel=4000000;
  k.file=path;
  arena_init(&k.arena,256u<<20);
  FILE *f=fopen(path,"rb");
  CHECK(f);
  size_t n=fread(text,1,sizeof text,f);
  CHECK(n<sizeof text && !ferror(f) && !fclose(f));
  const char *pre="kernel/prelude.lang";
  TokenList tokens;
  CHECK(lex_source(&k.arena,pre,(const char *)domain_source,domain_source_len,&tokens,&k.diag));
  CHECK(parse_source(&k.arena,pre,ORIGIN_DOMAIN,&tokens,&k.decls,&k.diag));
  CHECK(lex_source(&k.arena,path,text,n,&tokens,&k.diag));
  CHECK(parse_source(&k.arena,path,ORIGIN_PROGRAM,&tokens,&k.decls,&k.diag));
  program(&k);
  for (unsigned i=0;names[i];i++) check_one(&k,names[i]);
  arena_release(&k.arena);
}

int main(int argc,char **argv) {
  which="engine";
  engine=wasm_engine_new();
  CHECK(engine);
#ifdef TEST_EVM
  if (argc==2 && !strcmp(argv[1],"--words")) {
    const char *ops[]={"plus","times","minus","divide","modulo","lessEq","equal",NULL};
    full_words=1;
    suite("test/kernel/entries.lang",ops);
    wasm_engine_delete(engine);
    CHECK(modules==7 && answers==42756 && refusals==14);
    oracle_end(7,42756,14);
    return 0;
  }
  if (argc==2 && !strcmp(argv[1],"--fixtures")) {
    const char *old[]={"price",NULL}, *added[]={"measured","observed",NULL};
    suite("test/target/bounds.lang",old);
    suite("test/evm/laws.lang",added);
    wasm_engine_delete(engine);
    CHECK(modules==3 && answers==1571 && absences==235 && refusals==13);
    oracle_end(3,1571,13);
    return 0;
  }
#endif
  (void)argv;
  CHECK(argc==1);
  const char *base[]={"plus","times","divide","modulo","minus","lessEq","equal",
    "answer","double","ticket","fromIndex","choose","done","maybe","chooseOp","a7",NULL};
  const char *more[]={"limit","wide","mix","withEvidence","noneNat","yes","no","star","lastWord",
    "wordBits",NULL};
  const char *s4[]={"byteEq","byteLe","sameMode",NULL};
  const char *cells[]={"invert",NULL}, *history[]={"presenceEntry",NULL};
  suite("test/kernel/entries.lang",base);
  suite("test/target/bounds.lang",more);
  suite("build/views.lang",s4);
  suite("build/cells.lang",cells);
  suite("build/history.lang",history);
  wasm_engine_delete(engine);
  oracle_end(31,136057,93);
  CHECK(seen==(1u<<(M_MOD+1))-1 && absences && refusals && modules==31);
  printf("target: %u modules, %u answers (%u none), %u refused inputs and %u negative export lengths, "
         "all %u opcodes, zero mismatches\n",modules,answers,absences,refusals,modules,M_MOD+1);
  return 0;
}
