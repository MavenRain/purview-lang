/* Damage only private fixture copies. A broken dependency or missing
   proof must never cause a fallback to parsing retained declarations. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "db/program.h"
#include "temp.h"

static Library lib;
static char path[1024];
static unsigned refused;
#define MUST(c) do { if (!(c)) { fprintf(stderr,"integrity:%d: %s\n",__LINE__,#c); exit(1); } } while (0)

static void change(const char *sql) {
  sqlite3 *d=NULL;
  MUST(!sqlite3_open_v2(path,&d,SQLITE_OPEN_READWRITE,NULL));
  MUST(!sqlite3_exec(d,sql,NULL,NULL,NULL));
  MUST(sqlite3_changes(d)>0);
  MUST(!sqlite3_close(d));
}

static void rejected(const char *damage, const char *code, unsigned checks) {
  static const char *example="def price := 19\ndef nested := price\ndef law : Path Nat nested 19 := refl";
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/damaged.XXXXXXXX",dir ? dir : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
  Report r;
  Request q={.path=path,.verb="add",.a="before",.text=example};
  MUST(db_execute(&lib,&q,&r,stdout));
  change(damage);
  q=(Request){.path=path,.verb="update",.a="after",.text="def price := natAdd 10 9 fits"};
  int ok=db_execute(&lib,&q,&r,stdout);
  if (ok || strcmp(code,r.code)) fprintf(stderr,"damage=%s expected=%s got=%s\n",damage,code,r.message);
  MUST(!ok && !strcmp(code,r.code) && r.stats.ordinary==checks);
  sqlite3 *d=NULL;
  MUST(!sqlite3_open_v2(path,&d,SQLITE_OPEN_READONLY,NULL));
  sqlite3_stmt *st=NULL;
  MUST(!sqlite3_prepare_v2(d,"SELECT generation,(SELECT count(*) FROM history) FROM meta",-1,&st,NULL));
  MUST(sqlite3_step(st)==SQLITE_ROW && sqlite3_column_int(st,0)==1 && sqlite3_column_int(st,1)==1);
  MUST(!sqlite3_finalize(st) && !sqlite3_close(d));
  MUST(!discard_fixture(path));
  refused++;
}

static void no_change(const char *damage, const char *code) {
  rejected(damage,code,0);
}

static void hash_binding(unsigned char out[32], int slot, const char *name,
                         const unsigned char def[32], unsigned flags,
                         const char *file, const unsigned char seal[32]) {
  unsigned char buf[512];
  size_t n=0, nlen=strlen(name), flen=strlen(file);
  MUST(17+8+8+nlen+32+1+8+flen+32<=sizeof buf);
  memcpy(buf+n,"purview/binding/1",17); n+=17;
  set_word(buf+n,(uint64_t)slot,8); n+=8;
  set_word(buf+n,nlen,8); n+=8;
  memcpy(buf+n,name,nlen); n+=nlen;
  memcpy(buf+n,def,32); n+=32;
  buf[n++]=(unsigned char)flags;
  set_word(buf+n,flen,8); n+=8;
  memcpy(buf+n,file,flen); n+=flen;
  memcpy(buf+n,seal,32); n+=32;
  p2_hash(out,&lib.profile.params,buf,n);
}

static void tampered_unfolds(void) {
  static const char *src=
    "def pick := flagYes\n"
    "def firstPrice := 19\n"
    "def otherPrice := 19\n"
    "def chosen := flagIf pick firstPrice otherPrice\n"
    "def exact : Path Nat chosen 19 := refl\n";
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/unfolds.XXXXXXXX",dir ? dir : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
  Report r;
  MUST(db_execute(&lib,&(Request){.path=path,.verb="add",.a="before",.text=src},&r,stdout));
  sqlite3 *d=NULL;
  sqlite3_stmt *st=NULL;
  MUST(!sqlite3_open_v2(path,&d,SQLITE_OPEN_READWRITE,NULL));
  MUST(!sqlite3_prepare_v2(d,"SELECT b.slot,b.hash,b.flags,e.file,e.trace,"
                             "(SELECT slot FROM bindings WHERE name='firstPrice'),"
                             "(SELECT root FROM meta WHERE singleton=1) "
                             "FROM bindings b JOIN evidence e ON e.slot=b.slot WHERE b.name='exact'",
                           -1,&st,NULL));
  MUST(sqlite3_step(st)==SQLITE_ROW);
  int slot=sqlite3_column_int(st,0), first=sqlite3_column_int(st,5);
  unsigned flags=(unsigned)sqlite3_column_int(st,2);
  unsigned char def[32], root[32];
  memcpy(def,sqlite3_column_blob(st,1),32);
  memcpy(root,sqlite3_column_blob(st,6),32);
  char file[64];
  snprintf(file,sizeof file,"%s",(const char *)sqlite3_column_text(st,3));
  size_t len=(size_t)sqlite3_column_bytes(st,4);
  unsigned char *blob=malloc(len);
  MUST(blob && len>120);
  memcpy(blob,sqlite3_column_blob(st,4),len);
  MUST(!sqlite3_finalize(st));
  unsigned links=(unsigned)get_word(blob+84,4);
  MUST(links>0 && len>=88+(size_t)links*37+32);
  size_t base=len-32-(size_t)links*37;
  int found=-1;
  for (unsigned i=0; i<links; i++) {
    size_t off=base+(size_t)i*37;
    if ((int)get_word(blob+off,4)==first) { found=(int)i; break; }
  }
  MUST(found>=0 && blob[base+(size_t)found*37+4]==UNFOLDS);
  unsigned char old_state[32], new_state[32];
  hash_binding(old_state,slot,"exact",def,flags,file,blob+len-32);
  /* Remove the UNFOLDS-only link and re-seal trace, edges and snapshot roots. */
  size_t cut=base+(size_t)found*37;
  memmove(blob+cut,blob+cut+37,(len-32)-(cut+37));
  len-=37;
  set_word(blob+84,links-1,4);
  p2_hash(blob+len-32,&lib.profile.params,blob,len-32);
  hash_binding(new_state,slot,"exact",def,flags,file,blob+len-32);
  for (int i=0; i<32; i++) root[i]^=old_state[i]^new_state[i];
  MUST(!sqlite3_prepare_v2(d,"UPDATE evidence SET trace=?1 WHERE slot=?2",-1,&st,NULL));
  MUST(!sqlite3_bind_blob(st,1,blob,(int)len,SQLITE_TRANSIENT) && !sqlite3_bind_int(st,2,slot));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_prepare_v2(d,"DELETE FROM edges WHERE src=?1 AND dst=?2",-1,&st,NULL));
  MUST(!sqlite3_bind_int(st,1,slot) && !sqlite3_bind_int(st,2,first));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_prepare_v2(d,"UPDATE meta SET root=?1 WHERE singleton=1",-1,&st,NULL));
  MUST(!sqlite3_bind_blob(st,1,root,32,SQLITE_TRANSIENT));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_prepare_v2(d,"UPDATE history SET root=?1 WHERE generation=1",-1,&st,NULL));
  MUST(!sqlite3_bind_blob(st,1,root,32,SQLITE_TRANSIENT));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_close(d));
  free(blob);
  int ok=db_execute(&lib,&(Request){.path=path,.verb="verify"},&r,stdout);
  MUST(!ok && !strcmp(r.code,"DB_INTEGRITY"));
  MUST(!discard_fixture(path));
  refused++;
}

