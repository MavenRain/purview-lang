/* Independent account and packet observations for the local client. */
#include <stdint.h>
void reference_keccak(const uint8_t *,unsigned,uint8_t *);

static void exact(const char *line,const char *expected) {
  expect_sql("SELECT json_extract(?1,'$.result.structuredContent')=?2 AND "
    "json_extract(?1,'$.result.content[0].text')=?2 AND json_type(?1,'$.result.isError')='false'",
    reply(line),expected);
  good++;
}
#define ZERO "0000000000000000"
#define ONE "0000000000000001"
#define ZERO32 ZERO ZERO ZERO ZERO
#define ACCOUNT_KEY "0000000000000020" ZERO32
#define EMPTY_ROOT "56e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421"
#define CODE_HASH "c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470"
#define ACCOUNT "0000000000000046f8440180a0" EMPTY_ROOT "a0" CODE_HASH
#define LOGICAL "e30180a0" CODE_HASH
#define ETH_PAGE PAGE "\"profile\":\"s8-v6\",\"mode\":\"Ethereum\",\"format\":\"finite\"," \
    "\"limit\":16,\"lower\":null,\"upper\":null,"
#define ETH_CLAIM ETH_PAGE "\"receiver\":\"0x" ZERO "\",\"root\":\"0x%s\",\"claim\":\"%s\"," \
    "\"witness\":\"0x0000" ONE ACCOUNT_KEY "%s" ACCOUNT "0000" ZERO ZERO "\"" END
static void ethereum(void) {
  /* A single full key has a leaf at the root. Hash its RLP with the
     S7 reference. The first path byte encodes the even leaf path. */
  uint8_t leaf[108]={0xf8,106,0xa1,0x20},hash[32];
  const char *account=ACCOUNT;
  leaf[36]=0xb8; leaf[37]=70;
  for (int i=0;i<70;i++) {
    unsigned b;
    REQUIRE(sscanf(account+16+i*2,"%2x",&b)==1);
    leaf[38+i]=(uint8_t)b;
  }
  reference_keccak(leaf,sizeof leaf,hash);
  char root[65],line[2048],expected[2048];
  for (int i=0;i<32;i++) snprintf(root+i*2,3,"%02x",hash[i]);
  for (int i=0;i<2;i++) {
    const char *claim=i ? "change" : "range";
    snprintf(line,sizeof line,ETH_CLAIM,root,claim,i ? "01" : "");
    snprintf(expected,sizeof expected,
      "{\"ok\":true,\"profile\":\"s8-v6\",\"mode\":\"Ethereum\",\"claim\":\"%s\","
      "\"lower\":null,\"upper\":null,\"rows\":[[\"0x" ZERO32 "\",\"0x%s\"]],"
      "\"receiver\":[[\"0x" ZERO32 "\",\"0x" LOGICAL "\"]],\"continuation\":null}",
      claim,account+16);
    exact(line,expected);
    char *slot=strstr(line,EMPTY_ROOT);
    REQUIRE(slot);
    *slot='f';
    /* A change erases the supplied field. A range names exact bytes. */
    if (i) {
      char *derived=strstr(expected,EMPTY_ROOT);
      REQUIRE(derived);
      *derived='f';
      exact(line,expected);
    } else refused(line,"INVALID");
    snprintf(line,sizeof line,ETH_CLAIM,EMPTY_ROOT,claim,i ? "01" : "");
    refused(line,"ROOT_MISMATCH");
  }
#define DROP "\"claim\":\"change\",\"witness\":\"0x0000" ONE ACCOUNT_KEY "000000" ZERO ZERO "\"" END
  exact(ETH_PAGE "\"root\":\"0x" EMPTY_ROOT "\",\"receiver\":\"0x" ONE ACCOUNT_KEY ACCOUNT "\"," DROP,
    "{\"ok\":true,\"profile\":\"s8-v6\",\"mode\":\"Ethereum\",\"claim\":\"change\","
    "\"lower\":null,\"upper\":null,\"rows\":[[\"0x" ZERO32 "\",null]],"
    "\"receiver\":[],\"continuation\":null}");
  refused(ETH_PAGE "\"root\":null,\"receiver\":\"0x" ZERO "\"," DROP,"ROOT");
  refused(ETH_PAGE "\"root\":\"0x" EMPTY_ROOT "\",\"receiver\":\"0x" ONE ACCOUNT_KEY ONE "80\"," DROP,"RECEIVER");
}

