/* Integer Wasm machine. All memory is supplied by the caller. Decode
   proves the stack effects and resolves the labels before either pass. */
#include <string.h>
#include "target/byte-machine.h"

static uint32_t operation32(unsigned op,uint32_t a,uint32_t b) {
  unsigned n=b&31;
  switch (op) {
  case 0x46: return a==b;
  case 0x47: return a!=b;
  case 0x48: return (a^0x80000000u)<(b^0x80000000u);
  case 0x49: return a<b;
  case 0x4a: return (a^0x80000000u)>(b^0x80000000u);
  case 0x4b: return a>b;
  case 0x4c: return (a^0x80000000u)<=(b^0x80000000u);
  case 0x4d: return a<=b;
  case 0x4e: return (a^0x80000000u)>=(b^0x80000000u);
  case 0x4f: return a>=b;
  case 0x6a: return a+b;
  case 0x6b: return a-b;
  case 0x6c: return a*b;
  case 0x71: return a&b;
  case 0x72: return a|b;
  case 0x73: return a^b;
  case 0x74: return a<<n;
  case 0x75: return a>>31?~(~a>>n):a>>n;
  case 0x76: return a>>n;
  case 0x77: return (a<<n)|(a>>((-n)&31));
  default:   return (a>>n)|(a<<((-n)&31)); /* rotr */
  }
}

static uint64_t operation64(unsigned op,uint64_t a,uint64_t b) {
  unsigned n=(unsigned)b&63;
  switch (op) {
  case 0x83: return a&b;
  case 0x85: return a^b;
  case 0x86: return a<<n;
  case 0x88: return a>>n;
  default: return (a<<n)|(a>>((-n)&63));
  }
}

static int access_memory(ByteMachine *m,BCFrame *f,const BCOp *i,unsigned size,unsigned *left) {
  unsigned w=(i->op==0x28 || i->op==0x36)?4:(i->op==0x29 || i->op==0x37)?8:1;
  int store=i->op>=0x36;
  unsigned index=f->sp-1-store;
  uint64_t start=(uint32_t)f->stack[index]+(uint64_t)i->arg;
  uint64_t end=start+w;
  if (end>BC_PAGE || *left<w) return 0;
  *left-=w;
  /* The data segment and the entire framed input are read-only. */
  if (!(end<=BYTE_STACK || (start>=BYTE_RESULT && end<=BYTE_RESULT+BYTE_OUT) ||
        (!store && start>=BYTE_STACK && end<=BYTE_STACK+m->size) ||
        (!store && start>=BYTE_AT && end<=BYTE_AT+size))) return 0;
  uint8_t *p=m->page+start;
  uint64_t v=0;
  if (store) {
    v=f->stack[index+1];
    for (unsigned j=0;j<w;j++) p[j]=(uint8_t)(v>>(j*8));
    f->sp-=2;
  } else {
    for (unsigned j=0;j<w;j++) v|=(uint64_t)p[j]<<(j*8);
    if (i->op==0x2c && v>=128) v|=0xffffff00u;
    f->stack[index]=v;
  }
  return 1;
}

/* BC_STEPS is an inclusive bound. Every dispatch consumes at least one
   unit, including a loop back edge. Neither pass uses host recursion. */
unsigned byte_execute(ByteMachine *m,const uint8_t *input,unsigned n) {
  if (n>BYTE_IN) return 0;
  memset(m->page,0,BC_PAGE);
  memcpy(m->page+BYTE_STACK,m->data,m->size);
  memcpy(m->page+BYTE_AT,input,n);
  m->global=BYTE_STACK;
  unsigned depth=0,left=BC_STEPS;
  BCFrame *f=m->frame;
  f->pc=0; f->sp=0; f->fn=0;
  f->local[0]=n;
  while (left) {
    left--;
    if (f->pc>=m->count) return 0;
    const BCOp *i=&m->code[f->pc++];
    uint64_t *s=f->stack;
    unsigned h=f->sp;
    switch (i->op) {
    case 2: case 3: case 11: break;
    case 12: case 13:
      if (i->op==12 || s[--f->sp]) {
        f->sp=(unsigned)i->value;
        f->pc=m->code[i->arg].arg;
      }
      break;
    case 15: {
      int result=m->fn[f->fn].result;
      uint32_t v=result?(uint32_t)s[h-1]:0;
      if (!depth) return m->global==BYTE_STACK?v:0;
      f=&m->frame[--depth];
      if (result) f->stack[f->sp++]=v;
      break;
    }
    case 16: {
      BCFunction *g=m->fn+i->arg;
      if (++depth>=BC_FUNCTIONS || left<g->locals) return 0;
      left-=g->locals;
      BCFrame *callee=m->frame+depth;
      callee->pc=g->pc; callee->sp=0; callee->fn=i->arg;
      f->sp-=g->args;
      for (unsigned j=0;j<g->args;j++) callee->local[j]=s[f->sp+j];
      for (unsigned j=g->args;j<g->locals;j++) callee->local[j]=0;
      f=callee;
      break;
    }
    case 0x1b:
      if (!s[h-1]) s[h-3]=s[h-2];
      f->sp-=2;
      break;
    case 0x20: s[f->sp++]=f->local[i->arg]; break;
    case 0x21: f->local[i->arg]=s[--f->sp]; break;
    case 0x22: f->local[i->arg]=s[h-1]; break;
    case 0x23: s[f->sp++]=m->global; break;
    case 0x24:
      m->global=(unsigned)s[--f->sp];
      if (m->global>BYTE_STACK || m->global<4096 || (m->global&15)) return 0;
      break;
    case 0x28: case 0x29: case 0x2c: case 0x2d: case 0x31:
    case 0x36: case 0x37: case 0x3a: case 0x3c:
      if (!access_memory(m,f,i,n,&left)) return 0;
      break;
    case 0x41: case 0x42: s[f->sp++]=i->value; break;
    case 0x45: case 0x50: s[h-1]=!s[h-1]; break;
    case 0x51: s[h-2]=s[h-2]==s[h-1]; f->sp--; break;
    case 0x52: s[h-2]=s[h-2]!=s[h-1]; f->sp--; break;
    case 0x54: s[h-2]=s[h-2]<s[h-1]; f->sp--; break;
    case 0xa7: case 0xad: s[h-1]=(uint32_t)s[h-1]; break;
    default:
      if (i->op<0x80) s[h-2]=operation32(i->op,(uint32_t)s[h-2],(uint32_t)s[h-1]);
      else s[h-2]=operation64(i->op,s[h-2],s[h-1]);
      f->sp--;
    }
  }
  return 0;
}
