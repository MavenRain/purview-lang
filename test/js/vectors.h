/* Test-only stream. Write the exact common IR, inputs and expectations
   exercised by the source and Wasm oracles. The JS test checks totals
   and every record. Normal direct invocations need no output file. */
#ifndef PURVIEW_TEST_JS_VECTORS_H
#define PURVIEW_TEST_JS_VECTORS_H
#include "../evm/oracle.h"

static FILE *vectors;

static void vector_entry(unsigned id,const char *path,const char *name,const IRImage *image) {
  if (!vectors) {
    const char *file=getenv("PURVIEW_JS_VECTORS");
    if (!file) return;
    vectors=fopen(file,"wbx");
    CHECK(vectors);
  }
  CHECK(fprintf(vectors,"entry %u %s %s %zu\n",id,path,name,image->len)>0);
  CHECK(fwrite(image->bytes,1,image->len,vectors)==image->len);
}

static void vector_case(unsigned id,const uint8_t *in,size_t n,
                        const uint8_t *out,size_t m,const char *why) {
  oracle_case(id,in,n,out,m,why);
  if (!vectors) return;
  CHECK(fprintf(vectors,"case %u %zu %zu %s\n",id,n,m,why?why:"ok")>0);
  CHECK(fwrite(in,1,n,vectors)==n);
  if (m) CHECK(fwrite(out,1,m,vectors)==m);
}
#endif
