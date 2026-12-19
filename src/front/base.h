/* Arena allocation and the diagnostic sink. SHARED by the tcc kits. */
#ifndef LANG_FRONT_BASE_H
#define LANG_FRONT_BASE_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct ArenaChunk ArenaChunk;

/* Every compiler object lives in one arena. The arena frees all at once. */
typedef struct {
  ArenaChunk *head;
  size_t used_bytes;
  size_t limit_bytes;
} Arena;

void arena_init(Arena *arena, size_t limit_bytes);
/* Returns zeroed memory, or NULL when the limit is reached. */
void *arena_alloc(Arena *arena, size_t size);
char *arena_strndup(Arena *arena, const char *text, size_t len);
void arena_release(Arena *arena);

/* The first failure wins. Later failures do not overwrite it. */
typedef struct {
  int set;
  const char *code;
  char def[64];
  char msg[512];
#ifdef PURVIEW_KERNEL
  int line, col;
  size_t parsed;
  /* Parser and checker names live in the source arena. The fixed def
     field remains the short label for the existing text diagnostic. */
  const char *subject;
#endif
} Diag;

/* Keep the coordinates separate from the bounded human message. */
static inline Diag *diag_at(Diag *d,int line,int col) {
#ifdef PURVIEW_KERNEL
  if (!d->set) { d->line=line; d->col=col; }
#else
  (void)line;
  (void)col;
#endif
  return d;
}
static inline Diag *diag_subject(Diag *d,const char *name,int line,int col) {
#ifdef PURVIEW_KERNEL
  if (!d->set) d->subject=name;
#else
  (void)name;
#endif
  return diag_at(d,line,col);
}

void diag_init(Diag *diag);
/* Records the failure and returns 0, so a caller can write
   `return diag_fail(...)`. DEF is NULL when no definition applies. */
int diag_fail(Diag *diag, const char *code, const char *def, const char *fmt, ...);
/* Prints `langc: CODE: DEF: message`. */
void diag_print(const Diag *diag, FILE *out);

#endif
