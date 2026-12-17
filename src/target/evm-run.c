/* Local execution of the checked Cancun fragment. No DB, RPC, account
   state, allocator or callback. PC 0 gets the entire certified budget. */
#include <string.h>
#include "bytes/internal.h"
#include "target/byte-memory.h"
#include "target/evm-ops.h"

typedef struct { uint32_t limb[8]; } Word256;

static Word256 small(uint64_t x) {
  Word256 a={{(uint32_t)x,(uint32_t)(x>>32)}};
  return a;
}
static int narrow(Word256 a,uint64_t *out) {
  for (unsigned i=2;i<8;i++) if (a.limb[i]) return 0;
  *out=((uint64_t)a.limb[1]<<32)|a.limb[0];
  return 1;
}
static Word256 from_be(const uint8_t *p,unsigned n,unsigned width) {
  Word256 a={{0}};
  for (unsigned i=0;i<n;i++) {
    unsigned j=width-1-i;
    a.limb[j/4]|=(uint32_t)p[i]<<(8*(j%4));
  }
  return a;
}
static void to_be(uint8_t *p,Word256 a) {
  for (unsigned i=0;i<32;i++) p[31-i]=(uint8_t)(a.limb[i/4]>>(8*(i%4)));
}
static int compare(Word256 x,Word256 y) {
  for (unsigned i=8;i;i--) {
    if (x.limb[i-1]<y.limb[i-1]) return -1;
    if (x.limb[i-1]>y.limb[i-1]) return 1;
  }
  return 0;
}
static int arithmetic(unsigned op,Word256 x,Word256 y,Word256 *result) {
  Word256 z={{0}};
  uint64_t a,b,carry=0;
  switch (op) {
  case E_ADD: case E_SUB:
    for (unsigned i=0;i<8;i++) {
      a=x.limb[i]; b=y.limb[i]+carry;
      uint64_t r=op==E_ADD?a+b:a-b;
      z.limb[i]=(uint32_t)r;
      carry=op==E_ADD?r>>32:(uint64_t)(a<b);
    }
    break;
  case E_MUL:
    for (unsigned i=0;i<8;i++) {
      carry=0;
      for (unsigned j=0;j<8-i;j++) {
        a=(uint64_t)x.limb[i]*y.limb[j]+z.limb[i+j]+carry;
        z.limb[i+j]=(uint32_t)a;
        carry=a>>32;
      }
    }
    break;
  case E_DIV: case E_MOD:
    /* Every divisor and dividend in this lowering is a word. */
    if (!narrow(x,&a) || !narrow(y,&b)) return 0;
    z=small(!b?0:op==E_DIV?a/b:a%b);
    break;
  case E_SHR:
    if (narrow(x,&a) && a<256) {
      unsigned words=(unsigned)a/32,bits=(unsigned)a%32;
      for (unsigned i=words;i<8;i++) {
        z.limb[i-words]=y.limb[i]>>bits;
        if (bits && i<7) z.limb[i-words]|=y.limb[i+1]<<(32-bits);
      }
    }
    break;
  case E_LT: z=small(compare(x,y)<0); break;
  case E_GT: z=small(compare(x,y)>0); break;
  case E_EQ: z=small(compare(x,y)==0); break;
  default: return 0;
  }
  *result=z;
  return 1;
}

typedef struct {
  uint8_t *mem,*stack;
  unsigned sp,peak,limit;
  uint64_t left,paid;
} Vm;

/* Use byte copies for the caller's raw storage, independent of its
   declared type. All stack indices have already been checked. */
static int vm_push(Vm *v,Word256 a) {
  if (v->sp>=v->peak) return 0;
  memcpy(v->stack+32*v->sp++,&a,32);
  return 1;
}
static Word256 vm_pop(Vm *v) {
  Word256 a;
  memcpy(&a,v->stack+32*--v->sp,32);
  return a;
}
static int index_word(Vm *v,unsigned *out) {
  uint64_t a;
  if (!v->sp || !narrow(vm_pop(v),&a) || a>UINT32_MAX) return 0;
  *out=(unsigned)a;
  return 1;
}
static int pay(Vm *v,uint64_t gas) {
  if (gas>v->left) return 0;
  v->left-=gas;
  return 1;
}
static int memory(Vm *v,unsigned at,unsigned n) {
  uint64_t cost;
  if (at>v->limit || n>v->limit-at || !evm_memory(at,n,&cost)) return 0;
  if (cost<=v->paid) return 1;
  if (!pay(v,cost-v->paid)) return 0;
  v->paid=cost;
  return 1;
}

