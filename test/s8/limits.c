#include "model.h"

static void plan(int limited,uint64_t limit,uint64_t copies,uint64_t size,
                 uint64_t rest,uint64_t second,unsigned count,int more) {
  V in,out;
  tagged8(&in,limited);
  if (limited) num(&in,limit);
  num(&in,rest?2:1);
  num(&in,copies); num(&in,size);
  if (rest) { num(&in,rest); num(&in,second); }
  tagged8(&out,0); num(&out,count); octet(&out,more);
  OK(COLLECT_ITEMS,in,out);
  octet(&in,0); BAD(COLLECT_ITEMS,in);
}
static void frame_input(V *in,unsigned serialized,uint64_t header,uint64_t frames,uint64_t body) {
  tagged8(in,serialized); num(in,header); num(in,frames); num(in,body);
}
static void frame(unsigned serialized,uint64_t header,uint64_t frames,uint64_t body,unsigned result) {
  V in;
  frame_input(&in,serialized,header,frames,body);
  STATUS(FRAME_INFO,in,result);
  in.n--; BAD(FRAME_INFO,in);
}

enum { MAX_ITEMS=65536, ITEM_BUDGET=5242880, DECODED_BUDGET=6291456 };
typedef struct { uint64_t n,size; } Run;
#define COUNT8(a) (sizeof(a)/sizeof((a)[0]))

/* Expand each run one item at a time. The first item can exhaust
   the entire budget. After that every accepted sum fits 5 MiB.
   Even after stopping, all remaining runs must be well formed. */
static void items(int bounded,uint64_t bound,const Run *r,unsigned runs) {
  V a,z;
  tagged8(&a,bounded);
  if (bounded) num(&a,bound);
  num(&a,runs);
  unsigned taken=0;
  int stopped=0,invalid=0;
  uint64_t used=0;
  for (unsigned i=0;i<runs;i++) {
    num(&a,r[i].n);
    num(&a,r[i].size);
    if (!r[i].n) invalid=1;
    for (uint64_t j=0;!stopped && j<r[i].n;j++) {
      if ((bounded && taken==bound) || taken==MAX_ITEMS ||
          (taken && (used>ITEM_BUDGET || r[i].size>ITEM_BUDGET-used))) {
        stopped=1;
        break;
      }
      used+=r[i].size;
      taken++;
    }
  }
  CHECK(a.n<=DATA_MAX);
  if (invalid) { BAD(COLLECT_ITEMS,a); return; }
  tagged8(&z,YES_PAGE);
  num(&z,taken); octet(&z,stopped);
  OK(COLLECT_ITEMS,a,z);
}

static void envelope(int encoded,uint64_t header,uint64_t frames,uint64_t size) {
  V a;
  frame_input(&a,encoded,header,frames,size);
  unsigned tag=!encoded?NO_SERIAL:
    header==32 && frames==1 && size<=DECODED_BUDGET?YES_PAGE:INVALID_PAGE;
  STATUS(FRAME_INFO,a,tag);
}

void limit_products(void) {
  /* The first entry has no limit. The second has an explicit zero. */
  const uint64_t max[]={0,0,1,2,3,65535,65536,65537,UINT64_MAX};
  const uint64_t size[]={0,1,79,80,81,2621440,5242879,5242880,5242881,
                         6291456,6291457,UINT64_MAX};
  const uint64_t repeat[]={1,2,65535,65536,65537,UINT64_MAX};
  for (unsigned c=0;c<COUNT8(max);c++) {
    for (unsigned n=0;n<COUNT8(repeat);n++)
      for (unsigned i=0;i<COUNT8(size);i++)
        for (unsigned j=0;j<COUNT8(size);j++) {
          Run r[]={{repeat[n],size[i]},{2,size[j]}};
          items(c!=0,max[c],r,2);
        }
  }
  for (unsigned i=0;i<64;i++) {
    uint64_t power=UINT64_C(1)<<i;
    Run r[]={{1,0},{power,80},{1,1}}, q[]={{1,power},{UINT64_MAX,0}};
    items(1,power,r,3);
    items(0,0,q,2);
  }
  /* Fill as many whole runs as fit, with and without the limit. */
  for (unsigned bounded=0;bounded<2;bounded++) {
    Run group[511];
    unsigned n=511-bounded;
    for (unsigned i=0;i<n;i++) {
      group[i].n=1;
      group[i].size=i;
    }
    items(bounded,1,group,n);
    group[n-1].n=0;
    items(bounded,1,group,n);
  }
  const uint64_t headers[]={31,32,33,UINT64_MAX};
  const uint64_t frames[]={0,1,2,UINT64_MAX};
  const uint64_t bodies[]={0,5242880,5242881,6291455,6291456,6291457,UINT64_MAX};
  for (unsigned e=0;e<=1;e++)
    for (unsigned h=0;h<COUNT8(headers);h++)
      for (unsigned n=0;n<COUNT8(frames);n++)
        for (unsigned b=0;b<COUNT8(bodies);b++)
          envelope(e,headers[h],frames[n],bodies[b]);
}
#undef COUNT8

void limit_cases(void) {
  V in,out;
  tagged8(&in,0); num(&in,0);
  tagged8(&out,0); num(&out,0); octet(&out,0); OK(COLLECT_ITEMS,in,out);
  tagged8(&in,0); num(&in,1); num(&in,0); num(&in,1); BAD(COLLECT_ITEMS,in);
  plan(1,1,2,8,0,0,1,1);
  plan(1,0,1,1,0,0,0,1);
  plan(0,0,65535,0,1,0,65536,0);
  plan(0,0,65537,1,0,0,65536,1);
  plan(1,UINT64_MAX,UINT64_MAX,0,0,0,65536,1);
  plan(0,0,2,2621440,1,0,3,0);
  plan(0,0,2,2621440,1,1,2,1);
  plan(0,0,1,5242881,1,0,1,1);
  plan(0,0,1,UINT64_MAX,0,0,1,0);
  plan(0,0,1,0,1,UINT64_MAX,1,1);
  plan(1,4,5,1048576,1,1,4,1);
  frame(1,32,1,0,YES_PAGE);
  frame(1,32,1,6291456,YES_PAGE);
  frame(1,32,1,6291457,INVALID_PAGE);
  frame(1,32,1,UINT64_MAX,INVALID_PAGE);
  frame(1,31,1,0,INVALID_PAGE);
  frame(1,33,1,0,INVALID_PAGE);
  frame(1,32,0,0,INVALID_PAGE);
  frame(1,32,2,1024,INVALID_PAGE);
  frame(0,32,1,5242881,NO_SERIAL);
}
