/* Run the same CLI cases as probe/host.lang, without an installed
   compiler for another language. Execute only the selected local binary. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>
#include "../db/temp.h"

enum { LINE = 4096, OUTPUT = 16384, ARGS = 48 };
static unsigned positive, negative, failures;
static char db[1200], copy[1200];

static int invoke(char **args, char *buf) {
  int fd[2];
  if (pipe(fd) < 0) return -1;
  pid_t pid = fork();
  if (pid == 0) {
    close(fd[0]);
    if (dup2(fd[1],STDOUT_FILENO) < 0 || dup2(fd[1],STDERR_FILENO) < 0) _exit(125);
    close(fd[1]);
    signal(SIGALRM,SIG_DFL);
    alarm(30);
    execv(args[0],args);
    _exit(126);
  }
  close(fd[1]);
  if (pid < 0) { close(fd[0]); return -1; }
  size_t n = 0;
  int bad = 0;
  while (n < OUTPUT-1) {
    ssize_t got = read(fd[0],buf+n,OUTPUT-1-n);
    if (got == 0) break;
    if (got < 0) {
      if (errno == EINTR) continue;
      bad = 1;
      break;
    }
    n += (size_t)got;
  }
  close(fd[0]);
  buf[n] = 0;
  int status;
  pid_t waited;
  do { waited = waitpid(pid,&status,0); } while (waited < 0 && errno == EINTR);
  if (waited != pid || !WIFEXITED(status) || bad || n == OUTPUT-1 || strlen(buf) != n)
    return -1;
  if (n && buf[n-1] == '\n') buf[n-1] = 0;
  return WEXITSTATUS(status);
}

static int matches(int code, int expected, const char *needle, const char *buf) {
  if (code != expected || strstr(buf,"Sanitizer") || strstr(buf,"runtime error:")) return 0;
  return *needle == '=' ? !strcmp(needle+1,buf) : strstr(buf,needle) != NULL;
}

static int run_case(char *line, char *binary) {
  char *label = strtok(line,"|"), *ec = strtok(NULL,"|");
  char *expect = strtok(NULL,"|"), *cmd = strtok(NULL,"|");
  if (!label || !ec || !expect || !cmd || strtok(NULL,"|") ||
      (strcmp(ec,"0") && strcmp(ec,"1") && strcmp(ec,"2"))) return 0;
  char *arg[ARGS], *prog = strtok(cmd," ");
  if (!prog || strcmp(prog,"build/langc")) return 0;
  int n = 1;
  arg[0] = binary;
  for (;;) {
    if (n == ARGS) return 0;
    arg[n] = strtok(NULL," ");
    if (!arg[n]) break;
    if (!strcmp(arg[n],"$DB")) arg[n]=db;
    if (!strcmp(arg[n],"$COPY")) arg[n]=copy;
    if (!*arg[n]) return 0;
    n++;
  }
  char buf[OUTPUT] = {0};
  int want = *ec - '0', got = invoke(arg,buf);
  if (!matches(got,want,expect,buf)) {
    fprintf(stderr,"FAIL %s, expected %d %s, observed %d %s\n",label,want,expect,got,buf);
    failures++;
  } else if (want) negative++;
  else positive++;
  return 1;
}

static int cleanup_db(const char *dir) {
  int bad = 0;
  errno = 0;
  if (discard_fixture(db) && errno != ENOENT) bad = 1;
  errno = 0;
  if (discard_fixture(copy) && errno != ENOENT) bad = 1;
  if (rmdir(dir)) bad = 1;
  return bad;
}

int main(int argc, char **argv) {
  int database = argc >= 3 && !strcmp(argv[2],"--database");
  if (argc < 3 + database || matches(-1,1,"bad","bad") || matches(0,1,"bad","bad") ||
      matches(0,0,"=42","142") || !matches(1,1,"bad","bad value")) return 2;
  char dir[1024];
  if (database) {
    const char *tmp=getenv("TMPDIR");
    if (snprintf(dir,sizeof dir,"%s/dbcli.XXXXXXXX",tmp ? tmp : "/tmp")>=(int)sizeof dir ||
        !mkdtemp(dir)) return 2;
    snprintf(db,sizeof db,"%s/program.db",dir);
    snprintf(copy,sizeof copy,"%s/export.db",dir);
  }
  for (int i = 2+database; i < argc; i++) {
    FILE *f = fopen(argv[i],"r");
    if (!f) { perror(argv[i]); if (database) cleanup_db(dir); return 2; }
    char line[LINE];
    unsigned n = 0;
    while (fgets(line,sizeof line,f)) {
      n++;
      size_t len = strlen(line);
      if (len && line[len-1] == '\n') line[--len] = 0;
      if (!len || len == LINE-1 || !run_case(line,argv[1])) {
        fprintf(stderr,"invalid case at %s:%u\n",argv[i],n);
        fclose(f);
        if (database) cleanup_db(dir);
        return 2;
      }
    }
    int err = ferror(f);
    if (fclose(f) || err || !n) { if (database) cleanup_db(dir); return 2; }
  }
  printf("%s CLI: %u accepted, %u refused as expected, %u failures\n",
         database ? "database" : "kernel",positive,negative,failures);
  int status = failures || !positive || !negative;
  if (database && cleanup_db(dir) && !status) return 2;
  return status;
}
