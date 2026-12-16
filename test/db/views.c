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
enum { MAX_PROOFS = 12 };
typedef struct {
  const char *name, *source, *marker, *equivalent;
  const char *bad1, *code1, *bad2, *code2;
  const char *proofs[MAX_PROOFS];
} Example;

/* These eight programs share the S4 patch algebra. Exercise the same
   invalid precedence, mode change and equivalent edit in each. */
#define PAGE_PROGRAM(key,a,b,c,d) \
  {key,"build/s8/" key ".lang","def later :","test/db/s4/equivalent.lang", \
   "test/db/s4/first.lang","TYPE_REFL","test/db/s4/mode.lang","DB_TYPE_CHANGE", \
   {a,b,c,d,"fusion","units","append","lookupEntries","partitionLaw","accountFields","action_h","rowsLookup"}}

static const Example examples[]={
  {"views","build/views.lang","def later :","test/db/s4/equivalent.lang",
   "test/db/s4/first.lang","TYPE_REFL","test/db/s4/mode.lang","DB_TYPE_CHANGE",
   {"fusion","units","append","lookupEntries","partitionLaw","accountFields","action_h","rowsLookup"}},
  {"cells","build/cells.lang","def tick :","test/db/s5/tick.lang",
   "test/db/s5/substitute.lang","TYPE_MISMATCH","test/db/s5/response.lang","PATH_BOUNDARY",
   {"tickEntry","subRequest","subAssoc","qRight","qAssoc","coAssoc","qCoAssoc","unfoldStep",
    "mapCellComp","mapDualComp","qMapPoint","qMapBehavior"}},
  {"history","build/history.lang","def useTag :","test/db/s5/tag.lang",
   "test/db/s5/normal.lang","TYPE_REFL","test/db/s5/ignore.lang","TYPE_REFL",
   {"actionComputes","normalTrunc","section","roundtrip","actionFaces","presenceAction",
    "recoverContext","presenceEntryLaw","watchAction","classAction","noFiniteHist","noFullObserver"}},
  {"indexed","build/indexed.lang","def recoverEdit :","test/db/s5/recover.lang",
   "test/db/s5/empty.lang","TYPE_REFL","test/db/s5/put.lang","TYPE_REFL",
   {"actionComputes_h","normalTrunc_h","roundtrip_h","watchAction_h",
    "reflect_h","reflectAt","recoverAct","recoverApply","preserve","reflect","action_h","rowsLookup"}},
  {"roots","build/roots.lang","def effective :","test/db/s7/same.lang",
   "test/db/s7/root.lang","TYPE_REFL","test/db/s7/keep.lang","TYPE_REFL",
   {"erasePublish","publishAgain","rootCong","emptyCommitment","reconstruct","minimal",
    "unchanged","changed","cover","fromSource","convergeAll","changedRows"}},
  {"trie","build/s7/radix.lang","def sameNib :","test/db/s7/same-nib.lang",
   "test/db/s7/digits.lang","TYPE_REFL","test/db/s7/always.lang","TYPE_REFL",
   {"erasePublish","publishAgain","rootCong","emptyRoots","rowsLookup","action_h",
    "readInserted","preserveBranch","canonicalCong","digitsExample","shortPath","internalValue"}},
  PAGE_PROGRAM("verified","rangeAnswerLaw","installRangeChecked","identify","eraseTarget"),
  PAGE_PROGRAM("changes","changeAnswerLaw","changeInstallation","actualPage","installedChange"),
  PAGE_PROGRAM("stability","stableSuffices","stableAt","restoreAt","afterConcurrent"),
  PAGE_PROGRAM("commands","restartLaw","restartFailed","headLaw","decisions"),
  PAGE_PROGRAM("children","twoChildren","childPatch","childAppend","implementations"),
  PAGE_PROGRAM("correspondence","observeLaw","readOneLaw","streamLaw","constructWrongMode"),
  PAGE_PROGRAM("collection","collectionLaw","keepLarge","decodedLaw","continuationLaw"),
  PAGE_PROGRAM("boundaries","boundaryDecisions","accountTerminal","edgeCases","emptyCases")
};
#undef PAGE_PROGRAM
static const Example *example;

