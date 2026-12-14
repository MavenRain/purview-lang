#include "models.h"

typedef struct { char s[4]; } Word;

static Word substitute(Word outer, Word inner);
static int graph_tests(void);

void directed(void) {
  Word id = {"??"}, origin = {"00"}, left = {"0?"}, start = {"0"}, end = {"1"};
  CHECK(!strcmp(substitute(id, origin).s, "00"));
  CHECK(!strcmp(substitute(left, start).s, "01"));
  CHECK(!strcmp(substitute(left, end).s, "00"));
  CHECK(graph_tests() > 0);
}

/* Bit 0 is the first coordinate. Read words in that order. */
typedef struct { int v[8]; } Map;
typedef struct { Word label; Map map; } Arrow;
typedef struct { int count; Arrow a[27]; } Hom;
static Hom hom[4][4];

static int zeros(int x, int count) {
  int b = 0;
  for (int i = 0; i < count; i++) b ^= 1 ^ ((x >> i) & 1);
  return b;
}

/* The recursive prism and the parity presentation must give the same graph. */
static int prism(int n, int x, int y) {
  if (!n) return x == y;
  int a = x & 1, b = y & 1;
  x >>= 1;
  y >>= 1;
  if (a != b) return !a && x == y;
  return a ? prism(n-1, x, y) : prism(n-1, y, x);
}

/* -1 = absent edge, 0 = loop, i+1 = edge in coordinate i. */
static int edge(int n, int x, int y) {
  if (x == y) return 0;
  for (int i = 0; i < n; i++) {
    if ((x ^ y) == (1 << i) && ((x >> i) & 1) == zeros(x, i)) return i+1;
  }
  return -1;
}

static int preserves(int m, int n, Map f) {
  for (int i = 0; i < m; i++) {
    int dim = -1;
    for (int x = 0; x < (1 << m); x++) {
      int y = x ^ (1 << i);
      if (edge(m, x, y) < 0) continue;
      int d = edge(n, f.v[x], f.v[y]);
      if (d < 0 || (dim >= 0 && d != dim)) return 0;
      dim = d;
    }
  }
  return 1;
}

static Word label_of(int m, int n, Map f) {
  Word w = {{0}};
  for (int j = 0; j < n; j++) {
    int bit = 1 << j;
    w.s[j] = (f.v[0] & bit) ? '1' : '0';
    for (int x = 1; x < (1 << m); x++)
      if ((f.v[x] ^ f.v[0]) & bit) w.s[j] = '?';
  }
  return w;
}

static int face(Word w) {
  int bits = 0;
  for (int v = 0; v < (1 << strlen(w.s)); v++) {
    int ok = 1;
    for (int i = 0; w.s[i]; i++)
      if (w.s[i] != '?' && w.s[i] - '0' != ((v >> i) & 1)) ok = 0;
    if (ok) bits |= 1 << v;
  }
  return bits;
}

static int power(int base, int k) {
  int p = 1;
  for (int i = 0; i < k; i++) p *= base;
  return p;
}

static int enumerate(int m, int n) {
  Hom *h = &hom[m][n];
  int nv = 1 << n, mv = 1 << m;
  int size = power(nv, mv);
  for (int c = 0; c < size; c++) {
    Map f = {{0}};
    for (int i = 0; i < mv; i++) f.v[i] = (c >> (n*i)) & (nv-1);
    if (!preserves(m, n, f)) continue;
    Word w = label_of(m, n, f);
    int image = 0;
    for (int i = 0; i < mv; i++) image |= 1 << f.v[i];
    CHECK(image == face(w));
    for (int i = 0; i < h->count; i++) CHECK(strcmp(w.s, h->a[i].label.s));
    CHECK(h->count < 27);
    h->a[h->count++] = (Arrow){w, f};
  }
  int expected = 0;
  for (int c = 0; c < power(3, n); c++) {
    int open = 0;
    for (int i = 0; i < n; i++) open += (c / power(3,i)) % 3 == 2;
    if (open <= m) expected++;
  }
  CHECK(expected == h->count);
  return size;
}

/* A fixed zero toggles orientation until the next free coordinate.
   At that coordinate the inserted bit accounts for the flip. */
static Word substitute(Word outer, Word inner) {
  Word result = outer;
  int flip = 0, j = 0;
  for (int i = 0; outer.s[i]; i++) {
    if (outer.s[i] == '?') {
      char b = inner.s[j++];
      CHECK(b);
      result.s[i] = b == '?' ? '?' : '0' + ((b-'0') ^ flip);
      flip = 0;
    } else if (outer.s[i] == '0') flip ^= 1;
  }
  return result;
}

/* Negative control. Use the preceding *result* zeros, as printed in
   Pinyo and Kraus, Definition 34, equation (48). */
static Word printed(Word outer, Word inner) {
  Word result = outer;
  int flip = 0, j = 0;
  for (int i = 0; outer.s[i]; i++) {
    if (outer.s[i] == '?') {
      char b = inner.s[j++];
      CHECK(b);
      result.s[i] = b == '?' ? '?' : '0' + ((b-'0') ^ flip);
    }
    if (result.s[i] == '0') flip ^= 1;
  }
  return result;
}

static int inverse_image(int m, Map f, int bits) {
  int result = 0;
  for (int v = 0; v < (1 << m); v++)
    if ((bits >> f.v[v]) & 1) result |= 1 << v;
  return result;
}

static int is_face(int n, int bits) {
  if (!bits) return 1;
  Hom *h = &hom[n][n];
  for (int i = 0; i < h->count; i++)
    if (face(h->a[i].label) == bits) return 1;
  return 0;
}

/* A union of faces records the subfaces it covers. A set of vertices
   alone would incorrectly make the two ends cover the whole interval. */
