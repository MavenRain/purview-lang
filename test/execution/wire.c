#include "test.h"
#include "bytes/internal.h"

void test_wire(const XProgram *program) {
  XClaim c;
  XOpening w;
  example(&c,&w,19,23);
  uint8_t message[48]="PV11open",digest[32],pub[XP_STATEMENT],other[XP_STATEMENT];
  memcpy(message+8,w.nonce,32);
  integer(message+40,23);
  pv_sha256(message,sizeof message,digest);
  REQUIRE(!memcmp(digest,c.commitment,32));
  REQUIRE(xp_statement(program,&c,pub,sizeof pub));
  REQUIRE(!memcmp(pub,"pv11stmt",8));
  const uint32_t profile[]={2013265921,31,128,64,2048,480,192,576,12,6,9,156072,673,64};
  for (unsigned i=0;i<14;i++) REQUIRE(xp_read32(pub+8+4*i)==profile[i]);
  REQUIRE(!memcmp(pub+64,program->bytes,486));
  REQUIRE(!memcmp(pub+550,c.request,32) && !memcmp(pub+582,c.authority,32));
  REQUIRE(pub[621]==19 && pub[629]==19 && !memcmp(pub+630,c.commitment,32));
  REQUIRE(pub[662]==10 && !memcmp(pub+663,c.answer,10));
  for (unsigned i=0;i<XP_PROGRAM;i++) {
    XProgram wrong=*program;
    wrong.bytes[i]^=1;
    REQUIRE(!xp_statement(&wrong,&c,other,sizeof other));
  }
  REQUIRE(!xp_statement(NULL,&c,other,sizeof other));
  REQUIRE(!xp_statement(program,NULL,other,sizeof other));
  REQUIRE(!xp_statement(program,&c,NULL,sizeof other));
  REQUIRE(!xp_statement(program,&c,other,sizeof other-1));
  REQUIRE(!xp_statement(program,&c,other,SIZE_MAX));
  memset(other,0x73,sizeof other);
  XClaim bad;
#define REFUSE(change) do { bad=c; change; \
  REQUIRE(!xp_statement(program,&bad,other,sizeof other)); \
  for (unsigned j=0;j<sizeof other;j++) REQUIRE(other[j]==0x73); \
} while (0)
  REFUSE(bad.observed_at--);
  REFUSE(bad.observed++);
  REFUSE(bad.observer[31]^=1);
  REFUSE(memset(bad.request,0,32));
  REFUSE(memset(bad.authority,0,32); memset(bad.observer,0,32));
  REFUSE(bad.answer[0]=1);
  REFUSE(bad.answer[1]=2);
  REFUSE(bad.written=2);
  REFUSE(bad.written=0);
  REFUSE(bad.written=SIZE_MAX);
  example(&c,&w,UINT64_MAX,1);
  REQUIRE(xp_statement(program,&c,pub,sizeof pub));
  REQUIRE(pub[662]==2 && !memcmp(pub+663,c.answer,10));
  REFUSE(bad.written=10);
  REFUSE(bad.answer[2]=1);
  REFUSE(bad.answer[9]=1);
#undef REFUSE
  puts("execution: bound program bytes, external observation, lengths and tags");
}
