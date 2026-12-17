/* A single PC 0 entry. All branches have literal destinations and
   empty joins. No code path reaches the IR or certificate trailer. */
#include <string.h>
#include "target/evm-ops.h"

enum { REJECT, ABSENT, LIMITED, LOOP, NEXT, DONE, BY_COUNT, BY_BYTES, ADD_RUN, LABELS };
typedef struct {
  uint8_t *code;
  unsigned n,labels[LABELS],sites[64],count;
  int failed;
} Writer;

static void op(Writer *w,unsigned x) {
  if (w->n>=EVM_CODE || x>255) w->failed=1;
  else w->code[w->n++]=(uint8_t)x;
}

static void number(Writer *w,uint64_t x) {
  unsigned n=0;
  for (uint64_t v=x;v;v>>=8) n++;
  op(w,E_PUSH+n);
  while (n) op(w,(uint8_t)(x>>(8*--n)));
}

/* Encode some x as 2^64 + x, so zero denotes none and the tag is
   already the byte immediately before the payload. */
static void tag(Writer *w,unsigned x) {
  op(w,E_PUSH+9); op(w,1);
  for (unsigned i=0;i<7;i++) op(w,0);
  op(w,x);
}
static void jump(Writer *w,unsigned label) {
  if (label>=LABELS || w->count>=64) { w->failed=1; return; }
  op(w,E_PUSH+2);
  w->sites[w->count++]=w->n;
  op(w,0); op(w,label); op(w,E_BRANCH);
}
static void mark(Writer *w,unsigned label) {
  if (label>=LABELS || w->labels[label] || !w->n) { w->failed=1; return; }
  w->labels[label]=w->n;
  op(w,E_LABEL);
}
static int finish(Writer *w) {
  if (w->failed) return 0;
  for (unsigned i=0;i<w->count;i++) {
    unsigned at=w->sites[i],target=w->labels[w->code[at+1]];
    if (!target || target>=w->n) return 0;
    w->code[at]=(uint8_t)(target>>8);
    w->code[at+1]=(uint8_t)target;
  }
  return 1;
}
static void reply(Writer *w,unsigned at,unsigned n) {
  number(w,n); number(w,at); op(w,E_RETURN);
}
static void field(Writer *w,unsigned at,unsigned n) {
  if (!n) { number(w,0); return; }
  number(w,at); op(w,E_LOAD); number(w,256-8*n); op(w,E_SHR);
}
static void load(Writer *w,unsigned at) { number(w,at); op(w,E_READ); }
static void save(Writer *w,unsigned at) { number(w,at); op(w,E_STORE); }
static void reg(Writer *w,unsigned i) { load(w,32*(i+1)); }

static void scalar(Writer *w,const IR *s) {
  const Plan *p=&s->plan;
  unsigned start[M_INPUTS],width[M_INPUTS],at=0;
  number(w,s->layout.input_bytes); op(w,E_SIZE); op(w,E_EQ); op(w,E_ZERO);
  jump(w,REJECT);
  for (unsigned i=0;i<p->inputs;i++) {
    MType t=p->arg[i];
    start[i]=at;
    width[i]=t.kind==M_UNIT?0:t.kind==M_BOOL?1:8;
    if (t.kind==M_BOOL || t.kind==M_INDEX) {
      number(w,t.hi); field(w,at,width[i]); op(w,E_GT); jump(w,REJECT);
    }
    at+=width[i];
  }
  for (unsigned i=0;i<p->count;i++) {
    const Step *a=p->code+i;
    switch (a->op) {
    case M_ARG: field(w,start[a->x],width[a->x]); break;
    case M_NUM: case M_FLAG: case M_INDEX_LIT: number(w,a->imm); break;
    case M_STAR: case M_NONE: number(w,0); break;
    case M_VALUE: reg(w,a->x); break;
    case M_SOME: reg(w,a->x); tag(w,0); op(w,E_ADD); break;
    case M_IF:
      reg(w,a->y); reg(w,a->x); op(w,E_MUL);
      reg(w,a->z); reg(w,a->x); op(w,E_ZERO); op(w,E_MUL); op(w,E_ADD);
      break;
    case M_ADD: case M_MUL: case M_EQ: case M_LE:
      reg(w,a->y); reg(w,a->x);
      op(w,a->op==M_ADD?E_ADD:a->op==M_MUL?E_MUL:a->op==M_EQ?E_EQ:E_GT);
      if (a->op==M_LE) op(w,E_ZERO);
      break;
    case M_SUB: case M_TRY_ADD: case M_TRY_MUL:
      reg(w,a->y); reg(w,a->x);
      op(w,a->op==M_SUB?E_SUB:a->op==M_TRY_ADD?E_ADD:E_MUL);
      /* A wrapped negative difference has nonzero high bits. Sums
         and products of words fit 128 bits before the fit test. */
      op(w,E_DUP); number(w,64); op(w,E_SHR); op(w,E_ZERO);
      if (a->op!=M_SUB) { op(w,E_SWAP); tag(w,0); op(w,E_ADD); }
      op(w,E_MUL);
      break;
    case M_DIV: case M_MOD:
      reg(w,a->y); op(w,E_ZERO); op(w,E_ZERO);
      reg(w,a->y); reg(w,a->x); op(w,a->op==M_DIV?E_DIV:E_MOD);
      tag(w,0); op(w,E_ADD); op(w,E_MUL);
      break;
    default: w->failed=1; return;
    }
    save(w,32*(i+1));
  }
  reg(w,p->count-1); save(w,0);
  if (p->result.kind==M_MAYBE) { load(w,0); op(w,E_ZERO); jump(w,ABSENT); }
  reply(w,32-s->layout.output_bytes,s->layout.output_bytes);
}

