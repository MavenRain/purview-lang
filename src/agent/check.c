/* Machine diagnostics for the same parser, checker and proof predicate
   as the command line and the program database. */
#include <string.h>
#include "front/front.h"
#include "db/program.h"
#include "agent/agent.h"

int parse_program(Kernel *k,const char *source,size_t n) {
  const char *lib="kernel/prelude.lang";
  TokenList t;
  return lex_source(&k->arena,lib,(const char *)domain_source,domain_source_len,&t,&k->diag) &&
         parse_source(&k->arena,lib,ORIGIN_DOMAIN,&t,&k->decls,&k->diag) &&
         lex_source(&k->arena,k->file,source,n,&t,&k->diag) &&
         parse_source(&k->arena,k->file,ORIGIN_PROGRAM,&t,&k->decls,&k->diag);
}

/* File names are byte strings. Copy complete UTF-8 scalars and escape
   malformed bytes individually. A truncated diagnostic must still parse. */
void json_string(FILE *out,const char *s) {
  const unsigned char *p=(const unsigned char *)s;
  fputc('"',out);
  while (*p) {
    unsigned c=*p;
    if (c=='"' || c=='\\') fprintf(out,"\\%c",c);
    else if (c<32) fprintf(out,"\\u%04x",c);
    else if (c<128) fputc(c,out);
    else {
      unsigned n=c<194 ? 0 : c<=223 ? 2 : c<=239 ? 3 : c<=244 ? 4 : 0;
      for (unsigned i=1;i<n;i++) if ((p[i]&192)!=128) n=0;
      if (n && ((c==224 && p[1]<160) || (c==237 && p[1]>=160) ||
                (c==240 && p[1]<144) || (c==244 && p[1]>=144))) n=0;
      if (!n) fprintf(out,"\\u%04x",c);
      else { fwrite(p,1,n,out); p+=n-1; }
    }
    p++;
  }
  fputc('"',out);
}

static const char *hint(const char *code) {
  if (!strcmp(code,"USAGE")) return "Use langc check --json FILE.";
  if (!strcmp(code,"IO")) return "Check the file path and read permission.";
  if (!strcmp(code,"IO_SIZE")) return "Limit the source file to 1048576 bytes.";
  if (!strcmp(code,"LEX_NAT_RANGE")) return "Use a natural number at most 18446744073709551615.";
  if (!strncmp(code,"LEX_",4)) return "Remove the unexpected byte or separate the tokens with a space.";
  if (!strcmp(code,"PARSE_EXPECT")) return "Supply the missing token or close the preceding expression.";
  if (!strcmp(code,"TYPE_INFER")) return "Give the definition or binder an explicit type.";
  if (!strcmp(code,"REFUSE_NAME")) return "Choose a fresh name outside the prelude and kernel operations.";
  if (!strcmp(code,"REFUSE_REC")) return "Put dependencies first and use a supported eliminator.";
  if (!strcmp(code,"REFUSE_TRAP")) return "Use checked arithmetic or provide the required evidence.";
  if (!strcmp(code,"REFUSE_AXIOM")) return "Give the declaration a checked body.";
  if (!strcmp(code,"REFUSE_DATA")) return "Use a checked definition over the supported type constructors.";
  if (strstr(code,"PATH") || strstr(code,"BOUNDARY")) return "Check both endpoints under the stated faces.";
  if (strstr(code,"NAME")) return "Check the spelling and declare the name before use.";
  if (strstr(code,"DEPTH") || strstr(code,"BUDGET") || strstr(code,"MEMORY") ||
      !strcmp(code,"OOM")) return "Split the term into smaller checked definitions.";
  return "Compare the indicated term with its expected type and premises.";
}

/* Classification may unfold a reference or traverse a dependent result.
   Its fresh work and allocation budgets cannot change checking progress.
   The original first error wins even when classification also refuses. */
static int count_laws(Kernel *view,size_t *laws) {
  jmp_buf error;
  view->abort=&error;
  if (setjmp(error)) return 0;
  for (size_t i=0;i<view->done;i++) if (view->decls.items[i].origin==ORIGIN_PROGRAM) {
    view->owner=i;
    view->site=view->decls.items[i].body;
    view->name=view->defs[i].name;
    if (checked_law(view,whnf(view,view->defs[i].value.ty))) (*laws)++;
  }
  return 1;
}

int check_report(Kernel *k,const char *path,int status,FILE *out) {
  size_t parsed=0,typed=0,laws=0;
  for (size_t i=0;i<k->decls.count;i++) if (k->decls.items[i].origin==ORIGIN_PROGRAM) {
    parsed++;
    if (i<k->done) typed++;
  }
  if (!parsed) parsed=k->diag.parsed;
  if (typed) {
    Kernel v={0};
    arena_init(&v.arena,(size_t)256 << 20);
    v.decls=k->decls;
    v.defs=k->defs;
    v.done=k->done;
    v.serial=k->serial;
    v.file=path;
    v.ctx.directed=-1;
    v.fuel=4000000;
    if (!count_laws(&v,&laws) && !status) {
      status=1;
      k->diag=v.diag;
    }
    arena_release(&v.arena);
  }
  fprintf(out,"{\"schema\":\"purview-check-v1\",\"ok\":%s,\"counts\":{\"parsed\":%zu,"
          "\"typed\":%zu,\"laws_discharged\":%zu},\"diagnostics\":[",
          status ? "false" : "true",parsed,typed,laws);
  if (status) {
    Diag *d=&k->diag;
    const char *code=d->code ? d->code : "CHECK_ERROR";
    fputs("{\"code\":",out); json_string(out,code);
    fputs(",\"file\":",out); json_string(out,path);
    fputs(",\"def\":",out); json_string(out,d->subject ? d->subject : d->def);
    fprintf(out,",\"line\":%d,\"col\":%d,\"message\":",d->line,d->col);
    json_string(out,d->msg);
    fputs(",\"hint\":",out); json_string(out,hint(code));
    fputc('}',out);
  }
  fputs("]}\n",out);
  return status;
}
