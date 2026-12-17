/* File and process checks use the same reader as the Wasm and JS suites.
   Locate the IR and recompute the creation size from the public bytes. */
static char evm[1200],gas[32],host[4][32];

static uint64_t read_be(const uint8_t *p,unsigned n) {
  uint64_t x=0;
  for (unsigned i=0;i<n;i++) x=x*256+p[i];
  return x;
}

static void evm_files_for(char *path,char *entry) {
  source=path; name=entry;
  RUN(0,"","evm",source,name,"-o",evm);
  RUN(2,"IO","evm",source,name,"-o",evm);
  RUN(0,"ok\n","check-evm",source,name,evm);
  RUN(0,"","ir",source,name,"-o",ir);
  uint8_t data[24587],image[4097];
  FILE *f=fopen(evm,"rb");
  REQUIRE(f);
  size_t n=fread(data,1,sizeof data,f);
  REQUIRE(n>74 && n<sizeof data && !ferror(f) && !fclose(f));
  REQUIRE(data[0]==0x61 && read_be(data+1,2)==n-10);
  REQUIRE(!memcmp(data+3,"\x80\x60\x0a\x5f\x39\x5f\xf3",7) && data[10]==0x34);
  uint8_t *m=data+n-64;
  REQUIRE(!memcmp(m,"pvev\1\1\1",7) && m[7]>=1 && m[7]<=2);
  f=fopen(ir,"rb"); REQUIRE(f);
  size_t len=fread(image,1,sizeof image,f);
  REQUIRE(len>100 && len<sizeof image && !ferror(f) && !fclose(f));
  REQUIRE(len==read_be(m+10,2) && n==74+len+read_be(m+8,2));
  REQUIRE(!memcmp(data+n-64-len,image,len));
  uint64_t g=read_be(m+24,8);
  REQUIRE(g>0 && g<30000000);
  snprintf(gas,sizeof gas,"%llu",(unsigned long long)g);
  for (unsigned i=0;i<4;i++)
    snprintf(host[i],sizeof host[i],"%llu",(unsigned long long)read_be(m+32+8*i,8));
  validated++;
}

static void evm_answer(char *input,int ec,const char *want) {
  RUN(ec,want,"eval-hex",source,name,input);
  RUN(ec,want,"run-ir",source,name,ir,input);
  RUN(ec,want,"run-evm",source,name,evm,input,"--gas",gas);
  RUN(ec,want,"run-evm",source,name,evm,input,"--gas",gas,
      "--limits",host[0],host[1],host[2],host[3]);
  comparisons++;
}

static void evm_close(void) {
  REQUIRE(!unlink(evm) && !unlink(ir));
}

