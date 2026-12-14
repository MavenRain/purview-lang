/* Check the guest library through the public transaction engine. The second
   store gets one complete source submission and no replay data from the first. */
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
static Report last;
static char edited[1024], fresh[1024];
static const char *proofs[]={"--proof","units","--proof","fusion","--proof","append",
  "--proof","lookupEntries","--proof","partitionLaw","--proof","accountFields",
  "--proof","action_h","--proof","rowsLookup"};

#define MUST(x) do { if (!(x)) { fprintf(stderr,"views:%d: %s\n%s\n",__LINE__,#x,last.message); exit(1); } } while (0)

static void temporary(char *path) {
  const char *dir=getenv("TMPDIR");
  MUST(snprintf(path,1024,"%s/views.XXXXXXXX",dir ? dir : "/tmp")<1024);
  int fd=mkstemp(path);
  MUST(fd>=0 && !close(fd));
}

static void run(Request q, const char *expected) {
  int ok=db_execute(&lib,&q,&last,stdout);
  MUST(ok==(expected==NULL));
  if (!ok) MUST(!strcmp(last.code,expected));
  printf("views %s %s %s ordinary=%u dependent=%u rebound=%u replay=%u proofs=%u\n",
         q.verb,q.a ? q.a : "-",expected ? expected : "ok",last.stats.ordinary,
         last.stats.dependent,last.stats.rebindings,last.stats.replays,last.stats.proofs);
  fflush(stdout);
}

static void reject(const char *file, const char *id, const char *code) {
  run((Request){.path=edited,.verb="update",.tx=id,.a=file},code);
  run((Request){.path=edited,.verb="query",.a="transaction",.b=id},"DB_UNKNOWN");
}

static size_t read_source(const char *file, char *buf, size_t cap) {
  FILE *f=fopen(file,"rb");
  MUST(f);
  size_t n=fread(buf,1,cap-1,f);
  MUST(feof(f) && !ferror(f) && !fclose(f) && !memchr(buf,0,n));
  buf[n]=0;
  return n;
}

static char *candidate(void) {
  static char source[1024*1024], edit[4096];
  const char *marker="def later :";
  size_t n=read_source("build/views.lang",source,sizeof source);
  size_t m=read_source("test/db/s4/equivalent.lang",edit,sizeof edit);
  char *start=strstr(source,marker);
  MUST(start && !strstr(start+1,marker) && !strncmp(edit,marker,strlen(marker)));
  char *end=strstr(start,"\ndef ");
  MUST(end && n+m<sizeof source);
  memmove(start+m,end,strlen(end)+1);
  memcpy(start,edit,m);
  return source;
}

/* Compare active names, definitions, types, flags and origins regardless of
   generation, transaction IDs, source positions or unreachable history. */
static sqlite3_stmt *bindings(const char *path) {
  sqlite3 *db;
  sqlite3_stmt *s;
  const char *sql="SELECT b.name,b.hash,r.type_hash,b.flags,b.origin FROM bindings b "
                  "JOIN records r ON b.hash=r.hash ORDER BY b.name";
  MUST(sqlite3_open_v2(path,&db,SQLITE_OPEN_READONLY,NULL)==SQLITE_OK);
  MUST(sqlite3_prepare_v2(db,sql,-1,&s,NULL)==SQLITE_OK);
  return s;
}

static void close_reader(sqlite3_stmt *s) {
  sqlite3 *db=sqlite3_db_handle(s);
  MUST(sqlite3_finalize(s)==SQLITE_OK && sqlite3_close(db)==SQLITE_OK);
}

static unsigned compare(void) {
  sqlite3_stmt *a=bindings(edited), *b=bindings(fresh);
  unsigned count=0;
  for (;;) {
    int rc=sqlite3_step(a);
    MUST(rc==sqlite3_step(b));
    if (rc==SQLITE_DONE) break;
    MUST(rc==SQLITE_ROW);
    for (int i=0; i<3; i++) {
      const void *x=sqlite3_column_blob(a,i), *y=sqlite3_column_blob(b,i);
      int n=sqlite3_column_bytes(a,i);
      MUST(x && y && n>0 && n==sqlite3_column_bytes(b,i) && !memcmp(x,y,(size_t)n));
    }
    for (int i=3; i<5; i++) MUST(sqlite3_column_int(a,i)==sqlite3_column_int(b,i));
    if (sqlite3_column_int(a,4)==1) count++;
  }
  close_reader(a);
  close_reader(b);
  return count;
}

int main(void) {
  temporary(edited);
  temporary(fresh);
  MUST(library_init(&lib,stderr));
  Request put={.path=edited,.verb="add",.a="build/views.lang",
               .argc=sizeof proofs/sizeof *proofs,.args=proofs};
  run(put,NULL);
  Snapshot base=last.snapshot;
  unsigned defs=last.stats.ordinary;
  MUST(base.gen==1 && defs>0 && !last.stats.dependent && last.stats.proofs>=8);
  reject("test/db/s4/first.lang","first","TYPE_REFL");
  reject("test/db/s4/mode.lang","mixed","DB_TYPE_CHANGE");
  run((Request){.path=edited,.verb="query",.a="details",.b="fusion"},NULL);
  MUST(last.snapshot.gen==1 && hash_equal(last.snapshot.root,base.root));
  run((Request){.path=edited,.verb="update",.tx="same",.a="test/db/s4/equivalent.lang"},NULL);
  Snapshot changed=last.snapshot;
  Stats reuse=last.stats;
  MUST(changed.gen==2 && !hash_equal(changed.root,base.root));
  MUST(reuse.ordinary==1 && !reuse.dependent && reuse.rebindings && reuse.replays && reuse.proofs);
  run((Request){.path=edited,.verb="verify"},NULL);
  MUST(last.snapshot.gen==2 && hash_equal(changed.root,last.snapshot.root));
  MUST(!last.stats.ordinary && !last.stats.dependent && last.stats.replays);
  library_release(&lib);
  MUST(library_init(&lib,stderr));
  put.path=fresh;
  put.text=candidate();
  run(put,NULL);
  MUST(last.snapshot.gen==1 && last.stats.ordinary==defs && !last.stats.dependent);
  library_release(&lib);
  unsigned matched=compare();
  MUST(matched==defs);
  MUST(!discard_fixture(edited) && !discard_fixture(fresh));
  printf("views: %u fresh definitions matched, 2 rejected updates, %u rebindings, "
         "%u replayed comparisons, zero ordinary dependent rechecks\n",
         matched,reuse.rebindings,reuse.replays);
  return 0;
}
