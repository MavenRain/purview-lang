/* Link only to the external pinned C sources in the probe instructions. */
#include "models.h"
#include "db/poseidon2.h"
#include "front/crypto.h"
#include "keccak.h"

static void expect(const unsigned char *bytes, const char *hex) {
  char got[65];
  for (int i = 0; i < 32; i++) snprintf(got + 2*i, 3, "%02x", (unsigned)bytes[i]);
  CHECK(!strcmp(got,hex));
}

int main(void) {
  const unsigned char abc[] = "abc";
  unsigned char b[32], a[32], empty[32];
  sha256_bytes(abc,3,b);
  expect(b,"ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  sha256_bytes(abc,0,b);
  expect(b,"e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  keccak256(abc,3,b);
  expect(b,"4e03657aea45a94fc7d47ba826c8d667c0d1e6e33a64a036ec44f58fa12d6c45");
  keccak256(abc,0,b);
  expect(b,"c5d2460186f7233c927e7db2dcc703c0e500b653ca82273b7bfad8045d85a470");
  P2Params params;
  Fe s[3];
  p2_params(&params);
  for (int i = 0; i < 3; i++) fr_from_u64(&s[i],i);
  p2_perm(s,&params);
  /* All three output lanes of permute(0,1,2) from errand's pinned gate. */
  fr_to_be32(b,&s[0]);
  expect(b,"0bb61d24daca55eebcb1929a82650f328134334da98ea4f847f760054f4a3033");
  fr_to_be32(b,&s[1]);
  expect(b,"303b6f7c86d043bfcbcc80214f26a30277a15d3f74ca654992defe7ff8d03570");
  fr_to_be32(b,&s[2]);
  expect(b,"1ed25194542b12eef8617361c3ba7c52e660b145994427cc86296242cf766ec8");
  p2_hash(empty,&params,abc,0);
  p2_hash(a,&params,abc,3);
  p2_hash(b,&params,abc,4);
  CHECK(memcmp(empty,a,32) && memcmp(a,b,32));
  unsigned char buf[64] = {0};
  for (int n = 0; n <= 63; n++) {
    p2_hash(a,&params,buf,n);
    p2_hash(b,&params,buf,n+1);
    CHECK(memcmp(a,b,32));
  }
  puts("SHA-256 and Keccak-256: empty and abc. Poseidon2: 3 lanes and 66 length comparisons.");
  return 0;
}
