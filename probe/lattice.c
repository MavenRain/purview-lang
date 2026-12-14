#include "models.h"

static int path_tests(void);
static int mixed_tests(void);
static int pair_comparison(void);

void lattice(void) {
  CHECK(path_tests() == 20);
  CHECK(mixed_tests() == 36 * 30 * 9);
  CHECK(pair_comparison() == 168);
}

/* Bit s marks the conjunction of variables in subset s. Bit zero is
   the empty conjunction. A truth table uses bits indexed by assignments. */
typedef unsigned Form;
enum { ZERO = 0, ONE = 1 };

static Form var(int i) {
  return 1u << (1 << i);
}

static Form minimal(Form dnf) {
  for (int a = 0; a < 16; a++) if (dnf & (1u << a)) {
    for (int b = 0; b < 16; b++)
      if (a != b && (a & b) == a) dnf &= ~(1u << b);
  }
  return dnf;
}

static Form join(Form a, Form b) { return minimal(a | b); }

static Form meet(Form a, Form b) {
  Form out = 0;
  for (int i = 0; i < 16; i++) if (a & (1u << i))
    for (int j = 0; j < 16; j++) if (b & (1u << j)) out |= 1u << (i | j);
  return minimal(out);
}

/* Evaluate raw terms directly on a Boolean assignment. */
static int holds(Form raw, int assignment) {
  for (int i = 0; i < 16; i++) {
    if ((raw & (1u << i)) && (assignment & i) == i) return 1;
  }
  return 0;
}

static unsigned table(Form raw, int n) {
  unsigned t = 0;
  for (int a = 0; a < (1 << n); a++) t |= (unsigned)holds(raw,a) << a;
  return t;
}

static Form subst(Form a, const Form env[4]) {
  Form result = ZERO;
  for (int i = 0; i < 16; i++) if (a & (1u << i)) {
    Form clause = ONE;
    for (int j = 0; j < 4; j++) if (i & (1 << j)) clause = meet(clause, env[j]);
    result = join(result, clause);
  }
  return result;
}

static int normal_forms(int n, Form *forms) {
  static int seen[65536];
  int count = 0, max = 1 << (1 << n);
  for (int t = 0; t < max; t++) seen[t] = -1;
  for (int raw = 0; raw < max; raw++) {
    Form f = minimal((Form)raw);
    unsigned t = table((Form)raw,n);
    CHECK(table(f,n) == t);
    CHECK(minimal(f) == f);
    if (seen[t] == -1) {
      CHECK(count < 168);
      forms[count++] = f;
      seen[t] = (int)f;
    } else CHECK(seen[t] == (int)f);
  }
  return count;
}

static int path_tests(void) {
  Form f[168];
  int count = normal_forms(3, f), simultaneous = 0;
  for (int a = 0; a < count; a++) {
    Form p = f[a];
    CHECK(meet(p,ONE) == p && join(p,ZERO) == p);
    for (int i = 0; i < count; i++) {
      CHECK(meet(p,join(p,f[i])) == p && join(p,meet(p,f[i])) == p);
      CHECK(table(meet(p,f[i]),3) == (table(p,3) & table(f[i],3)));
      CHECK(table(join(p,f[i]),3) == (table(p,3) | table(f[i],3)));
      for (int j = 0; j < count; j++) for (int k = 0; k < count; k++) {
        Form env[4] = {f[i],f[j],f[k],ZERO};
        Form q = subst(p,env);
        for (int v = 0; v < 8; v++) {
          int x = holds(f[i],v) + 2*holds(f[j],v) + 4*holds(f[k],v);
          CHECK(holds(q,v) == holds(p,x));
        }
        simultaneous++;
      }
    }
  }
  printf("Dedekind paths: variables=3 normal-forms=%d simultaneous=%d\n", count, simultaneous);
  return count;
}

/* A principal path face is 0, 1 or 2 (generic) for each of i and j. */
static int endpoint(Form term, int face) {
  Form env[4] = {ZERO,ZERO,ZERO,ZERO};
  int low = 0, high = 0;
  for (int j = 0; j < 2; j++, face /= 3) {
    int bit = face % 3;
    env[j] = bit == 2 ? var(j) : (Form)bit;
    if (bit == 1) low |= 1 << j;
    if (bit != 0) high |= 1 << j;
  }
  /* Endpoint forcing by normal form must agree with all completions. */
  Form restricted = subst(term,env);
  int got = restricted == ZERO ? 0 : restricted == ONE ? 1 : 2;
  int seen[2] = {0,0};
  for (int x = 0; x < 4; x++)
    if ((x & low) == low && !(x & ~high)) seen[holds(term,x)] = 1;
  CHECK(got == (seen[0] && seen[1] ? 2 : seen[1]));
  return got;
}

