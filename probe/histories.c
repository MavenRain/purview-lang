#include "models.h"

static int all_inputs(void);
static int smaller_observer(void);
static int page_checks(void);

void histories(void) {
  CHECK(all_inputs() == 64);
  CHECK(smaller_observer() == 3);
  CHECK(page_checks() > 0);
}

/* States are ternary (absent, red, blue). Edits are base four
   (keep, delete, put red, put blue). The first key is least significant. */
enum { KEYS = 3, STATES = 27, PATCHES = 64, OPS = 13 };
static const char *const names[] = {"a","ab","b","c"};
static const char *const prefixes[] = {"","a","ab","b"};

static int digit(int x, int base, int k) {
  for (int i = 0; i < k; i++) x /= base;
  return x % base;
}

static int set_digit(int x, int base, int k, int d) {
  int diff = d - digit(x,base,k);
  for (int i = 0; i < k; i++) diff *= base;
  return x + diff;
}

static int compose(int p, int q) {
  for (int k = 0; k < KEYS; k++) {
    int later = digit(q,4,k);
    if (later) p = set_digit(p,4,k,later);
  }
  return p;
}

static int apply(int p, int m) {
  for (int k = 0; k < KEYS; k++) {
    int edit = digit(p,4,k);
    if (edit) m = set_digit(m,3,k,edit-1);
  }
  return m;
}

static int atom(int op) {
  if (op < 9) return set_digit(0,4,op/3,op%3+1);
  const char *s = prefixes[op-9];
  int p = 0;
  for (int k = 0; k < KEYS; k++)
    if (!strncmp(names[k],s,strlen(s))) p = set_digit(p,4,k,1);
  return p;
}

/* A second interpreter updates unpacked cells with no patch operations. */
static int run(const int *ops, int len, int m) {
  int cell[KEYS] = {m%3,(m/3)%3,m/9};
  for (int i = 0; i < len; i++) {
    int op = ops[i];
    if (op < 9) cell[op/3] = op%3;
    else {
      for (int k = 0; k < KEYS; k++)
        if (strstr(names[k],prefixes[op-9]) == names[k]) cell[k] = 0;
    }
  }
  return cell[0] + 3*cell[1] + 9*cell[2];
}

static int project(int p) {
  /* Slots 0 and 1 both watch "a". Red and blue both map to class 0,
     leaving class 1 unreachable. Use distinct digits for keep and delete. */
  int d = p % 4;
  return 5 * (d < 2 ? d : 2);
}

static int view(int m) { return (m % 3) ? 4 : 0; }

static int compatible(int p, int q) {
  for (int k = 0; k < KEYS; k++) {
    int a = digit(p,4,k), b = digit(q,4,k);
    if (a && b && a != b) return 0;
  }
  return 1;
}

static int all_inputs(void) {
  int seen[PATCHES] = {0}, signatures[PATCHES][STATES] = {{0}};
  int count = 0, total = 0;
  for (int len = 0, choices = 1; len <= 3; len++, choices *= OPS) {
    for (int x = 0; x < choices; x++) {
      int seq[3], p = 0;
      for (int i = 0; i < len; i++) {
        seq[i] = digit(x,OPS,i);
        p = compose(p,atom(seq[i]));
      }
      if (!seen[p]) count++;
      for (int m = 0; m < STATES; m++) {
        int result = run(seq,len,m);
        CHECK(result == apply(p,m));
        if (seen[p]) CHECK(result == signatures[p][m]);
        signatures[p][m] = result;
        CHECK(view(result) == apply(project(p),view(m)));
      }
      seen[p] = 1;
      total++;
    }
  }
  int first[] = {10,5}, second[] = {5,10}, overwrite[] = {1,2};
  CHECK(run(first,2,13) == 15 && run(second,2,13) == 9);
  CHECK(run(overwrite,2,0) == 2);
  CHECK(apply(0,0) == apply(atom(0),0));
  CHECK(apply(compose(atom(1),0),0) != apply(compose(atom(1),atom(0)),0));
  for (int m = 0; m < STATES; m++) CHECK(apply(atom(9),m) == 0);
  for (int p = 0; p < PATCHES; p++) {
    CHECK(seen[p] && compose(p,0) == p && compose(0,p) == p);
    int emitted[KEYS+1], len = 0;
    for (int i = 0; i <= KEYS; i++) {
      int k = i % KEYS, d = digit(p,4,k);
      if (d) emitted[len++] = 3*k + d-1;
    }
    for (int m = 0; m < STATES; m++)
      CHECK(run(emitted,len,m) == signatures[p][m]);
    for (int q = 0; q < PATCHES; q++) {
      int eq = 1, observed = 1;
      for (int m = 0; m < STATES; m++) {
        if (signatures[p][m] != signatures[q][m]) eq = 0;
        if (view(signatures[p][m]) != view(signatures[q][m])) observed = 0;
        CHECK(apply(compose(p,q),m) == apply(q,apply(p,m)));
      }
      CHECK(eq == (p == q));
      CHECK(eq == (signatures[p][0] == signatures[q][0] &&
                   signatures[p][13] == signatures[q][13]));
      CHECK(observed == (project(p) == project(q)));
      CHECK(project(compose(p,q)) == compose(project(p),project(q)));
      CHECK(compose(compose(p,q),p) == compose(q,p));
      CHECK((compose(p,q) == compose(q,p)) == compatible(p,q));
      for (int r = 0; r < PATCHES; r++)
        CHECK(compose(compose(p,q),r) == compose(p,compose(q,r)));
    }
  }
  printf("histories: batches=%d maps=%d full classes=%d ordered patch pairs=%d\n",
         total, STATES, count, PATCHES*PATCHES);
  return count;
}

