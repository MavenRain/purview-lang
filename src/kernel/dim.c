#include "kernel/dim.h"

#include <string.h>

static int dim_ok(int n) { return n >= 0 && n <= D_MAX; }

/* Pinyo and Kraus, defs. 17-19, 26. An edge changes bit j starting at
   the parity of the zero prefix. A loop has difference mask zero. */
static int start(int x, int j) {
  int b = 0;
  for (int i = 0; i < j; i++) b ^= 1 ^ ((x >> i) & 1);
  return ((x >> j) & 1) == b;
}

int dir_valid(const Dir *f) {
  if (!dim_ok(f->src) || !dim_ok(f->dst)) return 0;
  int size = 1 << f->src;
  for (int x = 0; x < size; x++) if (f->v[x] >= (1 << f->dst)) return 0;
  for (int j = 0; j < f->src; j++) {
    int diff = f->v[0] ^ f->v[1 << j];
    if (diff & (diff - 1)) return 0;
    int k = 0;
    if (diff) while ((1 << k) != diff) k++;
    for (int x = 0; x < size; x++) {
      if ((f->v[x] ^ f->v[x ^ (1 << j)]) != diff) return 0;
      if (diff && start(x,j) != start(f->v[x],k)) return 0;
    }
  }
  return 1;
}

int dir_id(Dir *out, int n) {
  if (!dim_ok(n)) return 0;
  Dir f = {n,n,{0}};
  for (int i = 0; i < (1 << n); i++) f.v[i] = (unsigned char)i;
  *out = f;
  return 1;
}

/* Decode a face spelling. Always validate the resulting graph. No word
   arithmetic is used by composition, equality or restriction. */
int dir_word(Dir *out, int src, const char *s) {
  if (!dim_ok(src) || strlen(s) > D_MAX) return 0;
  Dir f = {src,(int)strlen(s),{0}};
  for (int x = 0; x < (1 << src); x++) {
    int used = 0, flip = 0;
    for (int j = 0; s[j]; j++) {
      int b;
      if (s[j] == '?') {
        if (used >= src) return 0;
        b = flip ^ ((x >> used) & 1);
        flip = 0;
        used++;
      } else {
        if (s[j] != '0' && s[j] != '1') return 0;
        b = s[j] - '0';
        flip ^= 1 - b;
      }
      f.v[x] |= (unsigned char)(b << j);
    }
  }
  if (!dir_valid(&f)) return 0;
  *out = f;
  return 1;
}

int dir_equal(const Dir *a, const Dir *b) {
  return a->src == b->src && a->dst == b->dst && dim_ok(a->src) &&
         !memcmp(a->v,b->v,(size_t)1 << a->src);
}

int dir_after(Dir *out, const Dir *g, const Dir *f) {
  if (f->dst != g->src || !dir_valid(f) || !dir_valid(g)) return 0;
  Dir h = {f->src,g->dst,{0}};
  for (int x = 0; x < (1 << h.src); x++) h.v[x] = g->v[f->v[x]];
  *out = h;
  return 1;
}

int cell_inclusion(Dir *out, int n, Cell c) {
  char w[D_MAX+1];
  if (!dim_ok(n) || (c.zero & c.one) || ((c.zero | c.one) >> (P_MAX+n))) return 0;
  int m = 0;
  for (int i = 0; i < n; i++) {
    w[i] = c.zero & D_BIT(i) ? '0' : c.one & D_BIT(i) ? '1' : '?';
    if (w[i] == '?') ++m;
  }
  w[n] = 0;
  return dir_word(out,m,w);
}

int cell_meet(Cell *out, Cell a, Cell b) {
  out->zero = a.zero | b.zero;
  out->one  = a.one  | b.one;
  return !(out->zero & out->one);
}

static int below(Cell a, Cell b) {
  return !(b.zero & ~a.zero) && !(b.one & ~a.one);
}

int cover_forced(const Cover *c, Cell on) {
  for (int i = 0; i < c->n; i++) if (below(on,c->a[i])) return 1;
  return 0;
}

int cover_insert(Cover *c, Cell term) {
  if (term.zero & term.one) return 0;
  if (cover_forced(c,term)) return 1;
  int k = 0;
  for (int i = 0; i < c->n; ++i)
    if (!below(c->a[i],term)) c->a[k++] = c->a[i];
  if (k == COVER_MAX) return 0;
  c->a[k] = term;
  c->n = k+1;
  return 1;
}

