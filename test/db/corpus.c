/* Exercise every positive S2 check fixture through a closed file.
   Reopen the database with no source text and replay every derivation. */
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
static unsigned programs, definitions, comparisons;
static void one(const char *name) {
  char path[1024], file[256];
  const char *dir=getenv("TMPDIR");
  if (snprintf(path,sizeof path,"%s/corpus.XXXXXXXX",dir ? dir : "/tmp")>=(int)sizeof path) exit(1);
  if (snprintf(file,sizeof file,"test/kernel/%s.lang",name)>=(int)sizeof file) exit(1);
  int fd=mkstemp(path);
  if (fd<0 || close(fd)) exit(1);
  Request put={.path=path,.verb="add",.a=file};
  Request check={.path=path,.verb="verify"};
  Report a,b;
  if (!db_execute(&lib,&put,&a,stdout)) {
    fprintf(stderr,"add %s: %s\n",file,a.message);
    exit(1);
  }
  if (!db_execute(&lib,&check,&b,stdout) || !hash_equal(a.snapshot.root,b.snapshot.root) ||
      a.snapshot.gen!=1 || b.snapshot.gen!=1 || !a.stats.ordinary || b.stats.ordinary) {
    fprintf(stderr,"verify %s: %s\n",file,b.message);
    exit(1);
  }
  if (discard_fixture(path)) exit(1);
  definitions+=a.stats.ordinary;
  comparisons+=b.stats.replays;
  programs++;
  printf("%s checked=%u replayed=%u\n",name,a.stats.ordinary,b.stats.replays);
  fflush(stdout);
}

int main(void) {
  const char *cases[]={"coeq","eta-tube","eta-via","eta-intro","eta-cap","eta-line",
    "eta-arg","schema-transp","eta-cong","eta-neutral","directed-schema","foundations",
    "paths","elab","eta-type","support","glue","ua","action","universe-infer","kan",
    "twisted","mixed","prop","entries","set","substitute","univalence","univalence1",
    "view","words"};
  if (!library_init(&lib,stderr)) return 1;
  for (size_t i=0; i<sizeof cases/sizeof *cases; i++) one(cases[i]);
  printf("corpus: %u S2 files, %u definitions, %u replayed comparisons, zero ordinary rechecks\n",
         programs,definitions,comparisons);
  library_release(&lib);
  return 0;
}
