/* Compile the reader again with a test-only oracle. No changes,
   callbacks or alternative modes in the standalone verifier. */
#include "ideal.h"
#define xp_verify model_check
#define pv_keccak256 model_hash
#include "../../src/execution/verify.c"
