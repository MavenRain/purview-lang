#ifndef PURVIEW_STORE_H
#define PURVIEW_STORE_H

#include <sqlite3.h>
#include "db/proof.h"

enum { READ_DB, WRITE_DB, CREATE_DB };
enum { MAX_RECORDS=65536, MAX_RECORD_BYTES=64<<20 };
typedef struct { sqlite3_int64 gen; Hash root; } Snapshot;
typedef struct {
  Kernel *k;
  Profile *profile;
  sqlite3 *sql;
  sqlite3_stmt *st;
  size_t records, bytes;
  unsigned long long vm_steps;
} Db;

void db_open(Db *db, const char *path, int mode);
void db_close(Db *db);
void db_rollback(Db *db);
void db_measure(Db *db);
void db_put(Db *db, Record record, int kind, const Hash *type);
Snapshot db_snapshot(Db *db);
void db_sql(Db *db, const char *sql);
sqlite3_int64 db_number(Db *db, const char *sql);
void db_prepare(Db *db, const char *sql);
void db_text(Db *db, int i, const char *s);
void db_blob(Db *db, int i, const void *p, size_t size);
void db_int(Db *db, int i, sqlite3_int64 n);
void db_hash(Db *db, int i, Hash h);
Hash db_column_hash(Db *db, int i);
const char *db_column_text(Db *db, int i, size_t max);
int db_row(Db *db);
void db_end(Db *db);
void db_done(Db *db);
void db_write_one(Db *db);

#endif