static void tampered_child_tag(void) {
  static const char *src=
    "def T := Free Flag (fun b => Unit) Nat\n"
    "def l := leaf T 19\n"
    "def law : Path T l (leaf T 19) := refl\n";
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/childtag.XXXXXXXX",dir ? dir : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
  Report r;
  MUST(db_execute(&lib,&(Request){.path=path,.verb="add",.a="before",.text=src},&r,stdout));
  sqlite3 *d=NULL;
  sqlite3_stmt *st=NULL;
  MUST(!sqlite3_open_v2(path,&d,SQLITE_OPEN_READWRITE,NULL));
  MUST(!sqlite3_prepare_v2(d,"SELECT b.slot,b.hash,b.flags,e.file,e.trace,"
                             "(SELECT root FROM meta WHERE singleton=1) "
                             "FROM bindings b JOIN evidence e ON e.slot=b.slot WHERE b.name='law'",
                           -1,&st,NULL));
  MUST(sqlite3_step(st)==SQLITE_ROW);
  int slot=sqlite3_column_int(st,0);
  unsigned flags=(unsigned)sqlite3_column_int(st,2);
  unsigned char def[32], root[32];
  memcpy(def,sqlite3_column_blob(st,1),32);
  memcpy(root,sqlite3_column_blob(st,5),32);
  char file[64];
  snprintf(file,sizeof file,"%s",(const char *)sqlite3_column_text(st,3));
  size_t len=(size_t)sqlite3_column_bytes(st,4);
  unsigned char *blob=malloc(len);
  MUST(blob && len>120);
  memcpy(blob,sqlite3_column_blob(st,4),len);
  MUST(!sqlite3_finalize(st));
  /* Walk the pvtrace1 node table and point LEAF's child 0 at NAT. */
  unsigned nodes=(unsigned)get_word(blob+80,4);
  size_t off=88, leaf_child0=0;
  unsigned nat_id=0;
  for (unsigned i=1; i<=nodes; i++) {
    int tag=(int)get_word(blob+off,2)-1;
    int count=(int)blob[off+2];
    off+=12;
    if (tag==GRAPH) {
      int m=(int)blob[off];
      off+=2+(1u<<m);
    }
    if (tag==NAT && !nat_id) nat_id=i;
    if (tag==LEAF && !leaf_child0) leaf_child0=off;
    off+=(size_t)count*4;
  }
  MUST(nat_id && leaf_child0 && off<len-32);
  unsigned char old_state[32], new_state[32];
  hash_binding(old_state,slot,"law",def,flags,file,blob+len-32);
  set_word(blob+leaf_child0,nat_id,4);
  p2_hash(blob+len-32,&lib.profile.params,blob,len-32);
  hash_binding(new_state,slot,"law",def,flags,file,blob+len-32);
  for (int i=0; i<32; i++) root[i]^=old_state[i]^new_state[i];
  MUST(!sqlite3_prepare_v2(d,"UPDATE evidence SET trace=?1 WHERE slot=?2",-1,&st,NULL));
  MUST(!sqlite3_bind_blob(st,1,blob,(int)len,SQLITE_TRANSIENT) && !sqlite3_bind_int(st,2,slot));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_prepare_v2(d,"UPDATE meta SET root=?1 WHERE singleton=1",-1,&st,NULL));
  MUST(!sqlite3_bind_blob(st,1,root,32,SQLITE_TRANSIENT));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_prepare_v2(d,"UPDATE history SET root=?1 WHERE generation=1",-1,&st,NULL));
  MUST(!sqlite3_bind_blob(st,1,root,32,SQLITE_TRANSIENT));
  MUST(sqlite3_step(st)==SQLITE_DONE && !sqlite3_finalize(st));
  MUST(!sqlite3_close(d));
  free(blob);
  int ok=db_execute(&lib,&(Request){.path=path,.verb="verify"},&r,stdout);
  MUST(!ok && !strcmp(r.code,"DB_EVIDENCE"));
  MUST(!discard_fixture(path));
  refused++;
}

