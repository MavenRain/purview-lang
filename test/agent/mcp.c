/* This client parses responses with an independent JSON implementation. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include "driver.h"

#define INIT "{\"jsonrpc\":\"2.0\",\"id\":0,\"method\":\"initialize\",\"params\":{" \
  "\"protocolVersion\":\"2025-06-18\",\"capabilities\":{},\"clientInfo\":{\"name\":\"local\",\"version\":\"1\"}}}\n"
#define READY INIT "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}\n"
#define REQUEST "{\"jsonrpc\":\"2.0\",\"id\":\"q\\\"z\",\"method\":"
#define CALL REQUEST "\"tools/call\",\"params\":{\"name\":"
#define PAGE CALL "\"page\",\"arguments\":{"
#define END "}}}\n"
#define ROOT "a5bf6f72dc9b5e21007a32499c9ef1006867e8b2f396c972a41c5fe4a108296a"
#define BASE "0000000000000003000000000000000161000000000000000178" \
             "00000000000000016200000000000000017a000000000000000163000000000000000177"
#define WITNESS "010100000000000000026162000000000000000100000000000000026162000000000000000178" \
                "01000000000000000161000100000000000000026162012d711642b726b04401627ca9fbac32f5" \
                "c8530fb1903cc4db02258717921a48810000000000000001000000000000000162000000000000000179" \
                "0000000000000000"
#define VALID PAGE "\"profile\":\"s8-v6\",\"mode\":\"MerkleDB\",\"root\":\"0x" ROOT "\"," \
  "\"claim\":\"range\",\"lower\":\"0x61\",\"upper\":\"0x63\",\"limit\":1," \
  "\"receiver\":\"0x" BASE "\",\"witness\":\"0x" WITNESS "\",\"format\":\"finite\"" END
static unsigned good,bad;
static char input[65536];
static char *reply(const char *line) {
  size_t n=strlen(READY);
  REQUIRE(n+strlen(line)<sizeof input);
  memcpy(input,READY,n);
  strcpy(input+n,line);
  REQUIRE(!child(input,strlen(input),(const char *const[]){compiler,"mcp",NULL}));
  REQUIRE(!errors[0]);
  char *p=strchr(output,'\n');
  REQUIRE(p);
  *p++=0;
  expect_sql("SELECT json_extract(?1,'$.result.protocolVersion')='2025-06-18' AND "
             "json_type(?1,'$.result.capabilities.tools')='object' AND json_extract(?1,'$.id')=0",output,NULL);
  REQUIRE(strlen(p)<=65536 && strchr(p,'\n') && !strchr(p,'\n')[1]);
  expect_sql("SELECT json_valid(?1) AND json_extract(?1,'$.jsonrpc')='2.0'",p,NULL);
  return p;
}
static void fault(const char *line,int code) {
  char sql[160];
  snprintf(sql,sizeof sql,"SELECT json_extract(?1,'$.error.code')=%d",code);
  expect_sql(sql,reply(line),NULL);
  bad++;
}
static void refused(const char *line,const char *code) {
  expect_sql("SELECT json_type(?1,'$.result.isError')='true' AND "
    "json_extract(?1,'$.result.structuredContent.code')=?2 AND "
    "json_type(?1,'$.result.structuredContent.receiver') IS NULL",reply(line),code);
  bad++;
}
static void mutation(const char *from,const char *to,const char *code) {
  char line[33000];
  const char *full=VALID,*p=strstr(full,from);
  REQUIRE(p && strlen(full)+strlen(to)<sizeof line);
  snprintf(line,sizeof line,"%.*s%s%s",(int)(p-full),full,to,p+strlen(from));
  refused(line,code);
}
#include "pages.h"

#define PING REQUEST "\"ping\"}\n"
#define LIST REQUEST "\"tools/list\"}\n"
static void frames(void) {
  const char *const server[]={compiler,"mcp",NULL};
  /* Count complete frames including notifications. Bytes after 64
     requests belong in a new connection. */
  const char *pong="{\"jsonrpc\":\"2.0\",\"id\":\"q\\\"z\",\"result\":{}}\n";
  input[0]=0;
  for (int i=0;i<65;i++) strcat(input,PING);
  REQUIRE(!child(input,strlen(input),server) && !errors[0]);
  REQUIRE(strlen(output)==64*strlen(pong));
  for (int i=0;i<64;i++) REQUIRE(!memcmp(output+i*strlen(pong),pong,strlen(pong)));
  good++;
  size_t len=strlen(PING)-1;
  memcpy(input,PING,len);
  memset(input+len,' ',32768-len);
  input[32768]='\n';
  REQUIRE(!child(input,32769,server) && !strcmp(output,pong) && !errors[0]);
  good++;
  REQUIRE(child(input,len,server)==1 && !errors[0]);
  expect_sql("SELECT json_extract(?1,'$.error.code')=-32700 AND json_type(?1,'$.id')='null'",output,NULL);
  bad++;
  input[len]=0;
  REQUIRE(!child(input,32769,server) && !errors[0]);
  expect_sql("SELECT json_extract(?1,'$.error.code')=-32700",output,NULL);
  bad++;
  fault(REQUEST "\"ping\",\"params\":{\"_meta\":\"\\u0000\"}}\n",-32700);
  fault(REQUEST "\"ping\",\"params\":{\"_meta\":\"\xc0\xbf\"}}\n",-32700);
  fault(REQUEST "\"ping\",\"params\":{\"_meta\":\"\\ude00\"}}\n",-32700);
  fault("{\"jsonrpc\":\"2.0\",\"id\":1.5,\"method\":\"ping\"}\n",-32600);
  fault("{\"jsonrpc\":\"2.0\",\"id\":null,\"method\":\"ping\"}\n",-32600);
  fault("{\"jsonrpc\":\"2.0\",\"id\":01,\"method\":\"ping\"}\n",-32700);
  fault("[]\n",-32600);
  fault(INIT,-32602);
  fault(REQUEST "\"tools/list\",\"params\":{\"cursor\":\"unrequested\"}}\n",-32602);
  fault(CALL "\"inspect\",\"arguments\":{\"source\":\"def a := 1\"" END,-32602);
  char line[12000];
  strcpy(line,REQUEST "\"ping\",\"params\":{\"_meta\":{\"items\":[");
  for (int i=0;i<249;i++) strcat(line,i ? ",0" : "0");
  strcat(line,"]}}}\n");
  /* 7 nodes apart from the items. */
  REQUIRE(!strcmp(reply(line),pong));
  good++;
  strcpy(line+strlen(line)-5,",0]}}}\n");
  fault(line,-32001);
  const char *unicode="{\"jsonrpc\":\"2.0\",\"id\":\"\\ud83c\\udf32\\n\\\"\\\\\","
                      "\"method\":\"p\\u0069ng\"}\n";
  expect_sql("SELECT json_extract(?1,'$.id')=?2 AND json_extract(?1,'$.result')='{}'",
             reply(unicode),"\xf0\x9f\x8c\xb2\n\"\\");
  good++;
  snprintf(line,sizeof line,CALL "\"check\",\"arguments\":{\"source\":\"%8192s\"" END,"");
  expect_sql("SELECT json_type(?1,'$.result.isError')='false' AND "
             "json_extract(?1,'$.result.structuredContent.counts.typed')=0",reply(line),NULL);
  good++;
  snprintf(line,sizeof line,CALL "\"check\",\"arguments\":{\"source\":\"%8193s\"" END,"");
  refused(line,"BYTES");
  refused(CALL "\"inspect\",\"arguments\":{\"source\":\"\",\"name\":\"\"" END,"NAME");
  strcpy(line,CALL "\"inspect\",\"arguments\":{\"source\":\"def t0 := 1");
  for (int i=1;i<=10;i++)
    snprintf(line+strlen(line),256,"\\ndef t%d := pair t%d t%d",i,i-1,i-1);
  strcat(line,"\",\"name\":\"t10\"" END);
  refused(line,"OUTPUT");
  char outside[640]="0000000000000010";
  for (int i=0;i<16;i++) snprintf(outside+strlen(outside),40,ONE "%02x" ZERO,i);
  mutation(BASE,outside,"CAPACITY");
}

