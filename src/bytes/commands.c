/* D7. A trace consists of completed calls on a finite world. A final
   blocked marker reports that the next call has no completed outcome.
   A position names a fresh identity only in the appropriate namespace. */
#include "page.h"

enum {
  PROPOSE, RECONSTRUCT, HOLD, DROP, COMMIT, REBASE_COMMIT, CLEAN, READ_ROOT,
  REVISION, VIEW, DYNAMIC, SCAN, WRITE, BREAK_WORKER, CLOSE, REOPEN,
  CAPTURE, UPDATE_RESULT, FAILED_CHECK
};
enum {
  DONE, NOT_FOUND, NO_RIGHT, STALE, PENDING, REUSED, INSTALLED,
  INDEXED, DEFAULT_VIEW, ARCHIVED, REGISTERED, MISS, FOREIGN, FAULT,
  STOPPED, PARTIAL, WRONG_MODE, BAD_PROOF, BLOCKED
};
enum { RUNNING, FAILED, CLOSED };
enum { COMMITTED_VIEW=1, REBUILT_VIEW, PENDING_VIEW };
enum { STEPS=64, IDS=STEPS+2, ATOMS=128 };
typedef struct { Slice key,value; } Atom;
typedef struct {
  uint8_t item[ROWS],n,hash[WIDTH];
} Snapshot;
typedef struct {
  Snapshot map;
  /* Parent identity can change. The captured base never does. */
  uint8_t registered,right,pending,parent,base;
  uint8_t held,kind,archived,captured;
  uint8_t cleanup,original,revision,receipt,result;
} Slot;
typedef struct {
  unsigned mode,instance,first,head,retention,archive,capacity;
  unsigned visible,written,worker,saved,count,recent;
  uint8_t index[IDS],seen[256];
  Slot slot[IDS];
  Atom pool[ATOMS];
} World;
typedef struct { unsigned tag,id,root,scan,length; } Answer;

static int byte(Slice *s,unsigned *b) {
  if (!s->n) return 0;
  *b=*s->p++; s->n--; return 1;
}
static int contents(const World *w,const Snapshot *a,Table *t) {
  Forest f;
  f.n=0; t->n=0;
  for (unsigned i=0;i<a->n;i++) {
    const Atom *e=w->pool+a->item[i];
    if (!add_row(t,e->key,e->value)) return 0;
  }
  return w->mode==MERKLEDB || convert(t,&f,1,1,1);
}
static int has_digest(const World *w,const Snapshot *a) {
  return a->n || w->mode==ETHEREUM;
}
static int seal(const World *w,Snapshot *a) {
  Table t;
  Forest f;
  f.n=0;
  return contents(w,a,&t) &&
    (!has_digest(w,a) || pv_fold(w->mode,&t,(Slice){0,0},&f,a->hash));
}
static int root_is(const World *w,const Snapshot *a,Slice digest_bytes) {
  return has_digest(w,a) && !order((Slice){a->hash,WIDTH},digest_bytes);
}
static int same_root(const World *w,const Snapshot *a,const Snapshot *b) {
  /* Empty has no internal node in either mode. Its public digest
     is a separate lookup convention. */
  if (!a->n || !b->n) return a->n==b->n;
  return root_is(w,a,(Slice){b->hash,WIDTH});
}
static void copy_map(Snapshot *dst,const Snapshot *src) {
  dst->n=src->n;
  for (unsigned i=0;i<src->n;i++) dst->item[i]=src->item[i];
  for (unsigned i=0;i<WIDTH;i++) dst->hash[i]=src->hash[i];
}
static int locate(const World *w,const Snapshot *a,Slice k) {
  for (unsigned i=0;i<a->n;i++)
    if (!order(k,w->pool[a->item[i]].key)) return a->item[i];
  return -1;
}
static int place(const World *w,Snapshot *a,Slice k,int prefix,int value) {
  unsigned kept=0;
  for (unsigned i=0;i<a->n;i++) {
    Slice x=w->pool[a->item[i]].key;
    if (!(prefix?starts(x,k):!order(x,k))) a->item[kept++]=a->item[i];
  }
  a->n=(uint8_t)kept;
  if (value<0) return 1;
  if (kept>=ROWS) return 0;
  while (kept && order(k,w->pool[a->item[kept-1]].key)<0) {
    a->item[kept]=a->item[kept-1]; kept--;
  }
  a->item[kept]=(uint8_t)value; a->n++;
  return 1;
}

