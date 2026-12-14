/* One connection per client, one thread per process. The read and
   write transactions are separate, with a generation check between. */
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include "db/store.h"

enum { APPLICATION=0x50565231, SCHEMA=1 };
static const char schema[]=
  "CREATE TABLE meta(singleton INTEGER PRIMARY KEY CHECK(singleton=1),"
  " schema_id INTEGER NOT NULL CHECK(schema_id=1), rules BLOB NOT NULL, prelude BLOB,"
  " generation INTEGER NOT NULL CHECK(generation>=0),root BLOB NOT NULL CHECK(length(root)=32)) STRICT;"
  "CREATE TABLE records(hash BLOB PRIMARY KEY CHECK(length(hash)=32),"
  " kind INTEGER NOT NULL CHECK(kind BETWEEN 0 AND 2), bytes BLOB NOT NULL,"
  " type_hash BLOB REFERENCES records(hash),"
  " CHECK((kind=2)=(type_hash IS NOT NULL))) STRICT, WITHOUT ROWID;"
  "CREATE INDEX by_type ON records(type_hash);"
  "CREATE TABLE bindings(slot INTEGER PRIMARY KEY, name TEXT UNIQUE NOT NULL,"
  " hash BLOB NOT NULL REFERENCES records(hash), flags INTEGER NOT NULL CHECK(flags BETWEEN 0 AND 7),"
  " origin INTEGER NOT NULL CHECK(origin IN (0,1))) STRICT;"
  "CREATE INDEX by_hash ON bindings(hash);"
  "CREATE TABLE evidence(slot INTEGER PRIMARY KEY REFERENCES bindings(slot),"
  " file TEXT NOT NULL, trace BLOB NOT NULL, verdict INTEGER NOT NULL CHECK(verdict=1)) STRICT;"
  "CREATE TABLE edges(src INTEGER NOT NULL REFERENCES bindings(slot),"
  " dst INTEGER NOT NULL REFERENCES bindings(slot), mask INTEGER NOT NULL CHECK(mask BETWEEN 1 AND 15),"
  " PRIMARY KEY(src,dst),CHECK(src<>dst)) STRICT, WITHOUT ROWID;"
  "CREATE INDEX incoming ON edges(dst,src);"
  "CREATE TABLE history(generation INTEGER PRIMARY KEY, tx TEXT UNIQUE NOT NULL,"
  " root BLOB NOT NULL CHECK(length(root)=32), verb TEXT NOT NULL) STRICT;"
  "PRAGMA user_version=1; PRAGMA application_id=0x50565231;";

static void success(Db *db, int rc) {
  if (rc==SQLITE_OK) return;
  char why[280];
  snprintf(why,sizeof why,"SQLite %d (%d) %.200s",sqlite3_extended_errcode(db->sql),
      sqlite3_system_errno(db->sql),sqlite3_errmsg(db->sql));
  refuse(db->k,(rc&255)==SQLITE_BUSY || (rc&255)==SQLITE_LOCKED ? "DB_BUSY" : "DB_SQL",why);
}

void db_rollback(Db *db) {
  if (!db->sql) return;
  if (db->st) { sqlite3_finalize(db->st); db->st=NULL; }
  if (!sqlite3_get_autocommit(db->sql)) sqlite3_exec(db->sql,"ROLLBACK",NULL,NULL,NULL);
}

void db_close(Db *db) {
  db_rollback(db);
  if (db->sql) sqlite3_close(db->sql);
  db->sql=NULL;
}

void db_sql(Db *db, const char *sql) {
  success(db,sqlite3_exec(db->sql,sql,NULL,NULL,NULL));
}

void db_prepare(Db *db, const char *sql) {
  if (db->st) refuse(db->k,"DB_INTERNAL","unfinished query");
  success(db,sqlite3_prepare_v2(db->sql,sql,-1,&db->st,NULL));
}

void db_int(Db *db, int i, sqlite3_int64 n) {
  success(db,sqlite3_bind_int64(db->st,i,n));
}

void db_text(Db *db, int i, const char *s) {
  success(db,sqlite3_bind_text(db->st,i,s,-1,SQLITE_TRANSIENT));
}

