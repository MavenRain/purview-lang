/* The active graph uses stable binding slots. A canonical record, in
   contrast, can be shared by arbitrarily many aliases of the same term. */
#include <string.h>
#include "db/session.h"

void parse_block(Kernel *k, DeclList *list, Origin origin, const char *text, size_t len) {
  TokenList tokens;
  if (len>SOURCE_MAX_BYTES) refuse(k,"IO_SIZE","submission exceeds 1 MiB");
  if (!lex_source(&k->arena,k->file,text,len,&tokens,&k->diag) ||
      !parse_source(&k->arena,k->file,origin,&tokens,list,&k->diag))
    longjmp(*k->abort,1);
}

int valid_name(Kernel *k, const char *name) {
  TokenList tokens;
  Diag d={0};
  size_t n=strlen(name);
  return n && n<=MAX_NAME && !protected_name(name) &&
      lex_source(&k->arena,"name",name,n,&tokens,&d) && tokens.count==2 &&
      tokens.items[0].kind==TOK_IDENT && tokens.items[0].len==n;
}

int resolve(Session *s, const char *name) {
  for (size_t i=0; i<s->count; i++)
    if (!strcmp(s->kernel.defs[i].name,name)) return (int)i;
  return -1;
}

void focus(Session *s, int i) {
  Kernel *k=&s->kernel;
  s->current=i;
  k->owner=(size_t)i;
  k->file=s->slot[i].file;
  k->name=k->defs[i].name;
  k->site=NULL;
  k->trace=NULL;
  k->ctx=(Context){.directed=-1};
  k->depth=0;
  k->different[0]=0;
}

int library_init(Library *lib, FILE *err) {
  memset(lib,0,sizeof *lib);
  Kernel *k=&lib->kernel;
  k->file="kernel/prelude.lang";
  k->fuel=4000000;
  arena_init(&k->arena,(size_t)256<<20);
  jmp_buf failed;
  k->abort=&failed;
  if (setjmp(failed)) {
    diag_print(&k->diag,err);
    library_release(lib);
    return 0;
  }
  init_profile(k,&lib->profile);
  parse_block(k,&k->decls,ORIGIN_DOMAIN,(const char *)domain_source,domain_source_len);
  program(k);
  if (!k->done || k->done>=MAX_BINDINGS) refuse(k,"DB_LIMIT","prelude size");
  lib->types=allocate(k,k->done*sizeof(Record));
  lib->defs=allocate(k,k->done*sizeof(Record));
  lib->proofs=allocate(k,k->done*sizeof(Proof));
  lib->edges=allocate(k,k->done*k->done);
  Hash *names=allocate(k,k->done*sizeof(Hash));
  Buffer stamp={.k=k};
  put_bytes(&stamp,"purview/prelude/1",17);
  put_bytes(&stamp,lib->profile.rules.v,32);
  for (size_t i=0; i<k->done; i++) {
    Catalog c={k,&lib->profile,names,i};
    lib->types[i]=type_record(&c,k->defs[i].value.ty);
    lib->defs[i]=definition_record(&c,i,lib->types[i].hash);
    names[i]=lib->defs[i].hash;
    lib->proofs[i]=collect_proof(k,i);
    proof_links(&c,i,lib->proofs[i],lib->edges+i*k->done);
    put_bytes(&stamp,names[i].v,32);
    put_bytes(&stamp,lib->edges+i*k->done,i);
  }
  p2_hash(lib->stamp.v,&lib->profile.params,stamp.p,stamp.n);
  k->abort=NULL;
  return 1;
}

void library_release(Library *lib) { arena_release(&lib->kernel.arena); }

/* A consistency check on the current rows. Publication also compares
   the generation, so changing a binding and changing back cannot win
   a stale write. The XOR is not an execution-proof commitment. */
void combine(Hash *root, Hash state) {
  for (int i=0; i<32; i++) root->v[i]^=state.v[i];
}