static unsigned extend(World *w,Snapshot *a,Slice *s,unsigned batch,int initial) {
  unsigned count;
  Slice last={0,0};
  if (batch>1 || !number(s,ROWS,&count)) return PV_NONE;
  /* A child starts with a copy of a sealed snapshot. The empty update
     preserves that entire snapshot, including its checked commitment. */
  if (!initial && !count) return ACCEPT;
  for (unsigned i=0;i<count;i++) {
    unsigned tag=1;
    Slice k;
    int index=-1;
    if (!field(s,KEY,&k) || (!batch && i && order(last,k)>=0) ||
        (!initial && !byte(s,&tag)) || tag>1+batch) return PV_NONE;
    last=k;
    if (w->mode==ETHEREUM && tag!=2 && k.n!=WIDTH && k.n!=2*WIDTH) return PV_NONE;
    if (tag==1) {
      Slice value;
      if (!field(s,VALUE,&value) || (w->mode==ETHEREUM && !value.n)) return PV_NONE;
      if (w->mode==ETHEREUM && k.n==WIDTH) {
        Row row;
        row.value=value;
        if (!account(&row,1,0)) return PV_NONE;
      }
      if (w->count==ATOMS) return FULL;
      index=(int)w->count++;
      w->pool[index].key=k; w->pool[index].value=value;
    }
    if (a && !place(w,a,k,tag==2,index)) return FULL;
  }
  return !a || seal(w,a)?ACCEPT:INVALID;
}
/* Apply the effective difference, comparing logical atoms. Delete
   before inserting so a full final state need not have spare rows. */
static unsigned rebase(const World *w,Snapshot *a,const Slot *p) {
  const Snapshot *b=&w->slot[p->base].map,*t=&p->map;
  copy_map(a,&w->slot[w->head].map);
  for (unsigned i=0;i<b->n;i++) {
    Slice k=w->pool[b->item[i]].key;
    if (locate(w,t,k)<0 && !place(w,a,k,0,-1)) return FULL;
  }
  for (unsigned i=0;i<t->n;i++) {
    int v=t->item[i];
    Slice k=w->pool[v].key;
    int old=locate(w,b,k);
    if (old>=0 && !order(w->pool[old].value,w->pool[v].value)) continue;
    if (!place(w,a,k,0,v)) return FULL;
  }
  return seal(w,a)?ACCEPT:INVALID;
}
static void install(World *w,unsigned id) {
  if (w->recent==w->retention) {
    for (unsigned i=1;i<w->recent;i++) w->index[i-1]=w->index[i];
    w->recent--;
  }
  w->index[w->recent++]=(uint8_t)id;
  w->head=id;
}
static void persist(World *w) {
  w->saved=w->head;
  w->written=w->visible;
  if (w->archive) w->slot[w->saved].archived=1;
}
static void pin(World *w,unsigned step,unsigned source,unsigned kind) {
  w->slot[step].held=(uint8_t)source;
  w->slot[step].kind=(uint8_t)kind;
}
static void lookup(World *w,unsigned op,unsigned step,Slice h,Answer *a) {
  if (op==VIEW) for (unsigned i=w->first;i<step;i++) {
    const Slot *p=w->slot+i;
    if (p->registered && root_is(w,&p->map,h)) {
      a->tag=REGISTERED; a->id=i; pin(w,step,i,PENDING_VIEW); return;
    }
  }
  for (unsigned i=w->recent;i;i--) {
    unsigned r=w->index[i-1];
    if (root_is(w,&w->slot[r].map,h)) {
      a->tag=INDEXED; a->id=r; pin(w,step,r,COMMITTED_VIEW); return;
    }
  }
  if (w->mode==ETHEREUM && root_is(w,&w->slot[0].map,h)) {
    a->tag=DEFAULT_VIEW;
    copy_map(&w->slot[step].map,&w->slot[0].map);
    pin(w,step,step,COMMITTED_VIEW); return;
  }
  if (w->archive) for (unsigned i=step-1;i;i--) {
    const Slot *p=w->slot+i;
    if (p->archived && root_is(w,&p->map,h)) {
      a->tag=ARCHIVED; a->id=i; pin(w,step,i,COMMITTED_VIEW); return;
    }
  }
  a->tag=op==DYNAMIC?MISS:NOT_FOUND;
}

