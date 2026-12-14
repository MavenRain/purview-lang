/* Verify a pinned snapshot, including objects retained only by history.
   Export uses SQLite's backup API so a live WAL cannot be left behind. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "db/session.h"

typedef struct { size_t n; Hash *h; } Definitions;

static int known(void *context, const unsigned char *hash) {
  Definitions *d=context;
  size_t lo=0, hi=d->n;
  while (lo<hi) {
    size_t mid=lo+(hi-lo)/2;
    int cmp=memcmp(hash,d->h[mid].v,32);
    if (!cmp) return 1;
    if (cmp<0) hi=mid;
    else lo=mid+1;
  }
  return 0;
}

static void valid(Session *s, int ok) {
  if (!ok) refuse(&s->kernel,"DB_INTEGRITY","inconsistent program database");
}

static void records(Session *s) {
  Db *db=&s->db;
  sqlite3_int64 total=db_number(db,"SELECT count(*) FROM records");
  if (total<0 || total>MAX_RECORDS) refuse(db->k,"DB_LIMIT","record verification limit");
  Definitions defs={0,allocate(db->k,((size_t)total+1)*sizeof(Hash))};
  db_prepare(db,"SELECT hash FROM records WHERE kind=2 ORDER BY hash");
  while (db_row(db)) {
    valid(s,defs.n<(size_t)total);
    defs.h[defs.n++]=db_column_hash(db,0);
  }
  db_end(db);
  for (size_t i=0; i<s->prelude; i++) valid(s,known(&defs,s->lib->defs[i].hash.v));
  unsigned seen[TAG_COUNT]={0};
  db_prepare(db,"SELECT d.hash,d.kind,d.bytes,d.type_hash,t.kind FROM records d "
                "LEFT JOIN records t ON d.type_hash=t.hash");
  size_t budget=MAX_RECORD_BYTES;
  while (db_row(db)) {
    Hash h=db_column_hash(db,0);
    int kind=sqlite3_column_int(db->st,1);
    const unsigned char *p=sqlite3_column_blob(db->st,2);
    size_t n=(size_t)sqlite3_column_bytes(db->st,2);
    if (n>budget) refuse(db->k,"DB_LIMIT","record byte verification limit");
    budget-=n;
    valid(s,validate_links(db->profile,p,n,known,&defs) && p[9]==kind);
    if (kind==REC_PRIMITIVE) seen[get_word(p+42,2)-1]++;
    if (kind==REC_DEFINITION) {
      Hash type=db_column_hash(db,3);
      valid(s,sqlite3_column_int(db->st,4)==REC_TYPE && !memcmp(p+42,type.v,32));
    } else valid(s,sqlite3_column_type(db->st,3)==SQLITE_NULL);
    /* Active and library records were regenerated and compared byte
       for byte by load_snapshot in this very read transaction. */
    int checked=kind==REC_PRIMITIVE;
    for (size_t i=0; !checked && i<s->count; i++) {
      Hash type=i<s->prelude ? s->lib->types[i].hash : s->slot[i].type.hash;
      checked=hash_equal(h,s->hashes[i]) || hash_equal(h,type);
    }
    if (!checked) {
      Hash expected;
      p2_hash(expected.v,&db->profile->params,p,n);
      valid(s,hash_equal(h,expected));
    }
  }
  db_end(db);
  for (int i=0; i<TAG_COUNT; i++) valid(s,seen[i]==1);
}

