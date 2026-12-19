/* Check public bytes, status, progress, stored identity and recovery. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include "driver.h"
static unsigned passes, refusals;
static char before[1048578], formatted[1048578];

static void unchanged(const char *s,size_t n) {
  FILE *f=fopen(path,"rb");
  REQUIRE(f && fread(before,1,sizeof before,f)==n && feof(f) && !ferror(f));
  REQUIRE(!memcmp(before,s,n) && !fclose(f));
}
static void report(int status,const char *file,const char *code,int parsed,int typed,int laws,int line,int col) {
  char sql[1600];
  REQUIRE(!errors[0] && strchr(output,'\n') && !strchr(output,'\n')[1]);
  snprintf(sql,sizeof sql,
    "SELECT json_valid(?1) AND json_extract(?1,'$.schema')='purview-check-v1'"
    " AND json_type(?1,'$.ok')='%s' AND json_array_length(?1,'$.diagnostics')=%d"
    " AND json_extract(?1,'$.counts.parsed')=%d AND json_extract(?1,'$.counts.typed')=%d"
    " AND json_extract(?1,'$.counts.laws_discharged')=%d",
    status ? "false" : "true",!!status,parsed,typed,laws);
  expect_sql(sql,output,NULL);
  if (status) {
    snprintf(sql,sizeof sql,"SELECT json_extract(?1,'$.diagnostics[0].code')='%s'"
      " AND json_extract(?1,'$.diagnostics[0].file')=?2"
      " AND json_extract(?1,'$.diagnostics[0].line')=%d"
      " AND json_extract(?1,'$.diagnostics[0].col')=%d"
      " AND length(json_extract(?1,'$.diagnostics[0].hint'))>8"
      " AND length(json_extract(?1,'$.diagnostics[0].message'))>2",code,line,col);
    expect_sql(sql,output,file);
    refusals++;
  } else passes++;
}
static void bad(const char *s,size_t n,int status,const char *code,int parsed,int typed,int laws,int line,int col) {
  save(path,s,n);
  REQUIRE(RUN("check","--json",path)==status);
  report(status,path,code,parsed,typed,laws,line,col);
  REQUIRE(RUN("fmt",path)==status && !output[0] && strstr(errors,code));
  REQUIRE(RUN("fmt","--check",path)==status && !output[0] && strstr(errors,code));
  unchanged(s,n);
}
static void subjects(void) {
  /* Distinct source names can share the 63-byte database prefix. */
  static const char a[]="longName012345678901234567890123456789012345678901234567890123456789abc";
  char s[512];
  snprintf(s,sizeof s,"def %sd := 0\ndef %s : Nat := flagNo\n",a,a);
  bad(s,strlen(s),1,"TYPE_MISMATCH",2,1,0,2,strlen(a)+15);
  REQUIRE(RUN("check","--json",path)==1);
  expect_sql("SELECT json_extract(?1,'$.diagnostics[0].def')=?2",output,a);
  snprintf(s,sizeof s,"def %s :=\n",a);
  bad(s,strlen(s),1,"PARSE_EXPECT",0,0,0,2,1);
  REQUIRE(RUN("check","--json",path)==1);
  expect_sql("SELECT json_extract(?1,'$.diagnostics[0].def')=?2",output,a);
}
static void locations(void) {
  static const char family[]="def earlier := 0\n\n   family Result := Win | Lose\n";
  bad(family,sizeof family-1,1,"REFUSE_DATA",2,1,0,3,4);
  static const char digit[]="-- one\r\n\tdef v := 1x";
  bad(digit,sizeof digit-1,1,"LEX_CHAR",0,0,0,2,12);
  static const char spaced[]="def firstOK := 0\n   def right := 18446744073709551615\n";
  save(path,spaced,sizeof spaced-1);
  REQUIRE(!RUN("check","--json",path));
  report(0,path,NULL,2,2,0,0,0);
  REQUIRE(!RUN("eval",path,"right") && !strcmp(output,"ok 18446744073709551615\n"));
  /* A non-scalar sequence in a missing path cannot corrupt the line. */
  snprintf(other,sizeof other,"%s/bad-\xff-\xed\xa0\x80-\xf0\x9f\x8c\xb2.lang",dir);
  REQUIRE(RUN("check","--json",other)==2);
  REQUIRE(strstr(output,"bad-\\u00ff-\\u00ed\\u00a0\\u0080-\xf0\x9f\x8c\xb2.lang"));
  report(2,strcat(strcpy(before,dir),"/bad-\xc3\xbf-\xc3\xad\xc2\xa0\xc2\x80-\xf0\x9f\x8c\xb2.lang"),
         "IO",0,0,0,0,0);
}
static void law_counts(void) {
  static const char source[]=
    "def Word := Nat\n"
    "def Witness := Path Word 11 11\n"
    "def idLaw : Witness := refl\n"
    "def carried := idLaw\n"
    "def pointwise : (x : Word) -> Path Word x x := fun x => refl\n"
    "def fitsProduct : MulFits 18446744073709551615 1 := fits\n"
    "def pairLaw : Path (Prod Word Word) (pair 1 2) (pair 1 2) := refl\n"
    "def inner : Prod Witness Witness := pair refl refl\n"
    "def overflow : AddFits 18446744073709551615 1 := fits\n";
  save(path,source,sizeof source-1);
  REQUIRE(RUN("check","--json",path)==1);
  expect_sql("SELECT json_extract(?1,'$.diagnostics[0].def')='overflow' AND "
             "json_extract(?1,'$.counts.parsed')=9 AND json_extract(?1,'$.counts.typed')=8 "
             "AND json_extract(?1,'$.counts.laws_discharged')=5 AND json_type(?1,'$.ok')='false'",output,NULL);
  REQUIRE(!errors[0]);
  refusals++;
  unchanged(source,sizeof source-1);
}
static void diagnostics(void) {
  REQUIRE(RUN("check","--json")==2);
  report(2,"","USAGE",0,0,0,0,0);
  REQUIRE(RUN("check","--json",path,"extra")==2);
  report(2,path,"USAGE",0,0,0,0,0);
  snprintf(other,sizeof other,"%s/\"\\\t:\n\001.lang",dir);
  REQUIRE(RUN("check","--json",other)==2);
  report(2,other,"IO",0,0,0,0,0);
  save(other,"def ok := 1\n!",13);
  REQUIRE(RUN("check","--json",other)==1);
  report(1,other,"LEX_CHAR",0,0,0,2,1);
  snprintf(other,sizeof other,"%s/formatted.lang",dir);
  static const char nul[]="def a := 4\n\0def b := 2";
  bad(nul,sizeof nul-1,1,"LEX_CHAR",0,0,0,2,1);
  static const char tooBig[]="def number := 18446744073709551616";
  bad(tooBig,sizeof tooBig-1,1,"LEX_NAT_RANGE",0,0,0,1,15);
  static const char broken[]="def a := 1\ndef b :=\n";
  bad(broken,sizeof broken-1,1,"PARSE_EXPECT",1,0,0,3,1);
  static const char prefix[]="def a := 1\ndef law : (n : Nat) -> Path Nat n n := fun n => refl\n";
  static const char wrong[]="def bad : Nat := flagNo\ndef later := 0\n";
  char s[512];
  snprintf(s,sizeof s,"%s%s",prefix,wrong);
  bad(s,strlen(s),1,"TYPE_MISMATCH",4,2,1,3,18);
  REQUIRE(RUN("check","--json",path)==1);
  expect_sql("SELECT json_extract(?1,'$.diagnostics[0].def')='bad'",output,NULL);
  snprintf(s,sizeof s,"%sdef bad : Nat := a\ndef later := 0\n",prefix);
  save(path,s,strlen(s));
  REQUIRE(RUN("check","--json",path)==0);
  report(0,path,NULL,4,4,1,0,0);
  static const char dup[]="def a := 0\ndef a := 1\n";
  bad(dup,sizeof dup-1,1,"REFUSE_NAME",2,1,0,2,10);
  static const char infer[]="def f := fun x => x\n";
  bad(infer,sizeof infer-1,1,"TYPE_INFER",1,0,0,1,14);
  memset(formatted,' ',1048577);
  bad(formatted,1048577,2,"IO_SIZE",0,0,0,0,0);
  save(path,formatted,1048576);
  REQUIRE(!RUN("check","--json",path));
  report(0,path,NULL,0,0,0,0,0);
  REQUIRE(!RUN("fmt",path) && !output[0] && !errors[0]);
  unchanged(formatted,1048576);
}
static void roundtrip(const char *src) {
  REQUIRE(!RUN("fmt",src) && !errors[0] && strlen(output)<sizeof formatted);
  strcpy(formatted,output);
  save(other,formatted,strlen(formatted));
  REQUIRE(!RUN("fmt","--check",other) && !output[0] && !errors[0]);
  REQUIRE(!RUN("fmt",other) && !strcmp(output,formatted) && !errors[0]);
  REQUIRE(!RUN("check",other) && !strcmp(output,"ok\n") && !errors[0]);
}
static void expansion(void) {
  /* A small shared type can have a large printed tree. Check complete
     output below the limit and no prefix at all on refusal. */
  char s[1024]="def t0 := 1\n";
  size_t n=strlen(s);
  for (unsigned i=1;i<=16;i++) {
    int m=snprintf(s+n,sizeof s-n,"def t%u := pair t%u t%u\n",i,i-1,i-1);
    REQUIRE(m>0 && (size_t)m<sizeof s-n);
    n+=(size_t)m;
    if (i>=15) {
      save(path,s,n);
      REQUIRE(!RUN("check","--json",path));
      report(0,path,NULL,i+1,i+1,0,0,0);
      if (i==15) {
        roundtrip(path);
        REQUIRE(strlen(formatted)>512*1024);
      } else {
        REQUIRE(RUN("fmt",path)==1 && strstr(errors,"FMT_LIMIT") && !output[0]);
        REQUIRE(RUN("fmt","--check",path)==1 && strstr(errors,"FMT_LIMIT") && !output[0]);
      }
      unchanged(s,n);
    }
  }
}
/* Bind each header to its own verified snapshot. Its root includes
   source metadata. The complete definition row must be identical. */
