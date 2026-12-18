#include "test.h"
#include "vectors.h"
#include "cancun.h"
#include "bytes/internal.h"

static XCImage image;
static uint8_t input[XC_SIZE+1];

static void digest(void) {
  pv_keccak256(input+XC_STMT,XP_STATEMENT,input);
}

static uint64_t trial(const XProgram *p,const XClaim *c,unsigned n,unsigned value,int want) {
  uint8_t expected_hash[32];
  pv_keccak256(input+XC_STMT,XP_STATEMENT,expected_hash);
  int reference=!value && n==XC_SIZE && !memcmp(expected_hash,input,32) &&
    xp_verify(p,c,input+XC_STMT,XP_STATEMENT,input+XC_PROOF,XP_PROOF);
  REQUIRE(reference==want);
  XCResult r={0};
  REQUIRE(xc_run(&image,input,n,value,&r));
  if (r.result!=(unsigned)reference)
    fprintf(stderr,"mismatch pc=%u steps=%llu gas=%llu result=%u want=%d\n",
            r.pc,(unsigned long long)r.steps,(unsigned long long)r.gas,r.result,want);
  REQUIRE(r.result==(unsigned)reference);
  REQUIRE(r.steps<=image.steps && r.gas<=image.gas && r.peak<=image.peak && r.high<=image.memory);
  return r.gas;
}

static void prices(void) {
  uint8_t init[EVM_HEAD+EVM_CODE]={0x61};
  REQUIRE(evm_sizes(image.length,image.length+10));
  init[1]=(uint8_t)(image.length>>8);
  init[2]=(uint8_t)image.length;
  memcpy(init+3,evm_creation_tail,7);
  memcpy(init+10,image.code,image.length);
  uint64_t frame,total;
  REQUIRE(evm_creation(init,image.length+10,&frame,&total));
  uint64_t sum=0;
  for (unsigned i=0;i<XC_GROUPS;i++) sum+=image.parts[i];
  REQUIRE(image.gas==sum);
  REQUIRE(image.peak<=1024 && image.memory<=16384 && image.gas>0);
  printf("Cancun study runtime=%u init=%u stack=%u memory=%u steps<=%llu gas<=%llu\n",
         image.length,image.length+10,image.peak,image.memory,
         (unsigned long long)image.steps,(unsigned long long)image.gas);
  printf("frame=%llu transcript=%llu paths=%llu field=%llu constraints=%llu folds=%llu\n",
         (unsigned long long)image.parts[XC_FRAME],(unsigned long long)image.parts[XC_TRANSCRIPT],
         (unsigned long long)image.parts[XC_PATH],(unsigned long long)image.parts[XC_FIELD],
         (unsigned long long)image.parts[XC_AIR],(unsigned long long)image.parts[XC_FRI]);
  printf("init-frame=%llu creation=%llu calldata<=%u top<=%llu\n",
         (unsigned long long)frame,(unsigned long long)total,XC_SIZE*16,
         (unsigned long long)(image.gas+21000+16*XC_SIZE));
  uint64_t expansion;
  REQUIRE(evm_memory(0,XC_SIZE+1,&expansion));
  uint64_t grant=image.gas+(image.gas-1)/63;
  REQUIRE(grant-grant/64>=image.gas && (grant-1)-(grant-1)/64<image.gas);
  for (unsigned warm=0;warm<=1;warm++) {
    /* One static call. The specified prefix includes setup and the
       input copy. Reserve the tail and the full output span. */
    uint64_t prefix=30+3*((XC_SIZE+31)/32);
    EvmCaller caller={.warm=warm,.prefix=prefix,.inSize=XC_SIZE,.outAt=XC_SIZE,
                      .outSize=1,.depth=1,.tail=20};
    caller.available=prefix+expansion+(warm?100:2600)+grant;
    REQUIRE(evm_forward(image.gas,1,&caller));
    REQUIRE(!evm_forward(image.gas,2,&caller));
    printf("warm=%u prefix=%llu expansion=%llu parent=%llu\n",warm,
           (unsigned long long)prefix,(unsigned long long)expansion,(unsigned long long)caller.available);
    caller.available--;
    REQUIRE(!evm_forward(image.gas,1,&caller));
  }
  REQUIRE(evm_affords(image.gas,image.gas,image.gas));
  REQUIRE(!evm_affords(image.gas,image.gas-1,image.gas));
  fflush(stdout);
  /* Gas subgoal only. The input is still far too large for the
     existing comparison caller and remains outside S10 admission. */
  REQUIRE(image.gas<15000000);
  REQUIRE(image.gas+21000+16*XC_SIZE<15000000);
}

static void changes(const XProgram *p,const XClaim *c) {
  trial(p,c,XC_SIZE,1,0);
  trial(p,c,0,0,0);
  trial(p,c,XC_SIZE-1,0,0);
  trial(p,c,XC_SIZE+1,0,0);
  const unsigned positions[]={
    0,XC_STMT+621,XC_PROOF,XC_PROOF+64,XC_PROOF+287,XC_PROOF+359,
    XC_PROOF+360,XC_PROOF+360+4*2304,XC_PROOF+360+4*2304+800,XC_SIZE-1
  };
  for (unsigned i=0;i<sizeof positions/sizeof *positions;i++) {
    input[positions[i]]^=1;
    trial(p,c,XC_SIZE,0,0);
    input[positions[i]]^=1;
  }
  const unsigned fields[]={8,64+8+37,64+214,64+246,64+314,64+382,662,663,664,672};
  for (unsigned i=0;i<sizeof fields/sizeof *fields;i++) {
    input[XC_STMT+fields[i]]^=1;
    digest();
    trial(p,c,XC_SIZE,0,0);
    input[XC_STMT+fields[i]]^=1;
  }
  digest();
  const unsigned words[]={40,288,360+32};
  for (unsigned i=0;i<3;i++) {
    uint8_t *at=input+XC_PROOF+words[i];
    uint32_t before=xp_read32(at);
    xp_store32(at,i?before+XP_P:0);
    trial(p,c,XC_SIZE,0,0);
    xp_store32(at,before);
  }
  puts("Cancun study: 27 malformed, stale or unsupported frames returned zero");
}

int main(int argc,char **argv) {
  if (argc!=2) return 2;
  FILE *f=fopen(argv[1],"rb");
  REQUIRE(f);
  XProgram record;
  for (unsigned i=0;i<2;i++) {
    REQUIRE(fread(input+XC_STMT,1,XC_SIZE-XC_STMT,f)==XC_SIZE-XC_STMT);
    digest();
    if (!i) {
      memcpy(record.bytes,input+XC_STMT+64,XP_PROGRAM);
      record.bytes[222]^=1;
      REQUIRE(!xc_build(&image,&record));
      record.bytes[222]^=1;
      REQUIRE(xc_build(&image,&record));
      prices();
    }
    XClaim c=expected(i);
    uint64_t cost=trial(&record,&c,XC_SIZE,0,1);
    printf("Cancun vector %u valid gas=%llu\n",i,(unsigned long long)cost);
    if (!i) changes(&record,&c);
  }
  REQUIRE(fgetc(f)==EOF && !ferror(f) && !fclose(f));
  return 0;
}
