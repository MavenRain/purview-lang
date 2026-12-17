/* File and text boundaries are outside the execution contract. Source
   checking and entry selection precede any read or creation of a module. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "kernel/profile.h"
#include "target/command.h"
#include "target/wasm.h"
#include "target/byte.h"
#include "target/js.h"
#include "target/evm.h"

static int io(Kernel *k, const char *path) {
  diag_fail(&k->diag,"IO",NULL,"cannot read or create artifact %s",path);
  return 2;
}

static int save(Kernel *k, const char *path, const uint8_t *bytes, size_t n) {
  int fd=open(path,O_WRONLY|O_CREAT|O_EXCL,0600);
  if (fd<0) return io(k,path);
  size_t done=0;
  while (done<n) {
    ssize_t wrote=write(fd,bytes+done,n-done);
    if (wrote<0 && errno==EINTR) continue;
    if (wrote<=0) break;
    done+=(size_t)wrote;
  }
  if (close(fd) || done!=n) {
    (void)unlink(path);
    return io(k,path);
  }
  return 0;
}

static int load_file(Kernel *k, const char *path, uint8_t *buf, size_t cap, size_t *n) {
  FILE *f=fopen(path,"rb");
  if (!f) return io(k,path);
  *n=fread(buf,1,cap,f);
  int extra=fgetc(f)!=EOF;
  int failed=ferror(f);
  if (fclose(f) || failed) return io(k,path);
  if (extra) *n=cap+1; /* Rejected on length alone. */
  return 0;
}

static void layout(MType t) {
  switch (t.kind) {
  case M_WORD: fputs("nat:be64",stdout); break;
  case M_INDEX: printf("fin(%llu):be64",(unsigned long long)(t.hi+1)); break;
  case M_UNIT: fputs("unit:empty",stdout); break;
  case M_BOOL: fputs("flag:00|01",stdout); break;
  case M_MAYBE: fputs("option-nat:00|01+be64",stdout); break;
  }
}

static void show(const IR *ir, const WasmCert *wasm, size_t bytes) {
  const Plan *p=&ir->plan;
  char name[65],rules[65],ty[65];
  hash_hex(ir->entry.definition,name);
  hash_hex(ir->entry.rules,rules);
  hash_hex(ir->entry.type,ty);
  printf("%s-v1 entry=%s hash=%s type=%s rules=%s\n",
         wasm ? "wasm" : "ir",ir->entry.name,name,ty,rules);
  printf("inputs=%u instructions=%u input_bytes=%u output_max=%u artifact_bytes=%zu\n",
         p->inputs,p->count,ir->layout.input_bytes,ir->layout.output_bytes,bytes);
  Budget b=wasm ? wasm->cost : ir->cost;
  printf("steps=%llu frames=%llu stack=%llu bytes=%llu\n",
         (unsigned long long)b.steps,(unsigned long long)b.frames,
         (unsigned long long)b.stack,(unsigned long long)b.bytes);
  printf("max_inputs=%u max_instructions=%u max_input_bytes=%u max_output_bytes=%u "
         "max_ir_bytes=%u\n",M_INPUTS,M_STEPS,M_BYTES,IR_MAX_OUTPUT,IR_MAX_BYTES);
  fputs("input=[",stdout);
  for (unsigned i=0;i<p->inputs;i++) {
    if (i) putchar(',');
    layout(p->arg[i]);
  }
  fputs("] output=00+",stdout);
  layout(p->result);
  putchar('\n');
  if (wasm) {
    printf("max_module_bytes=%u max_ops=%u max_locals=%u max_operands=%u labels=%u\n",
           WASM_MAX_BYTES,WASM_OPS,WASM_LOCALS,WASM_STACK,WASM_LABELS);
    printf("run(i32)->i32 memory=1:1 input_at=0 output_at=%u reject=0 "
           "ops=%u locals=%u peak=%u\n",WASM_OUT,wasm->ops,wasm->locals,wasm->peak);
  } else {
    static const char *const op[]={
      "arg","nat","flag","unit","index","value","none","some","if",
      "add","mul","sub","le","eq","try-add","try-mul","div","mod"
    };
    for (unsigned i=0;i<p->count;i++) {
      Step s=p->code[i];
      printf("%u %s %u %u %u %llu\n",i,op[s.op],s.x,s.y,s.z,(unsigned long long)s.imm);
    }
  }
}

static Budget limits(Kernel *k, int argc, char **argv, Budget cost) {
  if (argc==2) return cost;
  Budget b;
  b.steps=scalar_decimal(k,argv[3]);
  b.frames=scalar_decimal(k,argv[4]);
  b.stack=scalar_decimal(k,argv[5]);
  b.bytes=scalar_decimal(k,argv[6]);
  return b;
}

