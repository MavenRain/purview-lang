/* Extra file client for the second target. The first three clients and
   their totals still run separately. Use the same process checks. */
static char js[1200];

static void make_js(char *path,char *entry) {
  source=path;
  name=entry;
  RUN(0,"","js",source,name,"-o",js);
  RUN(0,"ok\n","check-js",source,name,js);
  expect(0,"",(char *[]){"node","--check",js,NULL});
  validated++;
}

static void compare_js(int ec,char *hex,const char *want) {
  RUN(ec,want,"eval-hex",source,name,hex);
  RUN(ec,want,"run-js",source,name,js,hex);
  comparisons++;
}

static void reject_changes(void) {
  static char file[524289];
  FILE *f=fopen(js,"r+b");
  REQUIRE(f);
  size_t n=fread(file,1,sizeof file,f);
  REQUIRE(n>512 && n<sizeof file && !ferror(f) && file[n-1]=='\n');
  file[n]=0;
  REQUIRE(strlen(file)==n);
  const char *ir_text=strstr(file,"export const ir = '");
  const char *charge=strstr(file,"export const steps = ");
  REQUIRE(ir_text && charge);
  ir_text+=strlen("export const ir = '");
  charge+=strlen("export const steps = ");
  /* Rule, definition, type, name, last instruction, target charge and
     runtime. Keep all the IR mutations valid hex. */
  const char *end=strchr(ir_text,'\'');
  REQUIRE(end && end-ir_text>210);
  const char *at[]={ir_text+10,ir_text+74,ir_text+138,ir_text+204,
                    end-1,charge,file+n-2};
  for (size_t i=0;i<sizeof at/sizeof *at;i++) {
    long off=(long)(at[i]-file);
    REQUIRE(!fseek(f,off,SEEK_SET) && fputc(*at[i]=='1'?'2':'1',f)!=EOF && !fflush(f));
    RUN(1,"REFUSE_MODULE","check-js",source,name,js);
    RUN(1,"REFUSE_MODULE","run-js",source,name,js,"0xignored");
    REQUIRE(!fseek(f,off,SEEK_SET) && fputc(*at[i],f)!=EOF && !fflush(f));
  }
  if (strcmp(name,"plus")) {
    const char *fields[]={"const functions = '","const tape = '","const initial = '"};
    for (unsigned j=0;j<3;j++) {
      const char *p=strstr(file,fields[j]);
      REQUIRE(p);
      p+=strlen(fields[j]);
      const char *finish=strchr(p,'\'');
      REQUIRE(finish && finish-p>=2);
      p+=(finish-p)/2;
      REQUIRE(!fseek(f,(long)(p-file),SEEK_SET) && fputc(*p=='0'?'1':'0',f)!=EOF && !fflush(f));
      RUN(1,"REFUSE_MODULE","check-js",source,name,js);
      REQUIRE(!fseek(f,(long)(p-file),SEEK_SET) && fputc(*p,f)!=EOF && !fflush(f));
    }
  }
  REQUIRE(!fclose(f));
  RUN(0,"ok\n","check-js",source,name,js);
  REQUIRE(!truncate(js,(off_t)n-1));
  RUN(1,"REFUSE_MODULE","check-js",source,name,js);
  f=fopen(js,"ab");
  REQUIRE(f && fputs("\nthrow 1\n",f)>=0 && !fclose(f));
  RUN(1,"REFUSE_MODULE","run-js",source,name,js,"0x");
  oversize(js,524288);
  RUN(1,"REFUSE_MODULE","check-js",source,name,js);
  REQUIRE(!unlink(js));
}

/* This test-only host has no engine. Give the expected answer on the
   wrong descriptor, or the wrong answer on the right descriptor. */
static int fake_node(void) {
  static const uint8_t reply[]={'P','V','9',1, 0,1, 0,0,0,0,0,0,0,42};
  static char request[550000];
  size_t n=fread(request,1,sizeof request-1,stdin);
  REQUIRE(feof(stdin) && !ferror(stdin));
  request[n]=0;
  FILE *where=strstr(request,(INPUT)+2)?stderr:stdout;
  REQUIRE(fwrite(reply,1,sizeof reply,where)==sizeof reply);
  return 0;
}

