/* Use exactly the frames already checked against kernel reduction,
   the executable evaluator, IR and both Wasm engines. The JS reader
   consumes those same records. Count absent targets separately. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "oracle.h"
#include "engine.h"

typedef struct {
  IR s;
  ByteIR p;
  EvmEntry entry;
  EvmFile file;
  Geth *g;
  const char *name;
  unsigned hits,errors,none;
  uint64_t min_used,max_used;
} Trial;
static Trial cases[32];
static uint64_t scratch[EVM_SPACE/8];
static unsigned seen,enabled;
static const char *name;
#define REQUIRE(x) do { if (!(x)) { \
  fprintf(stderr,"evm oracle:%d %s: %s\n",__LINE__,name,#x); exit(1); } } while (0)

void oracle_entry(unsigned id,const IR *s,const ByteIR *p,const IRImage *ir) {
  name=s?s->entry.name:p->entry.name;
  REQUIRE(id<32 && !cases[id].name && (!s)!=(!p));
  if (!seen) geth_controls();
  seen++;
  Trial *t=cases+id;
  if (s) { t->s=*s; t->entry.scalar=&t->s; t->name=t->s.entry.name; }
  else { t->p=*p; t->entry.packet=&t->p; t->name=t->p.entry.name; }
  const char *e=evm_build(t->entry,&t->file);
  if (p && (p->pages?(p->op!=8 && p->op!=9):p->op>1)) {
    REQUIRE(e && !strcmp(e,"REFUSE_TARGET"));
    return;
  }
  REQUIRE(!e);
  const EvmCert *c=&t->file.cert;
  REQUIRE(t->file.len==10+c->body+ir->len+64);
  REQUIRE(!memcmp(t->file.bytes+10+c->body,ir->bytes,ir->len));
  EvmCert checked;
  REQUIRE(!evm_validate(t->entry,t->file.bytes,t->file.len,&checked));
  REQUIRE(c->vm.gas==checked.vm.gas && c->create==checked.create);
  /* Two contiguous caller spans. Derive X independently. The largest
     continuation that fits at the forwarding threshold is the margin. */
  uint64_t words=(c->input+c->output+31)/32;
  uint64_t margin=(c->vm.gas-1)/63;
  for (unsigned warm=0;warm<=1;warm++) {
    EvmCaller caller={.warm=warm,.prefix=38,.inSize=c->input,.outAt=c->input,
                      .outSize=c->output,.tail=margin,.depth=c->depth};
    caller.available=38+(warm?100:2600)+3*words+words*words/512+c->vm.gas+margin;
    REQUIRE(evm_forward(c->vm.gas,c->depth,&caller));
    caller.tail++;
    REQUIRE(!evm_forward(c->vm.gas,c->depth,&caller));
    caller.tail=0; caller.available--;
    REQUIRE(!evm_forward(c->vm.gas,c->depth,&caller));
  }
  REQUIRE(evm_affords(c->deploy,c->deploy,c->deploy));
  REQUIRE(!evm_affords(c->deploy,c->deploy-1,c->deploy));
  REQUIRE(!evm_affords(c->call,c->call,c->call-1));
  t->g=geth_open(name,t->file.bytes,t->file.len,c->create,c->vm.gas);
  enabled++;
}

void oracle_case(unsigned id,const uint8_t *in,size_t n,const uint8_t *out,size_t m,
                 const char *refusal) {
  REQUIRE(id<32 && cases[id].name);
  Trial *t=cases+id;
  name=t->name;
  if (refusal) t->errors++;
  else t->hits++;
  if (!t->g) return;
  uint8_t result[BYTE_OUT+1];
  memset(result,0xba,sizeof result);
  const EvmCert *c=&t->file.cert;
  EvmPermit permit={c->host,c->vm.gas,c->depth};
  size_t length=SIZE_MAX;
  if (!refusal && t->hits==1) {
    EvmPermit one_less=permit;
    one_less.gas--;
    for (unsigned i=0;i<2;i++) {
      const char *bad=evm_launch(t->entry,t->file.bytes,t->file.len,i?NULL:&one_less,
                                 scratch,sizeof scratch,in,n,result,c->output,&length);
      REQUIRE(bad && !strcmp(bad,"REFUSE_GAS") && length==SIZE_MAX);
      for (size_t j=0;j<=c->output;j++) REQUIRE(result[j]==0xba);
    }
  }
  const char *e=evm_launch(t->entry,t->file.bytes,t->file.len,&permit,scratch,sizeof scratch,
                           in,n,result,c->output,&length);
  uint64_t used=0;
  if (refusal) {
    REQUIRE(e && !strcmp(e,refusal) && !m && length==SIZE_MAX);
  } else {
    if (e) fprintf(stderr,"%s refused at %u (%zu bytes): %s\n",name,t->hits,n,e);
    REQUIRE(!e && length==m && m>0 && !memcmp(out,result,m));
    used=evm_spent(scratch);
    REQUIRE(used && used<=c->vm.gas);
    if (!t->min_used || used<t->min_used) t->min_used=used;
    if (used>t->max_used) t->max_used=used;
    if (m==2 && (t->entry.packet || t->s.plan.result.kind==M_MAYBE)) {
      REQUIRE(!out[0] && !out[1]);
      t->none++;
    }
  }
  for (size_t i=m;i<=c->output;i++) REQUIRE(result[i]==0xba);
  geth_compare(t->g,in,n,out,m,used);
}

void oracle_end(unsigned entries,unsigned answers,unsigned errors) {
  unsigned hit=0,bad=0,none=0,excluded=0,other=0;
  REQUIRE(seen==entries && enabled==((entries==31 || entries==3 || entries==7)?entries:2u));
  for (unsigned i=0;i<32;i++) {
    Trial *t=cases+i;
    if (!t->name) continue;
    name=t->name;
    REQUIRE(t->hits && t->errors);
    if (!t->g) {
      excluded+=t->hits; other+=t->errors;
      printf("evm %s: REFUSE_TARGET (%u answers and %u shared refusals outside profile)\n",
             name,t->hits,t->errors);
      continue;
    }
    geth_close(t->g);
    hit+=t->hits; bad+=t->errors; none+=t->none;
    EvmCert *c=&t->file.cert;
    printf("evm %s: answers=%u none=%u refusals=%u runtime=%u init=%zu peak=%u end=%u "
           "gas=%llu call=%llu create=%llu deploy=%llu used=%llu..%llu\n",name,t->hits,t->none,
           t->errors,c->runtime,t->file.len,c->vm.peak,c->vm.memory,
           (unsigned long long)c->vm.gas,(unsigned long long)c->call,
           (unsigned long long)c->create,(unsigned long long)c->deploy,
           (unsigned long long)t->min_used,(unsigned long long)t->max_used);
  }
  REQUIRE(hit+excluded==answers && bad+other==errors);
  if (entries==31) REQUIRE(hit==136057 && none==486 && bad==93);
  if (entries==3) REQUIRE(hit==1571 && none==235 && bad==13);
  if (entries==7) REQUIRE(hit==42756 && none==6097 && bad==14);
  if (entries==2) REQUIRE(hit==16386 && !none && bad==10);
  if (entries==11) REQUIRE(hit==8176 && none==25 && bad==10);
  if (entries==17) REQUIRE(hit==125 && !none && bad==10);
  printf("evm: %u images, %u matched answers (%u none), %u refused inputs, "
         "%u unsupported selectors, zero mismatches\n",enabled,hit,none,bad,seen-enabled);
}
