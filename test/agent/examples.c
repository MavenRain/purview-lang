#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include "driver.h"
#define SQUARES "examples/skill/squares.lang"
#define CHECKED "examples/skill/checked.lang"
static void lessons(void) {
  char doc[8192];
  FILE *f=fopen("SKILL.md","rb");
  REQUIRE(f);
  size_t n=fread(doc,1,sizeof doc,f);
  REQUIRE(n<sizeof doc && feof(f) && !fclose(f));
  doc[n]=0;
  REQUIRE(!strncmp(doc,"---\nname: purview-lang\ndescription: ",36));
  const char *cmd[]={"build/langc check --json " SQUARES,"build/langc eval " SQUARES " total",
    "build/langc fmt --check " CHECKED,"build/langc eval " CHECKED " plus 18446744073709551615 1",
    "build/langc evidence test/kernel/action.lang actionComputes","build/agent-mcp build/langc"};
  for (unsigned i=0;i<sizeof cmd/sizeof *cmd;i++) REQUIRE(strstr(doc,cmd[i]));
  REQUIRE(!RUN("check","--json",SQUARES));
  expect_sql("SELECT json_extract(?1,'$.counts.laws_discharged')=1 AND json_extract(?1,'$.counts.typed')=7",output,NULL);
  REQUIRE(!RUN("eval",SQUARES,"total") && !strcmp(output,"ok 385\n") && !errors[0]);
  REQUIRE(!RUN("fmt","--check",CHECKED) && !output[0] && !errors[0]);
  REQUIRE(!RUN("eval",CHECKED,"plus","18446744073709551615","1") && !strcmp(output,"ok none\n"));
  REQUIRE(!RUN("evidence","test/kernel/action.lang","actionComputes"));
  REQUIRE(strstr(output,"name=actionComputes ") && strstr(output,"ref actionPath "));
  /* The shared gate runs the fourth lesson with the same compiler. */
  puts("S12 lessons: three source examples passed, see MCP for the page example");
}
static int oracle(const char *value,const char *expected,char *result);
static unsigned tokens(const char *tool,const char *model,const char *label,const char *data);
static void measure(char **argv);
int main(int argc,char **argv) {
  REQUIRE(argc==2 || argc==8);
  setup(argv[1]);
  char message[64];
  REQUIRE(oracle("385\n","384\n",message)==1 && !strcmp(message,"expected 384, observed 385\n"));
  REQUIRE(oracle("385\n","385\n",message)==0 && !strcmp(message,"ok 385\n"));
  REQUIRE(oracle("385\njunk","385\n",message)==2);
  if (argc==2) lessons();
  else {
    REQUIRE(tokens(argv[2],argv[3],"empty","")==0);
    measure(argv);
  }
  REQUIRE(sqlite3_close(json)==SQLITE_OK);
  return 0;
}

/* The benchmark grammar is exactly three decimal digits followed by LF. */
static int answer(const char *s) {
  return strlen(s)==4 && s[3]=='\n' && strspn(s,"0123456789")==3;
}
static int oracle(const char *value,const char *expected,char *result) {
  if (!answer(value) || !answer(expected)) return 2;
  int mismatch=strcmp(value,expected)!=0;
  if (mismatch) snprintf(result,64,"expected %.3s, observed %.3s\n",expected,value);
  else snprintf(result,64,"ok %.3s\n",value);
  return mismatch;
}
static unsigned tokens(const char *tool,const char *model,const char *label,const char *data) {
  size_t n=strlen(data);
  REQUIRE(!child(data,n,(const char *const[]){tool,"--offline","-m",model,"--ids","--no-bos",
    "--no-escape","--no-parse-special","--show-count","--stdin",NULL}));
  printf("%s%s",errors,output);
  char *p=strchr(output,'[');
  REQUIRE(p);
  p++;
  unsigned ids=0;
  while (*p!=']') {
    p+=strspn(p," \n\t");
    size_t digits=strspn(p,"0123456789");
    REQUIRE(digits && digits<11);
    p+=digits;
    ids++;
    if (*p!=']') { REQUIRE(*p==','); p++; }
  }
  const char *msg="Total number of tokens:";
  char *total=strstr(output,msg);
  if (!total) total=strstr(errors,msg);
  unsigned count=0;
  REQUIRE(total && sscanf(total+strlen(msg),"%u",&count)==1 && ids==count);
  printf("tokenizer %s bytes=%zu ids=%u\n",label,n,ids);
  return ids;
}
static void measure(char **argv) {
  const char *file[]={SQUARES,argv[5],argv[6]};
  const char *language[]={"Purview","Python","Rust"};
  const char *want[]={"384\n","385\n"};
  unsigned check[2]={0,0};
  for (int i=0;i<3;i++) {
    FILE *f=fopen(file[i],"rb");
    char source[4096];
    REQUIRE(f);
    readback(f,source,sizeof source);
    unsigned cost=tokens(argv[2],argv[3],language[i],source);
    for (int attempt=0;attempt<2;attempt++) {
      int status;
      if (!i) status=RUN("eval",SQUARES,"total");
      else if (i==1) status=child("",0,(const char *const[]){argv[4],"-P",file[i],NULL});
      else status=child("",0,(const char *const[]){argv[7],NULL});
      REQUIRE(!status && !errors[0] && (i || !strncmp(output,"ok ",3)));
      const char *value=output+(i ? 0 : 3);
      char receipt[64];
      REQUIRE(!strcmp(value,"385\n") && oracle(value,want[attempt],receipt)==1-attempt);
      printf("%s run %d status=%d value=%s%s",language[i],attempt+1,status,value,receipt);
      unsigned input=tokens(argv[2],argv[3],"expectation",want[attempt]);
      unsigned reply=tokens(argv[2],argv[3],"receipt",receipt);
      if (!i) check[attempt]=input+reply;
      REQUIRE(check[attempt]==input+reply);
    }
    printf("%s source=%u failed=%u repair=%u total=%u\n",language[i],cost,check[0],check[1],
           cost+check[0]+check[1]);
  }
}
