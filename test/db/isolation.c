/* Deterministic scheduling at the actual publication boundaries. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "db/program.h"
#include "temp.h"

#define MUST(c) do { if (!(c)) { fprintf(stderr,"isolation:%d %s\n",__LINE__,#c); exit(1); } } while (0)
static Library lib;
static char path[1024], exported[1100], copied[1100];
static FILE *sink;
static const char *base="def price := 19\ndef mirror := price\ndef law : Path Nat mirror 19 := refl";
static const char *edit="def price := natAdd 10 9 fits";
static sqlite3 *reader, *other;
static int stopped=-1, faults, phases, blocked;
static Snapshot original;
static unsigned char price[32];

static Report execute(Request q, const char *error) {
  Report r;
  int ok=db_execute(&lib,&q,&r,sink);
  if (ok!=(error==NULL) || (!ok && strcmp(r.code,error))) {
    fprintf(stderr,"expected %s: got %d %s\n",error ? error : "success",ok,r.message);
    exit(1);
  }
  return r;
}

static Request update(const char *id) {
  return (Request){.path=path,.verb="update",.a="replacement",.text=edit,.tx=id};
}

static void start(void) {
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/isolate.XXXXXXXX",dir ? dir : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
  original=execute((Request){.path=path,.verb="add",.a="initial",.text=base,.tx="first"},NULL).snapshot;
  MUST(original.gen==1);
}

static sqlite3 *open_db(const char *file, int flags) {
  sqlite3 *d=NULL;
  MUST(sqlite3_open_v2(file,&d,flags,NULL)==SQLITE_OK);
  MUST(!sqlite3_busy_timeout(d,0));
  return d;
}

static void sql(sqlite3 *db, const char *s) {
  int rc=sqlite3_exec(db,s,NULL,NULL,NULL);
  if (rc) fprintf(stderr,"%s -> %d %s\n",s,rc,sqlite3_errmsg(db));
  MUST(rc==SQLITE_OK);
}

static void visible(sqlite3 *d, int generation, int initial) {
  sqlite3_stmt *st=NULL;
  const char *query="SELECT m.generation,m.root,b.hash,"
      "(SELECT count(*) FROM bindings b JOIN records r ON b.hash=r.hash "
      " JOIN records t ON t.hash=r.type_hash JOIN evidence e ON e.slot=b.slot "
      " WHERE b.origin=1 AND r.kind=2 AND t.kind=1 AND e.verdict=1 AND substr(e.trace,41,32)=b.hash),"
      "(SELECT count(*) FROM pragma_foreign_key_check),"
      "(SELECT count(*) FROM edges x JOIN bindings a ON x.src=a.slot JOIN bindings b ON x.dst=b.slot "
      " WHERE (mask&1)!=0 AND ((a.name='mirror' AND b.name='price') OR (a.name='law' AND b.name='mirror'))),"
      "(SELECT count(*) FROM history h WHERE h.generation=m.generation AND h.root=m.root) "
      "FROM meta m,bindings b WHERE b.name='price'";
  MUST(!sqlite3_prepare_v2(d,query,-1,&st,NULL));
  MUST(sqlite3_step(st)==SQLITE_ROW && sqlite3_column_int(st,0)==generation);
  MUST(sqlite3_column_bytes(st,1)==32 && sqlite3_column_bytes(st,2)==32);
  if (initial) memcpy(price,sqlite3_column_blob(st,2),32);
  MUST((!memcmp(sqlite3_column_blob(st,1),original.root.v,32))==(generation==1));
  MUST((!memcmp(sqlite3_column_blob(st,2),price,32))==(generation==1));
  MUST(sqlite3_column_int(st,3)==3 && !sqlite3_column_int(st,4));
  MUST(sqlite3_column_int(st,5)==2 && sqlite3_column_int(st,6)==1);
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
}

static void during(void *arg, Db *db, int stage) {
  (void)arg;
  phases++;
  visible(reader,1,0);
  visible(other,stage==COMMITTED ? 2 : 1,0);
  if (stage>READY && stage<COMMITTED) {
    MUST(sqlite3_exec(other,"BEGIN IMMEDIATE",NULL,NULL,NULL)==SQLITE_BUSY);
    blocked++;
  }
  if (stage==stopped) {
    faults++;
    refuse(db->k,"TEST_ABORT","injected interruption");
  }
}

static void inspect(const char *file, int expected) {
  sqlite3 *d=open_db(file,SQLITE_OPEN_READONLY);
  visible(d,expected,0);
  MUST(!sqlite3_close(d));
  Report r=execute((Request){.path=file,.verb="verify"},NULL);
  MUST(r.snapshot.gen==expected);
}

static void isolated(void) {
  start();
  reader=open_db(path,SQLITE_OPEN_READONLY);
  other=open_db(path,SQLITE_OPEN_READWRITE);
  sql(reader,"PRAGMA query_only=ON; BEGIN");
  visible(reader,1,1);
  Request bad=update("mismatch");
  bad.text="def price := 20";
  execute(bad,"TYPE_REFL");
  visible(reader,1,0);
  visible(other,1,0);
  Request w=update("second");
  w.observe=during;
  for (stopped=RECORDS_WRITTEN; stopped<=ROOT_WRITTEN; stopped++) {
    execute(w,"TEST_ABORT");
    visible(other,1,0);
  }
  sql(other,"BEGIN IMMEDIATE");
  execute(w,"DB_BUSY");
  sql(other,"ROLLBACK");
  stopped=COMMITTED;
  Report r=execute(w,NULL); /* The COMMIT reply was lost. Resolve by ID. */
  MUST(r.snapshot.gen==2 && faults==7 && phases>=8 && blocked>=6);
  visible(reader,1,0);
  visible(other,2,0);
  inspect(path,2);
  sql(reader,"COMMIT");
  visible(reader,2,0);
  MUST(!sqlite3_close(reader) && !sqlite3_close(other));
  w.observe=NULL;
  execute(w,"DB_TX");
  execute((Request){.path=path,.verb="query",.a="transaction",.b="second"},NULL);
  execute((Request){.path=path,.verb="query",.a="transaction",.b="mismatch"},"DB_UNKNOWN");
}