static int common(Kernel *k, const IR *ir, int run, int argc, char **argv) {
  IRImage *image=allocate(k,sizeof *image);
  if (!run) {
    const char *e=ir_encode(ir,image);
    if (e) refuse(k,e,"cannot encode checked IR");
    if (argc) return save(k,argv[1],image->bytes,image->len);
    show(ir,NULL,image->len);
    return 0;
  }
  if (load_file(k,argv[0],image->bytes,sizeof image->bytes,&image->len)) return 2;
  IR *decoded=allocate(k,sizeof *decoded);
  const char *e=ir_decode(ir,image->bytes,image->len,decoded);
  if (e) refuse(k,e,"expected the complete IR for this entry");
  Budget b=limits(k,argc,argv,decoded->cost);
  uint8_t input[M_BYTES];
  scalar_hex(k,argv[1],input,decoded->layout.input_bytes);
  Frame *frame=allocate(k,sizeof *frame);
  e=ir_run(decoded,&b,frame,sizeof *frame,input,decoded->layout.input_bytes);
  if (e) refuse(k,e,"IR admission failed");
  print_hex(frame->output,frame->written);
  return 0;
}

static size_t byte_hex(Kernel *k,const char *s,uint8_t *input,int raw) {
  size_t len=strlen(s);
  if (len<2 || (len&1) || len>2+2*(raw?PV_INPUT:BYTE_IN))
    refuse(k,"REFUSE_ENCODING","expected bounded lower-case hex bytes");
  unsigned n=(unsigned)(len-2)/2;
  scalar_hex(k,s,input+(raw?8:0),n);
  if (!raw) return n;
  set_word(input,n,8);
  return n+8;
}

static void show_byte(const ByteIR *ir,const char *format,Budget b,size_t size) {
  char def[65],rules[65],type[65];
  hash_hex(ir->entry.definition,def);
  hash_hex(ir->entry.rules,rules);
  hash_hex(ir->entry.type,type);
  printf("%s entry=%s hash=%s type=%s rules=%s\n",format,ir->entry.name,def,type,rules);
  printf("instructions=1 %s=%u input=be64+bytes output=00+(00|01+be64+bytes) "
         "input_max=%u output_max=%u artifact_bytes=%zu\n",
         ir->pages?"pageRun":"byteRun",ir->op,BYTE_IN,BYTE_OUT,size);
  printf("steps=%llu frames=%llu stack=%llu bytes=%llu\n",
         (unsigned long long)b.steps,(unsigned long long)b.frames,
         (unsigned long long)b.stack,(unsigned long long)b.bytes);
}

int byte_profile(Kernel *k,size_t slot,const char *cmd,int argc,char **argv) {
  int cert=!strcmp(cmd,"certify"), raw=!strcmp(cmd,"eval");
  ByteIR *ir=checked_bytes(k,slot);
  if (cert) {
    if (argc) refuse(k,"REFUSE_ARGS","certify expects one entry name");
    show_byte(ir,ir->pages?"pages-v1":"bytes-v1",ir->cost,0);
    return 0;
  }
  if (argc!=1) refuse(k,"REFUSE_ARGS","expected one byte string for evaluation");
  uint8_t *in=allocate(k,BYTE_IN),*out=allocate(k,BYTE_OUT);
  size_t n=byte_hex(k,argv[0],in,raw),z;
  const char *e=byte_eval(ir,&ir->cost,in,n,out,BYTE_OUT,&z);
  if (e) refuse(k,e,"byte input refused");
  if (!raw) print_hex(out,z);
  else if (!out[1]) puts("ok none");
  else { fputs("ok some ",stdout); print_hex(out+10,z-10); }
  return 0;
}

