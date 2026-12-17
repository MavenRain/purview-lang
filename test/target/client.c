/* Exercise the public file boundary with a fresh directory and real CLI. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

#define REQUIRE(p) do { if (!(p)) { fprintf(stderr,"client:%d: %s\n",__LINE__,#p); exit(1); } } while (0)
static char *langc, *source, *name;
static char ir[1200], wasm[1200];
static unsigned calls, refused, validated, comparisons;

static void expect(int status, const char *want, char **args) {
  int fd[2];
  REQUIRE(!pipe(fd));
  pid_t pid=fork();
  REQUIRE(pid>=0);
  if (!pid) {
    close(fd[0]);
    if (dup2(fd[1],1)<0 || dup2(fd[1],2)<0) _exit(124);
    close(fd[1]);
    alarm(30);
    execvp(args[0],args);
    _exit(125);
  }
  close(fd[1]);
  char buf[4096];
  size_t n=0;
  while (n<sizeof buf-1) {
    ssize_t m=read(fd[0],buf+n,sizeof buf-1-n);
    if (m<0 && errno==EINTR) continue;
    REQUIRE(m>=0);
    if (!m) break;
    n+=(size_t)m;
  }
  close(fd[0]);
  int s;
  pid_t waited;
  do { waited=waitpid(pid,&s,0); } while (waited<0 && errno==EINTR);
  REQUIRE(waited==pid && WIFEXITED(s));
  buf[n]=0;
  REQUIRE(n<sizeof buf-1 && n==strlen(buf));
  size_t len=strlen(want);
  int match=status ? n>=8+len && !memcmp(buf,"langc: ",7) &&
                     !memcmp(buf+7,want,len) && buf[7+len]==':' : !strcmp(buf,want);
  if (WEXITSTATUS(s)!=status || !match || strstr(buf,"Sanitizer") || strstr(buf,"runtime error:")) {
    for (unsigned i=0;args[i];i++) fprintf(stderr,"%s ",args[i]);
    fprintf(stderr,"\nexpected %d '%s', observed %d '%s'\n",status,want,WEXITSTATUS(s),buf);
    exit(1);
  }
  calls++;
  if (status) refused++;
}

#define RUN(ec,msg,...) expect(ec,msg,(char *[]){langc,__VA_ARGS__,NULL})
static void build(char *path, char *entry) {
  source=path;
  name=entry;
  RUN(0,"","build",source,name,"-o",wasm);
  RUN(0,"","ir",source,name,"-o",ir);
  expect(0,"",(char *[]){"wasm-validate",wasm,NULL});
  validated++;
  RUN(0,"ok\n","check-wasm",source,name,wasm);
}

static void compare(int ec, char *hex, const char *want) {
  RUN(ec,want,"eval-hex",source,name,hex);
  RUN(ec,want,"run-ir",source,name,ir,hex);
  RUN(ec,want,"run-wasm",source,name,wasm,hex);
  comparisons++;
}

static void discard(void) {
  REQUIRE(!unlink(wasm));
  REQUIRE(!unlink(ir));
}

#define INPUT "0x00000000000000130000000000000017"
#define ANSWER "0x0001000000000000002a\n"
#define ENOUGH "18446744073709551615"

static void changed_module(void) {
  /* The same signature and the same custom section, but subtraction
     in place of addition. This is a valid module with a different answer. */
  const unsigned char add[]={0x20,3,0x20,5,0x7c,0x21,7};
  unsigned char bytes[32768];
  FILE *f=fopen(wasm,"r+b");
  REQUIRE(f);
  size_t n=fread(bytes,1,sizeof bytes,f), at=0;
  REQUIRE(n<sizeof bytes && !ferror(f));
  for (size_t i=0;i+sizeof add<=n;i++) if (!memcmp(bytes+i,add,sizeof add)) {
    REQUIRE(!at);
    at=i+4;
  }
  REQUIRE(at && !fseek(f,(long)at,SEEK_SET) && fputc(0x7d,f)==0x7d && !fclose(f));
  expect(0,"",(char *[]){"wasm-validate",wasm,NULL});
  validated++;
  RUN(1,"REFUSE_MODULE","check-wasm",source,name,wasm);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,INPUT);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,"0xinvalid");
}

