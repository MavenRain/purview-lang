#ifndef PURVIEW_TEST_EXECUTION_CANCUN_H
#define PURVIEW_TEST_EXECUTION_CANCUN_H

#include "execution/execution.h"
#include "target/evm-ops.h"

/* Test-only offline study. These are never accepted S10 targets. */
enum {
  XC_STMT=32, XC_PROOF=XC_STMT+XP_STATEMENT, XC_SIZE=XC_PROOF+XP_PROOF,
  XC_AND=0x16, XC_SHL=0x1b, XC_CODECOPY=0x39, XC_JUMP=0x56
};
enum { XC_FRAME,XC_TRANSCRIPT,XC_PATH,XC_FIELD,XC_AIR,XC_FRI,XC_GROUPS };
typedef struct {
  uint8_t code[EVM_CODE];
  unsigned length,peak,memory;
  uint64_t steps,gas,parts[XC_GROUPS];
  unsigned visits[EVM_CODE];
} XCImage;
typedef struct {
  unsigned result,peak,high,pc;
  uint64_t steps,gas;
} XCResult;

int xc_build(XCImage *image,const XProgram *record);
int xc_run(const XCImage *image,const uint8_t *data,unsigned n,unsigned value,XCResult *out);

#endif