int cover_or(Cover *out, const Cover *a, const Cover *b) {
  Cover r = *a;
  for (int j = 0; j < b->n; ++j) if (!cover_insert(&r,b->a[j])) return 0;
  *out = r;
  return 1;
}

int cover_and(Cover *out, const Cover *a, const Cover *b) {
  Cover r = {0};
  for (int i = 0; i < a->n; i++) for (int j = 0; j < b->n; j++) {
    Cell meet;
    if (cell_meet(&meet,a->a[i],b->a[j]) && !cover_insert(&r,meet)) return 0;
  }
  *out = r;
  return 1;
}

int cover_implies(const Cover *a, const Cover *b, Cell on) {
  for (int i = 0; i < a->n; i++) {
    Cell meet;
    if (cell_meet(&meet,a->a[i],on) && !cover_forced(b,meet)) return 0;
  }
  return 1;
}

int cover_equal(const Cover *a, const Cover *b, Cell on) {
  return cover_implies(a,b,on) && cover_implies(b,a,on);
}

static int polynomial(const Cover *p, int n) {
  if (!p || p->n < 0 || p->n > COVER_MAX) return 0;
  for (int j = 0; j < p->n; j++)
    if (p->a[j].zero || (p->a[j].one >> n)) return 0;
  return 1;
}

int path_face(Cover *out, const Cover *p, int end) {
  if (!polynomial(p,P_MAX) || (end != 0 && end != 1)) return 0;
  if (end) { *out = *p; return 1; }
  /* Each join alternative needs a zero factor. This is an endpoint
     equation, not complementation in the lattice of faces. */
  Cover r = {1,{{0,0}}};
  for (int i = 0; i < p->n; i++) {
    Cover clause = {0};
    for (int j = 0; j < P_MAX; j++) {
      uint64_t b = UINT64_C(1) << j;
      if (p->a[i].one & b) clause.a[clause.n++] = (Cell){b,0};
    }
    if (!cover_and(&r,&r,&clause)) return 0;
  }
  *out = r;
  return 1;
}

/* Compute the inverse image from vertices. It is empty or a principal
   face. Verify the entire subcube, including the cases of no fixed bits
   and no free bits. This only applies to principal *directed* faces. */
static int pull_dir(Cover *out, Cell c, const Dir *d) {
  unsigned z = (unsigned)(c.zero >> P_MAX), o = (unsigned)(c.one >> P_MAX);
  unsigned size = 1u << d->src, all = size - 1;
  unsigned lo = all, hi = 0, count = 0;
  for (unsigned x = 0; x < size; x++) {
    if ((d->v[x] & z) || (d->v[x] & o) != o) continue;
    lo &= x;
    hi |= x;
    count++;
  }
  out->n = 0;
  if (count == 0) return 1;
  unsigned expected = 1;
  for (unsigned b = 1; b < size; b <<= 1) if ((lo ^ hi) & b) expected *= 2;
  return count == expected &&
         cover_insert(out,(Cell){(uint64_t)(all ^ hi) << P_MAX,(uint64_t)lo << P_MAX});
}

int cover_pull(Cover *out, const Cover *c, const Subst *s) {
  if (s->src < 0 || s->dst < 0 || s->src > P_MAX || s->dst > P_MAX ||
      c->n < 0 || c->n > COVER_MAX || !dir_valid(&s->d)) return 0;
  for (int j = 0; j < s->dst; j++) if (!polynomial(s->p[j],s->src)) return 0;
  uint64_t mask = ((UINT64_C(1) << s->dst) - 1) | (D_BIT(s->d.dst) - D_BIT(0));
  Cover r = {0};
  for (int i = 0; i < c->n; i++) {
    Cell v = c->a[i];
    Cover a = {0};
    if (((v.zero | v.one) & ~mask) || (v.zero & v.one) || !pull_dir(&a,v,&s->d)) return 0;
    for (int j = 0; j < s->dst; j++) {
      uint64_t b = UINT64_C(1) << j;
      if ((v.zero | v.one) & b) {
        Cover image;
        if (!path_face(&image,s->p[j],(v.one & b) != 0) ||
            !cover_and(&a,&a,&image)) return 0;
      }
    }
    if (!cover_or(&r,&r,&a)) return 0;
  }
  *out = r;
  return 1;
}
