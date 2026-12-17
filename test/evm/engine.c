/* The offline comparison engine. A small test-only caller combines
   independent STATICCALLs. Each gets its own fresh stack, memory and
   exact allowance. Inspect every child at PC 0 and at its final RETURN. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "engine.h"
#include "samples.h"

enum { CASES=96, RECORD=80, MAX_INPUT=8201, MAX_RESULT=42, SCRATCH=8192 };
struct Geth {
  char name[64];
  uint8_t code[24576],args[CASES*MAX_INPUT],expected[CASES*RECORD];
  size_t length,sizes[CASES],bytes;
  uint64_t gas,spent[CASES];
  unsigned count,total;
};
static const char *active;
#define MUST(p) do { if (!(p)) { \
  fprintf(stderr,"evm engine:%d %s: %s\n",__LINE__,active,#p); exit(1); } } while (0)
static const char hex[]="0123456789abcdef";

static void write_hex(FILE *f,const uint8_t *p,size_t n) {
  for (size_t i=0;i<n;i++) {
    MUST(fputc(hex[p[i]>>4],f)!=EOF && fputc(hex[p[i]&15],f)!=EOF);
  }
}

static void genesis(const char *path,uint64_t gas,const Geth *g) {
  FILE *f=fopen(path,"wx");
  MUST(f);
  MUST(fprintf(f,"{\"config\":{\"chainId\":1337,\"homesteadBlock\":0,"
    "\"eip150Block\":0,\"eip155Block\":0,\"eip158Block\":0,\"byzantiumBlock\":0,"
    "\"constantinopleBlock\":0,\"petersburgBlock\":0,\"istanbulBlock\":0,"
    "\"berlinBlock\":0,\"londonBlock\":0,\"mergeNetsplitBlock\":0,"
    "\"terminalTotalDifficulty\":0,\"terminalTotalDifficultyPassed\":true,"
    "\"shanghaiTime\":0,\"cancunTime\":0},\"gasLimit\":\"0x%llx\","
    "\"difficulty\":\"0x0\",\"alloc\":{",(unsigned long long)gas)>0);
  if (g) {
    MUST(fputs("\"0000000000000000000000000000000000000100\":{"
               "\"balance\":\"0x0\",\"code\":\"0x",f)>=0);
    write_hex(f,g->code,g->length);
    MUST(fputs("\"}",f)>=0);
  }
  MUST(fputs("}}\n",f)>=0 && !fclose(f));
}

/* Require the pinned engine's complete final record. In particular,
   a zero exit with the right bytes and an error is still a failure. */
static int result(const char *s,const uint8_t *want,size_t n,uint64_t gas,
                  uint64_t exact,int short_deposit) {
  const char prefix[]="{\"output\":\"";
  if (strncmp(s,prefix,sizeof prefix-1)) return 0;
  s+=sizeof prefix-1;
  for (size_t i=0;i<n;i++) {
    if (*s++!=hex[want[i]>>4] || *s++!=hex[want[i]&15]) return 0;
  }
  const char middle[]="\",\"gasUsed\":\"0x";
  if (strncmp(s,middle,sizeof middle-1)) return 0;
  s+=sizeof middle-1;
  char *end;
  errno=0;
  uint64_t used=strtoull(s,&end,16);
  if (errno || end==s || used>gas || (exact && used!=exact)) return 0;
  return !strcmp(end,short_deposit?
    "\",\"error\":\"contract creation code storage out of gas\"}\n":"\"}\n");
}

static void trace(FILE *f,const Geth *g,uint64_t gas,const uint8_t *want,
                  size_t n,uint64_t exact,int short_deposit) {
  char line[65536];
  unsigned first=1,child=0,finished=0,inside=0,lines=0;
  while (fgets(line,sizeof line,f)) {
    MUST(!finished && ++lines<=20000000 && strchr(line,'\n'));
    if (!strncmp(line,"{\"output\":",10)) {
      if (!result(line,want,n,gas,exact,short_deposit))
        fprintf(stderr,"expected %zu bytes, gas %llu, observed %.240s\n",
                n,(unsigned long long)exact,line);
      MUST(!first && !inside && result(line,want,n,gas,exact,short_deposit));
      finished=1;
      continue;
    }
    unsigned pc,op;
    unsigned long long left,charge;
    if (strstr(line,"\"error\"") || strncmp(line,"{\"pc\":",6))
      fprintf(stderr,"geth diagnostic %.240s\n",line);
    MUST(!strstr(line,"\"error\"") && sscanf(line,
      "{\"pc\":%u,\"op\":%u,\"gas\":\"0x%llx\",\"gasCost\":\"0x%llx\"",
      &pc,&op,&left,&charge)==4);
    unsigned nested=strstr(line,"\"depth\":2,")!=NULL;
    MUST(nested || strstr(line,"\"depth\":1,"));
    if (first) { MUST(!nested && !pc && left==gas); first=0; }
    if (!nested) { MUST(!inside); continue; }
    MUST(g && child<g->count && pc<g->length && op==g->code[pc]);
    if (!inside) { MUST(pc==0 && left==g->gas); inside=1; }
    else MUST(pc!=0);
    if (op==0xf3) {
      MUST(left>=charge && left<=g->gas);
      if (g->spent[child]) MUST(g->gas-(left-charge)==g->spent[child]);
      child++;
      inside=0;
    }
  }
  MUST(!ferror(f) && finished && (!g || child==g->count));
}