static void oversize(char *path, long cap) {
  FILE *f=fopen(path,"wb");
  REQUIRE(f && !fseek(f,cap,SEEK_SET) && fputc(0,f)==0 && !fclose(f));
}

static void boundary(void) {
  build("test/kernel/entries.lang","plus");
  RUN(2,"IO","build",source,name,"-o",wasm);
  RUN(2,"IO","ir",source,name,"-o",ir);
  compare(0,INPUT,ANSWER);
  compare(0,"0xffffffffffffffff0000000000000001","0x0000\n");
  compare(0,"0xffffffffffffffff0000000000000000","0x0001ffffffffffffffff\n");
  compare(1,"0x","REFUSE_ENCODING");
  compare(1,INPUT "0","REFUSE_ENCODING");
  compare(1,"0x0000000000000013000000000000001A","REFUSE_ENCODING");
  compare(1,"00000000000000130000000000000017","REFUSE_ENCODING");
  RUN(1,"REFUSE_MODULE","run-wasm",source,"times",wasm,INPUT);
  RUN(1,"REFUSE_MODULE","check-wasm",source,name,ir);
  RUN(1,"REFUSE_IR","run-ir",source,"times",ir,INPUT);
  RUN(1,"REFUSE_IR","run-ir",source,name,wasm,INPUT);
  RUN(0,ANSWER,"run-wasm",source,name,wasm,INPUT,"--limits",ENOUGH,"1","1000",ENOUGH);
  RUN(1,"REFUSE_STACK","run-wasm",source,name,wasm,INPUT,"--limits",ENOUGH,"0","1000",ENOUGH);
  RUN(1,"REFUSE_STACK","run-wasm",source,name,wasm,INPUT,"--limits",ENOUGH,"1","0",ENOUGH);
  RUN(1,"REFUSE_MEMORY","run-wasm",source,name,wasm,INPUT,"--limits",ENOUGH,"1","1000","65535");
  RUN(1,"REFUSE_STEPS","run-ir",source,name,ir,INPUT,"--limits","0","1","1000",ENOUGH);
  RUN(1,"REFUSE_STEPS","run-wasm",source,name,wasm,INPUT,"--limits","0","1","1000",ENOUGH);
  RUN(1,"REFUSE_ARGS","run-wasm",source,name,wasm,INPUT,"--limits","1000");
  RUN(1,"REFUSE_ENCODING","run-wasm",source,name,wasm,INPUT,"--limits",
      "18446744073709551616","1","1000",ENOUGH);
  RUN(1,"REFUSE_ENCODING","run-wasm",source,name,wasm,INPUT,"--limits",ENOUGH,"01","1000",ENOUGH);
  FILE *f=fopen(wasm,"ab");
  REQUIRE(f && fputc(0,f)==0 && !fclose(f));
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,INPUT);
  discard();
  build("test/kernel/entries.lang","plus");
  changed_module();
  oversize(ir,4096);
  oversize(wasm,32768);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,INPUT);
  RUN(1,"REFUSE_IR","run-ir",source,name,ir,INPUT);
  discard();
  RUN(2,"IO","check-wasm",source,name,wasm);
  RUN(2,"IO","run-ir",source,name,ir,INPUT);
}

#define MAXIN "0xffffffffffffffff000000000000000100000000000000020000000000000003" \
              "0000000000000004000000000000000500000000000000060000000000000007"