static void handshake(void) {
  const char *const server[]={compiler,"mcp",NULL};
  /* An invalid notification never receives a reply and must leave
     the server waiting. A subsequent valid one enables calls. */
  const char *sequence=INIT "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\","
    "\"params\":{\"_meta\":false}}\n" LIST
    "{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\",\"params\":{\"_meta\":{}}}\n" PING;
  REQUIRE(!child(sequence,strlen(sequence),server) && !errors[0]);
  char *next=strchr(output,'\n');
  REQUIRE(next);
  *next++=0;
  expect_sql("SELECT json_extract(?1,'$.result.serverInfo.name')='purview-lang'",output,NULL);
  char *last=strchr(next,'\n');
  REQUIRE(last);
  *last++=0;
  expect_sql("SELECT json_extract(?1,'$.error.code')=-32002",next,NULL);
  expect_sql("SELECT json_extract(?1,'$.result')='{}'",last,NULL);
  bad++;
  fault(REQUEST "\"tools/list\",\"params\":{\"_meta\":false}}\n",-32602);
  fault(CALL "\"check\",\"_meta\":[],\"arguments\":{\"source\":\"\"" END,-32602);
  const char *init=REQUEST "\"initialize\",\"params\":{\"clientInfo\":{\"name\":\"\",\"version\":\"1\"},"
    "\"capabilities\":{},\"protocolVersion\":\"2025-06-18\"}}\n";
  REQUIRE(!child(init,strlen(init),server) && !errors[0]);
  expect_sql("SELECT json_extract(?1,'$.error.code')=-32602",output,NULL);
  bad++;
  REQUIRE(RUN("mcp","extra")==2 && !output[0] && strstr(errors,"langc mcp"));
  bad++;
}