static const char *details(const char *store,const char *name,char *header) {
  REQUIRE(!RUN("--db",store,"query","details",name) && !errors[0]);
  char *line=strchr(output,'\n');
  REQUIRE(line && line-output==82 && !strncmp(output,"generation=1 root=",18));
  REQUIRE(strspn(output+18,"0123456789abcdef")==64);
  if (*header) REQUIRE(!memcmp(header,output,83));
  else memcpy(header,output,83);
  REQUIRE(strstr(line," type_hash=") && strstr(line," checked=1\n"));
  return line+1;
}
static void format(void) {
  const char *src="-- not a binding\r\ndef   v1:=00019\ndef p' : Nat:= natAdd ((v1)) 23 fits\n"
    "def f : (x y : Nat) -> Nat := fun x y => x\n"
    "def ty := Sigma (k : Nat) (Fin k)\n"
    "def same : Path Nat p' 42 := refl\n";
  const char *canonical="def v1 := 19 -- inferred Nat\ndef p' : Nat := natAdd v1 23 fits\n"
    "def f : (x : Nat) -> (y : Nat) -> Nat := fun x => fun y => x\n"
    "def ty := (k : Nat) * Fin k -- inferred Type 0\n"
    "def same : Path Nat p' 42 := refl\n";
  save(path,src,strlen(src));
  REQUIRE(RUN("fmt","--check",path)==1 && !output[0] && strstr(errors,"FMT_DIFF"));
  roundtrip(path);
  REQUIRE(!strcmp(formatted,canonical));
  unchanged(src,strlen(src));
  REQUIRE(!RUN("eval",other,"p'") && !strcmp(output,"ok 42\n"));
  REQUIRE(!RUN("check","--json",other));
  report(0,other,NULL,5,5,1,0,0);
  char first[512],second[2200];
  snprintf(second,sizeof second,"%s/second.db",dir);
  REQUIRE(!RUN("--db",db,"add",path,"--proof","same"));
  REQUIRE(!RUN("--db",second,"add",other,"--proof","same"));
  const char *names[]={"v1","p'","f","ty","same"};
  char left[84]={0},right[84]={0};
  for (int i=0;i<5;i++) {
    const char *row=details(db,names[i],left);
    REQUIRE(strlen(row)<sizeof first);
    strcpy(first,row);
    REQUIRE(!strcmp(details(second,names[i],right),first));
  }
  REQUIRE(strcmp(left,right));
  REQUIRE(!RUN("--db",db,"verify"));
  REQUIRE(!RUN("--db",second,"verify"));
  const char *evidence="def one : Nat := 1\ndef eq : Path Nat one 1 := refl\n"
    "def fit : AddFits 1 2 := fits\ndef bundle : Prod (Path Nat 1 1) (Path Nat 2 2) := pair refl refl\n";
  save(path,evidence,strlen(evidence));
  REQUIRE(!RUN("check","--json",path));
  report(0,path,NULL,4,4,2,0,0);
  roundtrip(path);
  const char *cases[]={"coeq","eta-tube","eta-via","eta-intro","eta-cap","eta-line",
    "eta-arg","schema-transp","eta-cong","eta-neutral","directed-schema","foundations",
    "paths","elab","eta-type","support","glue","ua","action","universe-infer","kan",
    "twisted","mixed","prop","entries","set","substitute","univalence","univalence1",
    "view","words"};
  for (size_t i=0;i<sizeof cases/sizeof *cases;i++) {
    char file[128];
    snprintf(file,sizeof file,"test/kernel/%s.lang",cases[i]);
    roundtrip(file);
  }
}
int main(int argc,char **argv) {
  REQUIRE(argc==3);
  setup(argv[1]);
  if (!strcmp(argv[2],"json")) { diagnostics(); subjects(); locations(); law_counts(); }
  else if (!strcmp(argv[2],"fmt")) { format(); expansion(); }
  else if (!strcmp(argv[2],"subjects")) subjects();
  else if (!strcmp(argv[2],"locations")) locations();
  else if (!strcmp(argv[2],"laws")) law_counts();
  else if (!strcmp(argv[2],"expansion")) expansion();
  else REQUIRE(0);
  REQUIRE(sqlite3_close(json)==SQLITE_OK);
  printf("S12 %s: %d processes, %u positive and %u negative JSON checks\n",argv[2],calls,passes,refusals);
  return 0;
}
