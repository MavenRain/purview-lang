/* Run the entire external engine in preflight. A process exit, exception,
   allocation failure, incomplete answer or disagreement cannot cross the
   admission point. This is a CLI adapter for a trusted local Node binary. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "kernel/profile.h"
#include "target/js.h"

/* Both pipe readers are nonblocking. At most len+1 reply bytes and
   one diagnostic byte can cross into the parent. Require two EOFs. */
static int collect(pid_t pid,int out,int err,uint8_t *buf,size_t len) {
  const struct timespec tick={0,10000000};
  size_t n=0;
  int done=0,closed=0,quiet=0;
  for (unsigned idle=0;idle<2000;) {
    if (!done) {
      int status;
      pid_t r=waitpid(pid,&status,WNOHANG);
      if (r<0 && errno!=EINTR) return 0;
      if (r==pid) {
        if (!WIFEXITED(status) || WEXITSTATUS(status)) return 0;
        done=1;
      }
    }
    if (!quiet) {
      uint8_t diagnostic;
      ssize_t r=read(err,&diagnostic,1);
      if (r>0 || (r<0 && errno!=EAGAIN && errno!=EINTR)) break;
      quiet=r==0;
    }
    if (!closed) {
      ssize_t r=read(out,buf+n,len+1-n);
      if (r<0 && errno!=EAGAIN && errno!=EINTR) break;
      if (r>0) {
        n+=(size_t)r;
        if (n>len) break;
        continue;
      }
      closed=r==0;
    }
    if (done && closed && quiet) return n==len && !memcmp(buf,"PV9\1",4);
    idle++;
    (void)nanosleep(&tick,NULL);
  }
  if (!done) {
    (void)kill(pid,SIGKILL);
    while (waitpid(pid,NULL,0)<0 && errno==EINTR) {}
  }
  return 0;
}

static int engine(int in,int out[2],int err[2],pid_t *pid) {
  if (out[0]<=2 || out[1]<=2 || err[0]<=2 || err[1]<=2 ||
      fcntl(out[0],F_SETFL,O_NONBLOCK)<0 || fcntl(err[0],F_SETFL,O_NONBLOCK)<0)
    return 0;
  posix_spawn_file_actions_t actions;
  if (posix_spawn_file_actions_init(&actions)) return 0;
  char *args[]={"node","--input-type=module","--no-addons","--max-old-space-size=128",
                "--disallow-code-generation-from-strings","-",NULL};
  char *env[]={NULL};
  int bad=posix_spawn_file_actions_adddup2(&actions,in,0) ||
          posix_spawn_file_actions_adddup2(&actions,out[1],1) ||
          posix_spawn_file_actions_adddup2(&actions,err[1],2) ||
          posix_spawn_file_actions_addclose(&actions,in) ||
          posix_spawn_file_actions_addclose(&actions,out[0]) ||
          posix_spawn_file_actions_addclose(&actions,out[1]) ||
          posix_spawn_file_actions_addclose(&actions,err[0]) ||
          posix_spawn_file_actions_addclose(&actions,err[1]) ||
          posix_spawnp(pid,args[0],&actions,NULL,args,env);
  posix_spawn_file_actions_destroy(&actions);
  return !bad;
}

static int host(int in,uint8_t *buf,size_t len) {
  int out[2],err[2];
  if (in<=2 || !getenv("PATH") || !*getenv("PATH") || pipe(out)) return 0;
  if (pipe(err)) { close(out[0]); close(out[1]); return 0; }
  pid_t pid;
  int started=engine(in,out,err,&pid);
  close(out[1]);
  close(err[1]);
  int ok=started && collect(pid,out[0],err[0],buf,len);
  close(out[0]);
  close(err[0]);
  return ok;
}

/* Only certified bytes and hex digits reach the child. Never reopen a
   supplied pathname, evaluate a supplied string or inherit Node options. */
static int prepare(FILE *f,const Js *j,const uint8_t *input,size_t n) {
  if (fwrite(j->source,1,j->len,f)!=j->len || fputs(
      "if (process.version !== 'v23.10.0') process.exit(1);\n"
      "const request = unpack('",f)<0) return 0;
  for (size_t i=0;i<n;i++) if (fprintf(f,"%02x",(unsigned)input[i])!=2) return 0;
  return fputs("', 2);\n"
               "const reply = new Uint8Array(outputMax + 4);\n"
               "reply[0] = 80; reply[1] = 86; reply[2] = 57; reply[3] = 1;\n"
               "const written = run(request, reply.subarray(4), steps, frames, stack, bytes);\n"
               "if (!Number.isSafeInteger(written) || written < 1 || written > outputMax)\n"
               "  process.exit(1);\n"
               "process.stdout.write(reply.subarray(0, written + 4));\n",f)>=0 &&
         !fflush(f) && !fseek(f,0,SEEK_SET);
}

static int preflight(const Js *j,const uint8_t *input,size_t n,uint8_t *buf,size_t len) {
  FILE *in=tmpfile();
  if (!in) return 0;
  int ok=prepare(in,j,input,n) && host(fileno(in),buf,len+4);
  if (fclose(in)) ok=0;
  return ok;
}

static size_t reference(Kernel *k,const Js *j,const uint8_t *in,size_t n,uint8_t *want) {
  if (j->scalar) {
    Frame *f=allocate(k,sizeof *f);
    const char *e=ir_run(j->scalar,&j->scalar->cost,f,sizeof *f,in,n);
    if (e) refuse(k,e,"JS scalar input refused");
    memcpy(want,f->output,f->written);
    return f->written;
  }
  size_t len;
  void *space=allocate(k,BYTE_IR_SPACE);
  const char *e=byte_ir_run(j->packet,&j->packet->cost,space,BYTE_IR_SPACE,
                            in,n,want,BYTE_OUT,&len);
  if (e) refuse(k,e,"JS byte input refused");
  unsigned count=byte_execute(j->machine,in,(unsigned)n);
  if (!count) refuse(k,"REFUSE_BOUND","primitive preflight refused");
  if (count!=len || memcmp(want,j->machine->page+BYTE_RESULT,len))
    refuse(k,"REFUSE_MODULE","primitive and IR disagree");
  return len;
}

void js_run(Kernel *k,const Js *j,const Budget *given,const uint8_t *input,size_t n) {
  const char *e=reserve_budget(&j->cost,given);
  if (e) refuse(k,e,"JS allowance refused");
  if (!input || n>j->input) refuse(k,"REFUSE_ENCODING","JS input too large");
  uint8_t *expected=allocate(k,j->output);
  uint8_t *received=allocate(k,j->output+5);
  uint8_t *output=allocate(k,j->output);
  size_t len=reference(k,j,input,n,expected);
  if (!len || len>j->output) refuse(k,"REFUSE_MODULE","invalid IR answer");
  if (!preflight(j,input,n,received,len)) refuse(k,"REFUSE_HOST","JS host unavailable or failed");
  if (memcmp(expected,received+4,len)) refuse(k,"REFUSE_MODULE","JS and IR disagree");

  /* Touch every destination byte before entry. At entry all JS work is
     complete. No engine, allocator, helper or I/O in the delivery loop. */
  volatile uint8_t *dst=output;
  for (unsigned i=0;i<j->output;i++) dst[i]=0;
  /* Entry. */
  for (size_t i=0;i<len;i++) dst[i]=received[i+4];
  /* End of execution. */
  print_hex(output,len);
}
