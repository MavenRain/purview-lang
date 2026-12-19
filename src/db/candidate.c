/* Resolve only submitted declarations. Unchanged definitions enter the
   candidate through their persisted derivation, never through the parser. */
#include <string.h>
#include "db/session.h"

static void submitted(Session *s, DeclList *list) {
  Kernel *k=&s->kernel;
  const Request *q=s->request;
  k->file=q->a;
  if (!*q->a || strlen(q->a)>MAX_FILE) refuse(k,"DB_PATH","source name exceeds limit");
  if (q->text) parse_block(k,list,ORIGIN_PROGRAM,q->text,strlen(q->text));
  else {
    char *text=allocate(k,SOURCE_MAX_BYTES+1);
    FILE *f=fopen(q->a,"rb");
    if (!f) refuse(k,"IO","cannot open submission");
    size_t n=fread(text,1,SOURCE_MAX_BYTES+1,f);
    int failed=ferror(f);
    if (fclose(f) || failed) refuse(k,"IO","cannot read submission");
    parse_block(k,list,ORIGIN_PROGRAM,text,n);
  }
  if (!list->count) refuse(k,"DB_EMPTY","submit at least one definition");
  int add=!strcmp(q->verb,"add");
  for (size_t j=0; j<list->count; j++) {
    Decl d=list->items[j];
    k->name=d.name;
    k->site=d.body ? d.body : d.type;
    int i=resolve(s,d.name);
    if (!valid_name(k,d.name) || (i>=0 && (add || (size_t)i<s->prelude || s->slot[i].order)))
      refuse(k,"REFUSE_NAME","duplicate, reserved or invalid binding");
    if (i<0) {
      if (!add) refuse(k,"DB_UNKNOWN","cannot update an unknown binding");
      if (s->count==MAX_BINDINGS) refuse(k,"DB_LIMIT","too many definitions");
      i=(int)s->count++;
      k->defs[i].name=d.name;
    }
    s->slot[i].order=(int)j+1;
    s->slot[i].file=k->file;
    k->decls.items[i]=d;
  }
  k->decls.count=k->done=s->count;
  if (q->argc<0 || q->argc%2) refuse(k,"DB_ARGS","obligations need a flag and a name");
  for (int j=0; j<q->argc; j+=2) {
    const char *what=q->args[j];
    unsigned flag=!strcmp(what,"--test") ? TEST : !strcmp(what,"--contract") ? CONTRACT :
        !strcmp(what,"--proof") ? PROOF : 0;
    int i=resolve(s,q->args[j+1]);
    if (!flag || i<0 || !s->slot[i].order) refuse(k,"DB_ARGS","invalid obligation or binding");
    s->slot[i].flags|=flag;
  }
  k->site=NULL;
  k->name=NULL;
}

typedef struct Bound Bound;
struct Bound { const char *name; const Bound *prev; };

/* Scheduling only. The kernel still resolves the occurrence and
   rejects forward references. A face word is data, not a name. */
static void schedule(Session *s, int i, const Term *t, const Bound *scope) {
  if (!t) return;
  Kernel *k=&s->kernel;
  enter_kernel(k);
  if (t->kind==TERM_VAR) {
    const Bound *b=scope;
    while (b && (!b->name || strcmp(b->name,t->name))) b=b->prev;
    int j=b ? -1 : resolve(s,t->name);
    if (j>=0) {
      if (s->slot[j].order>=s->slot[i].order) {
        k->site=t;
        refuse(k,"REFUSE_REC","self or forward reference in submission");
      }
      s->slot[i].edges[j]=CALLS;
    }
  } else {
    schedule(s,i,t->left,scope);
    Bound local={t->name,scope};
    int bind=t->kind==TERM_PI || t->kind==TERM_SIGMA || t->kind==TERM_LAM;
    const Term *head=t;
    int n=0;
    while (head->kind==TERM_APP) { n++; head=head->left; }
    int data=head->kind==TERM_VAR && ((n==1 && !strcmp(head->name,"vertex")) ||
        (n==2 && !strcmp(head->name,"dmap")) || (n==3 && !strcmp(head->name,"dtable")));
    if (!data) schedule(s,i,t->right,bind ? &local : scope);
  }
  leave_kernel(k);
}

