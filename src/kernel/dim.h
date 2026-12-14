/* The two dimension sorts use separate substitution rules. Bit 0 is
   the first coordinate in a vertex, and in a path context. */
#ifndef PURVIEW_DIM_H
#define PURVIEW_DIM_H

#include <stdint.h>

enum { D_MAX = 6, P_MAX = 32, COVER_MAX = 64 };
#define D_BIT(i) (UINT64_C(1) << (P_MAX + (i)))

typedef struct {
  int src, dst;
  unsigned char v[1 << D_MAX];
} Dir;

int dir_valid(const Dir *f);
int dir_id(Dir *out, int n);
int dir_word(Dir *out, int src, const char *s);
int dir_equal(const Dir *a, const Dir *b);
int dir_after(Dir *out, const Dir *g, const Dir *f);

/* A cell is a conjunction of fixed endpoints. The low bits refer to
   path names. The high bits refer to positions in the directed shape.
   A positive path polynomial uses only low bits in the one mask. */
typedef struct { uint64_t zero, one; } Cell;
typedef struct { int n; Cell a[COVER_MAX]; } Cover;
typedef struct {
  int src, dst;                 /* path arities */
  Dir d;                        /* directed arities and vertex map */
  const Cover *p[P_MAX];        /* simultaneous images of target names */
} Subst;

int cell_meet(Cell *out, Cell a, Cell b);
int cell_inclusion(Dir *out, int n, Cell c);
int cover_insert(Cover *c, Cell term);
int cover_or(Cover *out, const Cover *a, const Cover *b);
int cover_and(Cover *out, const Cover *a, const Cover *b);
int cover_forced(const Cover *c, Cell on);
int cover_implies(const Cover *a, const Cover *b, Cell on);
int cover_equal(const Cover *a, const Cover *b, Cell on);
int path_face(Cover *out, const Cover *p, int end);
int cover_pull(Cover *out, const Cover *c, const Subst *s);

#endif
