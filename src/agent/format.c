/* Canonical source keeps explicit and inferred declarations distinct.
   Expanding an inference to an annotation would change S3 evidence. */
#include <stdlib.h>
#include <string.h>
#include "front/front.h"
#include "agent/agent.h"
#include "agent/rpc.h"

typedef struct {
  Kernel *k;
  char *s;
  size_t n;
  const N *scope[MAX_DEPTH];
} Printer;

static void emit(Printer *p,const char *s) {
  size_t len=strlen(s);
  if (len>SOURCE_MAX_BYTES-p->n)
    refuse(p->k,"FMT_LIMIT","canonical source exceeds 1 MiB");
  memcpy(p->s+p->n,s,len);
  p->n+=len;
}
static void decimal(Printer *p,uint64_t n) {
  char word[32];
  snprintf(word,sizeof word,"%llu",(unsigned long long)n);
  emit(p,word);
}

/* Local indices in the inferred type are outside the identifier alphabet.
   Include graph vertices, direction flags and all children of core terms. */
static void resolved(Printer *p,const N *x,unsigned depth,unsigned locals) {
  if (depth>=MAX_DEPTH) refuse(p->k,"FMT_LIMIT","inferred type nesting limit");
  int op=x->tag;
  if (op<=DVAR) {
    while (locals && p->scope[locals-1]!=x) locals--;
    if (!locals) refuse(p->k,"FMT_SCOPE","free local in inferred type");
    emit(p,"$"); decimal(p,locals);
  } else if (op==REF) emit(p,p->k->defs[x->val].name);
  else if (op==NUM || op==FIN_LIT) decimal(p,x->val);
  else if (op==BIT) emit(p,x->val ? "flagYes" : "flagNo");
  else if (op==END) emit(p,x->val ? "i1" : "i0");
  else if (op==SHAPE || op==UNIV) {
    emit(p,tag_name(op)); emit(p," "); decimal(p,x->val);
  } else if (op==PI || op==SIG || op==LAM || op==ABS) {
    emit(p,op==PI || op==SIG ? "(($" : "(fun ($");
    decimal(p,locals+1);
    emit(p," : "); resolved(p,x->a[0],depth+1,locals);
    emit(p,op==PI ? ") -> " : op==SIG ? ") * " : ") => ");
    p->scope[locals]=x->a[1];
    resolved(p,x->a[2],depth+1,locals+1);
    emit(p,")");
  } else {
    int paren=x->count || op==GRAPH;
    if (paren) emit(p,"(");
    if (op!=APP) emit(p,tag_name(op));
    if ((op==HCOMP || op==TRANSP) && x->val) emit(p,"Back");
    if (op==GRAPH) {
      emit(p," "); decimal(p,x->map->src);
      emit(p," "); decimal(p,x->map->dst);
      for (int i=0;i<(1<<x->map->src);i++) {
        emit(p," "); decimal(p,x->map->v[i]);
      }
    }
    for (int i=0;i<x->count;i++) {
      if (i || op!=APP) emit(p," ");
      resolved(p,x->a[i],depth+1,locals);
    }
    if (op==D0 || op==D1) { emit(p," "); decimal(p,x->val); }
    if (paren) emit(p,")");
  }
}

enum { BINDER, JOIN_PREC, MEET_PREC, AT_PREC, APPLY, ATOM };
static void term(Printer *p,const Term *t,int context,unsigned depth) {
  if (depth>2*MAX_DEPTH) refuse(p->k,"FMT_LIMIT","source nesting limit");
  const char *symbol=NULL;
  int prec=ATOM;
  if (t->kind==TERM_APP) {
    prec=APPLY;
    const Term *left=t->left;
    if (left->kind==TERM_APP && left->left->kind==TERM_VAR) {
      const char *s=left->left->name;
      if (!strcmp(s,"$at")) { prec=AT_PREC; symbol=" @ "; }
      if (!strcmp(s,"$meet")) { prec=MEET_PREC; symbol=" /\\ "; }
      if (!strcmp(s,"$join")) { prec=JOIN_PREC; symbol=" \\/ "; }
    }
  } else if (t->kind==TERM_PI || t->kind==TERM_SIGMA || t->kind==TERM_LAM) prec=BINDER;
  if (prec<context) emit(p,"(");
  switch (t->kind) {
    case TERM_VAR: emit(p,t->name); break;
    case TERM_UNIV: emit(p,"Type "); decimal(p,t->nat); break;
    case TERM_NAT: decimal(p,t->nat); break;
    case TERM_APP:
      term(p,symbol ? t->left->right : t->left,prec,depth+1);
      emit(p,symbol ? symbol : " ");
      term(p,t->right,prec+1,depth+1);
      break;
    case TERM_LAM: case TERM_PI: case TERM_SIGMA:
      if (t->kind==TERM_LAM) emit(p,"fun ");
      if (!t->name) term(p,t->left,JOIN_PREC,depth+1);
      else if (!t->left) emit(p,t->name);
      else {
        emit(p,"("); emit(p,t->name); emit(p," : ");
        term(p,t->left,BINDER,depth+1);
        emit(p,")");
      }
      emit(p,t->kind==TERM_LAM ? " => " : t->kind==TERM_PI ? " -> " : " * ");
      term(p,t->right,BINDER,depth+1);
      break;
  }
  if (prec<context) emit(p,")");
}