Hash binding_state(Session *s, int slot, const char *name, Hash hash, unsigned flags,
                   const char *file, const unsigned char *seal) {
  Buffer b={.k=&s->kernel};
  put_bytes(&b,"purview/binding/1",17);
  put_word(&b,slot,8);
  put_word(&b,strlen(name),8);
  put_bytes(&b,name,strlen(name));
  put_bytes(&b,hash.v,32);
  put_word(&b,flags,1);
  put_word(&b,strlen(file),8);
  put_bytes(&b,file,strlen(file));
  put_bytes(&b,seal,32);
  Hash r;
  p2_hash(r.v,&s->lib->profile.params,b.p,b.n);
  return r;
}

static void intact(Session *s, int condition) {
  if (!condition) refuse(&s->kernel,"DB_INTEGRITY","inconsistent record, evidence, namespace or index");
}

void check_prelude(Session *s) {
  Db *db=&s->db;
  if (!s->base.gen) return;
  db_prepare(db,"SELECT prelude FROM meta WHERE singleton=1");
  if (!db_row(db) || !hash_equal(s->lib->stamp,db_column_hash(db,0)))
    refuse(db->k,"DB_VERSION","incompatible prelude");
  db_done(db);
  db_prepare(db,"SELECT root FROM history WHERE generation=?1");
  db_int(db,1,s->base.gen);
  intact(s,db_row(db) && hash_equal(db_column_hash(db,0),s->base.root));
  db_done(db);
}

static int matches(Db *db, int col, Record r) {
  const void *bytes=sqlite3_column_blob(db->st,col);
  return bytes && (size_t)sqlite3_column_bytes(db->st,col)==r.len && !memcmp(bytes,r.bytes,r.len);
}

static void pinned_record(Session *s, Record r, int kind, const Hash *type) {
  Db *db=&s->db;
  db_prepare(db,"SELECT kind,bytes,type_hash FROM records WHERE hash=?1");
  db_hash(db,1,r.hash);
  intact(s,db_row(db) && sqlite3_column_int(db->st,0)==kind && matches(db,1,r));
  intact(s,type ? hash_equal(*type,db_column_hash(db,2)) : sqlite3_column_type(db->st,2)==SQLITE_NULL);
  db_done(db);
}

static void load_names(Session *s) {
  Db *db=&s->db;
  Kernel *k=db->k;
  Kernel *lib=&s->lib->kernel;
  s->prelude=lib->done;
  k->serial=lib->serial;
  k->defs=allocate(k,MAX_BINDINGS*sizeof(Definition));
  k->decls.items=allocate(k,MAX_BINDINGS*sizeof(Decl));
  k->decls.cap=MAX_BINDINGS;
  for (size_t i=0; i<s->prelude; i++) {
    k->defs[i]=lib->defs[i];
    k->decls.items[i]=lib->decls.items[i];
    s->hashes[i]=s->old[i]=s->lib->defs[i].hash;
    s->slot[i].file="kernel/prelude.lang";
    s->slot[i].proof=s->lib->proofs[i];
    memcpy(s->slot[i].old_edges,s->lib->edges+i*s->prelude,i);
    s->slot[i].ready=1;
  }
  db_prepare(db,"SELECT slot,name,hash,origin,flags FROM bindings ORDER BY slot");
  size_t i=0;
  while (db_row(db)) {
    intact(s,i<MAX_BINDINGS && sqlite3_column_int64(db->st,0)==(sqlite3_int64)i);
    const char *name=db_column_text(db,1,MAX_NAME);
    Hash h=db_column_hash(db,2);
    unsigned flags=(unsigned)sqlite3_column_int(db->st,4);
    intact(s,flags<=7 && sqlite3_column_int(db->st,3)==(i>=s->prelude));
    if (i<s->prelude) {
      intact(s,!flags && !strcmp(name,k->defs[i].name) && hash_equal(h,s->old[i]));
    } else {
      intact(s,valid_name(k,name));
      k->decls.items[i]=(Decl){.name=name,.origin=ORIGIN_PROGRAM};
      k->defs[i].name=name;
      s->hashes[i]=s->old[i]=h;
      s->slot[i].flags=flags;
    }
    i++;
  }
  db_end(db);
  intact(s,s->base.gen ? i>s->prelude : !i);
  s->previous=s->count=k->decls.count=k->done=i ? i : s->prelude;
}

