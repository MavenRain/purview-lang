/* Check the executable prefix, with no help from the emitter's labels.
   Every join has an empty stack. All edges go forward except one
   optional counted loop whose counter has no other writer. */
#include <limits.h>
#include <string.h>
#include "target/evm-ops.h"

typedef struct {
  uint8_t start[EVM_CODE],target[EVM_CODE];
  unsigned head,back;
} Flow;

static int branches(const uint8_t *p,unsigned n,Flow *f) {
  for (unsigned i=0;i<n;) {
    f->start[i]=1;
    unsigned op=p[i++];
    if (op>=E_PUSH && op<=E_PUSH+32) {
      if (op>E_PUSH+9 || op-E_PUSH>n-i) return 0;
      i+=op-E_PUSH;
    } else if (op==E_BRANCH) {
      if (i<4 || !f->start[i-4] || p[i-4]!=E_PUSH+2) return 0;
      unsigned to=p[i-3]*256u+p[i-2];
      if (to>=n || p[to]!=E_LABEL) return 0;
      f->target[to]=1;
      if (to<i) {
        if (f->back) return 0;
        f->head=to;
        f->back=i-1;
      }
    }
  }
  if (f->back) {
    const uint8_t init[]={0x61,E_RUNS/256,E_RUNS%256,0x61,E_LOOP/256,E_LOOP%256,E_STORE};
    const uint8_t end[]={0x60,1,0x61,E_LOOP/256,E_LOOP%256,E_READ,E_SUB,E_DUP,
                         0x61,E_LOOP/256,E_LOOP%256,E_STORE,0x61,
                         (uint8_t)(f->head>>8),(uint8_t)f->head,E_BRANCH};
    if (f->head<sizeof init || f->back-f->head<sizeof end ||
        !f->start[f->head-sizeof init] || memcmp(p+f->head-sizeof init,init,sizeof init) ||
        !f->start[f->back+1-sizeof end] || memcmp(p+f->back+1-sizeof end,end,sizeof end))
      return 0;
  }
  for (unsigned i=0;i<n;i++) {
    if (f->target[i] && !f->start[i]) return 0;
    if (!f->start[i]) continue;
    if (p[i]==E_LABEL && !f->target[i]) return 0;
    if (p[i]==E_BRANCH && i<f->head) {
      unsigned to=p[i-2]*256u+p[i-1];
      if (to>=f->head && to<=f->back) return 0;
    }
  }
  return 1;
}

/* Values in the abstract stack are literal 16-bit words, unknown, or
   a variable bounded by PV_INPUT. Only a remainder by the exact
   positive literal PV_INPUT+1 produces the latter. */
#define UNKNOWN UINT_MAX
#define BOUNDED (UINT_MAX-1)

static int touch(EvmMeasure *m,unsigned at,unsigned size) {
  if (at>EVM_MEMORY || size>EVM_MEMORY-at) return 0;
  if (size && m->memory<at+size) m->memory=at+size;
  return 1;
}

int evm_analyze(const uint8_t *p,size_t n,EvmMeasure *measured) {
  Flow f={0};
  EvmMeasure m={0};
  unsigned stack[EVM_WORDS],h=0;
  int terminal=0;
  if (!p || !n || n>EVM_CODE || !measured || !branches(p,(unsigned)n,&f)) return 0;
  for (unsigned i=0;i<n;) {
    unsigned pc=i,op=p[i++],cost=3,take=0,give=0,val=UNKNOWN;
    unsigned a=h?stack[h-1]:UNKNOWN,b=h>=2?stack[h-2]:UNKNOWN;
    if (terminal && op!=E_LABEL) return 0;
    terminal=0;
    if (op>=E_PUSH && op<=E_PUSH+9) {
      unsigned k=op-E_PUSH;
      if (!k) cost=2;
      give=1;
      if (k<=2) {
        val=0;
        for (unsigned j=0;j<k;j++) val=256*val+p[i+j];
      }
      i+=k;
    } else switch (op) {
    case E_VALUE: case E_SIZE: case E_RETURN_SIZE: cost=2; give=1; break;
    case E_POP: cost=2; take=1; break;
    case E_DUP:
      if (!h) return 0;
      give=1; val=a; break;
    case E_SWAP:
      if (h<2) return 0;
      stack[h-1]=b; stack[h-2]=a;
      break;
    case E_ZERO: case E_LOAD: take=1; give=1; break;
    case E_ADD: case E_SUB: case E_SHR: case E_LT: case E_GT: case E_EQ:
      take=2; give=1; break;
    case E_MUL: case E_DIV: case E_MOD:
      take=2; give=1; cost=5;
      if (op==E_MOD && b==PV_INPUT+1) val=BOUNDED;
      break;
    case E_READ:
      if (!touch(&m,a,32)) return 0;
      take=1; give=1; break;
    case E_STORE: case E_BYTE: {
      unsigned width=op==E_STORE?32:1;
      if (!touch(&m,a,width)) return 0;
      if (f.back && a<E_LOOP+32 && a+width>E_LOOP &&
          pc!=f.head-1 && pc!=f.back-4) return 0;
      take=2; break;
    }
    case E_COPY:
      if (f.back || h<3 || a!=E_PAYLOAD || b!=8 || stack[h-3]!=BOUNDED ||
          !touch(&m,a,PV_INPUT)) return 0;
      take=3; cost=3+3*(PV_INPUT/32); break;
    case E_HASH:
      if (b!=BOUNDED || a!=E_PAYLOAD || !touch(&m,a,PV_INPUT)) return 0;
      take=2; give=1; cost=30+6*(PV_INPUT/32); break;
    case E_STATIC:
      if (f.back || h<6 || a!=E_SHA_GAS || b!=2 || stack[h-3]!=E_PAYLOAD ||
          stack[h-4]!=BOUNDED || stack[h-5]!=32 || stack[h-6]!=32 ||
          !touch(&m,32,32) || !touch(&m,E_PAYLOAD,PV_INPUT)) return 0;
      /* Account 2 is warm. Leave the full EIP-150 margin even
         when the remaining program would provide it anyway. */
      take=6; give=1; cost=100+E_SHA_GAS+(E_SHA_GAS-1)/63; break;
    case E_BRANCH:
      if (h!=2) return 0;
      take=2; cost=10; break;
    case E_LABEL:
      if (h) return 0;
      cost=1; break;
    case E_RETURN:
      if (h!=2 || !touch(&m,a,b)) return 0;
      take=2; cost=0; terminal=1; break;
    default: return 0;
    }
    if (take>h) return 0;
    h-=take;
    if (give) {
      if (h==EVM_WORDS) return 0;
      stack[h++]=val;
      if (m.peak<h) m.peak=h;
    }
    unsigned times=f.back && pc>=f.head && pc<=f.back?E_RUNS:1;
    if (times>UINT_MAX-m.ops || !add_charge(&m.gas,times,cost)) return 0;
    m.ops+=times;
  }
  uint64_t expansion;
  if (!terminal || !evm_memory(0,m.memory,&expansion) ||
      !add_charge(&m.gas,1,expansion)) return 0;
  *measured=m;
  return 1;
}
