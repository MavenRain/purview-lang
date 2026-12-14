/* Exercise the exact SQLite object linked into langc. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "db/store.h"
#include "temp.h"

#define MUST(c) do { if (!(c)) { fprintf(stderr,"store:%d: %s\n",__LINE__,#c); exit(1); } } while (0)

static int collision(Db *db, Record r, int kind, const Hash *t) {
  Kernel *k=db->k;
  jmp_buf failed;
  jmp_buf *outer=k->abort;
  k->abort=&failed;
  if (!setjmp(failed)) {
    db_put(db,r,kind,t);
    k->abort=outer;
    return 0;
  }
  k->abort=outer;
  MUST(k->diag.set && !strcmp(k->diag.code,"DB_COLLISION"));
  diag_init(&k->diag);
  db_rollback(db);
  return 1;
}

static void exercise(Db *db, Profile *p, const char *path) {
  MUST(sqlite3_libversion_number()==3054001 && !strcmp(SQLITE_SOURCE_ID,sqlite3_sourceid()));
  MUST(!sqlite3_threadsafe() && sqlite3_compileoption_used("OMIT_LOAD_EXTENSION"));
  MUST(sqlite3_compileoption_used("DQS=0") && sqlite3_compileoption_used("DEFAULT_MEMSTATUS=0"));
  db_open(db,path,CREATE_DB);
  MUST(db_number(db,"PRAGMA foreign_keys")==1 && db_number(db,"PRAGMA read_uncommitted")==0);
  MUST(db_number(db,"SELECT count(*) FROM pragma_journal_mode WHERE journal_mode='wal'")==1);
  Snapshot root=db_snapshot(db);
  MUST(!root.gen);
  Record r=p->prim[NAT], other=p->prim[FLAG];
  db_sql(db,"BEGIN IMMEDIATE");
  db_put(db,r,REC_PRIMITIVE,NULL);
  db_put(db,r,REC_PRIMITIVE,NULL);
  db_sql(db,"COMMIT");
  db_sql(db,"BEGIN IMMEDIATE");
  db_put(db,other,REC_PRIMITIVE,NULL);
  other.hash=r.hash;
  MUST(collision(db,other,REC_PRIMITIVE,NULL));
  MUST(db_number(db,"SELECT count(*) FROM records")==1);
  db_sql(db,"BEGIN IMMEDIATE");
  MUST(collision(db,r,REC_TYPE,NULL));
  db_sql(db,"BEGIN IMMEDIATE");
  MUST(collision(db,r,REC_PRIMITIVE,&r.hash));
  MUST(!db_snapshot(db).gen);
  db_close(db);

  db_open(db,path,READ_DB);
  MUST(db_number(db,"PRAGMA query_only")==1 && sqlite3_db_readonly(db->sql,"main")==1);
  MUST(sqlite3_exec(db->sql,"UPDATE meta SET generation=99",NULL,NULL,NULL)==SQLITE_READONLY);
  MUST(!db_snapshot(db).gen);
  db_close(db);
  printf("store: SQLite %s, WAL, query-only, 3 collision rollbacks and reopen passed\n",
         sqlite3_libversion());
}

int main(void) {
  char path[1024];
  const char *tmp=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/store.XXXXXXXX",tmp ? tmp : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && close(fd)==0);
  Kernel k={0};
  Profile p;
  Db db={.k=&k,.profile=&p};
  k.file=path;
  k.fuel=4000000;
  arena_init(&k.arena,(size_t)256<<20);
  jmp_buf f;
  k.abort=&f;
  if (setjmp(f)) { diag_print(&k.diag,stderr); return 1; }
  init_profile(&k,&p);
  exercise(&db,&p,path);
  arena_release(&k.arena);
  MUST(!discard_fixture(path));
  return 0;
}