/* The wire checks precede every use of the data. The remainder on
   each variable length is an identity on all admitted frames. It
   also gives the instruction checker a local proof of the copy bound. */
static void length(Writer *w) {
  number(w,PV_INPUT+1); field(w,0,8); op(w,E_MOD);
}
static void digest(Writer *w,unsigned sha) {
  length(w); number(w,8); number(w,E_PAYLOAD); op(w,E_COPY);
  if (sha) {
    number(w,32); number(w,32);
    length(w); number(w,E_PAYLOAD);
    number(w,2); number(w,E_SHA_GAS); op(w,E_STATIC);
    op(w,E_ZERO); jump(w,REJECT);
    number(w,32); op(w,E_RETURN_SIZE); op(w,E_EQ); op(w,E_ZERO); jump(w,REJECT);
  } else {
    length(w); number(w,E_PAYLOAD); op(w,E_HASH); save(w,32);
  }
  tag(w,32); save(w,0); reply(w,22,42);
}

static void envelope(Writer *w) {
  number(w,33); op(w,E_SIZE); op(w,E_EQ); op(w,E_ZERO); jump(w,ABSENT);
  number(w,1); field(w,8,1); op(w,E_GT); jump(w,ABSENT);
  number(w,32); field(w,9,8); op(w,E_EQ);
  number(w,1); field(w,17,8); op(w,E_EQ); op(w,E_MUL);
  number(w,6291456); field(w,25,8); op(w,E_GT); op(w,E_ZERO); op(w,E_MUL);
  /* Invalid (6) or accepted (0) when serializable, otherwise 9. */
  op(w,E_ZERO); number(w,6); op(w,E_MUL); field(w,8,1); op(w,E_MUL);
  field(w,8,1); op(w,E_ZERO); number(w,9); op(w,E_MUL); op(w,E_ADD);
  number(w,32); op(w,E_BYTE); tag(w,1); save(w,0); reply(w,22,11);
}

enum { CURSOR=64, CAP=96, COPIES=128, SIZE=160, TOTAL=192, USED=224,
       MORE=256, TAKE=288, FIT_COUNT=320, FIVE=5242880, ITEMS=65536 };