static void schema_constraint(void) {
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,sizeof path,"%s/schema.XXXXXXXX",dir ? dir : "/tmp")<(int)sizeof path);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
  Report r;
  MUST(db_execute(&lib,&(Request){.path=path,.verb="add",.a="before",.text="def price := 19"},&r,stdout));
  sqlite3 *d=NULL;
  MUST(!sqlite3_open_v2(path,&d,SQLITE_OPEN_READWRITE,NULL));
  MUST(sqlite3_exec(d,"UPDATE meta SET schema_id=4294967297",NULL,NULL,NULL)==SQLITE_CONSTRAINT);
  MUST(!sqlite3_close(d));
  MUST(!discard_fixture(path));
}

int main(void) {
  MUST(library_init(&lib,stderr));
  no_change("DELETE FROM evidence WHERE slot=(SELECT max(slot) FROM bindings)","DB_EVIDENCE");
  no_change("UPDATE evidence SET trace=substr(trace,1,length(trace)-1)","DB_EVIDENCE");
  no_change("UPDATE evidence SET trace=zeroblob(length(trace))","DB_EVIDENCE");
  no_change("UPDATE evidence SET trace=(SELECT trace FROM evidence ORDER BY slot LIMIT 1)","DB_EVIDENCE");
  no_change("UPDATE bindings SET flags=0 WHERE name='nested'; UPDATE bindings SET flags=1 WHERE name='nested'","DB_INTEGRITY");
  no_change("DELETE FROM edges WHERE src=(SELECT slot FROM bindings WHERE name='nested')","DB_INTEGRITY");
  no_change("DELETE FROM edges WHERE src=(SELECT slot FROM bindings WHERE name='ua')","DB_INTEGRITY");
  no_change("UPDATE edges SET mask=15 WHERE src=(SELECT slot FROM bindings WHERE name='law')","DB_INTEGRITY");
  no_change("UPDATE records SET bytes=zeroblob(length(bytes)) WHERE hash=(SELECT hash FROM bindings WHERE name='law')","DB_INTEGRITY");
  no_change("UPDATE records SET bytes=zeroblob(length(bytes)) WHERE kind=0","DB_INTEGRITY");
  no_change("UPDATE meta SET rules=zeroblob(32)","DB_VERSION");
  no_change("UPDATE meta SET rules=X'0aa0db2b6ac772b9b8ae57140064d2231111bdd512b23d28e2e5516338b936a5'",
            "DB_VERSION");
  no_change("UPDATE meta SET rules=X'185aaafd9baedec84c358f392ff0359c9f5d9fc9bf52403ee78f168b4e39fec0'",
            "DB_VERSION");
  no_change("UPDATE meta SET rules=X'1e5f33ea8eaf2101036b9e86d419be85de67e3dad1a1a4687b741c7da84a0928'",
            "DB_VERSION");
  no_change("UPDATE meta SET rules=X'2bafe3588760b923c4c49903292ada68cb384605628a025fbac981b958c590a8'",
            "DB_VERSION");
  no_change("UPDATE meta SET prelude=zeroblob(32)","DB_VERSION");
  no_change("PRAGMA ignore_check_constraints=ON; UPDATE meta SET schema_id=4294967297","DB_VERSION");
  no_change("UPDATE history SET root=zeroblob(32)","DB_INTEGRITY");
  schema_constraint();
  tampered_unfolds();
  tampered_child_tag();
  printf("integrity: %u damaged snapshots refused with no checks or publication\n",refused);
  /* Artificial history takes the store just to each verification
     limit. A new record must fail even when the new proof checks. */
  rejected("WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n "
           "WHERE i<65536-(SELECT count(*) FROM records)) "
           "INSERT INTO records SELECT randomblob(32),1,x'00',NULL FROM n","DB_LIMIT",1);
  rejected("WITH RECURSIVE n(i) AS (VALUES(1) UNION ALL SELECT i+1 FROM n WHERE i<7) "
           "INSERT INTO records SELECT randomblob(32),1,zeroblob(8388608),NULL FROM n;"
           "INSERT INTO records SELECT randomblob(32),1,zeroblob(67108864-sum(length(bytes))),NULL "
           "FROM records","DB_LIMIT",1);
  library_release(&lib);
  puts("integrity: count and byte limit crossings rolled back");
  return 0;
}