static Hash load_evidence(Session *s) {
  Db *db=&s->db;
  Kernel *k=db->k;
  Hash root=s->lib->stamp;
  Catalog c={k,db->profile,s->old,s->count};
  db_prepare(db,"SELECT b.slot,e.file,e.trace,d.bytes,d.type_hash,t.bytes "
      "FROM bindings b JOIN evidence e ON e.slot=b.slot "
      "JOIN records d ON d.hash=b.hash JOIN records t ON t.hash=d.type_hash "
      "WHERE b.origin=1 AND d.kind=2 AND t.kind=1 AND e.verdict=1 ORDER BY b.slot");
  size_t i=s->prelude;
  while (db_row(db)) {
    intact(s,i<s->count && sqlite3_column_int64(db->st,0)==(sqlite3_int64)i);
    Binding *v=&s->slot[i];
    v->file=db_column_text(db,1,MAX_FILE);
    focus(s,(int)i);
    const unsigned char *raw=sqlite3_column_blob(db->st,2);
    size_t n=(size_t)sqlite3_column_bytes(db->st,2);
    v->proof=load_proof(&c,i,s->old[i],raw,n,v->old_edges);
    k->defs[i].value=proof_value(v->proof);
    reuse_steps(k,v->proof);
    v->type=type_record(&c,k->defs[i].value.ty);
    v->def=definition_record(&c,i,v->type.hash);
    intact(s,hash_equal(v->type.hash,db_column_hash(db,4)) && hash_equal(v->def.hash,s->old[i]) &&
             matches(db,3,v->def) && matches(db,5,v->type));
    v->state=binding_state(s,(int)i,k->defs[i].name,s->old[i],v->flags,v->file,raw+n-32);
    combine(&root,v->state);
    i++;
  }
  db_end(db);
  if (i!=s->count) refuse(k,"DB_EVIDENCE","expected complete evidence, observed missing rows");
  return root;
}

static void check_edges(Session *s) {
  Db *db=&s->db;
  db_prepare(db,"SELECT src,dst,mask FROM edges ORDER BY src,dst");
  for (size_t i=0; i<s->count; i++) {
    for (size_t j=0; j<s->count; j++) {
      unsigned mask=s->slot[i].old_edges[j];
      if (mask) intact(s,db_row(db) && sqlite3_column_int64(db->st,0)==(sqlite3_int64)i &&
          sqlite3_column_int64(db->st,1)==(sqlite3_int64)j && sqlite3_column_int(db->st,2)==(int)mask);
    }
  }
  db_done(db);
}

void load_snapshot(Session *s) {
  load_names(s);
  if (s->base.gen) {
    for (int i=0; i<TAG_COUNT; i++)
      pinned_record(s,s->lib->profile.prim[i],REC_PRIMITIVE,NULL);
    for (size_t i=0; i<s->prelude; i++) {
      pinned_record(s,s->lib->types[i],REC_TYPE,NULL);
      pinned_record(s,s->lib->defs[i],REC_DEFINITION,&s->lib->types[i].hash);
    }
    intact(s,hash_equal(load_evidence(s),s->base.root));
    check_edges(s);
  }
  s->current=-1;
  s->kernel.ctx=(Context){.directed=-1};
  s->kernel.trace=NULL;
  s->kernel.name=NULL;
  s->kernel.site=NULL;
  s->kernel.file=s->request->path;
}
