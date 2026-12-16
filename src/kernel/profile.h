#ifndef PURVIEW_PROFILE_H
#define PURVIEW_PROFILE_H

#include "kernel/kernel.h"
#include "kernel/machine.h"

const Plan *scalar_plan(Kernel *k, Judgement entry, Certificate *cert);
uint64_t scalar_decimal(Kernel *k, const char *s);
void scalar_hex(Kernel *k, const char *s, uint8_t *buf, unsigned len);
void print_hex(const uint8_t *bytes, size_t n);

#endif
