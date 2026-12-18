#ifndef PURVIEW_EXECUTION_BIND_H
#define PURVIEW_EXECUTION_BIND_H

#include "kernel/kernel.h"
#include "execution.h"

/* As with checked_entry, call only after program(). No input from
   the claimant participates in selecting this checked declaration. */
int xp_record(Kernel *k,size_t slot,XProgram *out);

#endif
