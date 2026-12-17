#ifndef PURVIEW_TEST_EVM_SAMPLES_H
#define PURVIEW_TEST_EVM_SAMPLES_H
/* Initialize slot 480 to 511. Store zero at 416 each iteration.
   SUB leaves the new counter. DUP1 and PUSH2 480 leave three
   words before MSTORE. Branch on the retained counter. */
static const uint8_t counted[]={
  0x61,1,255,0x61,1,224,0x52,0x5b,0x5f,0x61,1,160,0x52,
  0x60,1,0x61,1,224,0x51,3,0x80,0x61,1,224,0x52,0x61,0,7,0x57,
  0x5f,0x5f,0xf3};
#endif
