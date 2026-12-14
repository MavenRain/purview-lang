/* Exercise pre-entry refusal independently of the surface translator. */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "kernel/machine.h"

static unsigned checks;
#define TEST(pred) do { if (!(pred)) { fprintf(stderr,"machine:%d: %s\n",__LINE__,#pred); return 1; } checks++; } while (0)
static int error_is(const char *e, const char *s) { return e && !strcmp(e,s); }

int main(void) {
  Plan p = {0};
  Certificate cert;
  Frame f = {0};
  const MType nat = {M_WORD,UINT64_MAX}, opt = {M_MAYBE,UINT64_MAX};
  p.inputs = 2;
  p.arg[0] = p.arg[1] = nat;
  p.result = opt;
  p.count = 3;
  p.code[0] = (Step){M_ARG,0,0,0,0};
  p.code[1] = (Step){M_ARG,1,0,0,0};
  p.code[2] = (Step){M_TRY_ADD,0,1,0,0};
  TEST(!inspect_plan(&p,&cert));
  TEST(cert.instructions == 3 && cert.input_bytes == 16 && cert.output_bytes == 10);
  TEST(cert.frame_bytes == sizeof f);
  uint8_t in[16] = {0};
  in[7] = 19;
  in[15] = 23;
  TEST(!machine_run(&p,&f,sizeof f,1,3,in,16));
  const uint8_t wanted[] = {0,1,0,0,0,0,0,0,0,42};
  TEST(f.written == sizeof wanted && !memcmp(wanted,f.output,sizeof wanted));

  f.written = 77;
  TEST(error_is(machine_run(&p,&f,sizeof f,1,2,in,16),"REFUSE_STEPS"));
  TEST(error_is(machine_run(&p,&f,sizeof f,0,3,in,16),"REFUSE_STACK"));
  TEST(error_is(machine_run(&p,&f,sizeof f-1,1,3,in,16),"REFUSE_MEMORY"));
  TEST(error_is(machine_run(&p,NULL,0,1,3,in,16),"REFUSE_MEMORY"));
  TEST(error_is(machine_run(&p,&f,sizeof f,1,3,in,15),"REFUSE_ENCODING"));
  TEST(error_is(machine_run(&p,&f,sizeof f,1,3,NULL,16),"REFUSE_ENCODING"));
  TEST(f.written == 77);

  p.code[2].op = M_ADD;
  p.result = nat;
  TEST(error_is(machine_run(&p,&f,sizeof f,1,3,in,16),"REFUSE_TRAP"));
  p.code[2].op = M_MUL;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_TRAP"));
  TEST(f.written == 77);
  p.code[2].op = M_LE;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_TYPE"));
  p.code[2].op = M_SUB;
  p.code[2].x = 2;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_PLAN"));
  p.code[2].x = 999;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_PLAN"));
  p.code[2].x = 0;
  p.code[1].x = 2;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_PLAN"));
  p.code[1].x = 1;
  p.code[2].op = 900;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_PLAN"));
  p.code[2].op = M_SUB;
  p.code[1] = (Step){M_FLAG,0,0,0,2};
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_TAG"));
  p.code[1].imm = 1;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_TYPE"));
  p.code[1] = (Step){M_INDEX_LIT,0,0,0,UINT64_MAX};
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_INDEX"));
  p.count = 0;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_PLAN"));
  p.count = M_STEPS+1;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_STEPS"));
  p.inputs = M_INPUTS+1;
  TEST(error_is(inspect_plan(&p,&cert),"REFUSE_ARGS"));
  printf("machine: %u checks\n",checks);
  return 0;
}
