/* Public transaction engine. Both stores use independently checked
   submissions. The replay side never receives the retained text. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "db/program.h"
#include "temp.h"

static Library lib;
static char path[1024], fresh[1024], output[32768];
static Report last;
static const char *file="submission.lang";
static unsigned checks;

#define MUST(c) do { if (!(c)) { fprintf(stderr,"transactions:%d: %s\n%s\n%s\n",__LINE__,#c,last.message,output); exit(1); } } while (0)
static void temporary(char *s) {
  const char *d=getenv("TMPDIR");
  MUST(snprintf(s,1024,"%s/tx.XXXXXXXX",d ? d : "/tmp")<1024);
  int fd=mkstemp(s);
  MUST(fd>=0 && !close(fd));
}

static void run(Request q, const char *expected) {
  FILE *f=tmpfile();
  MUST(f);
  int ok=db_execute(&lib,&q,&last,f);
  MUST(!fflush(f) && !fseek(f,0,SEEK_SET));
  size_t n=fread(output,1,sizeof output-1,f);
  output[n]=0;
  MUST(feof(f) && !ferror(f) && !fclose(f));
  checks++;
  if (ok!=(expected==NULL) || (!ok && strcmp(expected,last.code))) {
    fprintf(stderr,"verb=%s source=%s expected=%s got=%s\n",q.verb,q.text ? q.text : "-",
            expected ? expected : "success",last.code);
    MUST(0);
  }
}

static void submit(const char *db, const char *verb, const char *text, const char *err) {
  run((Request){.path=db,.verb=verb,.a=file,.text=text},err);
}

static void query(const char *db, const char *what, const char *arg) {
  run((Request){.path=db,.verb="query",.a=what,.b=arg},NULL);
}

static void same_results(const char *name) {
  char before[2048];
  query(path,"details",name);
  MUST(strlen(output)<sizeof before);
  strcpy(before,output);
  query(fresh,"details",name);
  /* The line after the generation header includes the immutable hash,
     type hash and obligation flags, independent of history. */
  MUST(strchr(before,'\n') && strchr(output,'\n'));
  MUST(!strcmp(strchr(before,'\n'),strchr(output,'\n')));
}

static const char *dependents=
  "def ordinary := natAdd price 23 fits\n"
  "def testPrice := natEq ordinary 42\n"
  "def contractPrice := natLe price 19\n"
  "def proofPrice : Path Nat price 19 := refl\n";

static void prelude(void) {
  temporary(path);
  submit(path,"add","def user := ua",NULL);
  query(path,"references","ua");
  MUST(strstr(output,"uaLine hash=") && !strstr(output,"idEquiv hash="));
  query(path,"callers","uaLine");
  MUST(strstr(output,"ua hash=") && !strstr(output,"user hash="));
  query(path,"dependents","idEquiv");
  MUST(strstr(output,"ua hash=") && strstr(output,"user hash="));
  query(path,"signature","(A : Type 0) -> Equiv A A");
  MUST(strstr(output,"idEquiv hash=") && !strstr(output,"idEquiv1 hash="));
  query(path,"evidence","ua");
  MUST(strstr(output,"kernel/prelude.lang:") && strstr(output,"annotations="));
  submit(path,"update","def ua := 1","REFUSE_NAME");
  MUST(!discard_fixture(path));
}