static void evm_files(const char *dir) {
  snprintf(evm,sizeof evm,"%s/image.evm",dir);
  evm_files_for("test/kernel/entries.lang","plus");
  char sum[]="0x00000000000000130000000000000017";
  evm_answer(sum,0,"0x0001000000000000002a\n");
  evm_answer("0xffffffffffffffff0000000000000001",0,"0x0000\n");
  evm_answer("0x",1,"REFUSE_ENCODING");
  char less[32];
  snprintf(less,sizeof less,"%llu",strtoull(gas,NULL,10)-1);
  RUN(1,"REFUSE_GAS","run-evm",source,name,evm,sum);
  RUN(1,"REFUSE_GAS","run-evm",source,name,evm,sum,"--gas",less);
  RUN(1,"REFUSE_GAS","run-evm",source,name,evm,sum,"--gas","0");
  RUN(1,"REFUSE_ENCODING","run-evm",source,name,evm,sum,"--gas","01");
  RUN(1,"REFUSE_ENCODING","run-evm",source,name,evm,sum,"--gas","-1");
  RUN(1,"REFUSE_ENCODING","run-evm",source,name,evm,sum,"--gas","18446744073709551616");
  RUN(0,"0x0001000000000000002a\n","run-evm",source,name,evm,sum,"--gas",ENOUGH);
  RUN(1,"REFUSE_STEPS","run-evm",source,name,evm,sum,"--gas",gas,"--limits",
      "0",ENOUGH,ENOUGH,ENOUGH);
  RUN(1,"REFUSE_MEMORY","run-evm",source,name,evm,sum,"--gas",gas,"--limits",
      ENOUGH,ENOUGH,ENOUGH,"0");
  RUN(1,"REFUSE_STACK","run-evm",source,name,evm,sum,"--gas",gas,"--limits",
      ENOUGH,"0",ENOUGH,ENOUGH);
  RUN(1,"REFUSE_STACK","run-evm",source,name,evm,sum,"--gas",gas,"--limits",
      ENOUGH,ENOUGH,"0",ENOUGH);
  RUN(1,"REFUSE_MODULE","check-evm",source,"times",evm);
  RUN(1,"REFUSE_MODULE","run-evm",source,"times",evm,sum,"--gas",gas);
  RUN(1,"REFUSE_MODULE","check-evm",source,name,ir);
  RUN(1,"REFUSE_IR","run-ir",source,name,evm,sum);
  FILE *f=fopen(evm,"r+b");
  REQUIRE(f && !fseek(f,10,SEEK_SET) && fputc(0xff,f)==0xff && !fclose(f));
  RUN(1,"REFUSE_MODULE","run-evm",source,name,evm,"bad","--gas",gas);
  REQUIRE(!truncate(evm,24587));
  RUN(1,"REFUSE_MODULE","check-evm",source,name,evm);
  evm_close();

  evm_files_for("test/evm/laws.lang","measured");
  evm_answer("0x00ffffffffffffffff0000000000000003",0,"0x00015555555555555555\n");
  evm_answer("0x01ffffffffffffffff0000000000000002",0,"0x0000\n");
  evm_answer("0x02ffffffffffffffff0000000000000002",1,"REFUSE_TAG");
  evm_close();
  evm_files_for("test/evm/laws.lang","observed");
  evm_answer("0x00000000000000ff010000000000000000",0,"0x0000000000000000ff\n");
  evm_answer("0x00000000000000ff010000000000000001",1,"REFUSE_INDEX");
  evm_close();
  evm_files_for("test/target/bounds.lang","price");
  evm_answer("0x",0,"0x000000000000000013\n");
  evm_close();
  evm_files_for("lib/d4/entries.lang","keccak256");
  evm_answer("0x0000000000000003616263",0,
    "0x000100000000000000204e03657aea45a94fc7d47ba826c8d667c0d1e6e33a64a036ec44f58fa12d6c45\n");
  RUN(1,"REFUSE_MODULE","check-evm",source,"sha256",evm);
  evm_answer("0xffffffffffffffff",1,"REFUSE_ENCODING");
  evm_close();
  evm_files_for("lib/d4/entries.lang","sha256");
  evm_answer("0x0000000000000000",0,
    "0x00010000000000000020e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855\n");
  evm_close();
  evm_files_for("lib/d6/entries.lang","checkEnvelope");
  evm_answer("0x0000000000000000",0,"0x0000\n");
  evm_answer("0x000000000000001901000000000000002000000000000000010000000000600001",
             0,"0x0001000000000000000106\n");
  evm_answer("0x000000000000001900000000000000002000000000000000010000000000600000",
             0,"0x0001000000000000000109\n");
  RUN(1,"REFUSE_MODULE","check-evm",source,"collectItems",evm);
  evm_close();
  evm_files_for("lib/d6/entries.lang","collectItems");
  evm_answer("0x0000000000000009000000000000000000",0,
             "0x0001000000000000000a00000000000000000000\n");
  evm_close();
  RUN(1,"REFUSE_TARGET","evm",source,"checkRange","-o",evm);
  REQUIRE(access(evm,F_OK)<0 && errno==ENOENT);
}
