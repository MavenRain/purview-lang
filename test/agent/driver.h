/* Local process observations for the agent CLI. Each run has a private directory
   for its scratch files. The compiler still runs from the checkout root. */
#ifndef AGENT_TEST_H
#define AGENT_TEST_H
#include <sys/types.h>
#include <sys/wait.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "sqlite3.h"

#define REQUIRE(p) do { if (!(p)) { \
  fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#p); exit(1); \
} } while (0)
static const char *compiler;
static char dir[2048], path[2200], other[2200], db[2200];
static char output[2097152], errors[65536];
static sqlite3 *json;
static int calls;

static void setup(const char *exe) {
  const char *tmp=getenv("TMPDIR");
  compiler=exe;
  REQUIRE(snprintf(dir,sizeof dir,"%s/purview-agent.XXXXXX",tmp ? tmp : "/tmp") < (int)sizeof dir);
  REQUIRE(mkdtemp(dir));
  snprintf(path,sizeof path,"%s/input.lang",dir);
  snprintf(other,sizeof other,"%s/formatted.lang",dir);
  snprintf(db,sizeof db,"%s/definitions.db",dir);
  REQUIRE(sqlite3_open(":memory:",&json)==SQLITE_OK);
}
static inline void save(const char *file,const char *s,size_t n) {
  FILE *f=fopen(file,"wb");
  REQUIRE(f && fwrite(s,1,n,f)==n && !fclose(f));
}
static void readback(FILE *f,char *buf,size_t cap) {
  rewind(f);
  size_t n=fread(buf,1,cap,f);
  REQUIRE(n<cap && feof(f) && !ferror(f) && !memchr(buf,0,n));
  buf[n]=0;
  REQUIRE(!fclose(f));
}
static int child(const char *in,size_t len,const char *const *args) {
  FILE *fi=tmpfile(), *fo=tmpfile(), *fe=tmpfile();
  REQUIRE(fi && fo && fe && fwrite(in,1,len,fi)==len && !fflush(fi));
  rewind(fi);
  pid_t pid=fork();
  REQUIRE(pid>=0);
  if (!pid) {
    if (dup2(fileno(fi),0)<0 || dup2(fileno(fo),1)<0 || dup2(fileno(fe),2)<0) _exit(126);
    execv(args[0],(char *const *)args);
    _exit(127);
  }
  int w;
  REQUIRE(waitpid(pid,&w,0)==pid && WIFEXITED(w));
  REQUIRE(!fclose(fi));
  readback(fo,output,sizeof output);
  readback(fe,errors,sizeof errors);
  calls++;
  return WEXITSTATUS(w);
}
#define RUN(...) child("",0,(const char *const[]){compiler,__VA_ARGS__,NULL})
static void expect_sql(const char *sql,const char *text,const char *extra) {
  sqlite3_stmt *q=NULL;
  REQUIRE(sqlite3_prepare_v2(json,sql,-1,&q,NULL)==SQLITE_OK);
  REQUIRE(sqlite3_bind_text(q,1,text,-1,SQLITE_STATIC)==SQLITE_OK);
  if (extra) REQUIRE(sqlite3_bind_text(q,2,extra,-1,SQLITE_STATIC)==SQLITE_OK);
  if (sqlite3_step(q)!=SQLITE_ROW || sqlite3_column_int(q,0)!=1) {
    fprintf(stderr,"Failed %.500s (%s) on %.500s\n",sql,extra ? extra : "",text);
    exit(1);
  }
  REQUIRE(sqlite3_finalize(q)==SQLITE_OK);
}
#endif