static void equal_edit(void) {
  temporary(path);
  temporary(fresh);
  const char *opts[]={"--test","testPrice","--contract","contractPrice","--proof","proofPrice"};
  char src[1024];
  snprintf(src,sizeof src,"def price := 19\n%s",dependents);
  Request q={.path=path,.verb="add",.a=file,.text=src,.argc=6,.args=opts,.tx="initial"};
  run(q,NULL);
  MUST(last.snapshot.gen==1 && last.stats.ordinary==5);
  Hash root=last.snapshot.root;
  submit(path,"update","def price := 20","DB_TEST");
  MUST(strstr(last.message,"price -> ordinary -> testPrice") && strstr(last.message,"expected flagYes"));
  query(path,"details","price");
  MUST(last.snapshot.gen==1 && hash_equal(root,last.snapshot.root));
  submit(path,"update","def price := natAdd 10 9 fits",NULL);
  MUST(last.snapshot.gen==2 && last.stats.ordinary==1 && !last.stats.dependent);
  MUST(last.stats.rebindings==4 && last.stats.replays && last.stats.tests==1 &&
       last.stats.contracts==1 && last.stats.proofs==1);
  snprintf(src,sizeof src,"def price := natAdd 10 9 fits\n%s",dependents);
  q.path=fresh;
  run(q,NULL);
  same_results("price");
  same_results("ordinary");
  same_results("proofPrice");
  same_results("testPrice");
  same_results("contractPrice");
  query(path,"transaction","initial");
  MUST(strstr(output,"generation=1"));
  submit(path,"add","def another := ordinary",NULL);
  MUST(last.stats.ordinary==1 && last.snapshot.gen==3);
  query(path,"callers","price");
  MUST(strstr(output,"ordinary") && !strstr(output,"another"));
  query(path,"dependents","price");
  MUST(strstr(output,"another") && strstr(output,"proofPrice"));
  query(path,"references","another");
  MUST(strstr(output,"ordinary"));
  query(path,"type","another");
  MUST(strstr(output,"Nat"));
  query(path,"signature","Nat");
  MUST(strstr(output,"ordinary") && strstr(output,"price") && !strstr(output,"proofPrice"));
  run((Request){.path=path,.verb="rename",.a="price",.b="charge"},NULL);
  MUST(last.snapshot.gen==4 && !last.stats.ordinary && !last.stats.rebindings);
  same_results("ordinary");
  query(path,"references","ordinary");
  MUST(strstr(output,"charge") && !strstr(output,"price"));
  run((Request){.path=path,.verb="rename",.a="charge",.b="Nat"},"REFUSE_NAME");
  run((Request){.path=path,.verb="rename",.a="charge",.b="ordinary"},"REFUSE_NAME");
  submit(path,"add","def charge := 0","REFUSE_NAME");
  submit(path,"update","def price := 0","DB_UNKNOWN");
  submit(path,"update","def charge := 20","DB_TEST");
  query(path,"type","charge");
  MUST(last.snapshot.gen==4);
  MUST(!discard_fixture(path) && !discard_fixture(fresh));
}

static void refuse_one(const char *deps, const char *code, const char *bad) {
  temporary(path);
  char src[2048];
  snprintf(src,sizeof src,"def price := 19\n%s",deps);
  const char *contract[]={"--contract","limit"};
  Request q={.path=path,.verb="add",.a=file,.text=src};
  if (!strcmp(code,"DB_CONTRACT")) { q.args=contract; q.argc=2; }
  run(q,NULL);
  Hash root=last.snapshot.root;
  submit(path,"update","def price := 20",code);
  MUST(strstr(last.message,bad) && strstr(last.message,"old=") &&
       strstr(last.message,"candidate=") && strstr(last.message,"expected") &&
       strstr(last.message,"observed") && strstr(last.message,"submission.lang:") &&
       strstr(last.message,"price -> ") && !last.stats.dependent);
  const char *old=strstr(last.message,"old=")+4;
  const char *next=strstr(last.message,"candidate=")+10;
  MUST(strspn(old,"0123456789abcdef")==64 && strspn(next,"0123456789abcdef")==64);
  MUST(strncmp(old,next,64));
  if (strstr(deps,"natSub x"))
    MUST(strstr(last.message,"expected natSub v1 19, observed natSub v1 price") &&
         strstr(last.message,"20 vs 19"));
  if (strstr(deps,"Fin price")) MUST(strstr(last.message,"expected Fin 20, observed Fin 19"));
  if (strstr(deps,"at0 i")) MUST(strstr(last.message,"expected 19, observed 20"));
  query(path,"details","price");
  MUST(last.snapshot.gen==1 && hash_equal(last.snapshot.root,root));
  temporary(fresh);
  snprintf(src,sizeof src,"def price := 20\n%s",deps);
  q.path=fresh;
  run(q,code);
  MUST(!discard_fixture(path) && !discard_fixture(fresh));
}

