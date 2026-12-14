/* Publication is the only writer. No parsing, type checking, or replay
   while holding a write lock. The observer is used by the C race tests. */
#include <string.h>
#include "db/session.h"

static void observe(Session *s, int phase) {
  if (s->request->observe) s->request->observe(s->request->context,&s->db,phase);
}

int resolve_transaction(Session *s, const char *tx, Snapshot *published) {
  Db *db=&s->db;
  db_prepare(db,"SELECT generation,root FROM history WHERE tx=?1");
  db_text(db,1,tx);
  int found=db_row(db);
  if (found) {
    *published=(Snapshot){sqlite3_column_int64(db->st,0),db_column_hash(db,1)};
    db_done(db);
  } else db_end(db);
  return found;
}

static void begin_write(Session *s) {
  Db *db=&s->db;
  observe(s,READY);
  db_sql(db,"BEGIN IMMEDIATE");
  Snapshot live=db_snapshot(db), existing;
  if (live.gen!=s->base.gen || !hash_equal(live.root,s->base.root))
    refuse(db->k,"DB_CONFLICT","the starting generation or root changed");
  if (resolve_transaction(s,s->report->tx,&existing))
    refuse(db->k,"DB_TX","transaction ID already committed");
}

static void finalize(Session *s) {
  Db *db=&s->db;
  db_prepare(db,"INSERT INTO history VALUES(?1,?2,?3,?4)");
  db_int(db,1,s->next.gen);
  db_text(db,2,s->report->tx);
  db_hash(db,3,s->next.root);
  db_text(db,4,s->request->verb);
  db_write_one(db);
  observe(s,HISTORY_WRITTEN);
  db_prepare(db,"UPDATE meta SET generation=?1,root=?2,prelude=?3 "
                "WHERE singleton=1 AND generation=?4 AND root=?5");
  db_int(db,1,s->next.gen);
  db_hash(db,2,s->next.root);
  db_hash(db,3,s->lib->stamp);
  db_int(db,4,s->base.gen);
  db_hash(db,5,s->base.root);
  db_write_one(db);
  observe(s,ROOT_WRITTEN);
  s->committing=1;
  db_sql(db,"COMMIT");
  observe(s,COMMITTED);
  s->committing=0;
  s->report->snapshot=s->next;
}

static void put_binding(Db *db, size_t i, const char *name, Hash hash, int flags, int origin, int insert) {
  db_prepare(db,insert ? "INSERT INTO bindings VALUES(?1,?2,?3,?4,?5)" :
      "UPDATE bindings SET hash=?3, flags=?4 WHERE slot=?1 AND name=?2 AND origin=?5");
  db_int(db,1,(sqlite3_int64)i);
  db_text(db,2,name);
  db_hash(db,3,hash);
  db_int(db,4,flags);
  db_int(db,5,origin);
  db_write_one(db);
}

void publish(Session *s) {
  Db *db=&s->db;
  begin_write(s);
  if (!s->base.gen) {
    for (int i=0; i<TAG_COUNT; i++)
      db_put(db,db->profile->prim[i],REC_PRIMITIVE,NULL);
    for (size_t i=0; i<s->prelude; i++) {
      db_put(db,s->lib->types[i],REC_TYPE,NULL);
      db_put(db,s->lib->defs[i],REC_DEFINITION,&s->lib->types[i].hash);
    }
  }
  for (size_t i=s->prelude; i<s->count; i++) {
    Binding *v=&s->slot[i];
    if (!v->order && !v->affected) continue;
    db_put(db,v->type,REC_TYPE,NULL);
    db_put(db,v->def,REC_DEFINITION,&v->type.hash);
  }
  observe(s,RECORDS_WRITTEN);
  if (!s->base.gen)
    for (size_t i=0; i<s->prelude; i++)
      put_binding(db,i,db->k->defs[i].name,s->hashes[i],0,0,1);
  for (size_t i=s->prelude; i<s->count; i++) {
    Binding *v=&s->slot[i];
    if (v->order || v->affected)
      put_binding(db,i,db->k->defs[i].name,s->hashes[i],(int)v->flags,1,i>=s->previous);
  }
  observe(s,NAMES_WRITTEN);
  for (size_t i=s->prelude; i<s->count; i++) {
    Binding *v=&s->slot[i];
    if (!v->order && !v->affected) continue;
    db_prepare(db,i>=s->previous ? "INSERT INTO evidence VALUES(?1,?2,?3,1)" :
        "UPDATE evidence SET file=?2,trace=?3,verdict=1 WHERE slot=?1");
    db_int(db,1,(sqlite3_int64)i);
    db_text(db,2,v->file);
    db_blob(db,3,v->trace.p,v->trace.n);
    db_write_one(db);
  }
  observe(s,EVIDENCE_WRITTEN);
  for (size_t i=s->base.gen ? s->prelude : 0; i<s->count; i++) {
    Binding *v=&s->slot[i];
    if (i>=s->prelude && !v->order && !v->affected) continue;
    const unsigned char *edges=i<s->prelude ? v->old_edges : v->edges;
    db_prepare(db,"DELETE FROM edges WHERE src=?1");
    db_int(db,1,(sqlite3_int64)i);
    db_done(db);
    for (size_t j=0; j<s->count; j++) if (edges[j]) {
      db_prepare(db,"INSERT INTO edges VALUES(?1,?2,?3)");
      db_int(db,1,(sqlite3_int64)i);
      db_int(db,2,(sqlite3_int64)j);
      db_int(db,3,edges[j]);
      db_write_one(db);
    }
  }
  observe(s,EDGES_WRITTEN);
  finalize(s);
}

void rename_binding(Session *s) {
  Db *db=&s->db;
  const char *from=s->request->a, *to=s->request->b;
  if (!valid_name(db->k,from) || !valid_name(db->k,to))
    refuse(db->k,"REFUSE_NAME","invalid or protected name");
  db_prepare(db,"SELECT 1 FROM bindings WHERE name=?1");
  db_text(db,1,to);
  if (db_row(db)) refuse(db->k,"REFUSE_NAME","name is already bound");
  db_end(db);
  db_prepare(db,"SELECT b.slot,b.hash,b.flags,e.file,substr(e.trace,-32) "
                "FROM bindings b JOIN evidence e USING(slot) WHERE b.name=?1 AND b.origin=1");
  db_text(db,1,from);
  if (!db_row(db)) refuse(db->k,"DB_UNKNOWN","no such program binding");
  int id=sqlite3_column_int(db->st,0);
  Hash hash=db_column_hash(db,1);
  unsigned flags=(unsigned)sqlite3_column_int(db->st,2);
  const char *file=db_column_text(db,3,MAX_FILE);
  Hash seal=db_column_hash(db,4);
  db_done(db);
  combine(&s->next.root,binding_state(s,id,from,hash,flags,file,seal.v));
  combine(&s->next.root,binding_state(s,id,to,hash,flags,file,seal.v));
  db_sql(db,"COMMIT");
  begin_write(s);
  db_prepare(db,"UPDATE bindings SET name=?1 WHERE slot=?2 AND name=?3 AND hash=?4");
  db_text(db,1,to);
  db_int(db,2,id);
  db_text(db,3,from);
  db_hash(db,4,hash);
  db_write_one(db);
  observe(s,NAMES_WRITTEN);
  finalize(s);
}