int main(int argc,char **argv) {
  REQUIRE(argc==2);
  setup(argv[1]);
  const char *p=reply(REQUEST "\"tools/list\"}\n");
  expect_sql("SELECT count(DISTINCT json_extract(value,'$.name'))=3 FROM json_each(?1,'$.result.tools') "
             "WHERE json_extract(value,'$.name') IN ('check','inspect','page') "
             "AND json_extract(value,'$.inputSchema.type')='object'",p,NULL);
  good++;
  p=reply(CALL "\"check\",\"arguments\":{\"source\":\"def a := 1\\ndef b : Path Nat a 1 := refl\" " END);
  expect_sql("SELECT json_extract(?1,'$.result.structuredContent.counts.laws_discharged')=1 AND "
    "json_extract(?1,'$.id')='q\"z' AND json_type(?1,'$.result.isError')='false'",p,NULL);
  good++;
  p=reply(CALL "\"check\",\"arguments\":{\"source\":\"def a := 1\\ndef b : Nat := flagNo\"" END);
  expect_sql("SELECT json_extract(?1,'$.result.structuredContent.counts.typed')=1 AND "
    "json_extract(?1,'$.result.structuredContent.diagnostics[0].line')=2 AND "
    "json_type(?1,'$.result.isError')='true'",p,NULL);
  bad++;
  p=reply(CALL "\"inspect\",\"arguments\":{\"source\":\"def a := 2\\ndef b := a\\ndef d := b\",\"name\":\"b\"" END);
  expect_sql("SELECT json_extract(?1,'$.result.structuredContent.type')='Nat' AND "
    "json_extract(?1,'$.result.structuredContent.references')='[\"a\"]' AND "
    "json_extract(?1,'$.result.structuredContent.callers')='[\"d\"]'",p,NULL);
  good++;
  refused(CALL "\"inspect\",\"arguments\":{\"source\":\"def a := 2\",\"name\":\"b\"" END,"UNKNOWN_NAME");

  /* D6 example. Only a..ab is replaced. Both b and c keep local values. */
  const char *expected="{\"ok\":true,\"profile\":\"s8-v6\",\"mode\":\"MerkleDB\",\"claim\":\"range\","
    "\"lower\":\"0x61\",\"upper\":\"0x6162\",\"rows\":[[\"0x6162\",\"0x78\"]],"
    "\"receiver\":[[\"0x6162\",\"0x78\"],[\"0x62\",\"0x7a\"],[\"0x63\",\"0x77\"]],"
    "\"continuation\":{\"lower\":\"0x616200\",\"upper\":\"0x63\"}}";
  for (int i=0;i<2;i++) {
    expect_sql("SELECT json_extract(?1,'$.result.structuredContent')=?2 AND "
      "json_extract(?1,'$.result.content[0].text')=?2 AND json_type(?1,'$.result.isError')='false'",
      reply(VALID),expected);
    good++;
  }
  mutation("finite","raw","UNSUPPORTED_PROOF");
  mutation("s8-v6","s7-v5","PROFILE");
  mutation("MerkleDB","Ethereum","MODE");
  mutation("MerkleDB","other","MODE");
  mutation("range","point","CLAIM");
  mutation("0xa5bf","0xb5bf","ROOT_MISMATCH");
  mutation(ROOT,"12","ROOT");
  mutation("0x61\"","0x65\"","BOUNDS");
  mutation("\"limit\":1","\"limit\":0","LIMIT");
  mutation("\"limit\":1","\"limit\":17","LIMIT");
  mutation(BASE,"0000000000000011","ROWS");
  mutation(BASE,"000000000000000000","RECEIVER");
  mutation(BASE,"00","RECEIVER");
  mutation(WITNESS,"aa","MODE");
  mutation(WITNESS,"01","MALFORMED");
  mutation(WITNESS,WITNESS "00","MALFORMED");
  /* One empty interval on a bounded request deletes b, leaving a and c.
     A change with an explicit delete has the same receiver. */
#define EMPTY "0000000000000000"
#define BKEY "000000000000000162"
#define EDGE "01" BKEY "00"
#define CUT PAGE "\"profile\":\"s8-v6\",\"mode\":\"MerkleDB\",\"root\":null," \
  "\"lower\":\"0x62\",\"upper\":\"0x62\",\"limit\":1,\"receiver\":\"0x" BASE "\"," \
  "\"format\":\"finite\",\"claim\":"
#define FINISH EDGE EDGE EMPTY EMPTY "\"" END
  const char *cut[]={CUT "\"range\",\"witness\":\"0x0101" BKEY EMPTY FINISH,
    CUT "\"change\",\"witness\":\"0x0101" BKEY "0000000000000001" BKEY "00" FINISH};
  for (int i=0;i<2;i++) {
    expect_sql("SELECT json_extract(?1,'$.result.structuredContent.receiver')="
               "'[[\"0x61\",\"0x78\"],[\"0x63\",\"0x77\"]]' AND "
               "json_extract(?1,'$.result.structuredContent.rows')=?2 AND "
               "json_type(?1,'$.result.structuredContent.continuation')='null' AND "
               "json_extract(?1,'$.result.structuredContent.upper')='0x62'",reply(cut[i]),
               i ? "[[\"0x62\",null]]" : "[]");
    good++;
  }
  /* The unchanged b survives a change with no edit. The reconstructed
     root differs before either boundary digest is considered. */
  refused(CUT "\"change\",\"witness\":\"0x0101" BKEY EMPTY FINISH,"ROOT_MISMATCH");
  refused(CUT "\"change\",\"witness\":\"0x0101" BKEY EMPTY "00" EDGE EMPTY EMPTY "\"" END,"INVALID");
  mutation("2d711642","2e711642","INVALID");
  mutation("0178010000","0179010000","INVALID");
  char big[17010];
  memset(big,'0',sizeof big-1);
  big[sizeof big-1]=0;
  mutation(WITNESS,big,"BYTES");
  fault("{\n",-32700);
  fault("{\"jsonrpc\":\"2.0\",\"id\":1,\"id\":2,\"method\":\"ping\"}\n",-32600);
  fault(REQUEST "\"missing\"}\n",-32601);
  fault(CALL "\"add\",\"arguments\":{" END,-32602);
  fault(CALL "\"check\",\"arguments\":{\"source\":1" END,-32602);
  fault(CALL "\"check\",\"arguments\":{\"source\":\"x\",\"\\u0073ource\":\"y\"" END,-32600);
  fault(CALL "\"check\",\"arguments\":{\"source\":\"x\",\"file\":\"a\"" END,-32602);
  fault(CALL "\"check\",\"arguments\":{\"source\":\"\\ud800\"" END,-32700);
  fault(REQUEST "\"ping\"}trailing\n",-32700);
  fault(REQUEST "\"ping\",\"params\":[[[[[[[[[[[[[[]]]]]]]]]]]]]]}\n",-32001);
  char long_source[8500];
  memset(long_source,' ',sizeof long_source-1);
  long_source[sizeof long_source-1]=0;
  char tool[10000];
  snprintf(tool,sizeof tool,CALL "\"check\",\"arguments\":{\"source\":\"%s\"" END,long_source);
  refused(tool,"BYTES");
  REQUIRE(!child(REQUEST "\"tools/list\"}\n",strlen(REQUEST "\"tools/list\"}\n"),
                (const char *const[]){compiler,"mcp",NULL}));
  expect_sql("SELECT json_extract(?1,'$.error.code')=-32002",output,NULL);
  bad++;
  memset(input,'a',33000);
  input[33000]='\n';
  REQUIRE(child(input,33001,(const char *const[]){compiler,"mcp",NULL})==1);
  expect_sql("SELECT json_extract(?1,'$.error.code')=-32001",output,NULL);
  bad++;
  ethereum();
  page_limits();
  frames();
  handshake();
  REQUIRE(sqlite3_close(json)==SQLITE_OK);
  printf("S12 MCP: %u accepted, %u refused, %d sessions\n",good,bad,calls);
  return 0;
}
