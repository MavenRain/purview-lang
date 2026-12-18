#include "test.h"

int main(int argc,char **argv) {
  XProgram program;
  if (argc==2 && !strcmp(argv[1],"vectors")) {
    vector_entry(&program);
    write_vectors(&program);
    return 0;
  }
  if (argc!=1) return 2;
  test_entry(&program);
  test_wire(&program);
  test_math();
  test_poly();
  test_trace();
  test_proof(&program);
  puts("experimental execution tests passed");
  return 0;
}
