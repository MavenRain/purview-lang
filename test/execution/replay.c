/* Link only the bounded off-chain reader, constraints and hash code. */
#include <stdio.h>
#include <string.h>
#include "vectors.h"

static uint8_t statement[XP_STATEMENT],proof[XP_PROOF];

static int read_pair(FILE *f,unsigned i,int exhaustive) {
  XClaim claim=expected(i);
  if (fread(statement,1,sizeof statement,f)!=sizeof statement ||
      fread(proof,1,sizeof proof,f)!=sizeof proof) return 0;
  XProgram record;
  /* The candidate record from the packet is untrusted. xp_statement
     checks its pin before using it to encode the expected public data. */
  memcpy(record.bytes,statement+64,XP_PROGRAM);
  if (!xp_verify(&record,&claim,statement,sizeof statement,proof,sizeof proof)) return 0;
  if (exhaustive) {
    for (unsigned j=0;j<XP_PROOF;j++) {
      proof[j]^=(uint8_t)(1u<<(j%8));
      if (xp_verify(&record,&claim,statement,sizeof statement,proof,sizeof proof)) {
        fprintf(stderr,"accepted changed proof %u byte %u\n",i,j);
        return 0;
      }
      proof[j]^=(uint8_t)(1u<<(j%8));
    }
    printf("vector %u: %u single-byte changes rejected\n",i,XP_PROOF);
    fflush(stdout);
  }
  return 1;
}

int main(int argc,char **argv) {
  if (argc!=2 && (argc!=3 || strcmp(argv[2],"--each-byte"))) return 2;
  FILE *f=fopen(argv[1],"rb");
  if (!f) return 1;
  int ok=read_pair(f,0,argc==3) && read_pair(f,1,argc==3) && fgetc(f)==EOF && !ferror(f);
  if (fclose(f) || !ok) return 1;
  puts("execution: standalone replay accepted both complete vectors");
  return 0;
}