static void sizes(void) {
  build("test/target/bounds.lang","limit");
  compare(0,MAXIN,"0x00010000000000000000\n");
  compare(1,MAXIN "00","REFUSE_ENCODING");
  discard();
  RUN(1,"REFUSE_STEPS","build",source,"firstOver","-o",wasm);
  REQUIRE(access(wasm,F_OK)!=0 && errno==ENOENT);
  RUN(1,"REFUSE_ARGS","ir",source,"firstWide","-o",ir);
  REQUIRE(access(ir,F_OK)!=0 && errno==ENOENT);
  build("test/target/bounds.lang","mix");
  compare(0,"0x000000000000000001fffffffffffffffe","0x00fffffffffffffffe\n");
  compare(1,"0x000000000000000002fffffffffffffffe","REFUSE_TAG");
  compare(1,"0x000000000000000000ffffffffffffffff","REFUSE_INDEX");
  compare(1,"0x0000000000000001010000000000000000","REFUSE_INDEX");
  discard();
  build("test/target/bounds.lang","withEvidence");
  compare(0,"0x","0x00000000000000002a\n");
  source="test/target/retyped.lang";
  RUN(0,"0x00000000000000002a\n","eval-hex",source,name,"0x");
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,"0x");
  RUN(1,"REFUSE_IR","run-ir",source,name,ir,"0x");
  discard();
}

static void fixed_ir(const char *hex, size_t n) {
  FILE *f=fopen(ir,"rb");
  REQUIRE(f && strlen(hex)==2*n);
  for (size_t i=0;i<n;i++) {
    unsigned byte;
    REQUIRE(sscanf(hex+2*i,"%2x",&byte)==1 && fgetc(f)==(int)byte);
  }
  REQUIRE(fgetc(f)==EOF && !ferror(f) && !fclose(f));
}

/* Same instruction, name, layout and resource vector, older rules,
   definition and type identities. A historical file is never rebound. */
static void old_ir(const char *dir,const char *stage,const char *previous,
                   const char *current,char *input) {
  char old[1200];
  REQUIRE(snprintf(old,sizeof old,"%s/%s.pvi",dir,stage)<(int)sizeof old);
  size_t n=strlen(current);
  REQUIRE(n>=202 && n%2==0 && strlen(previous)==n);
  REQUIRE(!memcmp(previous,current,10) && !strcmp(previous+202,current+202));
  REQUIRE(memcmp(previous+10,current+10,64));
  FILE *f=fopen(old,"wb");
  REQUIRE(f);
  for (size_t i=0;i<n;i+=2) {
    unsigned b;
    REQUIRE(sscanf(previous+i,"%2x",&b)==1 && fputc((int)b,f)!=EOF);
  }
  REQUIRE(!fclose(f));
  RUN(1,"REFUSE_IR","run-ir",source,name,old,input);
  REQUIRE(!unlink(old));
}

/* Independent IR v1 vector from the S5 rules, definition and type
   vectors in test/db/records.c. No target headers or codec calls. */
static void price_vector(const char *dir) {
  const char historical[]=
    "7076697201"
    "1e5f33ea8eaf2101036b9e86d419be85de67e3dad1a1a4687b741c7da84a0928"
    "0229427bfa4bd51900e761c5454dc55d73e3d5bd62d30c6bc731eef196889a63"
    "1a45308a42f022e64f8f0d386ec288997c59900ff2708c3d9fd0c818c0aebe31"
    "057072696365" "00" "00ffffffffffffffff" "0009"
    "000000000000000b" "0000000000000001" "0000000000000002" "0000000000004009"
    "0001" "01000000" "0000000000000013";
  const char s7[]=
    "7076697201"
    "2bafe3588760b923c4c49903292ada68cb384605628a025fbac981b958c590a8"
    "1f6c583fae326c6eb73a6442f802d5bc9005651ea448e36e989bdbe0b18975ee"
    "2b9693125efd95b439a72afd466c55a45a14746931f04f2e8910091925b1d41f"
    "057072696365" "00" "00ffffffffffffffff" "0009"
    "000000000000000b" "0000000000000001" "0000000000000002" "0000000000004009"
    "0001" "01000000" "0000000000000013";
  const char want[]=
    "7076697201"
    "2db125f81d1cdc3313ff135c7b89780c31598c732e1c640de565a7080a518a00"
    "0230516917717d9efd7d80be8b2766a4eb98cf5c229acfa80db09717796f27b7"
    "19de96352ec3b06ac6add33e294571709de7ca198998fad79e76a10f3a7ed64b"
    "057072696365" "00" "00ffffffffffffffff" "0009"
    "000000000000000b" "0000000000000001" "0000000000000002" "0000000000004009"
    "0001" "01000000" "0000000000000013";
  fixed_ir(want,165);
  old_ir(dir,"s6",historical,want,"0x");
  old_ir(dir,"s7",s7,want,"0x");
}