static void file_bytes(const char *path,const uint8_t *p,size_t n) {
  FILE *f=fopen(path,"wx"); MUST(f);
  write_hex(f,p,n);
  MUST(!fclose(f));
}

static void run(const Geth *g,const uint8_t *body,size_t len,
                const uint8_t *input,size_t size,const uint8_t *want,size_t n,
                uint64_t gas,uint64_t exact,int create,int short_deposit) {
  char dir[1024],state[1100],code[1100],args[1100],limit[32];
  const char *tmp=getenv("TMPDIR");
  MUST(snprintf(dir,sizeof dir,"%s/geth.XXXXXXXX",tmp?tmp:"/tmp")<(int)sizeof dir);
  MUST(mkdtemp(dir));
  snprintf(state,sizeof state,"%s/state.json",dir);
  snprintf(code,sizeof code,"%s/code",dir);
  snprintf(args,sizeof args,"%s/input",dir);
  snprintf(limit,sizeof limit,"%llu",(unsigned long long)gas);
  genesis(state,gas,g);
  file_bytes(code,body,len); file_bytes(args,input,size);
  /* Pinned engine: PIN and test/evm/engine.sha256 name this path. */
  const char *path="/opt/homebrew/bin/evm";
  if (access(path,X_OK)) {
    fprintf(stderr,"%s: pinned EVM engine %s is not executable\n",active,path);
    MUST(0);
  }
  int fd[2]; MUST(!pipe(fd));
  pid_t pid=fork();
  MUST(pid>=0);
  if (!pid) {
    close(fd[0]);
    if (dup2(fd[1],1)<0 || dup2(fd[1],2)<0) _exit(126);
    close(fd[1]);
    signal(SIGALRM,SIG_DFL);
    alarm(90);
    execl(path,path,"--verbosity","2","run","--prestate",state,"--gas",limit,
          "--codefile",code,"--inputfile",args,"--json","--nostack",
          create?"--create":(char *)NULL,(char *)NULL);
    _exit(127);
  }
  close(fd[1]);
  FILE *f=fdopen(fd[0],"r"); MUST(f);
  trace(f,g,gas,want,n,exact,short_deposit);
  MUST(!fclose(f));
  int status=0;
  pid_t got;
  do { got=waitpid(pid,&status,0); } while (got<0 && errno==EINTR);
  MUST(got==pid && WIFEXITED(status) && !WEXITSTATUS(status));
  MUST(!unlink(code) && !unlink(args) && !unlink(state) && !rmdir(dir));
}

void geth_controls(void) {
  active="controls";
  uint8_t forty_two[]={0,42};
  MUST(result("{\"output\":\"002a\",\"gasUsed\":\"0x10\"}\n",forty_two,2,16,16,0));
  MUST(!result("{\"output\":\"2a\",\"gasUsed\":\"0x10\"}\n",forty_two,2,16,16,0));
  MUST(!result("{\"output\":\"002a\",\"gasUsed\":\"0x10\",\"error\":\"out of gas\"}\n",
               forty_two,2,16,16,0));
  MUST(!result("{\"output\":\"002a\",\"gasUsed\":\"0x11\"}\n",forty_two,2,16,0,0));
  const uint8_t cancun[]={0x5f,0x5f,0x5f,0x5e,0};
  run(NULL,cancun,sizeof cancun,NULL,0,NULL,0,9,9,0,0);
  run(NULL,counted,sizeof counted,NULL,0,NULL,0,22034,22034,0,0);
  /* The raw creation frame includes memory, copy and deposit,
     excluding transaction overhead. Check the entire 24 KiB image. */
  static uint8_t full[10+24576]={0x61,0x60,0,0x80,0x60,10,0x5f,0x39,0x5f,0xf3};
  full[sizeof full-1]=0x42;
  run(NULL,full,sizeof full,NULL,0,full+10,24576,4920976,4920976,1,0);
  run(NULL,full,sizeof full,NULL,0,full+10,24576,4920975,4920975,1,1);
}