static int identical(const Term *x,const Term *y,unsigned depth) {
  if (!x || !y) return x==y;
  if (depth>3*MAX_DEPTH || x->kind!=y->kind || x->nat!=y->nat) return 0;
  if (x->name ? !y->name || strcmp(x->name,y->name) : y->name!=NULL) return 0;
  return identical(x->left,y->left,depth+1) && identical(x->right,y->right,depth+1);
}

static void render(Printer *p) {
  Kernel *k=p->k;
  for (size_t i=0;i<k->done;i++) {
    Decl *d=&k->decls.items[i];
    if (d->origin!=ORIGIN_PROGRAM) continue;
    k->name=d->name;
    k->site=d->body;
    emit(p,"def "); emit(p,d->name);
    if (d->type) { emit(p," : "); term(p,d->type,BINDER,0); }
    emit(p," := "); term(p,d->body,BINDER,0);
    if (!d->type) { emit(p," -- inferred "); resolved(p,k->defs[i].value.ty,0,0); }
    emit(p,"\n");
  }
}

static int verify_format(Kernel *k,Printer *p) {
  jmp_buf fail;
  k->abort=&fail;
  if (setjmp(fail)) return 0;
  if (!parse_program(k,p->s,p->n) || k->decls.count!=p->k->done) return 0;
  for (size_t i=0;i<k->decls.count;i++) {
    Decl *a=&k->decls.items[i], *b=&p->k->decls.items[i];
    if (a->origin!=b->origin || a->kind!=b->kind || a->is_rec!=b->is_rec ||
        strcmp(a->name,b->name) || !identical(a->type,b->type,0) ||
        !identical(a->body,b->body,0)) return 0;
  }
  program(k);
  Printer again={.k=k,.s=allocate(k,SOURCE_MAX_BYTES)};
  render(&again);
  return again.n==p->n && !memcmp(again.s,p->s,p->n);
}

int format_program(Kernel *k,const char *source,size_t n,int compare) {
  Printer p={.k=k,.s=allocate(k,SOURCE_MAX_BYTES)};
  render(&p);
  Kernel second={.file=k->file,.fuel=4000000};
  arena_init(&second.arena,(size_t)256<<20);
  int valid=verify_format(&second,&p);
  arena_release(&second.arena);
  k->site=NULL;
  k->name=NULL;
  if (!valid) refuse(k,"FMT_ROUNDTRIP","cannot reproduce checked syntax within the limits");
  if (compare) {
    if (n!=p.n || memcmp(source,p.s,n)) refuse(k,"FMT_DIFF","run langc fmt and review the output");
    return 0;
  }
  return fwrite(p.s,1,p.n,stdout)==p.n ? 0 : 2;
}

static void names(FILE *out,const Kernel *k,const unsigned char *seen) {
  int sep=0;
  fputc('[',out);
  for (size_t i=0;i<k->done;i++) if (seen[i]) {
    if (sep) fputc(',',out);
    json_string(out,k->defs[i].name);
    sep=1;
  }
  fputc(']',out);
}

static int query(Kernel *k,const char *source,const char *name,FILE *out) {
  jmp_buf fail;
  k->abort=&fail;
  if (setjmp(fail)) return check_report(k,k->file,1,out);
  if (!parse_program(k,source,strlen(source))) return check_report(k,k->file,1,out);
  program(k);
  if (!name) return check_report(k,k->file,0,out);
  size_t id=0;
  while (id<k->done && strcmp(name,k->defs[id].name)) id++;
  if (id==k->done) return refused(out,"UNKNOWN_NAME");
  Printer p={.k=k,.s=allocate(k,SOURCE_MAX_BYTES+1)};
  resolved(&p,k->defs[id].value.ty,0,0);
  if (p.n>RPC_SOURCE) return refused(out,"OUTPUT");
  p.s[p.n]=0;
  unsigned char *refs=allocate(k,k->done),*callers=allocate(k,k->done);
  for (Event *e=k->trace;e;e=e->prev) if (!e->speculative && e->kind==EV_REF) {
    if (!e->a || e->a->tag!=REF || e->a->val>=k->done || e->owner>=k->done)
      return refused(out,"EVIDENCE");
    if (e->owner==id) refs[e->a->val]=1;
    if (e->a->val==id) callers[e->owner]=1;
  }
  fputs("{\"ok\":true,\"name\":",out); json_string(out,name);
  fputs(",\"type\":",out); json_string(out,p.s);
  fputs(",\"references\":",out); names(out,k,refs);
  fputs(",\"callers\":",out); names(out,k,callers);
  fputc('}',out);
  return 0;
}
int source_tool(const char *source,const char *name,FILE *out) {
  if (strlen(source)>RPC_SOURCE) return refused(out,"BYTES");
  if (name && (!*name || strlen(name)>63)) return refused(out,"NAME");
  Kernel k={.file="<source>",.fuel=4000000};
  arena_init(&k.arena,(size_t)256<<20);
  int status=query(&k,source,name,out);
  arena_release(&k.arena);
  return status;
}