/* A breadth-first pass over active slots, never historical hashes. */
static void closure(Session *s, int start, int require_update) {
  unsigned char seen[MAX_BINDINGS]={0};
  int todo[MAX_BINDINGS], n=1;
  todo[0]=start;
  seen[start]=1;
  for (int at=0; at<n; at++) {
    int j=todo[at];
    for (size_t i=s->prelude; i<s->previous; i++) {
      Binding *v=&s->slot[i];
      if (seen[i] || !v->old_edges[j]) continue;
      seen[i]=1;
      v->affected=1;
      if (require_update && !v->order) {
        s->change_origin=start+1;
        focus(s,(int)i);
        s->kernel.site=v->proof.step[v->proof.count-1]->site;
        refuse(&s->kernel,"DB_CLOSURE","expected an updated dependent of a changed type, observed an omitted declaration");
      }
      todo[n++]=(int)i;
    }
  }
}

static int predecessor(Session *s, int goal, int *prev, int mask) {
  int todo[MAX_BINDINGS], n=0;
  for (size_t i=0; i<s->count; i++) {
    prev[i]=-2;
    Binding *v=s->slot+i;
    int changed=v->formed && (i>=s->previous || v->type_changed ||
                !hash_equal(s->hashes[i],s->old[i]));
    if (s->change_origin ? (int)i+1==s->change_origin : v->order && changed) {
      prev[i]=-1;
      todo[n++]=(int)i;
    }
  }
  for (int at=0; at<n; at++) {
    int j=todo[at];
    if (j==goal) return 1;
    for (size_t i=s->prelude; i<s->previous; i++) {
      if (prev[i]!=-2 || !(s->slot[i].old_edges[j]&mask)) continue;
      prev[i]=j;
      todo[n++]=(int)i;
    }
  }
  return 0;
}

void trace_chain(Session *s, int target) {
  int prev[MAX_BINDINGS], path[MAX_BINDINGS], n=0;
  if (target<0 || (size_t)target>=s->count) return;
  if (!predecessor(s,target,prev,CALLS)) predecessor(s,target,prev,ALL_EDGES);
  for (int i=target; i>=0; i=prev[i]) path[n++]=i;
  size_t at=0;
  while (n) {
    const char *name=s->kernel.defs[path[--n]].name;
    int len=snprintf(s->chain+at,sizeof s->chain-at,"%s%s",at ? " -> " : "",name);
    if (len<0 || (size_t)len>=sizeof s->chain-at) break;
    at+=(size_t)len;
  }
}

static int pending(Session *s, Binding *v) {
  const unsigned char *edges=v->order ? v->edges : v->old_edges;
  for (size_t i=0; i<s->count; i++)
    if (edges[i] && !s->slot[i].ready) return 1;
  return 0;
}

void check_obligations(Session *s, Binding *v, Judgement j) {
  Kernel *k=&s->kernel;
  Stats *stats=&s->report->stats;
  k->site=v->proof.step[v->proof.count-1]->site;
  N *type=whnf(k,j.ty);
  if (v->flags&(TEST|CONTRACT)) {
    N *result=type->tag==FLAG ? whnf(k,j.x) : NULL;
    if (v->flags&TEST) stats->tests++;
    if (v->flags&CONTRACT) stats->contracts++;
    if (!result || result->tag!=BIT || !result->val)
      refuse(k,v->flags&TEST ? "DB_TEST" : "DB_CONTRACT",
             result && result->tag==BIT ? "expected flagYes, observed flagNo" :
             "expected flagYes, observed a non-boolean or neutral result");
  }
  if (checked_law(k,type)) stats->proofs++;
  else if (v->flags&PROOF)
    refuse(k,"DB_PROOF","expected a Path or arithmetic proof, observed another type");
}