static void push(uint8_t *code,unsigned *at,size_t n) {
  MUST(n<=0xffffff && *at<8192-4);
  code[(*at)++]=0x62;
  code[(*at)++]=(uint8_t)(n>>16);
  code[(*at)++]=(uint8_t)(n>>8);
  code[(*at)++]=(uint8_t)n;
}

static void flush(Geth *g) {
  if (!g->count) return;
  uint8_t code[8192];
  unsigned at=0;
  size_t pos=0;
  /* Pay the entire possible memory extent, the EIP-150 margin and
     the final length/offset pushes in advance. Assume cold on every
     call. Each child is charged its whole grant even if it returns gas. */
  uint64_t w=(SCRATCH+MAX_INPUT+31)/32;
  uint64_t reserve=3*w+w*w/512+(g->gas-1)/63+5;
  for (unsigned i=0;i<g->count;i++) {
    /* Three pushes and copy, six pushes and access, then
       PUSH3 MSTORE8 RETURNDATASIZE PUSH3 MSTORE. */
    reserve+=12+3*((g->sizes[i]+31)/32)+18+2600+g->gas+14;
    size_t dest=i*RECORD;
    push(code,&at,g->sizes[i]); push(code,&at,pos); push(code,&at,SCRATCH);
    code[at++]=0x37;
    push(code,&at,MAX_RESULT); push(code,&at,dest+33);
    push(code,&at,g->sizes[i]); push(code,&at,SCRATCH);
    push(code,&at,0x100); push(code,&at,g->gas);
    code[at++]=0xfa;
    push(code,&at,dest); code[at++]=0x53;
    code[at++]=0x3d; push(code,&at,dest+1); code[at++]=0x52;
    pos+=g->sizes[i];
  }
  MUST(reserve<=30000000 && pos==g->bytes && g->count*RECORD<=SCRATCH);
  push(code,&at,g->count*RECORD); code[at++]=0x5f; code[at++]=0xf3;
  run(g,code,at,g->args,pos,g->expected,g->count*RECORD,30000000,0,0,0);
  g->total+=g->count;
  g->bytes=0; g->count=0;
}

Geth *geth_open(const char *name,const uint8_t *image,size_t len,uint64_t create,uint64_t gas) {
  active=name;
  Geth *g=calloc(1,sizeof *g);
  MUST(g && len>10 && len<=24586 && create>1 && gas>0 && gas<15000000);
  MUST(strlen(name)<sizeof g->name);
  strcpy(g->name,name);
  g->gas=gas; g->length=len-10;
  memcpy(g->code,image+10,g->length);
  run(NULL,image,len,NULL,0,g->code,g->length,create,create,1,0);
  run(NULL,image,len,NULL,0,g->code,g->length,create-1,create-1,1,1);
  return g;
}

void geth_compare(Geth *g,const uint8_t *in,size_t n,const uint8_t *out,size_t m,uint64_t used) {
  active=g->name;
  MUST(n<=MAX_INPUT && m<=MAX_RESULT && used<=g->gas);
  if (g->count==CASES || (g->count+1)*g->gas>25000000) flush(g);
  if (!g->total && !g->count)
    run(NULL,g->code,g->length,in,n,out,m,g->gas,used,0,0);
  memcpy(g->args+g->bytes,in,n);
  g->bytes+=n; g->sizes[g->count]=n; g->spent[g->count]=used;
  uint8_t *slot=g->expected+RECORD*g->count++;
  memset(slot,0,RECORD);
  slot[0]=1; slot[32]=(uint8_t)m;
  if (m) memcpy(slot+33,out,m);
}

void geth_close(Geth *g) {
  active=g->name;
  flush(g);
  MUST(g->total);
  free(g);
}

#ifdef ENGINE_SELF_TEST
int main(void) {
  geth_controls();
  const uint8_t sample[]={0x61,0,8,0x80,0x60,10,0x5f,0x39,0x5f,0xf3,
                          0x60,42,0x5f,0x52,0x60,32,0x5f,0xf3};
  uint8_t expected[32]={0},dummy[1]={1};
  expected[31]=42;
  Geth *g=geth_open("sample",sample,sizeof sample,1622,16);
  for (unsigned i=0;i<98;i++) geth_compare(g,dummy,i%2,expected,32,16);
  geth_close(g);
  puts("geth: Cancun, exact and short creation, 98 nested frames at 16 gas");
  return 0;
}
#endif