static int precompile(Vm *v) {
  unsigned gas,id,at,n,out,len;
  if (!index_word(v,&gas) || !index_word(v,&id) || !index_word(v,&at) ||
      !index_word(v,&n) || !index_word(v,&out) || !index_word(v,&len) ||
      gas!=E_SHA_GAS || id!=2 || at!=E_PAYLOAD || n>PV_INPUT ||
      out!=32 || len!=32 || !memory(v,at,n) || !memory(v,out,len) ||
      !pay(v,100) || v->left-v->left/64<gas ||
      !pay(v,60+12*((n+31)/32))) return 0;
  pv_sha256(v->mem+at,n,v->mem+out);
  return vm_push(v,small(1));
}

static int execute(Vm *v,const uint8_t *body,const EvmCert *c,const uint8_t *in,
                   unsigned size,const uint8_t **answer,size_t *count) {
  unsigned pc=0,last=0;
  for (unsigned step=0;step<c->vm.ops && pc<c->body;step++) {
    unsigned op=body[pc++],at,n,offset;
    Word256 x,y,z;
    if (op>=E_PUSH && op<=E_PUSH+9) {
      unsigned k=op-E_PUSH;
      if (k>c->body-pc || !pay(v,k?3:2) || !vm_push(v,from_be(body+pc,k,k))) return 0;
      pc+=k;
      continue;
    }
    switch (op) {
    case E_VALUE: case E_SIZE: case E_RETURN_SIZE:
      if (!pay(v,2) || !vm_push(v,small(op==E_SIZE?size:op==E_VALUE?0:last))) return 0;
      break;
    case E_POP:
      if (!v->sp || !pay(v,2)) return 0;
      v->sp--; break;
    case E_DUP:
      if (!v->sp || !pay(v,3)) return 0;
      x=vm_pop(v);
      if (!vm_push(v,x) || !vm_push(v,x)) return 0;
      break;
    case E_SWAP:
      if (v->sp<2 || !pay(v,3)) return 0;
      x=vm_pop(v); y=vm_pop(v);
      if (!vm_push(v,x) || !vm_push(v,y)) return 0;
      break;
    case E_ZERO:
      if (!v->sp || !pay(v,3)) return 0;
      x=vm_pop(v);
      if (!vm_push(v,small(!compare(x,small(0))))) return 0;
      break;
    case E_ADD: case E_SUB: case E_SHR: case E_LT: case E_GT: case E_EQ:
    case E_MUL: case E_MOD: case E_DIV:
      if (v->sp<2 || !pay(v,op==E_MUL || op==E_MOD || op==E_DIV?5:3)) return 0;
      x=vm_pop(v); y=vm_pop(v);
      if (!arithmetic(op,x,y,&z) || !vm_push(v,z)) return 0;
      break;
    case E_LOAD:
      if (!pay(v,3) || !index_word(v,&at)) return 0;
      n=at<size?size-at:0;
      if (!vm_push(v,n?from_be(in+at,n>32?32:n,32):small(0))) return 0;
      break;
    case E_READ:
      if (!pay(v,3) || !index_word(v,&at) || !memory(v,at,32) ||
          !vm_push(v,from_be(v->mem+at,32,32))) return 0;
      break;
    case E_STORE: case E_BYTE:
      if (v->sp<2 || !pay(v,3) || !index_word(v,&at) ||
          !memory(v,at,op==E_STORE?32:1)) return 0;
      x=vm_pop(v);
      if (op==E_STORE) to_be(v->mem+at,x);
      else v->mem[at]=(uint8_t)x.limb[0];
      break;
    case E_COPY:
      if (!index_word(v,&at) || !index_word(v,&offset) || !index_word(v,&n) ||
          offset>size || n>size-offset || !memory(v,at,n) || !pay(v,3+3*((n+31)/32))) return 0;
      memcpy(v->mem+at,in+offset,n);
      break;
    case E_HASH:
      if (!index_word(v,&at) || !index_word(v,&n) || !memory(v,at,n) ||
          !pay(v,30+6*((n+31)/32))) return 0;
      {
        uint8_t hash[32];
        pv_keccak256(v->mem+at,n,hash);
        if (!vm_push(v,from_be(hash,32,32))) return 0;
      }
      break;
    case E_STATIC:
      if (c->depth<2 || !precompile(v)) return 0;
      last=32;
      break;
    case E_BRANCH:
      if (v->sp!=2 || !pay(v,10) || !index_word(v,&at) ||
          at>=c->body || body[at]!=E_LABEL) return 0;
      if (compare(vm_pop(v),small(0))) pc=at;
      break;
    case E_LABEL:
      if (v->sp || !pay(v,1)) return 0;
      break;
    case E_RETURN:
      if (v->sp!=2 || !index_word(v,&at) || !index_word(v,&n) ||
          !n || n>c->output || !memory(v,at,n)) return 0;
      *answer=v->mem+at; *count=n;
      return 1;
    default: return 0;
    }
  }
  return 0;
}

