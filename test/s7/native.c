#include "checks.h"
#ifndef REFERENCE_ONLY
#include "bytes/bytes.h"
static unsigned negative;
#endif

static unsigned total;
void compare(unsigned op,const V *input,const V *expected,int line) {
  uint8_t out[10000];
  unsigned n=0;
#ifdef REFERENCE_ONLY
  if (op!=SHA && op!=KECCAK) return;
  (op==SHA?reference_sha:reference_keccak)(input->p,input->n,out);
  n=32;
#else
  memset(out,0xa5,sizeof out);
  n=pv_bytes(op,input->p,input->n,out);
  CHECK(PV_OUTPUT<sizeof out && out[PV_OUTPUT]==0xa5);
  if (n==PV_NONE) {
    for (unsigned i=0;i<PV_OUTPUT;i++) CHECK(out[i]==0xa5);
  }
  if (!expected && n==PV_NONE) { negative++; return; }
#endif
  if (!expected || n!=expected->n || memcmp(out,expected->p,n)) {
    fprintf(stderr,"case %d op %u in %u expected %d got %u\n",line,op,
            input->n,expected?(int)expected->n:-1,n);
    if (n<=128) {
      for (unsigned i=0;i<n;i++) fprintf(stderr,"%02x",out[i]);
      fputc('\n',stderr);
    }
    exit(1);
  }
  total++;
}
int main(void) {
  data_cases();
#ifdef REFERENCE_ONLY
  printf("S7 hash references %u\n",total);
  CHECK(total==21);
#else
  CHECK(PV_INPUT==DATA_MAX && PV_OPERATIONS==OPERATIONS);
  CHECK(total==619 && negative==217);
  uint8_t in[DATA_MAX+1]={0},out[PV_OUTPUT];
  for (unsigned i=0;i<OPERATIONS;i++)
    CHECK(pv_bytes(i,in,sizeof in,out)==PV_NONE);
  CHECK(pv_bytes(OPERATIONS,in,0,out)==PV_NONE);
  CHECK(pv_bytes(UINT32_MAX,in,0,out)==PV_NONE);
  printf("S7 data %u some %u none %u outside profile\n",total,negative,OPERATIONS+2);
  unsigned before=total;
  model_cases();
  printf("S7 independent state model %u\n",total-before);
  CHECK(total-before==38637);
  before=total;
  unsigned rejected=negative;
  ethereum_cases();
  CHECK(total-before==2869 && negative-rejected==2);
  printf("S7 Ethereum model %u some %u none\n",total-before,negative-rejected);
#endif
  return 0;
}
