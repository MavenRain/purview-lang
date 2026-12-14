#include <stdlib.h>
#include <string.h>
#include "db/session.h"

static void tx_id(Session *s) {
  const char *tx=s->request->tx;
  if (!tx) {
    Hash h;
    sqlite3_randomness(32,h.v);
    hash_hex(h,s->report->tx);
    return;
  }
  size_t n=strlen(tx);
  if (!n || n>MAX_TX || strspn(tx,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-.")!=n)
    refuse(&s->kernel,"DB_TX","invalid transaction ID");
  memcpy(s->report->tx,tx,n+1);
}

static void run_session(Session *s) {
  Kernel *k=&s->kernel;
  Db *db=&s->db;
  const Request *q=s->request;
  int add=!strcmp(q->verb,"add"), edit=!strcmp(q->verb,"update");
  int rename=!strcmp(q->verb,"rename"), query=!strcmp(q->verb,"query");
  int verify=!strcmp(q->verb,"verify"), exporting=!strcmp(q->verb,"export");
  if (verify || exporting) {
    if (q->argc || q->tx || q->b || (q->a!=NULL)!=exporting)
      refuse(k,"DB_ARGS","expected verify or export DESTINATION");
    db_open(db,q->path,READ_DB);
    db_sql(db,"BEGIN");
    s->report->snapshot=s->base=db_snapshot(db);
    check_prelude(s);
    load_snapshot(s);
    verify_snapshot(s);
    if (exporting) export_snapshot(s);
    db_sql(db,"COMMIT");
    return;
  }
  if (!q->a || (!(add || edit) && (!q->b || q->argc || !(query || rename))) ||
      (query && q->tx) || ((add || edit) && q->b))
    refuse(k,"DB_ARGS","expected add/update FILE, rename FROM TO or query FORM ARG");
  if (!query) tx_id(s);
  db_open(db,q->path,query ? READ_DB : add ? CREATE_DB : WRITE_DB);
  db_sql(db,"BEGIN");
  s->report->snapshot=s->base=db_snapshot(db);
  s->next=s->base;
  s->next.gen++;
  check_prelude(s);
  if (rename) { rename_binding(s); return; }
  if (!query || strcmp(q->a,"transaction")) load_snapshot(s);
  if (query) {
    query_snapshot(s);
    db_sql(db,"COMMIT");
    return;
  }
  db_measure(db);
  db_sql(db,"COMMIT");
  check_candidate(s);
  publish(s);
}

static void diagnostic(Session *s) {
  Kernel *k=&s->kernel;
  Report *r=s->report;
  const char *code=k->diag.set ? k->diag.code : "DB_ERROR";
  snprintf(r->code,sizeof r->code,"%s",code);
  if (s->current<0 || (size_t)s->current>=s->count) {
    snprintf(r->message,sizeof r->message,"%s %s %s",code,k->diag.def,k->diag.msg);
    return;
  }
  int i=s->current;
  char old[65], candidate[65];
  hash_hex(s->old[i],old);
  hash_hex(s->hashes[i],candidate);
  trace_chain(s,i);
  const Term *t=k->site;
  snprintf(r->message,sizeof r->message,
       "%s definition=%s old=%s candidate=%s span=%s:%d:%d-%d:%d rule=%s %s chain=%s",
       code,k->defs[i].name,(size_t)i<s->previous ? old : "new",
       s->slot[i].formed ? candidate : "unavailable",
       k->file,t ? t->line : 1,t ? t->col : 1,t ? t->end_line : 1,t ? t->end_col : 1,
       code,k->diag.msg,s->chain);
}

/* A COMMIT error does not prove that the transaction was rolled back.
   Release this connection and resolve the ID in a new committed view. */
static int resolve_commit(Session *s) {
  jmp_buf failed;
  Kernel *k=&s->kernel;
  k->abort=&failed;
  s->committing=0;
  k->file=s->request->path;
  k->site=NULL;
  k->name=NULL;
  diag_init(&k->diag);
  if (setjmp(failed)) {
    snprintf(s->report->code,sizeof s->report->code,"DB_UNCERTAIN");
    snprintf(s->report->message,sizeof s->report->message,
             "DB_UNCERTAIN query transaction %s before retrying",s->report->tx);
    return 0;
  }
  db_open(&s->db,s->request->path,READ_DB);
  Snapshot found;
  if (!resolve_transaction(s,s->report->tx,&found) || found.gen!=s->next.gen ||
      !hash_equal(found.root,s->next.root)) return 0;
  s->report->snapshot=found;
  s->report->message[0]=s->report->code[0]=0;
  return 1;
}

static int attempt_session(Session *s) {
  jmp_buf failed;
  s->kernel.abort=&failed;
  if (setjmp(failed)) {
    diagnostic(s);
    db_close(&s->db);
    return s->committing && resolve_commit(s);
  }
  run_session(s);
  return 1;
}

int db_execute(Library *lib, const Request *request, Report *report, FILE *out) {
  memset(report,0,sizeof *report);
  Session *s=calloc(1,sizeof *s);
  if (!s) {
    strcpy(report->code,"DB_LIMIT");
    strcpy(report->message,"DB_LIMIT session allocation");
    return 0;
  }
  s->current=-1;
  s->request=request;
  s->report=report;
  s->lib=lib;
  s->out=out;
  s->db=(Db){.k=&s->kernel,.profile=&lib->profile};
  s->kernel.ctx=(Context){.directed=-1};
  s->kernel.file=request->path;
  s->kernel.fuel=4000000;
  arena_init(&s->kernel.arena,(size_t)256<<20);
  int ok=attempt_session(s);
  db_close(&s->db);
  report->stats.ordinary=s->kernel.ordinary;
  report->vm_steps=s->db.vm_steps;
  arena_release(&s->kernel.arena);
  free(s);
  return ok;
}

int database_cli(int argc, char **argv) {
  Request q={.path="purview.db"};
  int i=1;
  while (i+1<argc) {
    if (!strcmp(argv[i],"--db")) q.path=argv[i+1];
    else if (!strcmp(argv[i],"--tx")) q.tx=argv[i+1];
    else break;
    i+=2;
  }
  if (i>=argc || (argc-i<2 && strcmp(argv[i],"verify"))) {
    fputs("usage: langc [--db PATH] [--tx ID] add|update FILE [--test|--contract|--proof NAME]... "
          "| rename OLD NEW | query FORM ARG | verify | export DESTINATION\n",stderr);
    return 2;
  }
  q.verb=argv[i++];
  if (i<argc) q.a=argv[i++];
  if (strcmp(q.verb,"add") && strcmp(q.verb,"update") && i<argc) q.b=argv[i++];
  q.argc=argc-i;
  q.args=(const char **)(argv+i);
  Library lib;
  if (!library_init(&lib,stderr)) return 1;
  Report r;
  int ok=db_execute(&lib,&q,&r,stdout);
  library_release(&lib);
  if (!ok) {
    fprintf(stderr,"langc: %s%s%s\n",r.message,*r.tx ? " tx=" : "",r.tx);
    return 1;
  }
  if (strcmp(q.verb,"query")) {
    Stats a=r.stats;
    char digest[65];
    hash_hex(r.snapshot.root,digest);
    printf("ok generation=%lld root=%s tx=%s ordinary=%u dependent=%u rebindings=%u "
           "replays=%u heads=%u indexes=%u fits=%u tests=%u contracts=%u proofs=%u vm_steps=%llu\n",
           (long long)r.snapshot.gen,digest,r.tx,a.ordinary,a.dependent,a.rebindings,a.replays,
           a.heads,a.indexes,a.fits,a.tests,a.contracts,a.proofs,r.vm_steps);
  }
  if (fflush(stdout) || ferror(stdout)) {
    if (*r.tx) fprintf(stderr,"langc: output error, resolve transaction %s\n",r.tx);
    return 2;
  }
  return 0;
}