static void diamond(void) {
  temporary(path);
  const char *old="def root := 19\ndef a := root\ndef b := root\ndef c := pair a b\ndef d := c";
  submit(path,"add",old,NULL);
  Hash before=last.snapshot.root;
  const char *nodes[]={"\ndef a := root","\ndef b := root","\ndef c := pair a b","\ndef d := c"};
  for (int m=0; m<=15; m++) {
    char src[256]="def root := flagYes";
    for (int j=0; j<4; j++) if (m & (1<<j)) strcat(src,nodes[j]);
    submit(path,"update",src,m==15 ? NULL : "DB_CLOSURE");
    if (m!=15) {
      query(path,"details","root");
      MUST(last.snapshot.gen==1 && hash_equal(last.snapshot.root,before));
    }
  }
  MUST(last.snapshot.gen==2 && last.stats.ordinary==5 && last.stats.dependent==4);
  query(path,"type","d");
  MUST(strstr(output,"Prod") && strstr(output,"Flag"));
  /* A same-type edit at the root does not mask an inferred change
     introduced at the second hop of this submission. */
  submit(path,"update","def root := flagNo\ndef a := 7","DB_CLOSURE");
  submit(path,"update","def root := flagNo\ndef a := 7\ndef c := pair a b","DB_CLOSURE");
  submit(path,"update","def root := flagNo\ndef a := 7\ndef c := pair a b\ndef d := c",NULL);
  MUST(last.stats.ordinary==4 && last.stats.rebindings==1);
  submit(path,"update","def d := d","REFUSE_REC");
  submit(path,"update","def root := b","REFUSE_REC");
  MUST(!discard_fixture(path));
}

static void branch_support(void) {
  temporary(path);
  temporary(fresh);
  const char *deps=
    "\ndef firstPrice := 19\ndef otherPrice := natSub 21 2"
    "\ndef chosen := flagIf pick firstPrice otherPrice"
    "\ndef exact : Path Nat chosen 19 := refl";
  char src[512];
  snprintf(src,sizeof src,"def pick := flagYes%s",deps);
  submit(path,"add",src,NULL);
  query(path,"unfolds","exact");
  MUST(strstr(output,"firstPrice") && strstr(output,"pick") && !strstr(output,"otherPrice"));
  query(path,"references","chosen");
  MUST(strstr(output,"firstPrice") && strstr(output,"otherPrice"));
  submit(path,"update","def pick := flagNo",NULL);
  MUST(last.stats.ordinary==1 && last.stats.rebindings==2 && last.stats.proofs==1);
  Hash root=last.snapshot.root;
  query(path,"unfolds","exact");
  MUST(strstr(output,"otherPrice") && strstr(output,"pick") && !strstr(output,"firstPrice"));
  query(path,"evidence","exact");
  MUST(strstr(output,"submission.lang:5:") && strstr(output,"rule=TYPE_REFL") &&
       strstr(output,"type=") && strstr(output,"body=") && strstr(output,"annotations="));
  snprintf(src,sizeof src,"def pick := flagNo%s",deps);
  submit(fresh,"add",src,NULL);
  same_results("exact");
  submit(path,"update","def otherPrice := 20","TYPE_REFL");
  MUST(strstr(last.message,"otherPrice -> chosen -> exact"));
  query(path,"type","chosen");
  MUST(last.snapshot.gen==2 && hash_equal(root,last.snapshot.root));
  MUST(!discard_fixture(path) && !discard_fixture(fresh));
}