static void identities(const char *dir) {
  char path[1200], long_name[65];
  snprintf(path,sizeof path,"%s/bindings.lang",dir);
  memset(long_name,'n',64);
  long_name[64]=0;
  FILE *f=fopen(path,"w");
  REQUIRE(f);
  for (unsigned i=0;i<498;i++) fprintf(f,"def pad%u := %u\n",i,i);
  fprintf(f,"def %s := 19\ndef %s := 19\ndef price := 19\n",long_name+1,long_name);
  REQUIRE(!ferror(f) && !fclose(f));
  /* 501 user definitions plus the prelude. The selected price record
     must be independent of unrelated declarations and its slot. */
  build(path,"price");
  price_vector(dir);
  compare(0,"0x","0x000000000000000013\n");
  source="test/target/bounds.lang";
  compare(0,"0x","0x000000000000000013\n");
  discard();
  build(path,long_name+1);
  compare(0,"0x","0x000000000000000013\n");
  discard();
  RUN(1,"REFUSE_BOUND","ir",path,long_name,"-o",ir);
  RUN(1,"REFUSE_BOUND","build",path,long_name,"-o",wasm);
  f=fopen(path,"a");
  REQUIRE(f && fputs("def more := 0\n",f)>=0 && !fclose(f));
  RUN(0,"ok\n","check",path);
  RUN(0,"ok 19\n","eval",path,"price");
  RUN(1,"REFUSE_BOUND","ir",path,"price","-o",ir);
  RUN(1,"REFUSE_BOUND","build",path,"price","-o",wasm);
  REQUIRE(access(ir,F_OK)!=0 && errno==ENOENT);
  REQUIRE(access(wasm,F_OK)!=0 && errno==ENOENT);
  REQUIRE(!unlink(path));
}

static void previous(void) {
  build("build/cells.lang","invert");
  compare(0,"0x00","0x0001\n");
  compare(0,"0x01","0x0000\n");
  compare(1,"0x02","REFUSE_TAG");
  discard();
  build("build/history.lang","presenceEntry");
  for (unsigned i=0;i<8;i++) {
    unsigned write=i>>2, value=(i>>1)&1, old=i&1;
    char buf[9];
    REQUIRE(snprintf(buf,sizeof buf,"0x0%u0%u0%u",write,value,old)==8);
    compare(0,buf,(write ? value : old) ? "0x0001\n" : "0x0000\n");
  }
  compare(1,"0x000200","REFUSE_TAG");
  discard();
}

/* A byte entry is bound to the full record and a canonical, single
   instruction IR. Run the same calls against all three CLI paths. */