static int principal(int n, int bits) {
  int out = 0;
  Hom *h = &hom[n][n];
  for (int i = 0; i < h->count; i++)
    if (!(face(h->a[i].label) & ~bits)) out |= 1 << i;
  return out;
}

static int pull(int m, int n, Map f, int sieve) {
  Hom *a = &hom[m][m], *b = &hom[n][n];
  int out = 0;
  for (int i = 0; i < a->count; i++) {
    int src = face(a->a[i].label), dst = 0;
    for (int x = 0; x < (1 << m); x++)
      if (src & (1 << x)) dst |= 1 << f.v[x];
    int j = 0;
    while (j < b->count && face(b->a[j].label) != dst) j++;
    CHECK(j < b->count);
    if (sieve & (1 << j)) out |= 1 << i;
  }
  return out;
}

static int face_tests(int m, int n, Map f) {
  Hom *h = &hom[n][n];
  int count = 0;
  for (int i = 0; i < h->count; i++) {
    int a = face(h->a[i].label), pa = inverse_image(m, f, a);
    CHECK(is_face(m, pa));
    int u = principal(n, a), pu = principal(m, pa);
    CHECK(pull(m,n,f,u) == pu);
    for (int j = 0; j < h->count; j++) {
      int b = face(h->a[j].label), pb = inverse_image(m, f, b);
      int v = principal(n, b), pv = principal(m, pb);
      CHECK((u & v) == principal(n, a & b));
      CHECK(pull(m,n,f,u & v) == (pu & pv));
      CHECK(pull(m,n,f,u | v) == (pu | pv));
      count++;
    }
  }
  return count;
}

/* A union of rectangles. Over the directed left edge require i = 0,
   over the bottom edge require j = 1. At their intersection either
   condition suffices. One bit per directed face, one row per path face. */
int mixed_checks(const int path_map[9]) {
  Word left = {"0?"}, bottom = {"?0"};
  int a = face(left), b = face(bottom);
  int target[9], total = 0;
  for (int k = 0; k < 9; k++) {
    target[k] = (k % 3 == 0 ? principal(2,a) : 0)
              | (k / 3 == 1 ? principal(2,b) : 0);
    CHECK(0 <= path_map[k] && path_map[k] < 9);
  }
  CHECK(target[8] == 0 && target[3] == (principal(2,a) | principal(2,b)));
  for (int m = 0; m <= 3; m++) {
    Hom *h = &hom[m][2];
    for (int t = 0; t < h->count; t++) {
      Map f = h->a[t].map;
      int directed_first[9];
      for (int k = 0; k < 9; k++) directed_first[k] = pull(m,2,f,target[k]);
      int pa = principal(m,inverse_image(m,f,a));
      int pb = principal(m,inverse_image(m,f,b));
      for (int k = 0; k < 9; k++) {
        int p = path_map[k];
        int direct = (p % 3 == 0 ? pa : 0) | (p / 3 == 1 ? pb : 0);
        CHECK(directed_first[p] == direct);
        CHECK(pull(m,2,f,target[p]) == direct);
        total++;
      }
    }
  }
  return total;
}

static int overlap(Word a, int va, Word b, int vb) {
  int common = face(a) & face(b);
  return !((va ^ vb) & common);
}

static int graph_tests(void) {
  int functions = 0, arrows = 0, compositions = 0, triples = 0, restrictions = 0;
  for (int n = 0; n <= 3; n++) {
    for (int x = 0; x < (1 << n); x++)
      for (int y = 0; y < (1 << n); y++)
        CHECK(prism(n,x,y) == (edge(n,x,y) >= 0));
    for (int m = 0; m <= 3; m++) {
      functions += enumerate(m,n);
      arrows += hom[m][n].count;
    }
  }
  Word id = {"??"}, origin = {"00"}, left = {"0?"}, bottom = {"?0"};
  CHECK(!strcmp(printed(id,origin).s, "01"));
  CHECK(edge(1,1,0) == -1);
  Map swap = {{0,2,1,3}}, diag = {{0,3}}, drop_first = {{0,0,1,1}};
  CHECK(!preserves(2,2,swap));
  CHECK(!preserves(1,2,diag));
  CHECK(!preserves(2,1,drop_first));
  CHECK((principal(1,1) | principal(1,2)) != principal(1,3));
  CHECK(overlap(left, 1, bottom, 3));
  CHECK(!overlap(left, 1, bottom, 2));

  for (int m = 0; m <= 3; m++) for (int n = 0; n <= 3; n++) {
    Hom *gs = &hom[m][n];
    for (int j = 0; j < gs->count; j++) {
      Arrow g = gs->a[j];
      restrictions += face_tests(m,n,g.map);
      for (int k = 0; k <= 3; k++) for (int i = 0; i < hom[k][m].count; i++) {
        Arrow f = hom[k][m].a[i];
        Map gf = {{0}};
        for (int x = 0; x < (1 << k); x++) gf.v[x] = g.map.v[f.map.v[x]];
        CHECK(preserves(k,n,gf));
        Word w = substitute(g.label,f.label);
        CHECK(!strcmp(w.s, label_of(k,n,gf).s));
        compositions++;
        for (int l = 0; l <= 3; l++) for (int t = 0; t < hom[l][k].count; t++) {
          Word h = hom[l][k].a[t].label;
          Word a = substitute(w,h);
          Word b = substitute(g.label,substitute(f.label,h));
          CHECK(!strcmp(a.s, b.s));
          triples++;
        }
      }
    }
  }
  printf("directed d=0..3 functions=%d arrows=%d composites=%d triples=%d face-pairs=%d\n",
         functions, arrows, compositions, triples, restrictions);
  puts("identity at 00: printed=01 graph=00. Reversal, swap, diagonal and bad overlap rejected.");
  return compositions;
}