static void inferred_projection(void) {
  temporary(path);
  temporary(fresh);
  const char *lines[]={
    "\ndef Shape := flagIf pick (Prod Nat Nat) (Prod Flag Nat)",
    "\ndef project := fun (p : Shape) => first p",
    "\ndef use := project",
    "\ndef forward := use"
  };
  char src[512]="def pick := flagYes";
  for (int j=0; j<4; j++) strcat(src,lines[j]);
  submit(path,"add",src,NULL);
  Hash root=last.snapshot.root;
  submit(path,"update","def pick := flagNo","DB_TYPE_CHANGE");
  MUST(strstr(last.message,"pick -> Shape -> project") && !last.stats.dependent);
  MUST(strstr(last.message,"expected Prod Nat Nat, observed Prod Flag Nat"));
  for (int m=0; m<4; m++) {
    strcpy(src,"def pick := flagNo");
    strcat(src,lines[1]);
    for (int j=0; j<2; j++) if (m&(1<<j)) strcat(src,lines[j+2]);
    submit(path,"update",src,m==3 ? NULL : "DB_CLOSURE");
    if (m!=3) {
      query(path,"details","project");
      MUST(last.snapshot.gen==1 && hash_equal(last.snapshot.root,root));
    }
  }
  MUST(last.stats.ordinary==4 && last.stats.rebindings==1 && last.stats.dependent==3);
  strcpy(src,"def pick := flagNo");
  for (int j=0; j<4; j++) strcat(src,lines[j]);
  submit(fresh,"add",src,NULL);
  same_results("project");
  same_results("forward");
  query(path,"type","forward");
  MUST(strstr(output,"Flag"));
  MUST(!discard_fixture(path) && !discard_fixture(fresh));
}

static void paths(void) {
  temporary(path);
  submit(path,"add","def price := 19\ndef steady := 19\ndef relay := price\n"
         "def policy : Path Nat relay steady := refl",NULL);
  submit(path,"update","def price := 20\ndef steady := 19","TYPE_REFL");
  MUST(strstr(last.message,"chain=price -> relay -> policy"));
  submit(path,"update","def price := flagYes","DB_CLOSURE");
  MUST(strstr(last.message,"chain=price -> relay") && strstr(last.message,"candidate=unavailable"));
  MUST(!discard_fixture(path));
  temporary(path);
  char src[8192]="def root := 19\n", prev[64]="root", next[64], line[256];
  for (int i=0; i<40; i++) {
    snprintf(next,sizeof next,"hop01234567890123456789012345678901234567890123456789n%d",i);
    snprintf(line,sizeof line,"def %s := %s\n",next,prev);
    strcat(src,line);
    strcpy(prev,next);
  }
  snprintf(line,sizeof line,"def deep : Path Nat %s 19 := refl",prev);
  strcat(src,line);
  submit(path,"add",src,NULL);
  submit(path,"update","def root := 20","TYPE_REFL");
  MUST(strstr(last.message,"chain=root -> hop") && strstr(last.message,"n39 -> deep"));
  MUST(!discard_fixture(path));
}

static void aliases(void) {
  temporary(path);
  submit(path,"add","def a := 19\ndef b := 19\ndef left := a\ndef right := b",NULL);
  char before[1024];
  query(path,"details","right");
  MUST(strlen(output)<sizeof before);
  strcpy(before,output);
  submit(path,"update","def a := 20",NULL);
  MUST(last.stats.rebindings==1 && last.stats.ordinary==1 && !last.stats.dependent);
  query(path,"details","right");
  MUST(!strcmp(strchr(before,'\n'),strchr(output,'\n')));
  query(path,"callers","b");
  MUST(strstr(output,"right") && !strstr(output,"left"));
  submit(path,"update","def a := b",NULL);
  query(path,"references","a");
  MUST(strstr(output,"b"));
  /* A and B share content today, but changing the selected type
     binding must also change the provenance of every inferred result. */
  submit(path,"add","def A := Nat\ndef B := Nat\ndef x : A := 19\ndef y := x\ndef z := y",NULL);
  Hash root=last.snapshot.root;
  submit(path,"update","def x : B := 19","DB_CLOSURE");
  submit(path,"update","def x : B := 19\ndef y := x","DB_CLOSURE");
  query(path,"type","z");
  MUST(hash_equal(last.snapshot.root,root) && strstr(output,"type=A"));
  submit(path,"update","def x : B := 19\ndef y := x\ndef z := y",NULL);
  MUST(last.stats.ordinary==3 && last.stats.dependent==2);
  query(path,"type","z");
  MUST(strstr(output,"type=B"));
  submit(path,"update","def A := Flag",NULL);
  MUST(!last.stats.rebindings);
  query(path,"dependents","B");
  MUST(strstr(output,"x hash=") && strstr(output,"z hash="));
  MUST(!discard_fixture(path));
}

