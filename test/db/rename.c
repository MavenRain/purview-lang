/* Fix the namespace and vary just the number of callers. Verify full
   set equality on both sides of each rename, outside its timed window. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "db/program.h"
#include "temp.h"

#define MUST(c) do { if (!(c)) { fprintf(stderr,"rename:%d %s\n",__LINE__,#c); exit(1); } } while (0)
static Library lib;
static Report run(Request q) {
  Report r;
  if (!db_execute(&lib,&q,&r,stdout)) { fprintf(stderr,"%s\n",r.message); exit(1); }
  return r;
}

static void sql(sqlite3 *db, const char *stmt) {
  MUST(sqlite3_exec(db,stmt,NULL,NULL,NULL)==SQLITE_OK);
}

static int number(sqlite3 *db, const char *stmt) {
  sqlite3_stmt *st;
  MUST(sqlite3_prepare_v2(db,stmt,-1,&st,NULL)==SQLITE_OK);
  MUST(sqlite3_step(st)==SQLITE_ROW);
  int result=sqlite3_column_int(st,0);
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  return result;
}

static unsigned long long elapsed(void) {
  struct timespec t;
  MUST(!clock_gettime(CLOCK_MONOTONIC,&t));
  return (unsigned long long)t.tv_sec*1000000000+(unsigned long long)t.tv_nsec;
}

static unsigned long long measure(int callers) {
  char text[8192]="def price := 19\ndef other := 23\n";
  char path[1024];
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/rename.XXXXXXXX",dir ? dir : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
  for (int i=0; i<64; i++) {
    char line[80];
    snprintf(line,sizeof line,"def use%d := %s\n",i,i<callers ? "price" : "other");
    strcat(text,line);
  }
  Report r=run((Request){.path=path,.verb="add",.a="fanout",.text=text});
  MUST(r.stats.ordinary==66);
  sqlite3 *db=NULL;
  MUST(!sqlite3_open_v2(path,&db,SQLITE_OPEN_READONLY,NULL));
  MUST(number(db,"SELECT count(*) FROM edges e JOIN bindings b ON b.slot=e.dst "
                 "WHERE b.name='price' AND (e.mask&1)=1")==callers);
  sql(db,"CREATE TEMP TABLE old_names AS SELECT slot,hash,flags,origin FROM bindings;"
         "CREATE TEMP TABLE old_edges AS SELECT * FROM edges;"
         "CREATE TEMP TABLE old_records AS SELECT * FROM records;"
         "CREATE TEMP TABLE old_checks AS SELECT * FROM evidence");
  unsigned long long cost=0, start=elapsed();
  for (int j=0; j<5; j++) {
    Request q={.path=path,.verb="rename",.a=j%2 ? "value" : "price",.b=j%2 ? "price" : "value"};
    r=run(q);
    MUST(!r.stats.ordinary && !r.stats.rebindings && !r.stats.replays && r.snapshot.gen==j+2);
    MUST(r.vm_steps && (!cost || r.vm_steps==cost));
    cost=r.vm_steps;
  }
  unsigned long long duration=elapsed()-start;
  MUST(number(db,"SELECT count(*) FROM bindings WHERE name='value'")==1);
  MUST(number(db,"SELECT count(*) FROM bindings WHERE name='price'")==0);
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM old_names EXCEPT SELECT slot,hash,flags,origin FROM bindings)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT slot,hash,flags,origin FROM bindings EXCEPT SELECT * FROM old_names)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM old_edges EXCEPT SELECT * FROM edges)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM edges EXCEPT SELECT * FROM old_edges)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM old_records EXCEPT SELECT * FROM records)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM records EXCEPT SELECT * FROM old_records)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM evidence EXCEPT SELECT * FROM old_checks)"));
  MUST(!number(db,"SELECT count(*) FROM (SELECT * FROM old_checks EXCEPT SELECT * FROM evidence)"));
  MUST(!sqlite3_close(db) && !discard_fixture(path));
  printf("rename: 66 program names, %d callers, %llu VM steps per rename, 5 runs in %llu us\n",
         callers,cost,duration/1000);
  return cost;
}

int main(void) {
  MUST(library_init(&lib,stderr));
  unsigned long long cost=measure(0);
  MUST(measure(1)==cost);
  MUST(measure(16)==cost);
  MUST(measure(64)==cost);
  library_release(&lib);
  return 0;
}
