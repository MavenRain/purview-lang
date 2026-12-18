#include "test.h"
#include "vectors.h"
#include "ideal.h"

static void arithmetic(void) {
  Estimate e={0};
  REQUIRE(interaction(688,384,6,&e));
  REQUIRE(e.visited==1376 && e.paired==704);
  REQUIRE(e.air_degree==700 && e.identity_degree==703 && e.points==48);
  REQUIRE(e.challenges==UINT64_C(4053239666646712320));
  REQUIRE(e.exceptions==375277461);
  /* Upper bound the sampling term by rounding up in each of 12
     fixed-point steps. The other term is below one in 10^10. */
  uint64_t upper=UINT64_C(1000000000000000);
  for (unsigned i=0;i<XP_QUERIES;i++) upper=(upper*687+1023)/1024;
  REQUIRE(upper+100000<UINT64_C(8315367000000));
  REQUIRE(e.exceptions*UINT64_C(10000000000)<e.challenges);
  REQUIRE(!interaction(687,384,6,&e));
  REQUIRE(!interaction(0,384,6,&e));
  REQUIRE(!interaction(1025,384,6,&e));
  REQUIRE(!interaction(688,383,6,&e));
  REQUIRE(!interaction(688,385,6,&e));
  REQUIRE(!interaction(688,0,6,&e));
  REQUIRE(!interaction(688,384,0,&e));
  REQUIRE(!interaction(688,384,5,&e));
  REQUIRE(!interaction(688,384,7,&e));
  puts("ideal public-coin arithmetic < 0.008315367, no noninteractive bound");
}

static uint8_t model[XP_PROOF],pub[XP_STATEMENT];

static void observe(const XProgram *p) {
  unsigned runs=0,max=0,dup=0,overlap=0,retries=0;
  /* Look for intersections using the actual transcript sampler. */
  for (unsigned k=1;k<=128;k++) {
    XClaim c=expected(k&1);
    Seen s={0};
    REQUIRE(xp_statement(p,&c,pub,sizeof pub));
    REQUIRE(simulate(p,&c,k,model,&s));
    REQUIRE(s.packets==12 && s.pairs>0 && s.pairs<=24);
    REQUIRE(s.rows<=2*s.pairs && s.rows>=s.pairs && s.rows<=48);
    REQUIRE(s.folds>=10 && s.folds<=120);
    REQUIRE(s.pairs==2*(12-s.duplicates));
    REQUIRE(s.rows==2*s.pairs-s.neighbors);
    REQUIRE(model_check(p,&c,pub,sizeof pub,model,sizeof model));
    REQUIRE(!xp_verify(p,&c,pub,sizeof pub,model,sizeof model));
    model_omit(1);
    REQUIRE(!model_check(p,&c,pub,sizeof pub,model,sizeof model));
    model_omit(2);
    REQUIRE(!model_check(p,&c,pub,sizeof pub,model,sizeof model));
    model_omit(0);
    model[XP_PREFIX]^=1;
    REQUIRE(!model_check(p,&c,pub,sizeof pub,model,sizeof model));
    model[XP_PREFIX]^=1;
    c.observed_at++;
    REQUIRE(!model_check(p,&c,pub,sizeof pub,model,sizeof model));
    c.epoch++;
    REQUIRE(xp_statement(p,&c,pub,sizeof pub));
    REQUIRE(!model_check(p,&c,pub,sizeof pub,model,sizeof model));
    if (s.rows>max) max=s.rows;
    dup+=s.duplicates;
    overlap+=s.neighbors;
    retries+=s.retries;
    runs++;
    if (runs>=2 && max==48 && dup && overlap && retries) break;
  }
  printf("ideal views=%u max_rows=%u duplicate_queries=%u shared_rows=%u retries=%u\n",
         runs,max,dup,overlap,retries);
  REQUIRE(max==48 && dup && overlap && retries);
}

int main(int argc,char **argv) {
  if (argc!=2) return 2;
  XProgram p;
  FILE *f=fopen(argv[1],"rb");
  REQUIRE(f && !fseek(f,64,SEEK_SET));
  REQUIRE(fread(p.bytes,1,sizeof p.bytes,f)==sizeof p.bytes && !fclose(f));
  arithmetic();
  observe(&p);
  return 0;
}
