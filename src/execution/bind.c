/* Resolve this one checked entry, including its type-only dependency.
   Keep compiler and target code out of the proof reader. */
#include <string.h>
#include "bind.h"
#include "db/program.h"
#include "kernel/profile.h"
#include "target/wasm.h"
#include "target/js.h"
#include "target/evm.h"
#include "bytes/internal.h"

static void store_be(uint8_t *p,uint64_t v,unsigned size) {
  while (size) {
    p[--size]=(uint8_t)v;
    v>>=8;
  }
}

static void artifact(uint8_t *p,const uint8_t *data,unsigned n,Budget cost) {
  pv_keccak256(data,n,p);
  store_be(p+32,n,4);
  store_be(p+36,cost.steps,8);
  store_be(p+44,cost.frames,8);
  store_be(p+52,cost.stack,8);
  store_be(p+60,cost.bytes,8);
}

static int links(Kernel *k,size_t slot) {
  Profile *profile=allocate(k,sizeof *profile);
  init_profile(k,profile);
  Hash *names=allocate(k,k->done*sizeof *names);
  Catalog cat={k,profile,names,k->done};
  unsigned char edges[MAX_BINDINGS];
  for (size_t i=slot-1;i<=slot;i++) {
    proof_links(&cat,i,collect_proof(k,i),edges);
    for (size_t j=0;j<k->done;j++)
      if (!!edges[j]!=(i==slot && j==slot-1)) return 0;
  }
  return 1;
}

int xp_record(Kernel *k,size_t slot,XProgram *out) {
  if (!k || !out || !slot || slot>=k->done || k->done>MAX_BINDINGS ||
      k->decls.items[slot].origin!=ORIGIN_PROGRAM ||
      k->decls.items[slot-1].origin!=ORIGIN_PROGRAM ||
      strcmp(k->defs[slot].name,"plus") || strcmp(k->defs[slot-1].name,"Word") ||
      !links(k,slot)) return 0;
  const IR *ir=checked_entry(k,slot);
  const Plan *p=&ir->plan;
  IRImage image;
  if (ir_encode(ir,&image) || image.len!=206 || p->inputs!=2 || p->count!=3 ||
      p->arg[0].kind!=M_WORD || p->arg[1].kind!=M_WORD || p->result.kind!=M_MAYBE ||
      p->code[0].op!=M_ARG || p->code[0].x!=0 || p->code[1].op!=M_ARG || p->code[1].x!=1 ||
      p->code[2].op!=M_TRY_ADD || p->code[2].x!=0 || p->code[2].y!=1) return 0;
  EntryId word=entry_identity(k,slot-1);
  XProgram record;
  uint8_t *b=record.bytes;
  memcpy(b,"pv11plus",8);
  memcpy(b+8,image.bytes,206);
  memcpy(b+214,word.definition.v,32);

  WasmFile *wasm=allocate(k,sizeof *wasm);
  WasmFrame *scratch=allocate(k,sizeof *scratch);
  WasmCert wc;
  if (wasm_build(ir,wasm,scratch,&wc) ||
      wasm_validate(ir,wasm->bytes,wasm->len,scratch,&wc)) return 0;
  artifact(b+246,wasm->bytes,(unsigned)wasm->len,wc.cost);
  const Js *js=checked_js(k,slot);
  IRImage target;
  if (!js->scalar || ir_encode(js->scalar,&target) || target.len!=image.len ||
      memcmp(target.bytes,image.bytes,image.len)) return 0;
  artifact(b+314,js->source,(unsigned)js->len,js->cost);
  EvmFile *evm=allocate(k,sizeof *evm);
  EvmCert ec;
  EvmEntry entry={ir,NULL};
  if (evm_build(entry,evm) || evm_validate(entry,evm->bytes,evm->len,&ec)) return 0;
  artifact(b+382,evm->bytes,(unsigned)evm->len,ec.host);
  store_be(b+450,ec.vm.gas,8);
  store_be(b+458,ec.depth,4);
  store_be(b+462,ec.call,8);
  store_be(b+470,ec.create,8);
  store_be(b+478,ec.deploy,8);
  *out=record;
  return 1;
}