static void quantity(Writer *w) {
  op(w,E_LOAD); number(w,192); op(w,E_SHR);
}
static void collect(Writer *w) {
  number(w,17); op(w,E_SIZE); op(w,E_LT); jump(w,ABSENT);
  number(w,1); field(w,8,1); op(w,E_GT); jump(w,ABSENT);
  field(w,8,1); number(w,8); op(w,E_MUL); number(w,17); op(w,E_ADD); save(w,CURSOR);
  load(w,CURSOR); op(w,E_SIZE); op(w,E_LT); jump(w,ABSENT);
  number(w,8); load(w,CURSOR); op(w,E_SUB); quantity(w);
  number(w,16); op(w,E_MUL); load(w,CURSOR); op(w,E_ADD);
  op(w,E_SIZE); op(w,E_EQ); op(w,E_ZERO); jump(w,ABSENT);
  number(w,ITEMS); save(w,CAP);
  field(w,8,1); op(w,E_ZERO); jump(w,LIMITED);
  number(w,ITEMS); field(w,9,8); op(w,E_GT); jump(w,LIMITED);
  field(w,9,8); save(w,CAP);
  mark(w,LIMITED);
  /* Even an omitted item must have a nonzero count. Walk at most
     floor((8192-9)/16) runs, independent of the actual counts. */
  number(w,E_RUNS); save(w,E_LOOP);
  mark(w,LOOP);
  load(w,CURSOR); op(w,E_SIZE); op(w,E_EQ); jump(w,DONE);
  load(w,CURSOR); quantity(w); save(w,COPIES);
  load(w,COPIES); op(w,E_ZERO); jump(w,ABSENT);
  load(w,MORE); jump(w,NEXT);
  load(w,CURSOR); number(w,8); op(w,E_ADD); quantity(w); save(w,SIZE);
  number(w,FIVE); load(w,USED); op(w,E_GT); save(w,MORE);
  load(w,MORE); jump(w,NEXT);
  load(w,TOTAL); load(w,CAP); op(w,E_SUB); save(w,TAKE);
  load(w,COPIES); load(w,TAKE); op(w,E_LT); jump(w,BY_COUNT);
  load(w,COPIES); save(w,TAKE);
  mark(w,BY_COUNT);
  load(w,SIZE); op(w,E_ZERO); jump(w,ADD_RUN);
  load(w,SIZE); load(w,USED); number(w,FIVE); op(w,E_SUB); op(w,E_DIV); save(w,FIT_COUNT);
  load(w,TOTAL); jump(w,BY_BYTES);
  load(w,FIT_COUNT); jump(w,BY_BYTES);
  number(w,1); save(w,FIT_COUNT);
  mark(w,BY_BYTES);
  load(w,FIT_COUNT); load(w,TAKE); op(w,E_LT); jump(w,ADD_RUN);
  load(w,FIT_COUNT); save(w,TAKE);
  mark(w,ADD_RUN);
  load(w,TOTAL); load(w,TAKE); op(w,E_ADD); save(w,TOTAL);
  load(w,SIZE); load(w,TAKE); op(w,E_MUL); load(w,USED); op(w,E_ADD); save(w,USED);
  load(w,COPIES); load(w,TAKE); op(w,E_LT); save(w,MORE);
  mark(w,NEXT);
  load(w,CURSOR); number(w,16); op(w,E_ADD); save(w,CURSOR);
  number(w,1); load(w,E_LOOP); op(w,E_SUB); op(w,E_DUP); save(w,E_LOOP); jump(w,LOOP);
  mark(w,DONE);
  load(w,TOTAL); number(w,256); op(w,E_MUL); load(w,MORE); op(w,E_ADD); save(w,10);
  tag(w,10); save(w,0); reply(w,22,20);
}

static void packet_body(Writer *w,const ByteIR *b) {
  number(w,8); op(w,E_SIZE); op(w,E_LT); jump(w,REJECT);
  number(w,BYTE_IN); op(w,E_SIZE); op(w,E_GT); jump(w,REJECT);
  field(w,0,8); number(w,8); op(w,E_ADD); op(w,E_SIZE); op(w,E_EQ); op(w,E_ZERO);
  jump(w,REJECT);
  if (!b->pages) digest(w,b->op==0);
  else if (b->op==8) collect(w);
  else envelope(w);
}

/* Allow for the checked reference run, private interpreter, full frame
   comparison and release copy. Encoding and validation precede the
   reservation. They are bounded compiler work, outside execution. */
static int budget(EvmCert *c,const Budget *ir) {
  Budget b=*ir;
  if (!add_charge(&b.frames,1,32) || !add_charge(&b.stack,1,EVM_HOST_STACK/8) ||
      !add_charge(&b.bytes,1,EVM_HOST_STACK+EVM_SPACE+EVM_CODE+EVM_HEAD+EVM_HOST_CODE) ||
      !add_charge(&b.bytes,1,c->input+c->output) ||
      !add_charge(&b.steps,1,EVM_SPACE) ||
      !add_charge(&b.steps,1,4*(c->input+c->output+32)) ||
      !add_charge(&b.steps,c->vm.ops,8192) ||
      !add_charge(&b.steps,256,65536)) return 0;
  c->host=b;
  c->call=21000;
  return add_charge(&c->call,c->input,16) && add_charge(&c->call,1,c->vm.gas);
}

