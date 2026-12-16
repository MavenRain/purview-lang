/* A deliberately small verifier for the linked integer library.
   Exact byte binding is an additional, independent requirement. */
#include <string.h>
#include "target/byte-machine.h"

enum { I32=127, I64=126 };
typedef struct { const uint8_t *p; size_t n; int bad; } Reader;
static unsigned get(Reader *r) {
  if (!r->n) { r->bad=1; return 0; }
  r->n--; return *r->p++;
}
/* The library uses canonical LEB values, including signed constants.
   No shift count can reach the word width. */
static uint64_t leb(Reader *r,unsigned width,int sign) {
  unsigned prev=0;
  uint64_t x=0;
  for (unsigned i=0;i<width;i+=7) {
    unsigned byte=get(r), v=byte&127;
    x|=(uint64_t)v<<i;
    if (!(byte&128)) {
      if (i+7>width) {
        unsigned m=1u<<(width-i-sign);
        if (v>=m && (!sign || v<128-m)) r->bad=1;
      }
      if (i && ((!v && !(sign && (prev&64))) ||
                (sign && v==127 && (prev&64)))) r->bad=1;
      if (sign && (v&64) && i+7<64) x|=UINT64_MAX<<(i+7);
      return width==32?(uint32_t)x:x;
    }
    prev=v;
  }
  r->bad=1;
  return 0;
}
static unsigned u(Reader *r) { return (unsigned)leb(r,32,0); }
static int section(Reader *r,unsigned id,Reader *s) {
  if (id && get(r)!=id) return 0;
  size_t len=u(r);
  if (r->bad || len>r->n) return 0;
  *s=(Reader){r->p,len,0};
  r->n-=len; r->p+=len;
  return 1;
}
static int exact(Reader *r,unsigned id,const uint8_t *bytes,unsigned n) {
  Reader s;
  return section(r,id,&s) && s.n==n && !memcmp(s.p,bytes,n);
}
static int finished(Reader *r) { return !r->bad && !r->n; }

typedef struct { unsigned pc,base,result; } Label;
typedef struct {
  Label scope[BC_LABELS];
  unsigned depth, height;
  uint8_t type[BC_STACK], local[BC_LOCALS];
} Types;
static int push_type(Types *s,unsigned type) {
  if (s->height>=BC_STACK) return 0;
  s->type[s->height++]=(uint8_t)type;
  return 1;
}
static int pop_type(Types *s,unsigned type) {
  unsigned base=s->depth?s->scope[s->depth-1].base:0;
  return s->height>base && s->type[--s->height]==type;
}
static int unary(Types *s,unsigned a,unsigned b) {
  return pop_type(s,a) && push_type(s,b);
}
static int binary(Types *s,unsigned type) {
  return pop_type(s,type) && pop_type(s,type) && push_type(s,type);
}

/* Fixed-width loads and stores, with their original unsigned offsets.
   The actual effective address is checked by the machine. */
static int memory(Reader *r,Types *s,BCOp *instr) {
  unsigned op=instr->op, type, align;
  switch (op) {
    case 0x28: case 0x36: type=I32; align=2; break;
    case 0x29: case 0x37: type=I64; align=3; break;
    case 0x2c: case 0x2d: case 0x3a: type=I32; align=0; break;
    case 0x31: case 0x3c: type=I64; align=0; break;
    default: return 0;
  }
  if (u(r)>align) return 0;
  instr->arg=u(r);
  if (op>=0x36) return pop_type(s,type) && pop_type(s,I32);
  return unary(s,I32,type);
}