static int byte_target(Kernel *k,size_t slot,const char *cmd,int argc,char **argv,int run,int check) {
  ByteIR *ir=checked_bytes(k,slot);
  int wasm=strcmp(cmd,"ir") && strcmp(cmd,"run-ir");
  size_t cap=wasm?BYTE_WASM_SPACE:BYTE_IR_SPACE;
  void *space=allocate(k,cap);
  Budget cost=ir->cost;
  ByteFile *file=wasm?allocate(k,sizeof *file):NULL;
  IRImage *image=wasm?NULL:allocate(k,sizeof *image);
  uint8_t *data=wasm?file->bytes:image->bytes;
  const char *e;
  if (!run && !check) {
    e=wasm?byte_build(ir,file,space,cap,&cost):byte_ir_encode(ir,image);
    if (e) refuse(k,e,"cannot encode checked byte entry");
    size_t n=wasm?file->len:image->len;
    if (argc) return save(k,argv[1],data,n);
    if (!strcmp(cmd,"build")) print_hex(data,n);
    else {
      show_byte(ir,ir->pages?(wasm?"wasm-pages-v1":"pvir-v3"):
                             (wasm?"wasm-bytes-v1":"pvir-v2"),cost,n);
      if (wasm) printf("run(i32)->i32 memory=1:1 input_at=%u output_at=%u reject=0\n",
                       BYTE_AT,BYTE_RESULT);
    }
    return 0;
  }
  size_t n;
  if (load_file(k,argv[0],data,wasm?module_bound(ir):IR_MAX_BYTES,&n)) return 2;
  if (wasm) e=byte_validate(ir,data,n,space,cap,&cost);
  else {
    ByteIR *decoded=allocate(k,sizeof *decoded);
    e=byte_ir_decode(ir,data,n,decoded);
    ir=decoded;
  }
  if (e) refuse(k,e,"expected the complete artifact for this byte entry");
  if (check) { puts("ok"); return 0; }
  Budget b=limits(k,argc,argv,cost);
  uint8_t *input=allocate(k,BYTE_IN),*out=allocate(k,BYTE_OUT);
  size_t len=byte_hex(k,argv[1],input,0),z;
  e=wasm?byte_launch(ir,data,n,&b,space,cap,input,len,out,BYTE_OUT,&z):
         byte_ir_run(ir,&b,space,cap,input,len,out,BYTE_OUT,&z);
  if (e) refuse(k,e,"byte execution refused before entry");
  print_hex(out,z);
  return 0;
}

static int js_target(Kernel *k,size_t slot,int argc,char **argv,int run,int check) {
  const Js *j=checked_js(k,slot);
  if (!run && !check) {
    if (argc) return save(k,argv[1],j->source,j->len);
    const EntryId *id=j->scalar?&j->scalar->entry:&j->packet->entry;
    char def[65],rules[65],type[65];
    hash_hex(id->definition,def);
    hash_hex(id->rules,rules);
    hash_hex(id->type,type);
    printf("js-v1 entry=%s hash=%s type=%s rules=%s\n",id->name,def,type,rules);
    printf("input_max=%u output_max=%u artifact_bytes=%zu\n",j->input,j->output,j->len);
    printf("steps=%llu frames=%llu stack=%llu bytes=%llu\n",
           (unsigned long long)j->cost.steps,(unsigned long long)j->cost.frames,
           (unsigned long long)j->cost.stack,(unsigned long long)j->cost.bytes);
    return 0;
  }
  uint8_t *file=allocate(k,JS_MAX);
  size_t n;
  if (load_file(k,argv[0],file,JS_MAX,&n)) return 2;
  if (n!=j->len || memcmp(file,j->source,n))
    refuse(k,"REFUSE_MODULE","expected the complete JS module for this entry");
  if (check) { puts("ok"); return 0; }
  Budget b=limits(k,argc,argv,j->cost);
  uint8_t *input=allocate(k,BYTE_IN);
  if (j->scalar) {
    n=j->input;
    scalar_hex(k,argv[1],input,j->input);
  } else n=byte_hex(k,argv[1],input,0);
  js_run(k,j,&b,input,n);
  return 0;
}

static void show_evm(EvmEntry entry,const EvmFile *file) {
  const EntryId *id=entry.scalar?&entry.scalar->entry:&entry.packet->entry;
  char def[65],rules[65],type[65];
  hash_hex(id->definition,def);
  hash_hex(id->rules,rules);
  hash_hex(id->type,type);
  const EvmCert *c=&file->cert;
  printf("evm-v1 entry=%s hash=%s type=%s rules=%s\n",id->name,def,type,rules);
  printf("fork=cancun cost_version=1 value=0 input_max=%u output_max=%u\n",c->input,c->output);
  printf("body=%u runtime=%u init=%zu ops=%u peak=%u memory=%u depth=%u\n",
         c->body,c->runtime,file->len,c->vm.ops,c->vm.peak,c->vm.memory,c->depth);
  printf("gas=%llu call_total_max=%llu create_frame=%llu create_total=%llu\n",
         (unsigned long long)c->vm.gas,(unsigned long long)c->call,
         (unsigned long long)c->create,(unsigned long long)c->deploy);
  printf("steps=%llu frames=%llu stack=%llu bytes=%llu\n",
         (unsigned long long)c->host.steps,(unsigned long long)c->host.frames,
         (unsigned long long)c->host.stack,(unsigned long long)c->host.bytes);
}