void db_blob(Db *db, int i, const void *p, size_t n) {
  if (n>MAX_RECORD) refuse(db->k,"DB_LIMIT","oversize database field");
  success(db,sqlite3_bind_blob(db->st,i,p,(int)n,SQLITE_TRANSIENT));
}

void db_hash(Db *db, int i, Hash h) { db_blob(db,i,h.v,32); }

Hash db_column_hash(Db *db, int i) {
  Hash h;
  const void *data=sqlite3_column_blob(db->st,i);
  if (!data || sqlite3_column_bytes(db->st,i)!=32)
    refuse(db->k,"DB_INTEGRITY","invalid hash column");
  memcpy(h.v,data,32);
  return h;
}

const char *db_column_text(Db *db, int i, size_t max) {
  const char *s=(const char *)sqlite3_column_text(db->st,i);
  int n=sqlite3_column_bytes(db->st,i);
  if (!s || n<=0 || (size_t)n>max || memchr(s,0,(size_t)n))
    refuse(db->k,"DB_INTEGRITY","invalid text column");
  char *copy=arena_strndup(&db->k->arena,s,(size_t)n);
  if (!copy) refuse(db->k,"DB_LIMIT","database text exceeds arena");
  return copy;
}

int db_row(Db *db) {
  int rc=sqlite3_step(db->st);
  if (rc==SQLITE_ROW) return 1;
  if (rc!=SQLITE_DONE) success(db,rc);
  return 0;
}

void db_end(Db *db) {
  db->vm_steps+=(unsigned)sqlite3_stmt_status(db->st,SQLITE_STMTSTATUS_VM_STEP,0);
  int rc=sqlite3_finalize(db->st);
  db->st=NULL;
  success(db,rc);
}

void db_done(Db *db) {
  if (db_row(db)) refuse(db->k,"DB_INTEGRITY","unexpected result row");
  db_end(db);
}

void db_write_one(Db *db) {
  db_done(db);
  if (sqlite3_changes(db->sql)!=1) refuse(db->k,"DB_CONFLICT","expected one changed row");
}

sqlite3_int64 db_number(Db *db, const char *sql) {
  db_prepare(db,sql);
  if (!db_row(db) || sqlite3_column_type(db->st,0)!=SQLITE_INTEGER)
    refuse(db->k,"DB_INTEGRITY","expected one number");
  sqlite3_int64 v=sqlite3_column_int64(db->st,0);
  db_done(db);
  return v;
}

Snapshot db_snapshot(Db *db) {
  db_prepare(db,"SELECT generation,root,rules,schema_id FROM meta WHERE singleton=1");
  if (!db_row(db) || sqlite3_column_type(db->st,3)!=SQLITE_INTEGER ||
      sqlite3_column_int64(db->st,3)!=SCHEMA ||
      !hash_equal(db_column_hash(db,2),db->profile->rules))
    refuse(db->k,"DB_VERSION","database requires a different kernel or schema");
  Snapshot s={sqlite3_column_int64(db->st,0),db_column_hash(db,1)};
  if (s.gen<0 || s.gen==INT64_MAX) refuse(db->k,"DB_LIMIT","generation out of range");
  db_done(db);
  return s;
}