static int simple(Reader *r,Types *s,BCOp *i,unsigned locals,int pages) {
  switch (i->op) {
  case 0x1b:
    if (!pop_type(s,I32) || !s->height) return 0;
    return pop_type(s,s->type[s->height-1]) && s->height &&
           s->type[s->height]==s->type[s->height-1] &&
           (!s->depth || s->height>s->scope[s->depth-1].base);
  case 0x20: case 0x21: case 0x22:
    i->arg=u(r);
    if (i->arg>=locals) return 0;
    if (i->op!=0x20 && !pop_type(s,s->local[i->arg])) return 0;
    return i->op==0x21 || push_type(s,s->local[i->arg]);
  case 0x23: case 0x24:
    if (u(r)!=0) return 0;
    return i->op==0x23?push_type(s,I32):pop_type(s,I32);
  case 0x41: i->value=leb(r,32,1); return push_type(s,I32);
  case 0x42: i->value=leb(r,64,1); return push_type(s,I64);
  case 0x45: return unary(s,I32,I32);
  case 0x50: case 0xa7: return unary(s,I64,I32);
  case 0x4c: case 0x4e: return pages && binary(s,I32);
  case 0x51: case 0x52: case 0x54:
    return pages && pop_type(s,I64) && pop_type(s,I64) && push_type(s,I32);
  case 0xad: return unary(s,I32,I64);
  case 0x46: case 0x47: case 0x48: case 0x49: case 0x4a: case 0x4b:
  case 0x4d: case 0x4f: case 0x6a: case 0x6b: case 0x6c: case 0x71:
  case 0x72: case 0x73: case 0x74: case 0x75: case 0x76: case 0x77:
  case 0x78: return binary(s,I32);
  case 0x83: case 0x85: case 0x86: case 0x88: case 0x89: return binary(s,I64);
  default: return memory(r,s,i);
  }
}

/* Record a branch's target label and stack height. The end of every
   block and the start of every loop are known before execution. */
static int body(ByteMachine *m,Reader *r,BCFunction *f) {
  Types s;
  s.height=0; s.depth=0;
  f->pc=m->count;
  f->locals=f->args;
  memset(f->calls,0,sizeof f->calls);
  for (unsigned i=0;i<f->args;i++) s.local[i]=I32;
  unsigned groups=u(r);
  if (groups>BC_LOCALS) return 0;
  for (unsigned i=0;i<groups;i++) {
    unsigned n=u(r),type=get(r);
    if (!n || n>BC_LOCALS-f->locals || (type!=I32 && type!=I64)) return 0;
    while (n--) s.local[f->locals++]=(uint8_t)type;
  }
  int dead=0;
  int pages=m->functions==PAGE_FUNCTIONS;
  while (r->n && !r->bad && m->count<(pages?PAGE_CODE:BC_CODE) && m->count-f->pc<BC_CODE) {
    unsigned op=get(r);
    BCOp *i=m->code+m->count++;
    *i=(BCOp){op,0,0};
    if (dead && op!=11) return 0;
    switch (op) {
    case 2: case 3: {
      unsigned type=get(r);
      if (type!=64 && !(pages && op==3 && type==I32)) return 0;
      if (s.depth==BC_LABELS) return 0;
      s.scope[s.depth++]=(Label){m->count-1,s.height,type==I32};
      break;
    }
    case 11:
      if (!s.depth) {
        if (!dead && ((f->result && !pop_type(&s,I32)) || s.height)) return 0;
        i->op=15;
        return finished(r);
      } else {
        Label scope=s.scope[--s.depth];
        if (!dead && s.height!=scope.base+scope.result) return 0;
        /* Loop labels have no inputs. A reachable fall-through must
           provide the result. After an unconditional branch the end
           is unreachable, but its enclosing type still uses the result. */
        if (scope.result && !dead && s.type[scope.base]!=I32) return 0;
        s.height=scope.base;
        if (scope.result && !push_type(&s,I32)) return 0;
        dead=0;
        BCOp *start=m->code+scope.pc;
        start->arg=start->op==2?m->count:scope.pc+1;
      }
      break;
    case 12: case 13: {
      unsigned depth=u(r);
      if (depth>=s.depth || (op==13 && !pop_type(&s,I32))) return 0;
      Label scope=s.scope[s.depth-1-depth];
      i->arg=scope.pc;
      i->value=scope.base;
      dead=op==12;
      break;
    }
    case 15:
      if (f->result && !pop_type(&s,I32)) return 0;
      dead=1;
      break;
    case 16: {
      unsigned callee=u(r);
      if (callee>=m->functions) return 0;
      i->arg=callee;
      f->calls[callee/32]|=1u<<(callee%32);
      BCFunction *g=m->fn+callee;
      for (unsigned j=0;j<g->args;j++) if (!pop_type(&s,I32)) return 0;
      if (g->result && !push_type(&s,I32)) return 0;
      break;
    }
    default:
      if (!simple(r,&s,i,f->locals,pages)) return 0;
    }
  }
  return 0;
}

