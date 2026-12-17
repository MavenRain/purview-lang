/* Offline Cancun arithmetic. No access lists, value transfer, refunds
   or constructor arguments. All byte ends are exclusive. */
#include <string.h>
#include "target/evm.h"

int evm_sizes(size_t runtime,size_t init) {
  return runtime && runtime<=EVM_CODE && init && init<=EVM_INIT;
}

int evm_affords(uint64_t need,uint64_t supplied,uint64_t remaining) {
  return need && need<=supplied && supplied<=remaining;
}

static uint64_t words(uint64_t n) { return n/32+(n%32!=0); }

int evm_memory(uint64_t at,uint64_t n,uint64_t *cost) {
  if (!cost || n>UINT64_MAX-at) return 0;
  uint64_t w=n?words(at+n):0,square=0;
  if (!add_charge(&square,w,w)) return 0;
  uint64_t c=square/512;
  if (!add_charge(&c,w,3)) return 0;
  *cost=c;
  return 1;
}

int evm_forward(uint64_t gas,unsigned depth,const EvmCaller *c) {
  uint64_t paid,in,out;
  if (!c || !gas || !depth || depth>c->depth || c->depth>EVM_DEPTH || c->warm>1 ||
      !evm_memory(0,c->paid,&paid) || !evm_memory(c->inAt,c->inSize,&in) ||
      !evm_memory(c->outAt,c->outSize,&out)) return 0;
  uint64_t end=in>out?in:out,fee=c->prefix;
  if (!add_charge(&fee,1,c->warm?100:2600) ||
      (end>paid && !add_charge(&fee,1,end-paid)) || fee>c->available) return 0;
  uint64_t x=c->available-fee;
  return x-x/64>=gas && x-gas>=c->tail;
}

/* PUSH2 length, DUP1, PUSH1 10, PUSH0, CODECOPY, PUSH0, RETURN.
   Copy and return exactly the suffix. Peak height is four. */
const uint8_t evm_creation_tail[7]={0x80,0x60,0x0a,0x5f,0x39,0x5f,0xf3};

int evm_creation(const uint8_t *init,size_t n,uint64_t *frame,uint64_t *total) {
  if (!init || !frame || !total || frame==total || n<=EVM_HEAD ||
      !evm_sizes(n-EVM_HEAD,n) || init[0]!=0x61 ||
      memcmp(init+3,evm_creation_tail,sizeof evm_creation_tail) ||
      init[1]*256u+init[2]!=n-EVM_HEAD || init[EVM_HEAD]==0xef) return 0;
  uint64_t len=n-EVM_HEAD,cost,deployment=53000;
  if (!evm_memory(0,len,&cost) || !add_charge(&cost,1,16) ||
      !add_charge(&cost,words(len),3) || !add_charge(&cost,len,200) ||
      !add_charge(&deployment,words(n),2) || !add_charge(&deployment,1,cost)) return 0;
  for (size_t i=0;i<n;i++)
    if (!add_charge(&deployment,1,init[i]?16:4)) return 0;
  *frame=cost;
  *total=deployment;
  return 1;
}
