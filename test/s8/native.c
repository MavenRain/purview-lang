#include "model.h"
#include "bytes/bytes.h"

unsigned pv_page(unsigned,const uint8_t *,unsigned,uint8_t *);
static unsigned good,bad,answer[PAGE_COUNT],refused[PAGE_COUNT];

void compare(unsigned op,const V *input,const V *expected,int line) {
  uint8_t out[10000];
  memset(out,0x6d,sizeof out);
  CHECK(op<PAGE_COUNT && input->n<=DATA_MAX);
  unsigned n=pv_page(op,input->p,input->n,out);
  if (n!=(expected?expected->n:PV_NONE) || (expected && memcmp(out,expected->p,n))) {
    fprintf(stderr,"page case %d op %u input %u expected length %d got %u\n",line,op,
            input->n,expected?(int)expected->n:-1,n);
    if (n!=PV_NONE && n<=PV_OUTPUT) {
      unsigned i=0;
      if (expected) while (i<expected->n && i<n && out[i]==expected->p[i]) i++;
      if (i<n) fprintf(stderr,"first difference at %u got %02x\n",i,out[i]);
    }
    exit(1);
  }
  for (unsigned i=expected?n:0;i<sizeof out;i++) CHECK(out[i]==0x6d);
  if (expected) { good++; answer[op]++; }
  else { bad++; refused[op]++; }
}

int main(void) {
  uint8_t in[DATA_MAX+1]={0},out[PV_OUTPUT];
  for (unsigned i=0;i<PAGE_COUNT;i++) {
    CHECK(pv_page(i,in,sizeof in,out)==PV_NONE);
    V empty={{0},0};
    BAD(i,empty);
  }
  CHECK(pv_page(PAGE_COUNT,in,0,out)==PV_NONE);
  CHECK(pv_page(UINT32_MAX,in,0,out)==PV_NONE);
  limit_cases();
  point_cases();
  page_cases();
  storage_cases();
  product_cases();
  world_cases();
  CHECK(good==4183 && bad==593);
  CHECK(answer[WORLD_TRACE]==12 && refused[WORLD_TRACE]==28);
  world_products();
  CHECK(answer[WORLD_TRACE]==2156 && refused[WORLD_TRACE]==28);
  CHECK(good==6327 && bad==593);
  output_edges();
  CHECK(answer[GEN_RANGE]==270 && answer[GEN_CHANGES]==328);
  CHECK(good==6339 && bad==593);
  limit_products();
  CHECK(answer[COLLECT_ITEMS]==7918 && refused[COLLECT_ITEMS]==15);
  CHECK(answer[FRAME_INFO]==233 && refused[FRAME_INFO]==10);
  CHECK(good==14469 && bad==595);
  for (unsigned i=0;i<PAGE_COUNT;i++) {
    CHECK(answer[i] && refused[i]);
    printf("S8 op %u some %u none %u\n",i,answer[i],refused[i]);
  }
  printf("S8 data %u some %u none %u outside profile\n",good,bad,PAGE_COUNT+2);
  return 0;
}