static void check_graph(Session *s) {
  size_t left=s->count-s->prelude;
  while (left) {
    size_t before=left;
    for (size_t i=s->prelude; i<s->count; i++) {
      Binding *v=&s->slot[i];
      if (v->ready) continue;
      size_t j=0;
      while (j<s->count && (!v->old_edges[j] || s->slot[j].ready)) j++;
      if (j<s->count) continue;
      v->ready=1;
      left--;
    }
    valid(s,left<before);
  }
  for (size_t i=s->prelude; i<s->count; i++) {
    focus(s,(int)i);
    Binding *v=s->slot+i;
    replay(&s->kernel,v->proof,&s->report->stats);
    check_obligations(s,v,s->kernel.defs[i].value);
    unsigned char unfolds[MAX_BINDINGS]={0};
    for (Event *e=s->kernel.trace; e; e=e->prev)
      if (e->owner==i && !e->speculative && e->kind==EV_STEP && e->a->tag==REF) {
        valid(s,e->a->val<s->count && e->a->val!=i);
        unfolds[e->a->val]=UNFOLDS;
      }
    for (size_t j=0; j<s->count; j++)
      valid(s,(v->old_edges[j]&UNFOLDS)==unfolds[j]);
  }
  s->current=-1;
  s->kernel.site=NULL;
  s->kernel.name=NULL;
  s->kernel.file=s->request->path;
}

void verify_snapshot(Session *s) {
  Db *db=&s->db;
  if (!s->base.gen) refuse(db->k,"DB_EMPTY","no published generation");
  valid(s,db_number(db,"SELECT count(*) FROM pragma_foreign_key_check")==0);
  valid(s,db_number(db,"SELECT count(*) FROM pragma_integrity_check WHERE integrity_check!='ok'")==0);
  valid(s,db_number(db,"SELECT count(*) FROM sqlite_schema WHERE type='index' AND name IN "
                       "('by_type','by_hash','incoming')")==3);
  valid(s,db_number(db,"SELECT count(*) FROM history")==s->base.gen);
  valid(s,db_number(db,"SELECT min(generation) FROM history")==1);
  valid(s,db_number(db,"SELECT max(generation) FROM history")==s->base.gen);
  valid(s,db_number(db,"SELECT count(*) FROM evidence")== (sqlite3_int64)(s->count-s->prelude));
  records(s);
  check_graph(s);
}

static int backup(Db *db, const char *path) {
  sqlite3 *out=NULL;
  int ok=sqlite3_open_v2(path,&out,SQLITE_OPEN_READWRITE,NULL)==SQLITE_OK;
  if (ok) {
    sqlite3_backup *copy=sqlite3_backup_init(out,"main",db->sql,"main");
    ok=copy!=NULL;
    if (copy) {
      int rc=sqlite3_backup_step(copy,-1);
      ok=sqlite3_backup_finish(copy)==SQLITE_OK && rc==SQLITE_DONE;
    }
  }
  if (ok) {
    sqlite3_stmt *st=NULL;
    ok=sqlite3_prepare_v2(out,"PRAGMA journal_mode=DELETE",-1,&st,NULL)==SQLITE_OK &&
       sqlite3_step(st)==SQLITE_ROW && sqlite3_column_text(st,0) &&
       !strcmp((const char *)sqlite3_column_text(st,0),"delete") && sqlite3_step(st)==SQLITE_DONE;
    if (sqlite3_finalize(st)!=SQLITE_OK) ok=0;
  }
  if (sqlite3_close(out)!=SQLITE_OK) ok=0;
  return ok;
}

static char *sidecar_path(Kernel *k, const char *path, const char *suffix) {
  size_t plen=strlen(path), slen=strlen(suffix);
  char *buf=allocate(k,plen+slen+1);
  memcpy(buf,path,plen);
  memcpy(buf+plen,suffix,slen+1);
  return buf;
}

void export_snapshot(Session *s) {
  static const char *const suffixes[]={"-wal","-shm","-journal"};
  const char *path=s->request->a;
  char *sides[3];
  for (int i=0; i<3; i++) {
    struct stat st;
    sides[i]=sidecar_path(&s->kernel,path,suffixes[i]);
    if (!lstat(sides[i],&st) || errno!=ENOENT)
      refuse(&s->kernel,"DB_EXPORT","export requires a new destination");
  }
  int fd=open(path,O_CREAT|O_EXCL|O_RDWR,0600);
  if (fd<0) refuse(&s->kernel,"DB_EXPORT","export requires a new destination");
  if (close(fd) || !backup(&s->db,path)) {
    unlink(path);
    for (int i=0; i<3; i++) unlink(sides[i]);
    refuse(&s->kernel,"DB_EXPORT","could not settle the exported database");
  }
}