static void cleanup(World *w,unsigned decision,unsigned step,Answer *a) {
  Slot *q=w->slot+decision;
  if (!q->cleanup) { a->tag=NOT_FOUND; return; }
  q->cleanup=0;
  if (q->original) {
    w->slot[q->original].registered=0;
    for (unsigned i=w->first;i<step;i++) {
      Slot *p=w->slot+i;
      if (p->registered && p->pending && p->parent==q->original) {
        p->pending=0; p->parent=q->revision;
      }
    }
  }
  /* A live child keeps its own pending ancestors. A held read pins
     contents, independently of the registry and the commit right. */
  uint8_t keep[IDS];
  for (unsigned i=0;i<step;i++) keep[i]=w->slot[i].right;
  for (unsigned i=w->first;i<step;i++) {
    Slot *p=w->slot+i;
    if (p->cleanup && p->original) keep[p->original]=1;
  }
  for (unsigned i=step-1;i>=w->first;i--) {
    Slot *p=w->slot+i;
    if (!keep[i]) p->registered=0;
    else if (p->pending) keep[p->parent]=1;
  }
}
static unsigned decide(World *w,unsigned op,unsigned step,unsigned instance,
                       unsigned id,Answer *a) {
  Slot *p=w->slot+id,*q=w->slot+step;
  if (instance!=w->instance) { a->tag=FOREIGN; return ACCEPT; }
  if (!p->right) { a->tag=NO_RIGHT; return ACCEPT; }
  int fresh=p->parent!=w->head;
  if (w->worker!=RUNNING) a->tag=FAULT;
  else if (p->pending) a->tag=op==COMMIT?STALE:PENDING;
  else if (fresh && op==COMMIT) a->tag=STALE;
  else {
    if (fresh) {
      unsigned rc=rebase(w,&q->map,p);
      if (rc) return rc;
    } else copy_map(&q->map,&p->map);
    if (same_root(w,&q->map,&w->slot[w->head].map)) a->tag=REUSED;
    else {
      if (w->visible-w->written>=w->capacity) { a->tag=BLOCKED; return ACCEPT; }
      install(w,step); w->visible++; a->tag=INSTALLED;
    }
    a->id=w->head;
    q->revision=(uint8_t)w->head;
    q->cleanup=1;
    /* A stale rebase commits a new candidate, with no existing children. */
    if (!fresh) q->original=(uint8_t)id;
  }
  p->right=0;
  if (op==COMMIT && p->captured) {
    q->receipt=(uint8_t)id; q->result=(uint8_t)a->tag;
  }
  return ACCEPT;
}
static unsigned make_child(World *w,unsigned step,unsigned op,unsigned x,
                           unsigned batch,Slice *s,Answer *a) {
  Slot *src=w->slot+x,*dst=w->slot+step;
  unsigned base=w->head;
  if (op==RECONSTRUCT) {
    if (src->kind==COMMITTED_VIEW || src->kind==REBUILT_VIEW) base=src->held;
    else a->tag=NOT_FOUND;
  } else if (x) {
    if (!src->right) a->tag=NO_RIGHT;
    else base=x;
  }
  /* A missing parent has no snapshot. Still parse every operand and
     charge each inserted atom against the input pool. */
  if (a->tag!=DONE) return extend(w,0,s,batch,0);
  copy_map(&dst->map,&w->slot[base].map);
  unsigned rc=extend(w,&dst->map,s,batch,0);
  if (rc) return rc;
  if (op==RECONSTRUCT) {
    src->kind=0;
    pin(w,step,step,REBUILT_VIEW);
  } else {
    dst->base=dst->parent=(uint8_t)base;
    dst->pending=x!=0;
    dst->registered=1;
    if (op==FAILED_CHECK) { a->tag=BAD_PROOF; return ACCEPT; }
    dst->right=1;
  }
  a->id=step;
  return ACCEPT;
}

