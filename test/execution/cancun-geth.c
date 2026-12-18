/* Independent, local Cancun comparison only. Reuse the pinned runner's
   prestate, stream parser, first frame checks and exact final record.
   The general S10 batch caller and its admission limits are unchanged. */
#define push engine_push3
#include "evm/engine.c"
#undef push
#include "test.h"
#include "vectors.h"
#include "cancun.h"
#include "bytes/internal.h"

static XCImage image;
static uint8_t data[XC_SIZE];

static void init_check(void) {
  uint8_t init[10+EVM_CODE]={0x61};
  uint64_t frame,total;
  MUST(evm_sizes(image.length,image.length+10));
  init[1]=(uint8_t)(image.length>>8);
  init[2]=(uint8_t)image.length;
  memcpy(init+3,evm_creation_tail,7);
  memcpy(init+10,image.code,image.length);
  MUST(evm_creation(init,image.length+10,&frame,&total));
  run(NULL,init,image.length+10,NULL,0,image.code,image.length,frame,frame,1,0);
  run(NULL,init,image.length+10,NULL,0,image.code,image.length,frame-1,frame-1,1,1);
}

static unsigned caller(uint8_t *code);

static void nested(unsigned want,uint64_t cost) {
  uint8_t parent[128],reply[3]={1,1,(uint8_t)want};
  unsigned n=caller(parent);
  MUST(n && n<=sizeof parent);
  Geth *g=calloc(1,sizeof *g);
  MUST(g);
  g->length=image.length;
  memcpy(g->code,image.code,image.length);
  g->gas=image.gas; g->spent[0]=cost; g->count=1;
  uint64_t expansion;
  MUST(evm_memory(0,XC_SIZE+1,&expansion));
  uint64_t setup=30+3*((XC_SIZE+31)/32)+expansion+2600;
  uint64_t budget=setup+image.gas+(image.gas-1)/63;
  MUST(budget<=30000000 && setup+cost+20<=budget);
  run(g,parent,n,data,XC_SIZE,reply,sizeof reply,budget,setup+cost+20,0,0);
  free(g);
}

static void compare(unsigned want,unsigned n,int child) {
  XCResult r={0};
  MUST(xc_run(&image,data,n,0,&r));
  MUST(r.result==want && r.gas<=image.gas);
  if (child) {
    MUST(n==XC_SIZE);
    nested(want,r.gas);
  } else {
    uint8_t verdict=(uint8_t)want;
    run(NULL,image.code,image.length,data,n,&verdict,1,image.gas,r.gas,0,0);
  }
  printf("geth verifier child=%u bytes=%u verdict=%u gas=%llu\n",
         (unsigned)child,n,want,(unsigned long long)r.gas);
  fflush(stdout);
}

int main(int argc,char **argv) {
  if (argc!=2) return 2;
  active="execution proof experiment";
  FILE *f=fopen(argv[1],"rb");
  MUST(f);
  for (unsigned i=0;i<2;i++) {
    MUST(fread(data+XC_STMT,1,XC_SIZE-XC_STMT,f)==XC_SIZE-XC_STMT);
    pv_keccak256(data+XC_STMT,XP_STATEMENT,data);
    if (!i) {
      XProgram record;
      memcpy(record.bytes,data+XC_STMT+64,XP_PROGRAM);
      MUST(xc_build(&image,&record));
      init_check();
      compare(0,XC_SIZE-1,0);
      data[0]^=1;
      compare(0,XC_SIZE,1);
      data[0]^=1;
      data[XC_PROOF+XP_PREFIX+32]^=1;
      compare(0,XC_SIZE,0);
      data[XC_PROOF+XP_PREFIX+32]^=1;
      compare(1,XC_SIZE,0);
      data[XC_SIZE-1]^=1;
      compare(0,XC_SIZE,1);
    } else compare(1,XC_SIZE,1);
  }
  MUST(fgetc(f)==EOF && !ferror(f) && !fclose(f));
  return 0;
}

static unsigned caller(uint8_t *code) {
  /* The parent includes setup for one cold STATICCALL. It preserves
     the success flag and return size alongside the verdict. */
  unsigned at=0;
  engine_push3(code,&at,XC_SIZE);
  engine_push3(code,&at,0); engine_push3(code,&at,0);
  code[at++]=0x37;
  engine_push3(code,&at,1); engine_push3(code,&at,XC_SIZE);
  engine_push3(code,&at,XC_SIZE); engine_push3(code,&at,0);
  engine_push3(code,&at,0x100);
  MUST(image.gas<=UINT32_MAX);
  code[at++]=0x63;
  xp_store32(code+at,(uint32_t)image.gas); at+=4;
  code[at++]=0xfa;
  engine_push3(code,&at,XC_SIZE-2); code[at++]=0x53;
  code[at++]=0x3d; engine_push3(code,&at,XC_SIZE-1); code[at++]=0x53;
  engine_push3(code,&at,3); engine_push3(code,&at,XC_SIZE-2); code[at++]=0xf3;
  return at;
}