/* A bounded empty target, with all local keys outside b..b. */
#define ABSENT_B "01" ONE "6200"
#define CLEAR PAGE "\"profile\":\"s8-v6\",\"mode\":\"MerkleDB\",\"root\":null," \
    "\"lower\":\"0x62\",\"upper\":\"0x62\",\"limit\":16,\"claim\":\"range\"," \
    "\"format\":\"finite\",\"witness\":\"0x0101" ONE "62" ZERO ABSENT_B ABSENT_B ZERO ZERO "\"," \
    "\"receiver\":\"0x%s\"" END
static void packet_size(unsigned count,unsigned last,const char *failure) {
  char base[18000],answer[18000],line[20000];
  int n=snprintf(base,sizeof base,"%016x",count);
  int m=snprintf(answer,sizeof answer,
    "{\"ok\":true,\"profile\":\"s8-v6\",\"mode\":\"MerkleDB\",\"claim\":\"range\","
    "\"lower\":\"0x62\",\"upper\":\"0x62\",\"rows\":[],\"receiver\":[");
  for (unsigned i=0;i<count;i++) {
    unsigned v=i+1==count ? last : count==4 ? 2048 : 0;
    REQUIRE(n+40+2*v<sizeof base && m+40+2*v<sizeof answer);
    n+=snprintf(base+n,sizeof base-n,ONE "%02x%016x",i,v);
    m+=snprintf(answer+m,sizeof answer-m,"%s[\"0x%02x\",\"0x",i ? "," : "",i);
    memset(base+n,'a',2*v);
    memset(answer+m,'a',2*v);
    n+=2*v; m+=2*v;
    m+=snprintf(answer+m,sizeof answer-m,"\"]");
  }
  base[n]=0;
  snprintf(answer+m,sizeof answer-m,"],\"continuation\":null}");
  if (count==4) REQUIRE(2+29+n/2+57==8192+(int)last-1884);
  REQUIRE(snprintf(line,sizeof line,CLEAR,base)<(int)sizeof line);
  if (failure) refused(line,failure);
  else exact(line,answer);
}
static void page_limits(void) {
  packet_size(4,1884,NULL);
  packet_size(4,1885,"BYTES");
  packet_size(16,0,NULL);
  packet_size(17,0,"ROWS");
  packet_size(1,2049,"RECEIVER");
  mutation("0x61\"","0x6\"","BOUNDS");
  mutation("0x63\"","0x6F\"","BOUNDS");
  mutation("\"limit\":1","\"limit\":1.0","LIMIT");
  mutation("\"limit\":1","\"limit\":1e0","LIMIT");
  mutation("\"limit\":1","\"limit\":18446744073709551616","LIMIT");
  mutation("\"limit\":1","\"limit\":1,\"extra\":1","FIELDS");
  mutation("010100000000000000026162","010100000000000000026164","INVALID");
  mutation("016200000000000000017a","016100000000000000017a","RECEIVER");
  mutation("range","change","MALFORMED");
  refused(PAGE "\"profile\":\"s8-v6\",\"mode\":\"MerkleDB\",\"claim\":\"range\",\"root\":null,"
    "\"lower\":null,\"upper\":null,\"limit\":16,\"receiver\":\"0x" ZERO "\","
    "\"format\":\"finite\",\"witness\":\"0x0100" ZERO "0000" ZERO ZERO "\"" END,"EMPTY_RANGE");
}