static void js_files(const char *dir,const char *client) {
  REQUIRE(snprintf(js,sizeof js,"%s/entry.mjs",dir)<(int)sizeof js);
  RUN(1,"REFUSE_STEPS","js","test/target/bounds.lang","firstOver","-o",js);
  REQUIRE(access(js,F_OK)!=0 && errno==ENOENT);
  make_js("test/kernel/entries.lang","plus");
  /* A valid allowance cannot replace an available, working host.
     Exercise absence, failing process, empty reply and a bad reply. */
  char engine[1200];
  REQUIRE(snprintf(engine,sizeof engine,"%s/node",dir)<(int)sizeof engine);
  REQUIRE(getenv("PATH") && strchr(langc,'/'));
  char *path=strdup(getenv("PATH"));
  REQUIRE(path && !setenv("PATH",dir,1));
  RUN(1,"REFUSE_HOST","run-js",source,name,js,INPUT);
  const char *standins[]={"/usr/bin/false","/usr/bin/true","/bin/echo"};
  for (unsigned i=0;i<3;i++) {
    REQUIRE(!symlink(standins[i],engine));
    RUN(1,"REFUSE_HOST","run-js",source,name,js,INPUT);
    REQUIRE(!unlink(engine));
  }
  char cwd[2048],program[4096];
  REQUIRE(getcwd(cwd,sizeof cwd));
  REQUIRE(snprintf(program,sizeof program,"%s/%s",cwd,client)<(int)sizeof program);
  REQUIRE(!symlink(client[0]=='/'?client:program,engine));
  RUN(1,"REFUSE_MODULE","run-js",source,name,js,"0x00000000000000130000000000000016");
  RUN(1,"REFUSE_HOST","run-js",source,name,js,INPUT);
  REQUIRE(!unlink(engine));
  REQUIRE(!setenv("PATH",path,1));
  free(path);
  RUN(2,"IO","js",source,name,"-o",js);
  compare_js(0,INPUT,ANSWER);
  compare_js(0,"0x00200000000000010000000000000002","0x00010020000000000003\n");
  compare_js(0,"0xffffffffffffffff0000000000000000","0x0001ffffffffffffffff\n");
  compare_js(0,"0xffffffffffffffff0000000000000001","0x0000\n");
  compare_js(1,INPUT "00","REFUSE_ENCODING");
  compare_js(1,"0x0000000000000013000000000000001A","REFUSE_ENCODING");
  RUN(1,"REFUSE_MODULE","check-js",source,"times",js);
  RUN(1,"REFUSE_MODULE","check-wasm",source,name,js);
  RUN(1,"REFUSE_IR","run-ir",source,name,js,INPUT);
  RUN(0,ANSWER,"run-js",source,name,js,INPUT,"--limits",ENOUGH,ENOUGH,ENOUGH,ENOUGH);
  RUN(1,"REFUSE_STEPS","run-js",source,name,js,INPUT,"--limits","0",ENOUGH,ENOUGH,ENOUGH);
  RUN(1,"REFUSE_STACK","run-js",source,name,js,INPUT,"--limits",ENOUGH,"0",ENOUGH,ENOUGH);
  RUN(1,"REFUSE_STACK","run-js",source,name,js,INPUT,"--limits",ENOUGH,ENOUGH,"0",ENOUGH);
  RUN(1,"REFUSE_MEMORY","run-js",source,name,js,INPUT,"--limits",ENOUGH,ENOUGH,ENOUGH,"0");
  RUN(1,"REFUSE_ENCODING","run-js",source,name,js,INPUT,"--limits",
      "18446744073709551616",ENOUGH,ENOUGH,ENOUGH);
  RUN(1,"REFUSE_ENCODING","run-js",source,name,js,INPUT,"--limits","01","1","1","1");
  RUN(1,"REFUSE_ARGS","run-js",source,name,js,INPUT,"--limits","1");
  reject_changes();
  RUN(2,"IO","check-js",source,name,js);
  make_js("test/target/bounds.lang","withEvidence");
  compare_js(0,"0x","0x00000000000000002a\n");
  RUN(1,"REFUSE_MODULE","run-js","test/target/retyped.lang",name,js,"0x");
  REQUIRE(!unlink(js));
  make_js("test/target/bounds.lang","mix");
  compare_js(1,"0x000000000000000002fffffffffffffffe","REFUSE_TAG");
  compare_js(1,"0x000000000000000000ffffffffffffffff","REFUSE_INDEX");
  REQUIRE(!unlink(js));
  make_js("test/target/bounds.lang","limit");
  compare_js(0,MAXIN,"0x00010000000000000000\n");
  compare_js(1,MAXIN "00","REFUSE_ENCODING");
  REQUIRE(!unlink(js));
  make_js("lib/d4/entries.lang","rootRows");
  compare_js(0,"0x0000000000000009010000000000000000","0x000100000000000000020100\n");
  compare_js(0,"0x0000000000000009020000000000000000","0x0000\n");
  compare_js(1,"0xffffffffffffffff","REFUSE_ENCODING");
  compare_js(1,"0x0000000000000001","REFUSE_ENCODING");
  RUN(1,"REFUSE_MODULE","check-js",source,"sha256",js);
  RUN(1,"REFUSE_MODULE","check-js","lib/d6/entries.lang","provePoint",js);
  reject_changes();
  make_js("lib/d6/entries.lang","checkEnvelope");
  compare_js(0,"0x000000000000001901000000000000002000000000000000010000000000600000",
             "0x0001000000000000000100\n");
  compare_js(0,"0x000000000000001901000000000000002000000000000000010000000000600001",
             "0x0001000000000000000106\n");
  compare_js(0,"0x0000000000000000","0x0000\n");
  compare_js(1,"0x000000000000000000","REFUSE_ENCODING");
  RUN(1,"REFUSE_MODULE","check-js",source,"completedCalls",js);
  reject_changes();
  REQUIRE(comparisons==19 && validated==6);
}
