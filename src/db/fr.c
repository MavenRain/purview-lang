/* The BN254 scalar field Fr (S3 U2). Ported from barter-lang
 * src/crypto/bn254.c 14-17 (r), 19-51 (the limb helpers), 83-98 (from_u64,
 * add) and 113-213 (the product and the remainder), with the modulus fixed
 * to r. See db/fr.h. */
#include "db/fr.h"

#include <string.h>

/* r = 21888242871839275222246405745257275088548364400416034343698204186575808495617,
 * the least significant limb first. */
static const uint32_t fr_r[FR_LIMBS] = {
  0xf0000001u, 0x43e1f593u, 0x79b97091u, 0x2833e848u,
  0x8181585du, 0xb85045b6u, 0xe131a029u, 0x30644e72u,
};

/* -1, 0 or 1 as A is less than, equal to or more than B. */
static int fr_cmp(const uint32_t *a, const uint32_t *b) {
  unsigned i;
  for (i = FR_LIMBS; i > 0; i--) {
    if (a[i - 1u] != b[i - 1u])
      return a[i - 1u] < b[i - 1u] ? -1 : 1;
  }
  return 0;
}

/* A = A - B modulo 2^256. Returns the borrow. */
static uint32_t fr_sub_limbs(uint32_t *a, const uint32_t *b) {
  uint64_t borrow = 0;
  unsigned i;
  for (i = 0; i < FR_LIMBS; i++) {
    uint64_t d = (uint64_t)a[i] - b[i] - borrow;
    a[i] = (uint32_t)d;
    borrow = d >> 63;
  }
  return (uint32_t)borrow;
}

/* A = A + B modulo 2^256. Returns the carry. */
static uint32_t fr_add_limbs(uint32_t *a, const uint32_t *b) {
  uint64_t carry = 0;
  unsigned i;
  for (i = 0; i < FR_LIMBS; i++) {
    uint64_t s = (uint64_t)a[i] + b[i] + carry;
    a[i] = (uint32_t)s;
    carry = s >> 32;
  }
  return (uint32_t)carry;
}

int fr_from_be32(Fe *out, const unsigned char in[32]) {
  Fe t;
  unsigned i;
  for (i = 0; i < FR_LIMBS; i++)
    t.w[i] = (uint32_t)in[31u - 4u * i] | ((uint32_t)in[30u - 4u * i] << 8) | ((uint32_t)in[29u - 4u * i] << 16) |
             ((uint32_t)in[28u - 4u * i] << 24);
  if (fr_cmp(t.w, fr_r) >= 0)
    return 0;
  *out = t;
  return 1;
}

void fr_to_be32(unsigned char out[32], const Fe *x) {
  unsigned i;
  for (i = 0; i < FR_LIMBS; i++) {
    out[31u - 4u * i] = (unsigned char)x->w[i];
    out[30u - 4u * i] = (unsigned char)(x->w[i] >> 8);
    out[29u - 4u * i] = (unsigned char)(x->w[i] >> 16);
    out[28u - 4u * i] = (unsigned char)(x->w[i] >> 24);
  }
}

void fr_from_u64(Fe *out, uint64_t n) {
  memset(out, 0, sizeof *out);
  out->w[0] = (uint32_t)n;
  out->w[1] = (uint32_t)(n >> 32);
}

void fr_add(Fe *out, const Fe *a, const Fe *b) {
  /* a + b < 2r < 2^256, so the carry is 0; the test stays as in the
     source. */
  Fe t = *a;
  uint32_t carry = fr_add_limbs(t.w, b->w);
  if (carry != 0 || fr_cmp(t.w, fr_r) >= 0)
    (void)fr_sub_limbs(t.w, fr_r);
  *out = t;
}

/* The number of zero bits above the top 1 bit of X (X is not 0). */
static unsigned fr_top_zeros(uint32_t x) {
  unsigned n;
  for (n = 0; n < 32u && (x & 0x80000000u) == 0; n++)
    x <<= 1;
  return n;
}

/* OUT = U modulo r for the 512-bit U (16 limbs, least significant first), by
 * Knuth algorithm D (TAOCP vol. 2, 4.3.1; divmnu of Hacker's Delight) on
 * 32-bit limbs with uint64_t intermediates. The top limb of r is not 0, so
 * N = 8 and the short division branch of the source is not here. D1 shifts r
 * and U left by S bits (S = 2), so that the top bit of r is 1. For each
 * quotient limb from the top, D3 estimates the limb from the top 2 limbs of
 * the partial remainder and corrects it with the third limb; the estimate is
 * then the true limb or 1 more. D4 subtracts the estimate times r. On a
 * borrow (the estimate is 1 more), D6 adds r back. The quotient is not kept.
 * D8 shifts the remainder right by S bits. */
