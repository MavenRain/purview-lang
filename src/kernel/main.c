/* The Purview entry point. Only checked definitions reach evaluation.
   The kit writer is linked in the comparison target only. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "front/front.h"
#include "kernel/kernel.h"
#include "db/program.h"
#include "target/command.h"
#include "target/byte.h"

static int read_file(Kernel *k) {
  char *buf = allocate(k,SOURCE_MAX_BYTES+1);
  FILE *f = fopen(k->file,"rb");
  if (!f) return diag_fail(&k->diag,"IO",NULL,"cannot open %s",k->file);
  size_t len = fread(buf,1,SOURCE_MAX_BYTES+1,f);
  int fail = ferror(f);
  if (fclose(f) || fail) return diag_fail(&k->diag,"IO",NULL,"cannot read %s",k->file);
  if (len > SOURCE_MAX_BYTES) return diag_fail(&k->diag,"IO_SIZE",NULL,"file exceeds 1 MiB");
  TokenList tokens;
  const char *prelude = "kernel/prelude.lang";
  return lex_source(&k->arena,prelude,(const char *)domain_source,domain_source_len,&tokens,&k->diag) &&
         parse_source(&k->arena,prelude,ORIGIN_DOMAIN,&tokens,&k->decls,&k->diag) &&
         lex_source(&k->arena,k->file,buf,len,&tokens,&k->diag) &&
         parse_source(&k->arena,k->file,ORIGIN_PROGRAM,&tokens,&k->decls,&k->diag);
}

static size_t select_entry(Kernel *k, const char *name) {
  k->name = name;
  for (size_t i = 0; i < k->done; i++) {
    Decl *d = &k->decls.items[i];
    if (d->origin == ORIGIN_PROGRAM && !strcmp(k->defs[i].name,name)) {
      k->site = d->body;
      k->owner = i;
      return i;
    }
  }
  refuse(k,"REFUSE_ENTRY","unknown program definition");
  return 0;
}

static int is_target_command(const char *cmd) {
  return !strcmp(cmd,"build") || !strcmp(cmd,"js") || !strcmp(cmd,"evm") ||
         !strcmp(cmd,"ir") || !strcmp(cmd,"abi") || !strcmp(cmd,"check-wasm") ||
         !strcmp(cmd,"run-ir") || !strcmp(cmd,"run-wasm") ||
         !strcmp(cmd,"check-js") || !strcmp(cmd,"run-js") ||
         !strcmp(cmd,"check-evm") || !strcmp(cmd,"run-evm");
}

static int is_kernel_command(const char *cmd) {
  return !strcmp(cmd,"check") || !strcmp(cmd,"evidence") ||
         !strcmp(cmd,"certify") || !strcmp(cmd,"eval") || !strcmp(cmd,"eval-hex");
}

static int usage(void) {
  fputs("usage: langc check FILE | evidence FILE NAME | certify FILE NAME | eval FILE NAME [ARG ...] | "
        "eval-hex FILE NAME 0xHEX\n"
        "       langc ir|build|js|evm FILE NAME [-o NEW] | abi FILE NAME\n"
        "       langc check-wasm|check-js|check-evm FILE NAME ARTIFACT\n"
        "       langc run-ir|run-wasm|run-js FILE NAME ARTIFACT 0xHEX [--limits STEPS FRAMES STACK BYTES]\n"
        "       langc run-evm FILE NAME ARTIFACT 0xHEX --gas G [--limits STEPS FRAMES STACK BYTES]\n",stderr);
  return 2;
}

static int run(Kernel *k, int argc, char **argv) {
  jmp_buf failure;
  k->abort = &failure;
  if (setjmp(failure)) return 1;
  k->file = argv[2];
  if (!strcmp(argv[1],"check") && argc != 3)
    refuse(k,"REFUSE_ARGS","check expects one file");
  if (!strcmp(argv[1],"evidence")) {
    if (argc < 4) refuse(k,"REFUSE_ARGS","missing entry name");
    if (argc > 4) refuse(k,"REFUSE_ARGS","evidence expects one entry name");
  }
  if (strcmp(argv[1],"check") && argc < 4)
    refuse(k,"REFUSE_ARGS","missing entry name");
  if (!read_file(k)) return !strncmp(k->diag.code,"IO",2) ? 2 : 1;
  program(k);
  k->name = NULL;
  k->site = NULL;
  if (!strcmp(argv[1],"check")) {
    puts("ok");
    return 0;
  }
  if (!strcmp(argv[1],"evidence")) {
    size_t index = select_entry(k,argv[3]);
    report_evidence(k,index);
    return 0;
  }
  size_t index = select_entry(k,argv[3]);
  if (is_target_command(argv[1])) return target_command(k,index,argv[1],argc-4,argv+4);
  if (byte_candidate(k->defs[index].value))
    return byte_profile(k,index,argv[1],argc-4,argv+4);
  profile(k,k->defs[index].value,argv[1],argc-4,argv+4);
  return 0;
}

int main(int argc, char **argv) {
  if (argc>=2 && (!strcmp(argv[1],"--db") || !strcmp(argv[1],"--tx") ||
      !strcmp(argv[1],"add") || !strcmp(argv[1],"update") ||
      !strcmp(argv[1],"rename") || !strcmp(argv[1],"query") ||
      !strcmp(argv[1],"verify") || !strcmp(argv[1],"export")))
    return database_cli(argc,argv);
  if (argc < 3 || (!is_kernel_command(argv[1]) && !is_target_command(argv[1])))
    return usage();
  Kernel k = {0};
  k.fuel = 4000000;
  arena_init(&k.arena,(size_t)256 << 20);
  int status = run(&k,argc,argv);
  if (!status && (fflush(stdout) || ferror(stdout))) status = 2;
  if (k.diag.set) diag_print(&k.diag,stderr);
  arena_release(&k.arena);
  return status;
}
