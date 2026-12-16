/* Bounded interpretation of the D4 and D5 row operations. Keep the
   input immutable. Only canonical encodings are compared as bytes. */
#include "internal.h"

enum {
  SHA, KECCAK, FORGET, PUBLISH, CANONICAL, ROOT, DELTA, CHANGES, REBASE,
  REPLACE, APPLY, MASK, LOGICAL, STORAGE, EXTERIOR, PREFIX, LOOKUP
};
#include "rows.h"

/* Pointwise over the union of up to three sorted domains. A null row
   is absent. A present edit with a null value means delete. */
static int same(const Row *a,const Row *b) {
  return a && b?!order(a->value,b->value):a==b;
}
static unsigned merge(Writer *w,unsigned op,const Table *tables,unsigned nt,
                      Range span,Slice query) {
  unsigned at[3]={0,0,0},count=0;
  int patch=op==DELTA || op==CHANGES || op==MASK;
  write_number(w,0);
  for (;;) {
    Slice key={0,0};
    const Row *x[3]={0,0,0};
    for (unsigned i=0;i<nt;i++) {
      const Table *t=tables+i;
      if (at[i]>=t->n) continue;
      Slice k=t->row[at[i]].key;
      if (!key.p || order(k,key)<0) key=k;
    }
    if (!key.p) break;
    for (unsigned i=0;i<nt;i++) {
      const Table *t=tables+i;
      if (at[i]<t->n && !order(key,t->row[at[i]].key)) x[i]=t->row+at[i]++;
    }
    const Row *v=x[0];
    if (patch) {
      if (same(x[0],x[1]) || (op==MASK && !inside(span,key))) continue;
      v=x[1];
    } else if (op==REBASE) v=same(x[0],x[1])?x[2]:x[1];
    else if (op==REPLACE || op==APPLY || op==LOGICAL) {
      if (inside(span,key) && (op==REPLACE || x[1])) v=x[1];
    } else if (op==PREFIX && starts(key,query)) continue;
    if (!patch && (!v || !v->value.p)) continue;
    write_field(w,key);
    if (patch) put(w,v!=0);
    if (v) write_field(w,v->value);
    count++;
  }
  w->p[8]=(uint8_t)count;
  return w->bad?PV_NONE:w->n;
}

static unsigned rows(unsigned op,Slice s,uint8_t *out) {
  Table t[3];
  Forest f;
  f.n=0;
  unsigned mode=ETHEREUM,nt=1;
  Range span={{0,0},{0,0}};
  Slice query={0,0},top={0,0};
  int storage=op==STORAGE,root=op==ROOT || op==EXTERIOR;
  if (!storage && !flag(&s,&mode)) return PV_NONE;
  if (op>=REPLACE && op<=LOGICAL && !interval(&s,&span)) return PV_NONE;
  if (op>=DELTA && op<=LOGICAL) nt=op==REBASE?3:2;
  for (unsigned i=0;i<nt;i++) {
    int patch=i==1 && (op==APPLY || op==LOGICAL);
    if (!table(&s,mode,patch,storage,t+i)) return PV_NONE;
  }
  if ((storage || op==EXTERIOR) && !exterior(&s,mode,storage,t,&f)) return PV_NONE;
  if ((op==PREFIX || op==LOOKUP) && !field(&s,op==PREFIX?KEY:PV_INPUT,&query)) return PV_NONE;
  if (s.n) return PV_NONE;
  if (op==REPLACE || op==APPLY || op==LOGICAL)
    for (unsigned i=0;i<t[1].n;i++)
      if (!inside(span,t[1].row[i].key)) return PV_NONE;
  if (storage) return pv_fold(mode,t,top,&f,out)?WIDTH:PV_NONE;
  if (mode==ETHEREUM) {
    int publish=root || op==PUBLISH || op==CANONICAL || op==CHANGES || op==LOOKUP;
    for (unsigned i=0;i<nt;i++) {
      int logical=op==PUBLISH || (op==LOGICAL && i==1);
      if (!convert(t+i,&f,logical,publish,root)) return PV_NONE;
    }
  }
  Writer w={out,0,PV_OUTPUT,0};
  if (op==LOOKUP) {
    for (unsigned i=0;i<t->n;i++) {
      if (!order(t->row[i].key,query)) {
        put(&w,1); write_field(&w,t->row[i].value);
        return w.bad?PV_NONE:w.n;
      }
    }
    put(&w,0); return w.n;
  }
  if (root) {
    int present=mode==ETHEREUM || t->n || f.n;
    if (present && !pv_fold(mode,t,top,&f,out+2)) return PV_NONE;
    put(&w,mode); put(&w,present);
    return present?w.n+WIDTH:w.n;
  }
  put(&w,mode);
  return merge(&w,op,t,nt,span,query);
}

unsigned pv_bytes(unsigned op,const uint8_t *p,unsigned n,uint8_t *out) {
  if (op>=PV_OPERATIONS || n>PV_INPUT) return PV_NONE;
  if (op==SHA) pv_sha256(p,n,out);
  else if (op==KECCAK) pv_keccak256(p,n,out);
  else return rows(op,(Slice){p,n},out);
  return WIDTH;
}
