#ifndef PURVIEW_TARGET_JS_H
#define PURVIEW_TARGET_JS_H

#include "target/byte-machine.h"

/* Private to the CLI. Each invocation owns the source arena. Only a
   freshly selected and checked entry may supply a module or a charge. */
enum { JS_MAX=524288 };
typedef struct {
  const IR *scalar;
  const ByteIR *packet;
  ByteMachine *machine;
  Budget cost;
  unsigned input, output;
  size_t len;
  uint8_t source[JS_MAX];
} Js;

const Js *checked_js(Kernel *k,size_t slot);
void js_run(Kernel *k,const Js *js,const Budget *given,const uint8_t *input,size_t n);
#endif