/* Remove one layer of leaves per round. Any function left over is
   cyclic, depends on a cycle, or exceeds the 32-frame allowance. */
static int bounded_calls(const ByteMachine *m) {
  uint32_t live[CALL_WORDS]={0};
  for (unsigned i=0;i<m->functions;i++) live[i/32]|=1u<<(i%32);
  unsigned left=m->functions;
  for (unsigned depth=0;depth<BC_FUNCTIONS;depth++) {
    uint32_t next[CALL_WORDS];
    memcpy(next,live,sizeof live);
    for (unsigned i=0;i<m->functions;i++) {
      uint32_t bit=1u<<(i%32);
      if (!(live[i/32]&bit)) continue;
      unsigned j=0;
      while (j<CALL_WORDS && !(m->fn[i].calls[j]&live[j])) j++;
      if (j==CALL_WORDS) { next[i/32]&=~bit; left--; }
    }
    if (!left) return 1;
    memcpy(live,next,sizeof live);
  }
  return 0;
}
static int decode(ByteMachine *m,const uint8_t *data,size_t n,unsigned selector,int pages) {
  static const uint8_t mem[]={1,1,1,1};
  static const uint8_t global[]={1,127,1,65,128,192,2,11};
  static const uint8_t exports[]={2,6,'m','e','m','o','r','y',2,0,3,'r','u','n',0,0};
  if (!data || !m || n<8 || (pages?n!=PAGE_TEMPLATE:n>BYTE_MODULE) ||
      selector>=(pages?PV_PAGE_OPS:PV_OPERATIONS) ||
      memcmp(data,"\0asm\1\0\0\0",8)) return 0;
  Reader r={data+8,n-8,0},s;
  unsigned args[BC_TYPES],result[BC_TYPES];
  if (!section(&r,1,&s)) return 0;
  unsigned types=u(&s);
  if (!types || types>BC_TYPES) return 0;
  for (unsigned i=0;i<types;i++) {
    if (get(&s)!=96) return 0;
    args[i]=u(&s);
    if (args[i]>BC_LOCALS) return 0;
    for (unsigned j=0;j<args[i];j++) if (get(&s)!=I32) return 0;
    result[i]=u(&s);
    if (result[i]>1 || (result[i] && get(&s)!=I32)) return 0;
  }
  m->functions=pages?PAGE_FUNCTIONS:BC_FUNCTIONS;
  if (!finished(&s) || !section(&r,3,&s) || u(&s)!=m->functions) return 0;
  for (unsigned i=0;i<m->functions;i++) {
    unsigned t=u(&s);
    if (t>=types) return 0;
    m->fn[i].args=args[t];
    m->fn[i].result=result[t];
  }
  if (m->fn[0].args!=1 || m->fn[0].result!=1 || !finished(&s) ||
      !exact(&r,5,mem,sizeof mem) || !exact(&r,6,global,sizeof global) ||
      !exact(&r,7,exports,sizeof exports) || !section(&r,10,&s) ||
      u(&s)!=m->functions) return 0;
  m->count=0;
  for (unsigned i=0;i<m->functions;i++) {
    Reader b;
    if (!section(&s,0,&b) || !body(m,&b,m->fn+i)) return 0;
  }
  if (!finished(&s) || m->fn[1].pc!=4 || m->code[0].op!=32 || m->code[0].arg ||
      m->code[1].op!=65 || m->code[1].value!=selector ||
      m->code[2].op!=16 || m->code[2].arg!=1 || m->code[3].op!=15) return 0;
  if ((pages && m->count!=PAGE_CODE) || !bounded_calls(m)) return 0;
  if (!section(&r,11,&s) || u(&s)!=1 || get(&s)!=0 || get(&s)!=65 ||
      leb(&s,32,1)!=BYTE_STACK || get(&s)!=11) return 0;
  m->size=u(&s);
  if (s.bad || m->size!=s.n || m->size>sizeof m->data || !finished(&r)) return 0;
  memcpy(m->data,s.p,s.n);
  return 1;
}
int byte_decode(ByteMachine *m,const uint8_t *data,size_t n,unsigned selector) {
  return decode(m,data,n,selector,0);
}
int page_decode(ByteMachine *m,const uint8_t *data,size_t n,unsigned selector) {
  return decode(m,data,n,selector,1);
}
