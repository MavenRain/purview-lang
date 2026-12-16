#include "target/byte.h"

int byte_candidate(Judgement j) {
  N *x=j.x;
  while (x->tag==LAM) x=x->a[2];
  return x->tag==BYTE_RUN || x->tag==PAGE_RUN;
}
ByteIR *checked_bytes(Kernel *k,size_t slot) {
  if (slot>=k->done || k->decls.items[slot].origin!=ORIGIN_PROGRAM)
    refuse(k,"REFUSE_ENTRY","expected a checked program definition");
  size_t owner=k->owner;
  const char *name=k->name;
  const Term *site=k->site;
  Event *declarations=k->trace;
  k->owner=slot;
  k->name=k->defs[slot].name;
  if (k->decls.items[slot].body) k->site=k->decls.items[slot].body;
  Judgement j=k->defs[slot].value;
  N *x=j.x;
  int pages=x->tag==LAM && x->a[2]->tag==PAGE_RUN;
  if (x->tag!=LAM || (!pages && x->a[2]->tag!=BYTE_RUN) || x->a[2]->a[0]->tag!=FIN_LIT ||
      x->a[2]->a[0]->val>=(pages?PV_PAGE_OPS:PV_OPERATIONS) || x->a[2]->a[1]!=x->a[1])
    refuse(k,"REFUSE_DEMAND","expected a fixed byte selector on the single argument");
  N *bytes=node(k,LIST,1,node(k,FIN,1,literal(k,NUM,256)));
  if (!same(k,NULL,j.ty,arrow(k,bytes,node(k,OPTION,1,bytes))))
    refuse(k,"REFUSE_TYPE","expected Bytes -> Option Bytes");
  /* Compute the identity over the declarations alone and keep k->trace clean. */
  k->trace=declarations;
  EntryId id=entry_identity(k,slot);
  k->owner=owner;
  k->name=name;
  k->site=site;
  ByteIR *ir=allocate(k,sizeof *ir);
  unsigned op=(unsigned)x->a[2]->a[0]->val;
  const char *e=pages?page_init(ir,id,op):byte_init(ir,id,op);
  if (e) refuse(k,e,"cannot certify byte entry");
  return ir;
}