static void regressions(void) {
  /* Proof aliases under Pi binders (B1) and verify UNFOLDS on valid DBs (B2). */
  temporary(path);
  const char *opts[]={"--proof","law","--proof","law1"};
  const char *src=
    "def EqNat : Nat -> Nat -> Type 0 := fun a b => Path Nat a b\n"
    "def law : (n : Nat) -> EqNat n n := fun n => refl\n"
    "def Eq0 : Type 0 := Path Nat 0 0\n"
    "def law1 : Nat -> Eq0 := fun n => refl\n"
    "def myAlong := along\n"
    "def A := Nat\n"
    "def b := flagYes\n"
    "def T := Prod (Prod (flagIf b A Nat) Nat) Nat\n"
    "def p : T := pair (pair 1 2) 3\n"
    "def r : T := pair (first p) 3\n";
  run((Request){.path=path,.verb="add",.a=file,.text=src,.argc=4,.args=opts},NULL);
  MUST(last.stats.proofs==3);
  run((Request){.path=path,.verb="verify"},NULL);
  /* Failed queries must not emit stdout headers and must classify unknown forms as DB_QUERY (B5). */
  run((Request){.path=path,.verb="query",.a="bogus",.b="missing"},"DB_QUERY");
  MUST(!output[0]);
  run((Request){.path=path,.verb="query",.a="details",.b="missing"},"DB_UNKNOWN");
  MUST(!output[0]);
  MUST(!discard_fixture(path));
  /* Generation-0 directed signature query must work with ctx.directed == -1 (B4). */
  temporary(path);
  submit(path,"add","def bad : Nat := flagYes","TYPE_MISMATCH");
  query(path,"signature","(d : D 2) -> Nat");
  MUST(strstr(output,"generation=0 root="));
  MUST(!discard_fixture(path));
  /* Failed same_alias trials must not record phantom UNFOLDS edges. */
  temporary(path);
  submit(path,"add",
    "def helper : Nat -> Nat := fun x => x\n"
    "def wrap : Nat -> Nat := fun y => helper y\n"
    "def ignore : Nat -> Nat -> Nat := fun x y => 0\n"
    "def law : Path Nat (ignore (wrap 1) 2) (ignore 9 2) := refl\n",NULL);
  query(path,"support","law");
  MUST(!strstr(output,"helper"));
  query(path,"unfolds","law");
  MUST(strstr(output,"ignore") && !strstr(output,"wrap") && !strstr(output,"helper"));
  query(path,"callers","helper");
  MUST(strstr(output,"wrap") && !strstr(output,"law"));
  submit(path,"update","def helper : Nat -> Nat := fun x => 0",NULL);
  MUST(last.stats.ordinary==1 && !last.stats.dependent);
  run((Request){.path=path,.verb="verify"},NULL);
  MUST(!discard_fixture(path));
}

int main(void) {
  MUST(library_init(&lib,stderr));
  prelude();
  equal_edit();
  refuse_one("def law : Path Nat price 19 := refl","TYPE_REFL","law");
  refuse_one("def token : Fin 19 := 7\ndef tagged : Fin price := token","TYPE_MISMATCH","tagged");
  refuse_one("def law : (x : Nat) -> Path Nat (natSub x price) (natSub x 19) := fun x => refl","TYPE_REFL","law");
  refuse_one("def face : (i : I) -> Nat := fun i => hcomp Nat (on (at0 i) (fun j => price) emptySys) 19","HCOMP_CAP","face");
  refuse_one("def big := natAdd price 18446744073709551596 fits","REFUSE_TRAP","big");
  refuse_one("def limit := natLe price 19","DB_CONTRACT","limit");
  diamond();
  inferred_projection();
  branch_support();
  paths();
  aliases();
  regressions();
  library_release(&lib);
  printf("transactions: %u commands, 15 incomplete diamonds refused, separate full checks, queries, alias isolation and rollback passed\n",checks);
  return 0;
}
