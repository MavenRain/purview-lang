/* All resolution, including the signature expression, uses one snapshot. */
#include <stdio.h>
#include <string.h>
#include "db/session.h"

static void show(Session *s, N *x, N **scope, unsigned depth, unsigned *remaining) {
  Kernel *k=&s->kernel;
  FILE *f=s->out;
  if (!*remaining) refuse(k,"DB_LIMIT","type display exceeds 8192 nodes");
  --*remaining;
  enter_kernel(k);
  int op=x->tag;
  if (op<=DVAR) {
    unsigned n=depth;
    while (n && scope[n-1]!=x) n--;
    if (!n) refuse(k,"DB_SCOPE","unbound variable in displayed type");
    fprintf(f,"v%u",n);
  } else if (op==REF) fputs(k->defs[x->val].name,f);
  else if (op==NUM || op==FIN_LIT) fprintf(f,"%llu",(unsigned long long)x->val);
  else if (op==UNIV || op==SHAPE) fprintf(f,"%s %u",tag_name(op),(unsigned)x->val);
  else if (op==BIT) fputs(x->val ? "flagYes" : "flagNo",f);
  else if (op==END) fputs(x->val ? "i1" : "i0",f);
  else if (op==LAM || op==ABS || op==PI || op==SIG) {
    if (depth>=MAX_DEPTH) refuse(k,"DB_LIMIT","display binder limit");
    fprintf(f,"(%s(v%u : ",op==PI ? "" : op==SIG ? "Sigma " : "fun ",depth+1);
    show(s,x->a[0],scope,depth,remaining);
    fputs(op==PI ? ") -> " : op==SIG ? ") " : ") => ",f);
    scope[depth]=x->a[1];
    show(s,x->a[2],scope,depth+1,remaining);
    fputc(')',f);
  } else if (op==GRAPH) {
    fprintf(f,"(graph %d %d",x->map->src,x->map->dst);
    for (int i=0; i<(1<<x->map->src); i++) fprintf(f," %u",x->map->v[i]);
    if (x->count) { fputc(' ',f); show(s,x->a[0],scope,depth,remaining); }
    fputc(')',f);
  } else {
    if (x->count) fputc('(',f);
    if (op!=APP) fputs(tag_name(op),f);
    if ((op==HCOMP || op==TRANSP) && x->val) fputs("Back",f);
    int n=x->count;
    if (op==AT || op==APP) n=2;
    if (op==FST || op==SND || op==WIT || op==PAY) n=1;
    if (op==ARM || op==IF || op==OPT || op==EITHER) n=3;
    for (int i=0; i<n; i++) {
      if (i || op!=APP) fputc(' ',f);
      show(s,x->a[i],scope,depth,remaining);
    }
    if (op==D0 || op==D1) fprintf(f," %u",(unsigned)x->val);
    if (x->count) fputc(')',f);
  }
  leave_kernel(k);
}

static void one(Session *s, int id, int type) {
  char a[65], b[65];
  Binding *v=s->slot+id;
  int prelude=(size_t)id<s->prelude;
  hash_hex(s->hashes[id],a);
  hash_hex(prelude ? s->lib->types[id].hash : v->type.hash,b);
  Definition d=s->kernel.defs[id];
  fprintf(s->out,"%s hash=%s type_hash=%s",d.name,a,b);
  if (type) {
    N *scope[MAX_DEPTH];
    unsigned remaining=8192;
    fputs(" type=",s->out);
    show(s,d.value.ty,scope,0,&remaining);
  } else fprintf(s->out," flags=%u checked=1",v->flags);
  fputc('\n',s->out);
}

static void evidence(Session *s, int id) {
  Binding *v=s->slot+id;
  N *scope[MAX_DEPTH];
  unsigned remaining=8192;
  one(s,id,1);
  fputs("body=",s->out);
  show(s,s->kernel.defs[id].value.x,scope,0,&remaining);
  Proof p=v->proof;
  const Term *site=p.step[p.count-1]->site;
  unsigned count[EV_KINDS]={0};
  for (size_t i=0; i<p.count; i++) count[p.step[i]->kind]++;
  fprintf(s->out,"\nsource=%s:%d:%d-%d:%d annotations=%u comparisons=%u heads=%u indexes=%u fits=%u\n",
          v->file,site->line,site->col,site->end_line,site->end_col,count[EV_TYPED],
          count[EV_REQUIRE],count[EV_HEAD],count[EV_INDEX],count[EV_FIT]);
  for (size_t i=0; i<p.count; i++) {
    Event *e=p.step[i];
    if (e->kind!=EV_REQUIRE) continue;
    const Term *t=e->site;
    fprintf(s->out,"rule=%s span=%d:%d-%d:%d zero=%llx one=%llx\n",
            e->rule,t->line,t->col,t->end_line,t->end_col,
            (unsigned long long)e->ctx.face.zero,(unsigned long long)e->ctx.face.one);
  }
}