static void manage(World *w,unsigned op,unsigned step,unsigned x,unsigned y,Answer *a) {
  if (op==REOPEN) {
    if (w->worker!=CLOSED) a->tag=FAULT;
    else if (x!=w->mode) a->tag=WRONG_MODE;
    else if (!y || w->seen[y]) a->tag=FOREIGN;
    else {
      w->first=step; w->instance=y; w->seen[y]=1;
      w->recent=0; w->worker=RUNNING;
      copy_map(&w->slot[step].map,&w->slot[w->saved].map);
      install(w,step); a->id=step;
    }
  } else if (w->worker==FAILED) a->tag=FAULT;
  else if (op==BREAK_WORKER) w->worker=FAILED;
  else {
    persist(w); a->id=w->head;
    if (op==CLOSE) w->worker=CLOSED;
  }
}
static unsigned ref(const World *w,unsigned step,unsigned id) {
  return id>=w->first && id<step?id:0;
}
static unsigned command(World *w,unsigned step,Slice *s,Answer *a) {
  unsigned op,x,y;
  if (!byte(s,&op) || op>FAILED_CHECK || !byte(s,&x) || !byte(s,&y)) return PV_NONE;
  unsigned id=ref(w,step,x);
  Slot *p=w->slot+id;
  if (w->worker==CLOSED && op!=REOPEN) {
    if (op==PROPOSE || op==RECONSTRUCT || op==FAILED_CHECK || (op>=REVISION && op<=DYNAMIC))
      return PV_NONE;
    a->tag=STOPPED;
  } else if (op==PROPOSE || op==RECONSTRUCT || op==FAILED_CHECK) {
    if (x && !id) return PV_NONE;
    return make_child(w,step,op,x,y,s,a);
  } else if (op==HOLD) {
    if (!p->right) a->tag=NO_RIGHT;
    else { pin(w,step,id,PENDING_VIEW); a->id=step; }
  } else if (op==DROP) {
    if (p->right) p->right=0;
    else if (p->kind) p->kind=0;
    else a->tag=NOT_FOUND;
  } else if (op==COMMIT || op==REBASE_COMMIT)
    return decide(w,op,step,x,ref(w,step,y),a);
  else if (op==CLEAN) cleanup(w,id,step,a);
  else if (op==READ_ROOT) a->root=a->id=w->head;
  else if (op>=REVISION && op<=DYNAMIC) {
    Slice h;
    if (!take(s,WIDTH,&h)) return PV_NONE;
    lookup(w,op,step,h,a);
  } else if (op==SCAN) {
    if (x && !p->kind) a->tag=NOT_FOUND;
    else {
      a->id=x?id:w->head;
      a->scan=x?p->held:w->head;
      unsigned n=w->slot[a->scan].map.n;
      if (y<n) a->tag=PARTIAL;
      a->length=y<n?y:n;
    }
  } else if (op==CAPTURE) {
    if (!p->right || p->pending) a->tag=NO_RIGHT;
    else { p->captured=1; a->root=a->id=id; }
  } else if (op==UPDATE_RESULT) {
    if (!p->receipt) a->tag=NOT_FOUND;
    else {
      if (p->result==REUSED || p->result==INSTALLED) a->root=a->id=p->receipt;
      else a->tag=p->result;
      p->receipt=0;
    }
  } else manage(w,op,step,x,y,a);
  return ACCEPT;
}
static unsigned report(const World *w,const Answer *a,Writer *out) {
  put(out,a->tag);
  if (a->tag==BLOCKED) return ACCEPT;
  put(out,a->id); put(out,w->head); put(out,w->visible); put(out,w->written);
  put(out,w->worker); put(out,w->instance);
  if (a->root) {
    const Snapshot *m=&w->slot[a->root].map;
    int present=has_digest(w,m);
    put(out,present);
    if (present) write_bytes(out,m->hash,WIDTH);
  }
  if (a->scan) {
    Table t;
    if (!contents(w,&w->slot[a->scan].map,&t)) return INVALID;
    t.n=a->length; emit_rows(out,&t,0);
  }
  return out->bad?FULL:ACCEPT;
}
unsigned pv_completed(Slice s,Writer *out) {
  World w;
  for (unsigned i=0;i<sizeof w;i++) ((uint8_t *)&w)[i]=0;
  if (!flag(&s,&w.mode) || !byte(&s,&w.instance) || !w.instance ||
      !byte(&s,&w.retention) || !w.retention || w.retention>STEPS ||
      !flag(&s,&w.archive) || !byte(&s,&w.capacity) || !w.capacity) return PV_NONE;
  w.first=1; w.seen[w.instance]=1;
  if (!seal(&w,&w.slot[0].map)) return INVALID;
  unsigned rc=extend(&w,&w.slot[1].map,&s,0,1);
  if (rc) return rc;
  install(&w,1);
  unsigned count;
  if (!number(&s,STEPS,&count)) return PV_NONE;
  write_number(out,count);
  for (unsigned step=2;step<count+2;step++) {
    Answer a={DONE,0,0,0,0};
    rc=command(&w,step,&s,&a);
    if (rc) return rc;
    if (a.tag==BLOCKED && step!=count+1) return PV_NONE;
    rc=report(&w,&a,out);
    if (rc) return rc;
  }
  return s.n?PV_NONE:ACCEPT;
}