static int mixed_tests(void) {
  Form i = var(0), j = var(1);
  CHECK(endpoint(i,8) == 2);
  /* The two endpoint faces cover the vertices but miss generic i. */
  CHECK(endpoint(i,6) == 0 && endpoint(i,7) == 1);
  CHECK(endpoint(i,8) != 0 && endpoint(i,8) != 1);
  CHECK(endpoint(meet(i,j),6) == 0 && endpoint(join(i,j),7) == 1);
  CHECK(endpoint(meet(i,j),7) == 2 && endpoint(join(i,j),6) == 2);
  Form f[168];
  int count = normal_forms(2,f), total = 0;
  CHECK(count == 6);
  for (int a = 0; a < count; a++) for (int b = 0; b < count; b++) {
    int image[9];
    for (int k = 0; k < 9; k++)
      image[k] = endpoint(f[a],k) + 3*endpoint(f[b],k);
    total += mixed_checks(image);
  }
  printf("mixed: 36 path substitutions, 30 graph maps, 9 faces, %d comparisons\n",total);
  return total;
}

/* Comparison only. The discarded pair proposal has no role in the
   graph maps or in the equality path grammar. */
typedef struct { Form p, n; } Pair;

static Pair rev(Pair x) { return (Pair){x.n,x.p}; }
static int same(Pair x, Pair y) { return x.p == y.p && x.n == y.n; }
static Pair cap(Pair x, Pair y) { return (Pair){meet(x.p,y.p),join(x.n,y.n)}; }
static Pair cup(Pair x, Pair y) { return (Pair){join(x.p,y.p),meet(x.n,y.n)}; }

static Pair restrict_pair(Pair x, Pair i, Pair j) {
  Form env[4] = {i.p,i.n,j.p,j.n};
  return (Pair){subst(x.p,env),subst(x.n,env)};
}

/* Interpret a DNF in two variables and their reversals by pair operations. */
static Pair interpret(Form f, Pair i, Pair j) {
  Pair atoms[4] = {i,rev(i),j,rev(j)}, out = {ZERO,ONE};
  for (int a = 0; a < 16; a++) if (f & (1u << a)) {
    Pair term = {ONE,ZERO};
    for (int k = 0; k < 4; k++) if (a & (1 << k)) term = cap(term,atoms[k]);
    out = cup(out,term);
  }
  return out;
}

static int pair_comparison(void) {
  Pair zero = {ZERO,ONE}, one = {ONE,ZERO};
  Pair i = {var(0),var(1)}, j = {var(2),var(3)};
  Pair middle = cap(i,rev(i));
  CHECK(same(rev(zero),one) && same(rev(one),zero));
  CHECK(!same(middle,zero) && holds(middle.p,3));
  CHECK(same(restrict_pair(middle,zero,j),zero));
  CHECK(same(restrict_pair(middle,one,j),zero));
  Form forms[168];
  Pair a[168];
  int count = normal_forms(4,forms);
  for (int x = 0; x < count; x++) {
    a[x] = interpret(forms[x],i,j);
    CHECK(a[x].p == forms[x]);
    CHECK(same(rev(rev(a[x])),a[x]));
    CHECK(same(cap(a[x],one),a[x]) && same(cup(a[x],zero),a[x]));
    CHECK(same(restrict_pair(a[x],rev(j),i),interpret(forms[x],rev(j),i)));
    for (int s = 0; s < 2; s++) for (int t = 0; t < 2; t++) {
      Pair l = s ? one : zero, r = t ? one : zero;
      Pair x0 = restrict_pair(a[x],l,j), x1 = restrict_pair(a[x],i,r);
      CHECK(same(restrict_pair(x0,i,r),restrict_pair(x1,l,j)));
      CHECK(same(restrict_pair(x0,i,r),interpret(forms[x],l,r)));
    }
  }
  for (int x = 0; x < count; x++) for (int y = 0; y < count; y++) {
    Pair p = a[x], q = a[y];
    CHECK(same(rev(cap(p,q)),cup(rev(p),rev(q))));
    CHECK(same(rev(cup(p,q)),cap(rev(p),rev(q))));
    CHECK(same(cap(p,cup(p,q)),p) && same(cup(p,cap(p,q)),p));
    CHECK(table(cap(p,q).p,4) == (table(p.p,4) & table(q.p,4)));
    CHECK(table(cap(p,q).n,4) == (table(p.n,4) | table(q.n,4)));
  }
  printf("comparison only: four coordinates, forms=%d ordered pairs=%d, i meet rev(i) nonzero\n",
         count, count*count);
  return count;
}
