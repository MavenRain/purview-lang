/* Only for fresh fixture files owned by these tests, after closing
   every reader and writer. A final read-only opener may leave a WAL
   and shared memory even after a successful checkpoint. */
#ifndef PURVIEW_TEST_TEMP_H
#define PURVIEW_TEST_TEMP_H

#include <errno.h>
#include <stdio.h>
#include <unistd.h>

static int discard_fixture(const char *path) {
  const char *suffix[]={"-shm","-wal","-journal"};
  for (int i=0; i<3; i++) {
    char name[1400];
    if (snprintf(name,sizeof name,"%s%s",path,suffix[i])>=(int)sizeof name) return -1;
    if (unlink(name) && errno!=ENOENT) return -1;
  }
  return unlink(path);
}
#endif