static Hash signature(Session *s, const char *expr) {
  Kernel *k=&s->kernel;
  if (strlen(expr)>4096) refuse(k,"DB_LIMIT","signature too long");
  char source[4200];
  snprintf(source,sizeof source,"def requestedSignature := %s",expr);
  DeclList list={0};
  k->ctx=(Context){.directed=-1};
  k->file="query";
  k->owner=s->count;
  parse_block(k,&list,ORIGIN_PROGRAM,source,strlen(source));
  if (list.count!=1 || !list.items[0].body) refuse(k,"DB_QUERY","expected one type expression");
  int level;
  N *ty=type_term(k,list.items[0].body,&level);
  Catalog c={k,s->db.profile,s->hashes,s->count};
  return type_record(&c,ty).hash;
}

static int lookup_binding(Session *s, const char *arg) {
  int id=resolve(s,arg);
  if (id>=0) return id;
  if (strlen(arg)==64) {
    for (size_t i=0; i<s->count; i++) {
      char str[65];
      hash_hex(s->hashes[i],str);
      if (strcmp(str,arg)) continue;
      if (id!=-1) refuse(&s->kernel,"DB_ALIAS","shared hash, use a binding name");
      id=(int)i;
    }
  }
  if (id<0) refuse(&s->kernel,"DB_UNKNOWN","unknown name or active hash");
  return id;
}

enum {
  Q_TX, Q_SIG, Q_DETAILS, Q_EVIDENCE, Q_TYPE, Q_REFS, Q_SUPPORT, Q_UNFOLDS,
  Q_CALLERS, Q_DEPENDENTS
};

static int query_kind(const char *what) {
  if (!strcmp(what,"transaction")) return Q_TX;
  if (!strcmp(what,"signature") || !strcmp(what,"find-by-signature")) return Q_SIG;
  if (!strcmp(what,"details") || !strcmp(what,"name") || !strcmp(what,"hash")) return Q_DETAILS;
  if (!strcmp(what,"evidence")) return Q_EVIDENCE;
  if (!strcmp(what,"type") || !strcmp(what,"types")) return Q_TYPE;
  if (!strcmp(what,"references") || !strcmp(what,"refs")) return Q_REFS;
  if (!strcmp(what,"support")) return Q_SUPPORT;
  if (!strcmp(what,"unfolds")) return Q_UNFOLDS;
  if (!strcmp(what,"callers")) return Q_CALLERS;
  if (!strcmp(what,"dependents")) return Q_DEPENDENTS;
  return -1;
}

static void header(Session *s, Snapshot snap) {
  char root[65];
  hash_hex(snap.root,root);
  fprintf(s->out,"generation=%lld root=%s\n",(long long)snap.gen,root);
}

void query_snapshot(Session *s) {
  const char *what=s->request->a, *arg=s->request->b;
  int kind=query_kind(what);
  if (kind<0) refuse(&s->kernel,"DB_QUERY","unknown query form");
  Snapshot snap=s->base;
  if (kind==Q_TX) {
    if (!resolve_transaction(s,arg,&snap))
      refuse(&s->kernel,"DB_UNKNOWN","no committed transaction with this ID");
    header(s,snap);
    return;
  }
  if (kind==Q_SIG) {
    Hash h=signature(s,arg);
    header(s,snap);
    for (size_t i=0; i<s->count; i++) {
      Hash type=i<s->prelude ? s->lib->types[i].hash : s->slot[i].type.hash;
      if (hash_equal(h,type)) one(s,(int)i,0);
    }
    return;
  }
  int id=lookup_binding(s,arg);
  header(s,snap);
  if (kind==Q_DETAILS) one(s,id,0);
  else if (kind==Q_EVIDENCE) evidence(s,id);
  else if (kind==Q_TYPE) one(s,id,1);
  else if (kind==Q_REFS || kind==Q_SUPPORT || kind==Q_UNFOLDS) {
    int mask=kind==Q_SUPPORT ? ALL_EDGES : kind==Q_UNFOLDS ? UNFOLDS : CALLS;
    for (size_t i=0; i<s->count; i++)
      if (s->slot[id].old_edges[i]&mask) one(s,(int)i,0);
  } else {
    int transitive=kind==Q_DEPENDENTS;
    int todo[MAX_BINDINGS]={id}, n=1;
    unsigned char seen[MAX_BINDINGS]={0};
    seen[id]=1;
    for (int at=0; at<n && (transitive || !at); at++) {
      for (size_t i=0; i<s->count; i++) {
        int mask=s->slot[i].old_edges[todo[at]];
        if (seen[i] || !(transitive ? mask : mask&CALLS)) continue;
        seen[i]=1;
        todo[n++]=(int)i;
        one(s,(int)i,0);
      }
    }
  }
}