/* Follow the checked telescope under its own dimension assumptions. */
int checked_law(Kernel *k,N *type) {
  Context saved=k->ctx;
  k->computing++;
  while (type->tag==PI) {
    N *dom=type->a[0], *var=type->a[1], *cod=type->a[2];
    int needed=1;
    if (dom->tag==INTERVAL) {
      if (!mentions(k,cod,var)) needed=0;
      else {
        if (k->ctx.paths==P_MAX) break;
        k->ctx.paths++;
      }
    } else if (dom->tag==SHAPE) {
      if (!mentions(k,cod,var)) needed=0;
      else {
        if (k->ctx.directed>=0 && !enter_independent(k,type,NULL,NULL)) break;
        k->ctx.directed=(int)dom->val;
      }
    }
    if (needed) {
      Local *l=allocate(k,sizeof *l);
      *l=(Local){NULL,var,dom,k->ctx.locals,0};
      k->ctx.locals=l;
    }
    type=whnf(k,cod);
  }
  k->computing--;
  k->ctx=saved;
  return type->tag==PATH || type->tag==FIT_ADD || type->tag==FIT_MUL;
}

static void build_one(Session *s, int i) {
  Kernel *k=&s->kernel;
  Binding *v=s->slot+i;
  Stats *stats=&s->report->stats;
  Catalog c={k,s->db.profile,s->hashes,s->count};
  focus(s,i);
  int existed=(size_t)i<s->previous;
  Judgement old=k->defs[i].value;
  if (v->order) {
    if (v->affected) stats->dependent++;
    check_declaration(k,(size_t)i);
    v->proof=collect_proof(k,i);
  } else {
    reuse_steps(k,v->proof);
    stats->rebindings++;
  }
  Judgement j=k->defs[i].value;
  v->type=type_record(&c,j.ty);
  v->def=definition_record(&c,i,v->type.hash);
  s->hashes[i]=v->def.hash;
  v->formed=1;
  if (v->order && existed) {
    Record rebound=type_record(&c,old.ty);
    /* Equal content can belong to independent bindings. Replacing the
       selected alias in a signature also changes the active type. */
    if (rebound.len!=v->type.len || memcmp(rebound.bytes,v->type.bytes,rebound.len) ||
        !same_structure(k,old.ty,j.ty)) {
      v->type_changed=1;
      closure(s,i,1);
    }
  } else if (!v->order) {
    replay(k,v->proof,stats);
  }
  check_obligations(s,v,j);
  v->trace=save_proof(&c,i,v->proof,v->def.hash,v->edges);
  if (existed) combine(&s->next.root,v->state);
  v->state=binding_state(s,i,k->defs[i].name,v->def.hash,v->flags,v->file,
                         v->trace.p+v->trace.n-32);
  combine(&s->next.root,v->state);
  v->ready=1;
}

void check_candidate(Session *s) {
  DeclList list={0};
  submitted(s,&list);
  Kernel *k=&s->kernel;
  if (!s->base.gen) s->next.root=s->lib->stamp;
  for (size_t i=s->prelude; i<s->count; i++) {
    if (!s->slot[i].order) continue;
    focus(s,(int)i);
    schedule(s,(int)i,k->decls.items[i].type,NULL);
    schedule(s,(int)i,k->decls.items[i].body,NULL);
    closure(s,(int)i,0);
  }
  size_t remaining=0;
  for (size_t i=s->prelude; i<s->count; i++) {
    Binding *v=s->slot+i;
    if (!v->order && !v->affected) v->ready=1;
    else remaining++;
  }
  while (remaining) {
    size_t before=remaining;
    for (size_t i=s->prelude; i<s->count; i++) {
      if (s->slot[i].ready || pending(s,s->slot+i)) continue;
      build_one(s,(int)i);
      remaining--;
    }
    if (remaining==before) {
      for (size_t i=s->prelude; i<s->count; i++)
        if (!s->slot[i].ready) { focus(s,(int)i); break; }
      refuse(k,"REFUSE_REC","cycle through retained definitions");
    }
  }
  s->current=-1;
  k->site=NULL;
  k->name=NULL;
  k->file=s->request->path;
}
