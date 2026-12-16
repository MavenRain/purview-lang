#include "model.h"
#include "target/byte-machine.h"

static ByteMachine machine;
static uint8_t module[PAGE_MODULE+1];
static size_t size;
static unsigned tests;
static void reject(size_t at,uint8_t x) {
  CHECK(at<size && module[at]!=x);
  uint8_t saved=module[at];
  module[at]=x;
  CHECK(!page_decode(&machine,module,size,0));
  module[at]=saved; tests++;
}
int main(void) {
  FILE *f=fopen("build/pages.wasm","rb");
  CHECK(f);
  size=fread(module,1,sizeof module,f);
  CHECK(size>256 && size<sizeof module && !ferror(f) && !fclose(f));
  const uint8_t start[]={8,0,32,0,65,47,16,1,11};
  size_t pc=0;
  while (pc+sizeof start<size && memcmp(module+pc,start,sizeof start)) pc++;
  CHECK(pc+sizeof start<size);
  for (unsigned op=0;op<PAGE_COUNT;op++) {
    module[pc+5]=(uint8_t)op;
    if (!page_decode(&machine,module,size,op)) {
      unsigned fn=0;
      for (unsigned i=1;i<PAGE_FUNCTIONS;i++) if (machine.fn[i].pc) fn=i;
      fprintf(stderr,"selector %u function %u pc %u opcode %x\n",op,fn,machine.count,
              machine.count?machine.code[machine.count-1].op:0);
      return 1;
    }
    CHECK(!byte_decode(&machine,module,size,op));
    CHECK(!page_decode(&machine,module,size,(op+1)%PAGE_COUNT));
  }
  module[pc+5]=0;
  CHECK(!page_decode(&machine,module,SIZE_MAX,0));
  CHECK(!page_decode(&machine,module,size+1,0));
  CHECK(!page_decode(&machine,module,size,PAGE_COUNT));
  for (size_t i=0;i<size;i+=37) {
    CHECK(!page_decode(&machine,module,i,0)); tests++;
  }
  reject(0,1); reject(4,2); reject(8,2); reject(10,255);
  reject(11,0); reject(13,126); reject(15,126);
  reject(pc,7); reject(pc+1,1); reject(pc+2,0); reject(pc+2,0x40);
  reject(pc+2,0x11); reject(pc+2,0x1b); reject(pc+3,1);
  reject(pc+4,0x42); reject(pc+5,11);
  reject(pc+6,0x6a); reject(pc+7,0); reject(pc+7,127); reject(pc+8,2);
  /* Both value-producing loops must leave exactly one i32. */
  CHECK(module[0x8f7]==3 && module[0x1623]==3);
  reject(0x8f7,2); reject(0x8f8,126); reject(0x8f8,64);
  reject(0x1623,2); reject(0x1624,126); reject(0x1624,64);
  CHECK(page_decode(&machine,module,size,0));
  printf("S8 decoder %u refusals, %u selector pairs, %u instructions, %u static bytes\n",
         tests+3,PAGE_COUNT,machine.count,machine.size);
  return 0;
}