static void fr_rem(Fe *out, const uint32_t *u) {
  uint32_t vn[FR_LIMBS];
  uint32_t un[2u * FR_LIMBS + 1u];
  unsigned n = FR_LIMBS;
  unsigned s = fr_top_zeros(fr_r[FR_LIMBS - 1u]);
  unsigned i;
  unsigned j;
  for (i = n - 1u; i > 0; i--)
    vn[i] = (uint32_t)(((uint64_t)fr_r[i] << s) | ((uint64_t)fr_r[i - 1u] >> (32u - s)));
  vn[0] = fr_r[0] << s;
  un[2u * FR_LIMBS] = (uint32_t)((uint64_t)u[2u * FR_LIMBS - 1u] >> (32u - s));
  for (i = 2u * FR_LIMBS - 1u; i > 0; i--)
    un[i] = (uint32_t)(((uint64_t)u[i] << s) | ((uint64_t)u[i - 1u] >> (32u - s)));
  un[0] = u[0] << s;
  for (j = 2u * FR_LIMBS - n + 1u; j > 0; j--) {
    unsigned k = j - 1u;
    uint64_t num = ((uint64_t)un[k + n] << 32) | un[k + n - 1u];
    uint64_t qhat = num / vn[n - 1u];
    uint64_t rhat = num % vn[n - 1u];
    uint64_t borrow = 0;
    while (qhat > 0xffffffffu || qhat * vn[n - 2u] > ((rhat << 32) | un[k + n - 2u])) {
      qhat--;
      rhat += vn[n - 1u];
      if (rhat > 0xffffffffu)
        break;
    }
    for (i = 0; i < n; i++) {
      uint64_t p = qhat * vn[i] + borrow;
      uint32_t lo = (uint32_t)p;
      borrow = (p >> 32) + (un[i + k] < lo ? 1u : 0u);
      un[i + k] -= lo;
    }
    if ((uint64_t)un[k + n] < borrow) {
      uint64_t carry = 0;
      un[k + n] = (uint32_t)((uint64_t)un[k + n] - borrow);
      for (i = 0; i < n; i++) {
        uint64_t t = (uint64_t)un[i + k] + vn[i] + carry;
        un[i + k] = (uint32_t)t;
        carry = t >> 32;
      }
      un[k + n] += (uint32_t)carry;
    } else {
      un[k + n] -= (uint32_t)borrow;
    }
  }
  for (i = 0; i < n; i++)
    out->w[i] = (uint32_t)(((uint64_t)un[i] >> s) | ((uint64_t)un[i + 1u] << (32u - s)));
}

/* Four Montgomery products for a single fifth power. Only the S-box
 * uses this radix. Record encoding and Fr values remain in plain form.
 * B = 2^29, R = B^9. For inputs below 2r the unreduced answer is
 * (a*b + k*r)/R with k < R, hence below 2r since 4r < R. */
typedef struct { uint32_t d[9]; } Radix29;
#define FR_MASK 0x1fffffffu

static void mont29(Radix29 *out, const Radix29 *a, const Radix29 *b) {
  uint64_t t[9] = {0};
  unsigned i;
  for (i=0; i<9; i++) {
    uint64_t x = a->d[i];
    uint64_t low = t[0] + x*b->d[0];
    /* -1/r mod B = 2^28 - 1. Cancel the low digit, then divide by B.
     * The constants multiplying q are the nine digits of r. Delay
     * carries above digit zero for TinyCC. Each column receives at most
     * 18 products below B^2 and one carry below 20B, well within 64 bits. */
    uint64_t q = ((uint32_t)low * 0x0fffffffu) & FR_MASK;
    t[0] = t[1] + x*b->d[1] + q*0x1f0fac9fu + ((low + q*0x10000001u) >> 29);
    t[1] = t[2] + x*b->d[2] + q*0x0e5c2450u;
    t[2] = t[3] + x*b->d[3] + q*0x07d090f3u;
    t[3] = t[4] + x*b->d[4] + q*0x1585d283u;
    t[4] = t[5] + x*b->d[5] + q*0x02db40c0u;
    t[5] = t[6] + x*b->d[6] + q*0x00a6e141u;
    t[6] = t[7] + x*b->d[7] + q*0x0e5c2634u;
    t[7] = x*b->d[8] + q*0x0030644eu;
  }
  for (i=0; i<8; i++) {
    out->d[i] = (uint32_t)t[i] & FR_MASK;
    t[i+1] += t[i] >> 29;
  }
  out->d[8] = (uint32_t)t[8];
}

void fr_pow5(Fe *x) {
  /* 2^522 mod r, in radix 2^29. */
  static const Radix29 r2 = {{0x05b69bd4u, 0x06170a5au, 0x020cddceu,
    0x1db6310bu, 0x0e54d0ffu, 0x1cf855e3u, 0x1c15e103u, 0x07d09161u, 0x000a054au}};
  Radix29 plain, m, sq;
  unsigned i;
  plain.d[0] = x->w[0] & FR_MASK;
  for (i=1; i<8; i++)
    plain.d[i] = ((x->w[i-1] >> (32u-3u*i)) | (x->w[i] << (3u*i))) & FR_MASK;
  plain.d[8] = x->w[7] >> 8;
  mont29(&m, &plain, &r2);
  mont29(&sq, &m, &m);
  mont29(&m, &sq, &sq);
  mont29(&sq, &m, &plain);
  for (i=0; i<8; i++)
    x->w[i] = (sq.d[i] >> (3u*i)) | (sq.d[i+1] << (29u-3u*i));
  if (fr_cmp(x->w, fr_r) >= 0) (void)fr_sub_limbs(x->w, fr_r);
}
#undef FR_MASK

void fr_mul(Fe *out, const Fe *a, const Fe *b) {
  uint32_t p[2u * FR_LIMBS];
  unsigned i;
  unsigned j;
  memset(p, 0, sizeof p);
  for (i = 0; i < FR_LIMBS; i++) {
    uint64_t carry = 0;
    for (j = 0; j < FR_LIMBS; j++) {
      uint64_t t = (uint64_t)a->w[i] * b->w[j] + p[i + j] + carry;
      p[i + j] = (uint32_t)t;
      carry = t >> 32;
    }
    p[i + FR_LIMBS] = (uint32_t)carry;
  }
  fr_rem(out, p);
}
