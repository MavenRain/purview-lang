#ifndef PURVIEW_BYTES_H
#define PURVIEW_BYTES_H

#include <stdint.h>

/* The inner wire profile uses only byte strings. The caller owns
   disjoint buffers of n and PV_OUTPUT bytes. An invalid packet gives
   none. On none the result buffer remains untouched. */
#define PV_INPUT 8192u
#define PV_OUTPUT 9216u
#define PV_OPERATIONS 17u
#define PV_PAGE_OPS 11u
#define PV_NONE UINT32_MAX

unsigned pv_bytes(unsigned selector, const uint8_t *p, unsigned n, uint8_t *out);
unsigned pv_page(unsigned selector, const uint8_t *p, unsigned n, uint8_t *out);

#endif
