/* An isolated SQLite feasibility check. Run in a fresh directory. */
#include "models.h"
#include <fcntl.h>
#include <sqlite3.h>
#include <unistd.h>

static int exercise(const char *path);

int main(int argc, char **argv) {
  CHECK(argc == 2);
  CHECK(exercise(argv[1]) == 2);
  printf("SQLite %s: readers kept one generation, rollback and reopen passed\n",
         sqlite3_libversion());
  return 0;
}

static void exec_ok(sqlite3 *db, const char *sql) {
  if (sqlite3_exec(db,sql,NULL,NULL,NULL) != SQLITE_OK) {
    fprintf(stderr, "%s: %s (sqlite=%d errno=%d)\n", sql, sqlite3_errmsg(db),
            sqlite3_extended_errcode(db), sqlite3_system_errno(db));
    exit(1);
  }
}

static int number(sqlite3 *db, const char *sql) {
  sqlite3_stmt *stmt = NULL;
  CHECK(sqlite3_prepare_v2(db,sql,-1,&stmt,NULL) == SQLITE_OK);
  CHECK(sqlite3_step(stmt) == SQLITE_ROW);
  int value = sqlite3_column_int(stmt,0);
  CHECK(sqlite3_step(stmt) == SQLITE_DONE);
  CHECK(sqlite3_finalize(stmt) == SQLITE_OK);
  return value;
}

static sqlite3 *connection(const char *path, int mode) {
  sqlite3 *db = NULL;
  CHECK(sqlite3_open_v2(path,&db,mode,NULL) == SQLITE_OK);
  CHECK(sqlite3_db_readonly(db,"main") == (mode == SQLITE_OPEN_READONLY));
  CHECK(sqlite3_busy_timeout(db,0) == SQLITE_OK);
  CHECK(number(db,"PRAGMA read_uncommitted") == 0);
  return db;
}

static int generation(sqlite3 *db) {
  return number(db,"SELECT h.g FROM head h JOIN names n USING(g) "
                   "JOIN defs d USING(g) JOIN callers c USING(g) "
                   "WHERE n.ref=d.id AND d.id=c.ref AND d.checked=1");
}

static void candidate(sqlite3 *w) {
  exec_ok(w,"BEGIN IMMEDIATE");
  exec_ok(w,"INSERT INTO defs VALUES(2,202,0)");
  exec_ok(w,"UPDATE names SET g=2,ref=202");
  exec_ok(w,"UPDATE callers SET g=2,ref=202");
  exec_ok(w,"UPDATE head SET g=2 WHERE g=1");
  CHECK(sqlite3_changes(w) == 1);
}

static int exercise(const char *path) {
  int fd = open(path,O_RDWR | O_CREAT | O_EXCL,0600);
  CHECK(fd >= 0 && close(fd) == 0);
  sqlite3 *w = connection(path,SQLITE_OPEN_READWRITE);
  exec_ok(w,"PRAGMA journal_mode=DELETE");
  CHECK(number(w,"SELECT count(*) FROM pragma_journal_mode WHERE journal_mode='delete'") == 1);
  exec_ok(w,"BEGIN IMMEDIATE");
  exec_ok(w,"CREATE TABLE head(g INTEGER PRIMARY KEY)");
  exec_ok(w,"CREATE TABLE defs(g INTEGER PRIMARY KEY,id INTEGER,checked INTEGER)");
  exec_ok(w,"CREATE TABLE names(g INTEGER,ref INTEGER)");
  exec_ok(w,"CREATE TABLE callers(g INTEGER,ref INTEGER)");
  exec_ok(w,"INSERT INTO head VALUES(1)");
  exec_ok(w,"INSERT INTO defs VALUES(1,101,1)");
  exec_ok(w,"INSERT INTO names VALUES(1,101)");
  exec_ok(w,"INSERT INTO callers VALUES(1,101)");
  exec_ok(w,"COMMIT");

  /* Compare live file modes without changing the visibility checks. */
#ifdef MIXED_READER
  sqlite3 *r = connection(path,SQLITE_OPEN_READONLY);
#else
  sqlite3 *r = connection(path,SQLITE_OPEN_READWRITE);
#endif
  exec_ok(r,"PRAGMA query_only=ON");
  CHECK(number(r,"PRAGMA query_only") == 1);
  CHECK(sqlite3_exec(r,"UPDATE head SET g=9",NULL,NULL,NULL) == SQLITE_READONLY);
  sqlite3 *other = connection(path,SQLITE_OPEN_READWRITE);
  exec_ok(r,"BEGIN");
  CHECK(generation(r) == 1);
  puts("reader pinned generation 1");
  candidate(w);
  CHECK(sqlite3_exec(other,"BEGIN IMMEDIATE",NULL,NULL,NULL) == SQLITE_BUSY);
  CHECK(generation(r) == 1 && generation(other) == 1);
  exec_ok(w,"ROLLBACK");
  CHECK(generation(w) == 1 && number(w,"SELECT count(*) FROM defs") == 1);
  puts("rollback preserved generation 1");

  candidate(w);
  exec_ok(w,"UPDATE defs SET checked=1 WHERE g=2");
  CHECK(generation(w) == 2 && generation(other) == 1);
  CHECK(sqlite3_exec(w,"COMMIT",NULL,NULL,NULL) == SQLITE_BUSY);
  CHECK(generation(r) == 1);
  exec_ok(r,"COMMIT");
  exec_ok(w,"COMMIT");
  CHECK(generation(r) == 2 && generation(other) == 2);
  puts("both readers observed generation 2");
  exec_ok(other,"BEGIN IMMEDIATE");
  exec_ok(other,"UPDATE head SET g=3 WHERE g=1");
  CHECK(sqlite3_changes(other) == 0);
  exec_ok(other,"ROLLBACK");
  CHECK(sqlite3_close(other) == SQLITE_OK);
  CHECK(sqlite3_close(w) == SQLITE_OK);
  CHECK(sqlite3_close(r) == SQLITE_OK);

  r = connection(path,SQLITE_OPEN_READONLY);
  CHECK(number(r,"SELECT count(*) FROM defs WHERE checked=1") == 2);
  int last = generation(r);
  CHECK(sqlite3_close(r) == SQLITE_OK);
  return last;
}