#define MUST(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n%s\n",example->name,__LINE__,#x,last.message); exit(1); } } while (0)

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
  printf("%s %s %s %s ordinary=%u dependent=%u rebound=%u replay=%u proofs=%u\n",
         example->name,q.verb,q.a ? q.a : "-",expected ? expected : "ok",last.stats.ordinary,
         last.stats.dependent,last.stats.rebindings,last.stats.replays,last.stats.proofs);
  fflush(stdout);
}

static void reject(const char *file, const char *id, const char *code, Snapshot base) {
  run((Request){.path=edited,.verb="update",.tx=id,.a=file},code);
  run((Request){.path=edited,.verb="query",.a="transaction",.b=id},"DB_UNKNOWN");
  run((Request){.path=edited,.verb="query",.a="details",.b=example->proofs[0]},NULL);
  MUST(last.snapshot.gen==base.gen && hash_equal(last.snapshot.root,base.root));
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
  const char *marker=example->marker;
  size_t n=read_source(example->source,source,sizeof source);
  size_t m=read_source(example->equivalent,edit,sizeof edit);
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

int main(int argc, char **argv) {
  const char *name=argc==1 ? "views" : argv[1];
  for (size_t i=0; i<sizeof examples/sizeof *examples; i++)
    if (!strcmp(name,examples[i].name)) example=&examples[i];
  if (!example || argc>2) return 2;
  const char *proofs[2*MAX_PROOFS];
  unsigned named=0;
  while (named<MAX_PROOFS && example->proofs[named]) {
    proofs[2*named]="--proof";
    proofs[2*named+1]=example->proofs[named];
    named++;
  }
  MUST(named==(!strcmp(name,"views") ? 8 : MAX_PROOFS));
  temporary(edited);
  temporary(fresh);
  MUST(library_init(&lib,stderr));
  Request put={.path=edited,.verb="add",.a=example->source,
               .argc=(int)(2*named),.args=proofs};
  run(put,NULL);
  Snapshot base=last.snapshot;
  unsigned defs=last.stats.ordinary;
  MUST(base.gen==1 && defs>0 && !last.stats.dependent && last.stats.proofs>=named);
  unsigned initial_proofs=last.stats.proofs;
  reject(example->bad1,"first",example->code1,base);
  reject(example->bad2,"mixed",example->code2,base);
  run((Request){.path=edited,.verb="update",.tx="same",.a=example->equivalent},NULL);
  Snapshot changed=last.snapshot;
  Stats reuse=last.stats;
  MUST(changed.gen==2 && !hash_equal(changed.root,base.root));
  MUST(reuse.ordinary==1 && !reuse.dependent && reuse.rebindings && reuse.replays && reuse.proofs);
  library_release(&lib);
  MUST(library_init(&lib,stderr));
  run((Request){.path=edited,.verb="query",.a="transaction",.b="same"},NULL);
  MUST(last.snapshot.gen==2 && hash_equal(changed.root,last.snapshot.root));
  run((Request){.path=edited,.verb="verify"},NULL);
  MUST(last.snapshot.gen==2 && hash_equal(changed.root,last.snapshot.root));
  MUST(!last.stats.ordinary && !last.stats.dependent && last.stats.replays);
  library_release(&lib);
  MUST(library_init(&lib,stderr));
  put.path=fresh;
  put.text=candidate();
  run(put,NULL);
  MUST(last.snapshot.gen==1 && last.stats.ordinary==defs && !last.stats.dependent);
  MUST(last.stats.proofs==initial_proofs);
  library_release(&lib);
  unsigned matched=compare();
  MUST(matched==defs);
  MUST(!discard_fixture(edited) && !discard_fixture(fresh));
  printf("%s: %u fresh definitions matched, 2 rejected updates, %u rebindings, "
         "%u replayed comparisons, zero ordinary dependent rechecks\n",
         example->name,matched,reuse.rebindings,reuse.replays);
  return 0;
}