static void byte_files(const char *dir) {
  const char s7[]=
    "7076697202"
    "2bafe3588760b923c4c49903292ada68cb384605628a025fbac981b958c590a8"
    "02ee864aff075fa7ba73e77bbedbf24d755257e61799a9bbf93806debbde8e56"
    "1f78ebae28a81d632c84dcc68eaba4f2fd26cba4567696cb99a5b391d21eba4b"
    "08726f6f74526f7773" "01" "0000000000002000" "0000000000002400"
    "000000003800681e" "0000000000000020" "0000000000004000" "0000000000048412"
    "015f05";
  const char want[]=
    "7076697202"
    "2db125f81d1cdc3313ff135c7b89780c31598c732e1c640de565a7080a518a00"
    "26c1248c74b6a9154587a633f9043bdef882c1aec7036e3a6331dc2808a7b060"
    "1a7f6b618f8e8bae124b573b89ecb61522bea26c9901a97c7696145e5596956d"
    "08726f6f74526f7773" "01" "0000000000002000" "0000000000002400"
    "000000003800681e" "0000000000000020" "0000000000004000" "0000000000048412"
    "015f05";
  char empty[]="0x0000000000000009010000000000000000";
  build("lib/d4/entries.lang","rootRows");
  FILE *f;
  fixed_ir(want,162);
  old_ir(dir,"s7-root",s7,want,empty);
  compare(0,empty,"0x000100000000000000020100\n");
  compare(0,"0x0000000000000009000000000000000000",
          "0x00010000000000000022000156e81f171bcc55a6ff8345e692c0f86e5b48e01b996cadc001622fb5e363b421\n");
  compare(0,"0x0000000000000009020000000000000000","0x0000\n");
  compare(0,"0x0000000000000000","0x0000\n");
  compare(1,"0x0000000000000001","REFUSE_ENCODING");
  compare(1,"0xffffffffffffffff","REFUSE_ENCODING");
  compare(1,"0x0000000000000001Af","REFUSE_ENCODING");
  RUN(1,"REFUSE_MODULE","check-wasm",source,"sha256",wasm);
  RUN(1,"REFUSE_MODULE","run-wasm",source,"sha256",wasm,"0xignored");
  RUN(1,"REFUSE_IR","run-ir",source,"sha256",ir,empty);
  RUN(1,"REFUSE_IR","run-ir",source,name,wasm,empty);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,ir,empty);
  RUN(1,"REFUSE_ARGS","run-wasm",source,name,wasm,empty,"--limits","1");
  RUN(1,"REFUSE_STEPS","run-wasm",source,name,wasm,empty,"--limits","0",ENOUGH,ENOUGH,ENOUGH);
  RUN(1,"REFUSE_STACK","run-ir",source,name,ir,empty,"--limits",ENOUGH,"31",ENOUGH,ENOUGH);
  RUN(1,"REFUSE_MEMORY","run-wasm",source,name,wasm,empty,"--limits",ENOUGH,ENOUGH,ENOUGH,"65536");
  RUN(2,"IO","build",source,name,"-o",wasm);
  RUN(2,"IO","ir",source,name,"-o",ir);
  /* This changes the selected operation. The module still validates. */
  f=fopen(wasm,"r+b");
  REQUIRE(f && !fseek(f,155,SEEK_SET) && fgetc(f)==5);
  REQUIRE(!fseek(f,155,SEEK_SET) && fputc(1,f)==1 && !fclose(f));
  expect(0,"",(char *[]){"wasm-validate",wasm,NULL});
  validated++;
  RUN(1,"REFUSE_MODULE","check-wasm",source,name,wasm);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,empty);
  discard();
  build("lib/d4/entries.lang","keccak256");
  compare(0,"0x0000000000000003616263",
          "0x000100000000000000204e03657aea45a94fc7d47ba826c8d667c0d1e6e33a64a036ec44f58fa12d6c45\n");
  discard();
}