static void be(uint8_t *p,unsigned n,uint64_t x) {
  while (n) { p[--n]=(uint8_t)x; x>>=8; }
}
static void trailer(uint8_t *p,const EvmCert *c,size_t ir) {
  memcpy(p,"pvev\1\1\1",7); /* format, Cancun, cost table */
  p[7]=(uint8_t)c->depth;
  be(p+8,2,c->body); be(p+10,2,ir);
  be(p+12,2,c->input); be(p+14,2,c->output);
  be(p+16,2,c->vm.peak); be(p+18,2,c->vm.memory);
  be(p+20,4,c->vm.ops); be(p+24,8,c->vm.gas);
  be(p+32,8,c->host.steps); be(p+40,8,c->host.frames);
  be(p+48,8,c->host.stack); be(p+56,8,c->host.bytes);
}

const char *evm_build(EvmEntry entry,EvmFile *out) {
  IRImage image;
  IR s;
  ByteIR b;
  const char *e;
  if (!out || (!entry.scalar)==(!entry.packet)) return "REFUSE_TARGET";
  EvmCert c={0};
  c.depth=1;
  int optional;
  if (entry.scalar) {
    e=ir_encode(entry.scalar,&image);
    if (!e) e=ir_decode(entry.scalar,image.bytes,image.len,&s);
    if (e) return e;
    c.input=s.layout.input_bytes;
    c.output=s.layout.output_bytes;
    optional=s.plan.result.kind==M_MAYBE;
  } else {
    e=byte_ir_encode(entry.packet,&image);
    if (!e) e=byte_ir_decode(entry.packet,image.bytes,image.len,&b);
    if (e) return e;
    if (b.pages?(b.op!=8 && b.op!=9):b.op>1) return "REFUSE_TARGET";
    if (!b.pages && !b.op) c.depth=2;
    c.input=BYTE_IN; c.output=BYTE_OUT;
    optional=b.pages;
  }
  Writer w={.code=out->bytes+EVM_HEAD};
  op(&w,E_VALUE); jump(&w,REJECT);
  if (entry.scalar) scalar(&w,&s);
  else packet_body(&w,&b);
  if (optional) {
    mark(&w,ABSENT); number(&w,0); save(&w,0); reply(&w,0,2);
  }
  mark(&w,REJECT); reply(&w,0,0);
  if (!finish(&w) || image.len>EVM_CODE-EVM_META ||
      w.n>EVM_CODE-EVM_META-image.len) return "REFUSE_BOUND";
  c.body=w.n;
  c.runtime=w.n+(unsigned)image.len+EVM_META;
  if (!evm_sizes(c.runtime,EVM_HEAD+c.runtime) ||
      !evm_analyze(w.code,w.n,&c.vm) ||
      !budget(&c,entry.scalar?&s.cost:&b.cost)) return "REFUSE_BOUND";
  out->bytes[0]=0x61; be(out->bytes+1,2,c.runtime);
  memcpy(out->bytes+3,evm_creation_tail,sizeof evm_creation_tail);
  memcpy(w.code+w.n,image.bytes,image.len);
  trailer(w.code+w.n+image.len,&c,image.len);
  out->len=EVM_HEAD+c.runtime;
  if (!evm_creation(out->bytes,out->len,&c.create,&c.deploy)) return "REFUSE_BOUND";
  out->cert=c;
  return NULL;
}

const char *evm_validate(EvmEntry entry,const uint8_t *data,size_t n,EvmCert *cert) {
  EvmFile ref;
  const char *e=evm_build(entry,&ref);
  if (e) return e;
  if (!data || !cert || n!=ref.len || memcmp(data,ref.bytes,n)) return "REFUSE_MODULE";
  /* Only trusted lengths are used, even after exact binding. */
  EvmCert c=ref.cert;
  const uint8_t *body=data+EVM_HEAD,*image=body+c.body;
  size_t len=c.runtime-c.body-EVM_META;
  IR s;
  ByteIR b;
  if ((entry.scalar?ir_decode(entry.scalar,image,len,&s):byte_ir_decode(entry.packet,image,len,&b)) ||
      !evm_analyze(body,c.body,&c.vm) || !evm_creation(data,n,&c.create,&c.deploy) ||
      c.vm.gas!=ref.cert.vm.gas || c.vm.peak!=ref.cert.vm.peak ||
      c.vm.ops!=ref.cert.vm.ops || c.vm.memory!=ref.cert.vm.memory ||
      c.create!=ref.cert.create || c.deploy!=ref.cert.deploy) return "REFUSE_MODULE";
  *cert=c;
  return NULL;
}