static int action(int a, int b, int m) {
  return compose(compose(a,m),b);
}

/* A bounded dual query observes the watched cell after each of up to
   three repetitions. Record absence or presence as a bit per step. */
static int prefix_bits(int p, int n) {
  int state = 0, bits = 0;
  for (int i = 0; i < n; i++) {
    state = apply(p,state);
    bits |= (view(state) != 0) << i;
  }
  return bits;
}

static int smaller_observer(void) {
  int states[9] = {0}, patches[16] = {0}, ns = 0, np = 0;
  int image[3] = {0,5,10}, pairs = 0, tests = 0;
  for (int m = 0; m < STATES; m++) states[view(m)] = 1;
  for (int p = 0; p < PATCHES; p++) patches[project(p)] = 1;
  for (int m = 0; m < 9; m++) ns += states[m];
  for (int p = 0; p < 16; p++) np += patches[p];
  CHECK(ns == 2 && states[0] && states[4]);
  CHECK(np == 3 && patches[0] && patches[5] && patches[10]);
  for (int x = 0; x < 3; x++) {
    int p = image[x];
    CHECK(project(x) == p && project(p % 4) == p);
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++)
      for (int c = 0; c < 3; c++) for (int d = 0; d < 3; d++) {
        int left = compose(image[a],image[c]), right = compose(image[d],image[b]);
        int product = action(left,right,p);
        int nested = action(image[a],image[b],action(image[c],image[d],p));
        CHECK(product == nested);
        CHECK(action(0,0,p) == p);
        for (int n = 0; n <= 3; n++) CHECK(prefix_bits(product,n) == prefix_bits(nested,n));
        tests++;
      }
  }
  for (int p = 0; p < PATCHES; p++) for (int q = 0; q < PATCHES; q++) {
    int ordinary = 1, dual = 1;
    for (int a = 0; a < 3; a++) for (int b = 0; b < 3; b++) {
      int u = action(a,b,p), v = action(a,b,q);
      if (view(apply(u,0)) != view(apply(v,0))) ordinary = 0;
      for (int n = 0; n <= 3; n++)
        if (prefix_bits(u,n) != prefix_bits(v,n)) dual = 0;
    }
    CHECK(ordinary == (project(p) == project(q)) && ordinary == dual);
    pairs++;
  }
  printf("observer: states=%d/9 patches=%d/16 contexts on %d pairs, twisted actions=%d\n",
         ns, np, pairs, tests);
  return np;
}

static int cut(int r, int b, int t) {
  for (int k = 0; k < 4; k++)
    if (r & (1 << k)) b = set_digit(b,3,k,digit(t,3,k));
  return b;
}

static int delta(int b, int t, int mask) {
  int p = 0;
  for (int k = 0; k < KEYS; k++) {
    int v = digit(t,3,k);
    if ((mask & (1 << k)) && digit(b,3,k) != v) p = set_digit(p,4,k,1+v);
  }
  return p;
}

static int agrees(int r, int x, int y) { return cut(r,0,x) == cut(r,0,y); }

static int stable(int r, int b, int t, int d) {
  for (int k = 0; k < KEYS; k++) {
    int v = digit(t,3,k);
    if ((r & (1 << k)) && digit(b,3,k) == v && digit(d,3,k) != v) return 0;
  }
  return 1;
}

static int page_checks(void) {
  int checks = 0, lost = 0;
  /* a, ab, b, c. Only a through ab are certified. */
  CHECK(cut(3,40,6) == 42 && cut(15,40,6) == 6);
  CHECK(apply(delta(1,1,7),2) == 2 && apply(atom(1),2) == 1);
  CHECK(!stable(3,4,7,5) && apply(delta(4,7,7),5) == 8);
  for (int b = 0; b < STATES; b++) for (int t = 0; t < STATES; t++) {
    CHECK(apply(delta(b,t,7),b) == t);
    for (int r = 0; r < 8; r++) {
      int page = cut(r,b,t);
      for (int s = 0; s < 8; s++) CHECK(cut(s,page,t) == cut(r | s,b,t));
      for (int d = 0; d < STATES; d++) {
        int next = apply(delta(b,page,7),d);
        if (agrees(r,d,b)) CHECK(apply(delta(b,t,r),d) == cut(r,d,t));
        CHECK(stable(r,b,t,d) == agrees(r,next,t));
        CHECK(stable(r,b,t,d) == (next == cut(r,d,t)));
        if (!agrees(r,next,t)) lost++;
        checks++;
      }
    }
  }
  CHECK(lost > 0);
  printf("pages: stability cases=%d lost=%d certified=[absent,blue,red,red]\n", checks, lost);
  return checks;
}
