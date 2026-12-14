/* Standalone finite experiments. Nothing here is linked into langc. */
#ifndef PURVIEW_S1_MODELS_H
#define PURVIEW_S1_MODELS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(p) do { \
  if (!(p)) { \
    fprintf(stderr, "%s:%d: %s failed\n", __FILE__, __LINE__, #p); \
    exit(1); \
  } \
} while (0)

void directed(void);
int mixed_checks(const int path_map[9]);
void lattice(void);
void histories(void);
void updates(void);

#endif
