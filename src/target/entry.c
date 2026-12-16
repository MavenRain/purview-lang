/* Entry identities come from the same checked declarations as program
   storage. The compiler never accepts a caller-supplied digest or opens
   a store. Work on the checked dependency closure, including type inputs. */
#include <string.h>
#include "db/program.h"
#include "kernel/profile.h"
#include "target/ir.h"

EntryId entry_identity(Kernel *k, size_t slot) {
  EntryId id={0};
  size_t n=strlen(k->defs[slot].name);
  if (!n || n>IR_MAX_NAME || k->done>MAX_BINDINGS)
    refuse(k,"REFUSE_BOUND","entry name or declaration count exceeds profile");
  memcpy(id.name,k->defs[slot].name,n);
  Profile *profile=allocate(k,sizeof *profile);
  init_profile(k,profile);
  id.rules=profile->rules;
  Hash *names=allocate(k,k->done*sizeof *names);
  Catalog cat={k,profile,names,k->done};
  unsigned char needed[MAX_BINDINGS]={0}, edges[MAX_BINDINGS];
  needed[slot]=1;
  for (size_t end=slot+1;end>0;) {
    size_t i=--end;
    if (!needed[i]) continue;
    Proof p=collect_proof(k,i);
    proof_links(&cat,i,p,edges);
    for (size_t j=0;j<k->done;j++) if (edges[j]) {
      if (j>=i) refuse(k,"REFUSE_IR","entry needs a non-prior declaration");
      needed[j]=1;
    }
  }
  for (size_t i=0;i<=slot;i++) if (needed[i]) {
    cat.count=i;
    Hash type=type_record(&cat,k->defs[i].value.ty).hash;
    names[i]=definition_record(&cat,i,type).hash;
    if (i==slot) {
      id.definition=names[i];
      id.type=type;
    }
  }
  return id;
}

IR *checked_entry(Kernel *k, size_t slot) {
  if (slot>=k->done || k->decls.items[slot].origin!=ORIGIN_PROGRAM)
    refuse(k,"REFUSE_ENTRY","expected a checked program definition");
  size_t owner=k->owner;
  const char *name=k->name;
  const Term *site=k->site;
  Event *declarations=k->trace;
  k->owner=slot;
  k->name=k->defs[slot].name;
  if (k->decls.items[slot].body) k->site=k->decls.items[slot].body;
  Certificate cert;
  const Plan *p=scalar_plan(k,k->defs[slot].value,&cert);
  /* Lowering can demand type heads. Keep only declaration checking
     events on k->trace so subsequent proof collections stay intact. */
  k->trace=declarations;
  EntryId id=entry_identity(k,slot);
  k->owner=owner;
  k->name=name;
  k->site=site;
  IR *ir=allocate(k,sizeof *ir);
  const char *e=ir_init(ir,&id,p);
  if (e) refuse(k,e,"common IR check failed");
  return ir;
}