static int evm_target(Kernel *k,size_t slot,const char *cmd,int argc,char **argv) {
  int run=!strcmp(cmd,"run-evm"),check=!strcmp(cmd,"check-evm");
  if (run) {
    if (argc==2) refuse(k,"REFUSE_GAS","supply --gas at entry");
    if ((argc!=4 && (argc!=9 || strcmp(argv[4],"--limits"))) || strcmp(argv[2],"--gas"))
      refuse(k,"REFUSE_ARGS","expected artifact, input, --gas G and optional four limits");
  } else if (check?argc!=1:(argc && (argc!=2 || strcmp(argv[0],"-o"))))
    refuse(k,"REFUSE_ARGS","wrong target arguments");
  EvmEntry entry={0};
  if (byte_candidate(k->defs[slot].value)) entry.packet=checked_bytes(k,slot);
  else entry.scalar=checked_entry(k,slot);
  EvmFile *file=allocate(k,sizeof *file);
  const char *e=evm_build(entry,file);
  if (e) refuse(k,e,"cannot encode checked EVM entry");
  if (!run && !check) {
    if (argc) return save(k,argv[1],file->bytes,file->len);
    show_evm(entry,file);
    return 0;
  }
  if (load_file(k,argv[0],file->bytes,sizeof file->bytes,&file->len)) return 2;
  e=evm_validate(entry,file->bytes,file->len,&file->cert);
  if (e) refuse(k,e,"expected the complete EVM artifact for this entry");
  if (check) { puts("ok"); return 0; }
  /* Fixed order: limits refuse before gas. */
  Budget host=limits(k,argc-2,argv+2,file->cert.host);
  uint64_t gas=scalar_decimal(k,argv[3]);
  EvmPermit permit={host,gas,file->cert.depth};
  uint8_t *input=allocate(k,BYTE_IN),*output=allocate(k,BYTE_OUT);
  size_t n=file->cert.input,written;
  if (entry.scalar) scalar_hex(k,argv[1],input,(unsigned)n);
  else n=byte_hex(k,argv[1],input,0);
  e=evm_launch(entry,file->bytes,file->len,&permit,allocate(k,EVM_SPACE),EVM_SPACE,
               input,n,output,BYTE_OUT,&written);
  if (e) refuse(k,e,"EVM admission failed");
  print_hex(output,written);
  return 0;
}

int target_command(Kernel *k, size_t slot, const char *cmd, int argc, char **argv) {
  if (!strcmp(cmd,"evm") || !strcmp(cmd,"check-evm") || !strcmp(cmd,"run-evm"))
    return evm_target(k,slot,cmd,argc,argv);
  int run=!strcmp(cmd,"run-wasm") || !strcmp(cmd,"run-ir") || !strcmp(cmd,"run-js");
  int abi=!strcmp(cmd,"abi"), check=!strcmp(cmd,"check-wasm") || !strcmp(cmd,"check-js");
  if (run) {
    if (argc!=2 && (argc!=7 || strcmp(argv[2],"--limits")))
      refuse(k,"REFUSE_ARGS","expected artifact, input and optional four limits");
  } else if (abi || check) {
    if (argc!=check) refuse(k,"REFUSE_ARGS","wrong number of target arguments");
  } else if (argc && (argc!=2 || strcmp(argv[0],"-o"))) {
    refuse(k,"REFUSE_ARGS","expected no options or -o NEW");
  }
  if (!strcmp(cmd,"js") || !strcmp(cmd,"check-js") || !strcmp(cmd,"run-js"))
    return js_target(k,slot,argc,argv,run,check);
  if (byte_candidate(k->defs[slot].value)) return byte_target(k,slot,cmd,argc,argv,run,check);
  const IR *ir=checked_entry(k,slot);
  if (!strcmp(cmd,"ir") || !strcmp(cmd,"run-ir")) return common(k,ir,run,argc,argv);
  WasmFile *file=allocate(k,sizeof *file);
  WasmFrame *frame=allocate(k,sizeof *frame);
  WasmCert cert;
  if (!run && !check) {
    const char *e=wasm_build(ir,file,frame,&cert);
    if (e) refuse(k,e,"cannot build a checked module");
    if (argc) return save(k,argv[1],file->bytes,file->len);
    if (abi) show(ir,&cert,file->len);
    else print_hex(file->bytes,file->len);
    return 0;
  }
  if (load_file(k,argv[0],file->bytes,sizeof file->bytes,&file->len)) return 2;
  const char *e=wasm_validate(ir,file->bytes,file->len,frame,&cert);
  if (e) refuse(k,e,"expected the complete Wasm module for this entry");
  if (check) {
    puts("ok");
    return 0;
  }
  Budget b=limits(k,argc,argv,cert.cost);
  uint8_t input[M_BYTES], output[IR_MAX_OUTPUT];
  size_t n=0;
  scalar_hex(k,argv[1],input,ir->layout.input_bytes);
  e=wasm_launch(ir,file->bytes,file->len,&b,frame,sizeof *frame,
                input,ir->layout.input_bytes,output,sizeof output,&n);
  if (e) refuse(k,e,"Wasm admission failed");
  print_hex(output,n);
  return 0;
}
