/* Bind the separate T, Q and P before appending the supplied Wr or Wc.
   Only the complete S8 verifier can return rows to this adapter. */
#include "agent/rpc.h"
#include "bytes/page.h"

static int decode(const Json *v,Writer *pool,Slice *b,int optional) {
  *b=(Slice){0,0};
  if (optional && v && v->kind=='n') return 1;
  if (!v || v->kind!='"' || strncmp(v->s,"0x",2)) return 0;
  unsigned start=pool->n;
  for (const char *p=v->s+2;*p;p+=2) {
    int hi=digit16(p[0]),lo=digit16(p[1]);
    if (hi<0 || lo<0) return 0;
    put(pool,hi*16+lo);
    if (pool->bad) return 0;
  }
  *b=(Slice){pool->p+start,pool->n-start};
  return 1;
}
static void hex(FILE *f,Slice s) {
  if (!s.p) { fputs("null",f); return; }
  fputs("\"0x",f);
  for (unsigned i=0;i<s.n;i++) fprintf(f,"%02x",(unsigned)s.p[i]);
  fputc('"',f);
}
static void rows(FILE *f,const Table *t) {
  fputc('[',f);
  for (unsigned i=0;i<t->n;i++) {
    fputs(i ? ",[" : "[",f);
    hex(f,t->row[i].key); fputc(',',f); hex(f,t->row[i].value);
    fputc(']',f);
  }
  fputc(']',f);
}
static int result(FILE *f,Slice reply,unsigned mode,int change) {
  unsigned m,more;
  Range span,next;
  Table items,after;
  if (!flag(&reply,&m) || mode!=m || !edge(&reply,&span.lo) || !edge(&reply,&span.hi) ||
      !table(&reply,m,change,0,&items) || !table(&reply,m,0,0,&after) ||
      !flag(&reply,&more) ||
      (more && (!field(&reply,KEY+1,&next.lo) || !edge(&reply,&next.hi))) ||
      reply.n) return refused(f,"RESULT");
  fprintf(f,"{\"ok\":true,\"profile\":\"s8-v6\",\"mode\":\"%s\",\"claim\":\"%s\",\"lower\":",
          mode==MERKLEDB ? "MerkleDB" : "Ethereum",change ? "change" : "range");
  hex(f,span.lo);
  fputs(",\"upper\":",f); hex(f,span.hi);
  fputs(",\"rows\":",f); rows(f,&items);
  fputs(",\"receiver\":",f); rows(f,&after);
  fputs(",\"continuation\":",f);
  if (more) {
    fputs("{\"lower\":",f); hex(f,next.lo);
    fputs(",\"upper\":",f); hex(f,next.hi);
    fputc('}',f);
  } else fputs("null",f);
  fputc('}',f);
  return 0;
}

int page_tool(const Json *args,FILE *out) {
  if (!ONLY(args,"profile","mode","claim","format","root","lower","upper","limit","receiver","witness"))
    return refused(out,"FIELDS");
  const char *profile=string_field(args,"profile"), *format=string_field(args,"format");
  const char *name=string_field(args,"mode"), *claim=string_field(args,"claim");
  if (!profile || strcmp(profile,"s8-v6")) return refused(out,"PROFILE");
  if (!format || strcmp(format,"finite")) return refused(out,"UNSUPPORTED_PROOF");
  if (!name || (strcmp(name,"MerkleDB") && strcmp(name,"Ethereum"))) return refused(out,"MODE");
  unsigned mode=!strcmp(name,"MerkleDB") ? MERKLEDB : ETHEREUM;
  if (!claim || (strcmp(claim,"range") && strcmp(claim,"change"))) return refused(out,"CLAIM");
  int change=!strcmp(claim,"change");
  const Json *amount=member(args,"limit");
  if (!amount || amount->kind!='0' || strlen(amount->s)>2 ||
      strspn(amount->s,"0123456789")!=strlen(amount->s)) return refused(out,"LIMIT");
  unsigned limit=0;
  for (const char *p=amount->s;*p;p++) limit=10*limit+(*p-'0');
  if (!limit || limit>ROWS) return refused(out,"LIMIT");
  uint8_t raw[PV_INPUT],packet[PV_INPUT],answer[PV_OUTPUT];
  Writer pool={raw,0,PV_INPUT,0},w={packet,0,PV_INPUT,0};
  Slice root,lo,hi,base,witness;
  if (!decode(member(args,"root"),&pool,&root,mode==MERKLEDB) ||
      (root.p && root.n!=WIDTH)) return refused(out,"ROOT");
  if (!decode(member(args,"lower"),&pool,&lo,1) || !decode(member(args,"upper"),&pool,&hi,1) ||
      (lo.p && hi.p && order(lo,hi)>0)) return refused(out,pool.bad ? "BYTES" : "BOUNDS");
  if (!decode(member(args,"receiver"),&pool,&base,0)) return refused(out,pool.bad ? "BYTES" : "RECEIVER");
  if (!decode(member(args,"witness"),&pool,&witness,0) || !witness.n)
    return refused(out,pool.bad ? "BYTES" : "MALFORMED");
  if (witness.p[0]!=mode) return refused(out,"MODE");
  Table receiver;
  Slice check=base;
  unsigned count;
  if (base.n>=8 && !number(&check,ROWS,&count)) return refused(out,"ROWS");
  check=base;
  if (!table(&check,mode,0,0,&receiver) || check.n) return refused(out,"RECEIVER");
  /* Check physical account syntax on a private table. The verifier
     still gets the exact input and may keep a partial local exterior. */
  if (mode==ETHEREUM && !convert(&receiver,NULL,0,0,0)) return refused(out,"RECEIVER");
  put(&w,mode); put(&w,root.p!=NULL);
  if (root.p) write_bytes(&w,root.p,root.n);
  option_field(&w,lo); option_field(&w,hi);
  put(&w,1); write_number(&w,limit);
  write_bytes(&w,base.p,base.n);
  write_bytes(&w,witness.p,witness.n);
  if (w.bad) return refused(out,"BYTES");
  unsigned n=pv_page(change ? CHANGE_CHECK : RANGE_CHECK,packet,w.n,answer);
  if (n==PV_NONE || !n || n>PV_OUTPUT) return refused(out,"MALFORMED");
  if (answer[0]==ROOT_MISMATCH) return refused(out,"ROOT_MISMATCH");
  if (answer[0]==FULL) return refused(out,"CAPACITY");
  if (answer[0]==EMPTY_RANGE) return refused(out,"EMPTY_RANGE");
  if (answer[0]!=ACCEPT) return refused(out,"INVALID");
  return result(out,(Slice){answer+1,n-1},mode,change);
}