static void page_files(void) {
  const char want[]=
    "7076697203"
    "2db125f81d1cdc3313ff135c7b89780c31598c732e1c640de565a7080a518a00"
    "230fada88e8665d58074dfa3c05800cfc57f0fd94ae243f133d51694eeba3c12"
    "231b59328f223ca17b175579ba6f43008430167cbef034907e998609ffc7e0b4"
    "0a70726f7665506f696e74" "02" "0000000000002000" "0000000000002400"
    "0000001f80008c28" "0000000000000020" "0000000000004000" "0000000000048412"
    "016000";
  char empty[]="0x00000000000000110100000000000000000000000000000000";
  build("lib/d6/entries.lang","provePoint");
  fixed_ir(want,164);
  compare(0,empty,"0x0001000000000000000101\n");
  compare(0,"0x0000000000000000","0x0000\n");
  compare(1,"0x0000000000000001","REFUSE_ENCODING");
  compare(1,"0x000000000000000000","REFUSE_ENCODING");
  compare(1,"0xffffffffffffffff","REFUSE_ENCODING");
  RUN(1,"REFUSE_MODULE","check-wasm",source,"checkPoint",wasm);
  RUN(1,"REFUSE_IR","run-ir",source,"checkPoint",ir,empty);
  RUN(1,"REFUSE_IR","run-ir","lib/d4/entries.lang","sha256",ir,empty);
  RUN(1,"REFUSE_MODULE","run-wasm","lib/d4/entries.lang","sha256",wasm,empty);
  RUN(1,"REFUSE_IR","run-ir",source,name,wasm,empty);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,ir,empty);
  RUN(1,"REFUSE_ARGS","run-ir",source,name,ir,empty,"--limits",ENOUGH);
  RUN(1,"REFUSE_STEPS","run-wasm",source,name,wasm,empty,"--limits","0",ENOUGH,ENOUGH,ENOUGH);
  RUN(1,"REFUSE_STACK","run-ir",source,name,ir,empty,"--limits",ENOUGH,"31",ENOUGH,ENOUGH);
  RUN(1,"REFUSE_MEMORY","run-wasm",source,name,wasm,empty,"--limits",ENOUGH,ENOUGH,ENOUGH,"65536");
  /* The selector is an instruction operand. The altered file passes
     structural validation but cannot be used with the original entry. */
  FILE *f=fopen(wasm,"r+b");
  REQUIRE(f && !fseek(f,208,SEEK_SET) && fgetc(f)==0);
  REQUIRE(!fseek(f,208,SEEK_SET) && fputc(1,f)==1 && !fclose(f));
  expect(0,"",(char *[]){"wasm-validate",wasm,NULL});
  validated++;
  RUN(1,"REFUSE_MODULE","check-wasm",source,name,wasm);
  RUN(1,"REFUSE_MODULE","run-wasm",source,name,wasm,empty);
  discard();
  build("lib/d6/entries.lang","proveRange");
  compare(0,"0x000000000000000c010000000000000000000000","0x0001000000000000000102\n");
  discard();
  build("lib/d6/entries.lang","proveChanges");
  compare(0,"0x0000000000000006010000000000","0x0001000000000000000103\n");
  compare(0,"0x000000000000000e0100000001000000000000000000","0x0001000000000000000104\n");
  discard();
  build("lib/d6/entries.lang","checkEnvelope");
  compare(0,"0x000000000000001901000000000000002000000000000000010000000000600000",
          "0x0001000000000000000100\n");
  compare(0,"0x000000000000001901000000000000002000000000000000010000000000600001",
          "0x0001000000000000000106\n");
  discard();
  build("lib/d6/entries.lang","completedCalls");
  compare(0,"0x0000000000000000","0x0000\n");
  discard();
}

#include "../js/files.h"
#include "../evm/files.h"

int main(int argc, char **argv) {
  if (argc>1 && !strcmp(argv[1],"--input-type=module")) return fake_node();
  int javascript=argc==3 && !strcmp(argv[2],"--js");
  int cancun=argc==3 && !strcmp(argv[2],"--evm");
  int pages=argc==3 && !strcmp(argv[2],"--pages");
  REQUIRE(argc==2 || pages || javascript || cancun || (argc==3 && !strcmp(argv[2],"--bytes")));
  langc=argv[1];
  const char *tmp=getenv("TMPDIR");
  char dir[1024];
  REQUIRE(snprintf(dir,sizeof dir,"%s/target.XXXXXXXX",tmp ? tmp : "/tmp")<(int)sizeof dir);
  REQUIRE(mkdtemp(dir));
  snprintf(ir,sizeof ir,"%s/entry.pvi",dir);
  snprintf(wasm,sizeof wasm,"%s/entry.wasm",dir);
  if (cancun) {
    evm_files(dir);
    REQUIRE(!rmdir(dir));
    printf("EVM CLI: %u comparisons, %u images, %u successful calls, %u exact refusals\n",
           comparisons,validated,calls-refused,refused);
    return 0;
  }
  if (javascript) {
    js_files(dir,argv[0]);
    REQUIRE(!rmdir(dir));
    printf("JS CLI: %u comparisons, %u syntax checks, %u successful calls, %u exact refusals\n",
           comparisons,validated,calls-refused,refused);
    return 0;
  }
  if (pages) page_files();
  else if (argc==3) byte_files(dir);
  else {
    boundary();
    sizes();
    identities(dir);
    previous();
  }
  REQUIRE(!rmdir(dir));
  if (pages) printf("S8 page ");
  else if (argc==3) printf("S7 byte ");
  printf("target CLI: %u comparisons, %u WABT validations, %u successful calls, %u exact refusals\n",
         comparisons,validated,calls-refused,refused);
  return 0;
}