void db_open(Db *db, const char *path, int mode) {
  if (!path || !*path || !strcmp(path,":memory:")) refuse(db->k,"DB_PATH","expected a database file");
  int flags=mode==READ_DB ? SQLITE_OPEN_READONLY : SQLITE_OPEN_READWRITE;
  if (mode==CREATE_DB) flags|=SQLITE_OPEN_CREATE;
  int rc=sqlite3_open_v2(path,&db->sql,flags,NULL);
  if (rc!=SQLITE_OK) refuse(db->k,"DB_OPEN","cannot open program database");
  sqlite3_limit(db->sql,SQLITE_LIMIT_LENGTH,MAX_RECORD+65536);
  success(db,sqlite3_busy_timeout(db->sql,0));
  db_sql(db,"PRAGMA trusted_schema=OFF; PRAGMA foreign_keys=ON; PRAGMA read_uncommitted=OFF");
  if (db_number(db,"PRAGMA foreign_keys")!=1 || db_number(db,"PRAGMA read_uncommitted")!=0)
    refuse(db->k,"DB_POLICY","foreign keys or isolation unavailable");
  if (mode==READ_DB) db_sql(db,"PRAGMA query_only=ON");
  else if (sqlite3_db_readonly(db->sql,"main")!=0) refuse(db->k,"DB_OPEN","database is read only");
  if (mode==CREATE_DB && db_number(db,"PRAGMA application_id")==0) {
    db_sql(db,"BEGIN IMMEDIATE");
    if (db_number(db,"PRAGMA application_id")==0) {
      if (db_number(db,"PRAGMA user_version") || db_number(db,"SELECT count(*) FROM sqlite_schema"))
        refuse(db->k,"DB_VERSION","refusing a non-Purview file");
      db_sql(db,schema);
      db_prepare(db,"INSERT INTO meta VALUES(1,?1,?2,NULL,0,zeroblob(32))");
      db_int(db,1,SCHEMA);
      db_hash(db,2,db->profile->rules);
      db_write_one(db);
    }
    db_sql(db,"COMMIT");
  }
  if (db_number(db,"PRAGMA application_id")!=APPLICATION ||
      db_number(db,"PRAGMA user_version")!=SCHEMA)
    refuse(db->k,"DB_VERSION","unknown program database");
  (void)db_snapshot(db);
  if (mode!=READ_DB) {
    db_sql(db,"PRAGMA journal_mode=WAL; PRAGMA synchronous=FULL");
    if (db_number(db,"SELECT count(*) FROM pragma_journal_mode WHERE journal_mode='wal'")!=1 ||
        db_number(db,"PRAGMA synchronous")!=2)
      refuse(db->k,"DB_POLICY","WAL and full synchronization required");
  }
}

/* Measure history in the pinned read, before taking the write lock.
   The generation comparison protects these counts during publication. */
void db_measure(Db *db) {
  db_prepare(db,"SELECT count(*),coalesce(sum(length(bytes)),0) FROM records");
  if (!db_row(db)) refuse(db->k,"DB_INTEGRITY","missing record counts");
  sqlite3_int64 count=sqlite3_column_int64(db->st,0), bytes=sqlite3_column_int64(db->st,1);
  if (count<0 || count>MAX_RECORDS || bytes<0 || bytes>MAX_RECORD_BYTES)
    refuse(db->k,"DB_LIMIT","record history exceeds the verification budget");
  db->records=(size_t)count;
  db->bytes=(size_t)bytes;
  db_done(db);
}

/* The caller holds BEGIN IMMEDIATE. Only an exact triple is a hit.
   A conflict on any other constraint is a failure as well. */
void db_put(Db *db, Record r, int kind, const Hash *type) {
  if (sqlite3_get_autocommit(db->sql)) refuse(db->k,"DB_INTERNAL","record outside a transaction");
  db_prepare(db,"SELECT kind,bytes,type_hash FROM records WHERE hash=?1");
  db_hash(db,1,r.hash);
  if (db_row(db)) {
    int length=sqlite3_column_bytes(db->st,1);
    const void *p=sqlite3_column_blob(db->st,1);
    int has_type=sqlite3_column_type(db->st,2)!=SQLITE_NULL;
    if (kind!=sqlite3_column_int(db->st,0) || (size_t)length!=r.len || !p ||
        memcmp(p,r.bytes,r.len) || (type!=NULL)!=has_type ||
        (type && !hash_equal(*type,db_column_hash(db,2))))
      refuse(db->k,"DB_COLLISION","same hash with different bytes, kind or type link");
    db_done(db);
    return;
  }
  db_end(db);
  if (!record_valid(db->profile,r.bytes,r.len) || kind!=r.bytes[9] ||
      (type!=NULL)!=(kind==REC_DEFINITION) || (type && memcmp(type->v,r.bytes+42,32)))
    refuse(db->k,"DB_RECORD","noncanonical record or wrong type link");
  if (db->records>=MAX_RECORDS || r.len>MAX_RECORD_BYTES-db->bytes)
    refuse(db->k,"DB_LIMIT","publication would exceed the record verification budget");
  db_prepare(db,"INSERT INTO records VALUES(?1,?2,?3,?4)");
  db_hash(db,1,r.hash);
  db_int(db,2,kind);
  db_blob(db,3,r.bytes,r.len);
  if (type) db_hash(db,4,*type);
  db_write_one(db);
  db->records++;
  db->bytes+=r.len;
}