static void race(void *arg, Db *db, int stage) {
  (void)arg;
  (void)db;
  if (stage==READY) {
    Report r=execute(update("winner"),NULL);
    MUST(r.snapshot.gen==3);
  }
}

static void crash(void *arg, Db *db, int stage) {
  if (stage==*(const int *)arg) {
    if (stage<COMMITTED) MUST(sqlite3_db_cacheflush(db->sql)==SQLITE_OK);
    _exit(50+stage);
  }
}

static void interrupted(void) {
  start();
  sqlite3 *d=open_db(path,SQLITE_OPEN_READONLY);
  visible(d,1,1);
  MUST(!sqlite3_close(d));
  for (int stage=RECORDS_WRITTEN; stage<=COMMITTED; stage++) {
    pid_t child=fork();
    MUST(child>=0);
    if (!child) {
      Request q=update("crashed");
      q.context=&stage;
      q.observe=crash;
      execute(q,NULL);
      _exit(1);
    }
    int status;
    MUST(waitpid(child,&status,0)==child && WIFEXITED(status) && WEXITSTATUS(status)==50+stage);
    inspect(path,stage<COMMITTED ? 1 : 2);
    execute((Request){.path=path,.verb="query",.a="transaction",.b="crashed"},
            stage<COMMITTED ? "DB_UNKNOWN" : NULL);
  }
  MUST(!discard_fixture(path));
}

static void single_file(void) {
  snprintf(exported,sizeof exported,"%s.export",path);
  snprintf(copied,sizeof copied,"%s.copy",path);
  char stale_wal[1200];
  snprintf(stale_wal,sizeof stale_wal,"%s-wal",exported);
  FILE *sw=fopen(stale_wal,"wb");
  MUST(sw && fputs("stale",sw)!=EOF && !fclose(sw));
  Request q={.path=path,.verb="export",.a=exported};
  execute(q,"DB_EXPORT");
  MUST(access(stale_wal,F_OK)==0 && !unlink(stale_wal));
  execute(q,NULL);
  execute(q,"DB_EXPORT");
  const char *suffix[]={"-wal","-shm","-journal"};
  for (int i=0; i<3; i++) {
    char name[1200];
    snprintf(name,sizeof name,"%s%s",exported,suffix[i]);
    MUST(access(name,F_OK)<0 && errno==ENOENT);
  }
  FILE *from=fopen(exported,"rb"), *to=fopen(copied,"wb");
  MUST(from && to);
  unsigned char chunk[8192];
  size_t n;
  while ((n=fread(chunk,1,sizeof chunk,from))) MUST(fwrite(chunk,1,n,to)==n);
  MUST(!ferror(from) && !fclose(from) && !fclose(to));
  inspect(copied,2);
  inspect(exported,2);
  MUST(!unlink(copied) && !unlink(exported));
}

int main(void) {
  sink=tmpfile();
  MUST(sink && library_init(&lib,stderr));
  isolated();
  single_file();
  Request stale=update("stale");
  stale.observe=race;
  execute(stale,"DB_CONFLICT");
  execute((Request){.path=path,.verb="query",.a="transaction",.b="stale"},"DB_UNKNOWN");
  MUST(!discard_fixture(path));
  interrupted();
  library_release(&lib);
  MUST(!fclose(sink));
  printf("isolation: %d boundaries, %d blocked writes, 6 injected rollbacks, stale root, lost reply, 7 process exits, single-file export and copy, zero hybrids\n",phases,blocked);
  return 0;
}
