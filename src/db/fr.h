/* The BN254 scalar field Fr, for the Poseidon2 hash of src/db/poseidon2.c
 * (S3 U2). The plain field arithmetic comes from barter-lang
 * src/crypto/bn254.c. The S-box uses temporary Montgomery products
 * and returns a plain field element. */
#ifndef ERRAND_DB_FR_H
#define ERRAND_DB_FR_H

#include <stdint.h>

#define FR_LIMBS 8u

/* An element of Fr: 8 limbs of 32 bits, the least significant first. The
 * value is below r. */
typedef struct {
  uint32_t w[FR_LIMBS];
} Fe;

/* OUT = the 32-byte big-endian number IN. Returns 0 (OUT does not change)
 * when the number is r or more, else 1. */
int fr_from_be32(Fe *out, const unsigned char in[32]);
/* OUT = X as a 32-byte big-endian number. */
void fr_to_be32(unsigned char out[32], const Fe *x);
void fr_from_u64(Fe *out, uint64_t n);
/* OUT = A + B mod r. OUT can be A or B. */
void fr_add(Fe *out, const Fe *a, const Fe *b);
/* OUT = A * B mod r. OUT can be A or B. */
void fr_mul(Fe *out, const Fe *a, const Fe *b);
/* X = X^5 mod r. */
void fr_pow5(Fe *x);

#endif
