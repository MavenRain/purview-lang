/* The input to this instruction is the whole byte string. Length and
   option tags are part of the instance layout, outside the view data. */
#include <string.h>
#include "target/byte-memory.h"

static int measured(Budget *b,unsigned pages) {
  /* See docs/BYTE-TARGETS.md for the loop and frame counts. A word step
     includes at most one byte access or word operation. */
  *b=(Budget){1,32,BYTE_HOST_STACK/8,BYTE_HOST_STACK+BYTE_HOST_CODE};
  if (pages) {
    /* At most 64 transitions plus initial and empty states. Reserve a
       complete S7 fold/scan allowance twice per command, plus 16 extra
       units for initialization, point trails and boundary comparisons. */
    return add_charge(&b->steps,1,BYTE_IN+3*BYTE_OUT+1) &&
           add_charge(&b->steps,144*8192,65536) &&
           add_charge(&b->steps,144*4096,65536) &&
           add_charge(&b->steps,144*512,262144) &&
           add_charge(&b->bytes,1,BYTE_IR_SPACE+BYTE_IN+BYTE_OUT);
  }
  return add_charge(&b->steps,1,BYTE_IN+2*BYTE_OUT+1) &&
         add_charge(&b->steps,8192,65536) && /* compression blocks */
         add_charge(&b->steps,4096,65536) && /* scans and path comparisons */
         add_charge(&b->steps,512,262144) && /* node, row and fold work */
         add_charge(&b->bytes,1,BYTE_IR_SPACE+BYTE_IN+BYTE_OUT);
}
static int valid(const ByteIR *ir) {
  if (!ir || ir->pages>1 || ir->op>=(ir->pages?PV_PAGE_OPS:PV_OPERATIONS) || !ir->entry.name[0] ||
      !memchr(ir->entry.name,0,sizeof ir->entry.name)) return 0;
  Budget b;
  return measured(&b,ir->pages) && ir->cost.steps==b.steps && ir->cost.frames==b.frames &&
         ir->cost.stack==b.stack && ir->cost.bytes==b.bytes;
}

static const char *initialize(ByteIR *ir,EntryId id,unsigned op,unsigned pages) {
  if (!ir) return "REFUSE_IR";
  ByteIR tmp={0};
  tmp.entry=id;
  tmp.op=op;
  tmp.pages=pages;
  if (!measured(&tmp.cost,pages)) return "REFUSE_BOUND";
  if (!valid(&tmp)) return "REFUSE_IR";
  *ir=tmp;
  return NULL;
}

const char *byte_init(ByteIR *ir,EntryId id,unsigned op) { return initialize(ir,id,op,0); }
const char *page_init(ByteIR *ir,EntryId id,unsigned op) { return initialize(ir,id,op,1); }

static void word(IRImage *a,uint64_t n) {
  for (int i=7;i>=0;i--) a->bytes[a->len++]=(uint8_t)(n>>(i*8));
}
const char *byte_ir_encode(const ByteIR *ir,IRImage *a) {
  if (!valid(ir) || !a || sizeof a->bytes<256) return "REFUSE_IR";
  size_t n=strlen(ir->entry.name);
  if (n>63) return "REFUSE_IR";
  memcpy(a->bytes,ir->pages?"pvir\3":"pvir\2",5);
  memcpy(a->bytes+5,ir->entry.rules.v,32);
  memcpy(a->bytes+37,ir->entry.definition.v,32);
  memcpy(a->bytes+69,ir->entry.type.v,32);
  a->bytes[101]=(uint8_t)n;
  memcpy(a->bytes+102,ir->entry.name,n);
  a->len=102+n;
  a->bytes[a->len++]=ir->pages?2:1;
  word(a,PV_INPUT); word(a,PV_OUTPUT);
  word(a,ir->cost.steps); word(a,ir->cost.frames);
  word(a,ir->cost.stack); word(a,ir->cost.bytes);
  a->bytes[a->len++]=1; /* instruction count */
  a->bytes[a->len++]=ir->pages?96:95;
  a->bytes[a->len++]=(uint8_t)ir->op;
  return NULL;
}

const char *byte_ir_decode(const ByteIR *expected,const uint8_t *data,size_t n,ByteIR *decoded) {
  IRImage image;
  if (byte_ir_encode(expected,&image) || !data || !decoded ||
      n!=image.len || memcmp(image.bytes,data,n)) return "REFUSE_IR";
  return initialize(decoded,expected->entry,data[n-1],expected->pages);
}
const char *byte_eval(const ByteIR *ir,const Budget *b,const uint8_t *input,size_t n,
                      uint8_t *out,size_t cap,size_t *written) {
  if (!valid(ir)) return "REFUSE_IR";
  const char *e=reserve_budget(&ir->cost,b);
  if (e) return e;
  e=buffers(NULL,0,input,n,out,cap,written);
  if (e) return e;
  if (!input_ok(input,(unsigned)n)) return "REFUSE_ENCODING";
  *written=packet(ir->pages,ir->op,input,(unsigned)n,out);
  return NULL;
}
const char *byte_ir_run(const ByteIR *ir,const Budget *b,void *space,size_t cap,
                        const uint8_t *input,size_t n,uint8_t *out,size_t outcap,size_t *written) {
  if (!valid(ir)) return "REFUSE_IR";
  const char *e=reserve_budget(&ir->cost,b);
  if (e) return e;
  if (cap<BYTE_IR_SPACE) return "REFUSE_MEMORY";
  e=buffers(space,BYTE_IR_SPACE,input,n,out,outcap,written);
  if (e) return e;
  if (!input_ok(input,(unsigned)n)) return "REFUSE_ENCODING";
  size_t len=packet(ir->pages,ir->op,input,(unsigned)n,space);
  memcpy(out,space,len);
  *written=len;
  return NULL;
}