uint64_t evm_spent(const void *work) {
  uint64_t x;
  memcpy(&x,work,sizeof x);
  return x;
}

typedef struct { const void *base; size_t len; } Region;

static int separate(const Region *r,size_t count) {
  for (size_t i=0;i<count;i++) {
    if (!r[i].base && r[i].len) return 0;
    for (size_t j=0;j<i;j++)
      if (!disjoint(r[i].base,r[i].len,r[j].base,r[j].len)) return 0;
  }
  return 1;
}

const char *evm_launch(EvmEntry entry,const uint8_t *data,size_t n,const EvmPermit *given,
                       void *work,size_t capacity,const uint8_t *input,size_t size,
                       uint8_t *output,size_t room,size_t *written) {
  EvmCert c;
  const char *e=evm_validate(entry,data,n,&c);
  if (e) return e;
  if (!given || given->gas<c.vm.gas) return "REFUSE_GAS";
  if (given->depth<c.depth || given->depth>EVM_DEPTH) return "REFUSE_STACK";
  e=reserve_budget(&c.host,&given->host);
  if (e) return e;
  if (size>c.input || (size && !input)) return "REFUSE_ENCODING";
  Region r[]={{work,EVM_SPACE},{input,size},{output,c.output},{written,sizeof *written},
              {data,n},{given,sizeof *given},{entry.scalar,entry.scalar?sizeof(IR):0},
              {entry.packet,entry.packet?sizeof(ByteIR):0}};
  if (capacity<EVM_SPACE || room<c.output || ((uintptr_t)work&7) ||
      sizeof(Word256)!=32 || !separate(r,sizeof r/sizeof *r)) return "REFUSE_MEMORY";

  enum { STACK_AT=8, MEM_AT=STACK_AT+32*EVM_WORDS, IR_AT=MEM_AT+EVM_MEMORY,
         ANSWER_AT=IR_AT+BYTE_IR_SPACE };
  if (ANSWER_AT+BYTE_OUT>EVM_SPACE) return "REFUSE_MEMORY";
  uint8_t *area=work,*want=area+ANSWER_AT;
  size_t len;
  if (entry.scalar) {
    Frame f;
    e=ir_run(entry.scalar,&entry.scalar->cost,&f,sizeof f,input,size);
    if (e) return e;
    len=f.written;
    memcpy(want,f.output,len);
  } else {
    e=byte_ir_run(entry.packet,&entry.packet->cost,area+IR_AT,BYTE_IR_SPACE,
                  input,size,want,BYTE_OUT,&len);
    if (e) return e;
  }
  Vm v={area+MEM_AT,area+STACK_AT,0,c.vm.peak,c.vm.memory,c.vm.gas,0};
  memset(v.mem,0,c.vm.memory);
  const uint8_t *answer;
  size_t count;
  if (!execute(&v,data+EVM_HEAD,&c,input,(unsigned)size,&answer,&count) ||
      count!=len || memcmp(answer,want,len)) return "REFUSE_MODULE";
  uint64_t spent=c.vm.gas-v.left;
  memcpy(area,&spent,sizeof spent);
  /* Admission. The result is private, checked and completely reserved. */
  memcpy(output,answer,count);
  *written=count;
  return NULL;
}
