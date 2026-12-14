/* S1 is the oracle, never part of the checker. Use its private enumerators
   in this translation unit without changing the independent experiment. */
#include "../../probe/directed.c"
#include "../../probe/lattice.c"
#include "kernel/dim.h"

static void word_compose(char out[D_MAX+1], const char *g, const char *f) {
  int pos = 0, flip = 0, i = 0;
  for (; g[i]; i++) {
    if (g[i] == '?') {
      char c = f[pos++];
      if (c == '?') out[i] = '?';
      else out[i] = (char)('0' + ((c - '0') ^ flip));
      flip = 0;
    } else {
      out[i] = g[i];
      if (g[i] == '0') flip ^= 1;
    }
  }
  out[i] = 0;
}

static Dir graph(int m, int n, Arrow a) {
  Dir d;
  CHECK(dir_word(&d, m, a.label.s));
  CHECK(d.src == m && d.dst == n && dir_valid(&d));
  for (int x = 0; x < (1 << m); ++x) CHECK(d.v[x] == a.map.v[x]);
  return d;
}

static void compare_graphs(void) {
  Dir bad[] = {{1,1,{1,0}}, {2,2,{0,2,1,3}}, {1,2,{0,3}},
               {2,1,{0,0,1,1}}, {1,1,{0,2}}, {2,1,{0,1,0,0}}};
  Dir id, left, origin, r;
  for (size_t q = 0; q < sizeof bad / sizeof *bad; q++) CHECK(!dir_valid(&bad[q]));
  CHECK(!dir_word(&r, 1, "??") && !dir_word(&r, 1, "!"));
  CHECK(dir_word(&id, 2, "??") && dir_word(&origin, 0, "00"));
  CHECK(dir_after(&r, &id, &origin) && dir_equal(&r, &origin));
  CHECK(!dir_after(&r, &origin, &id));
  CHECK(dir_word(&left, 1, "0?") && left.v[0] == 2 && left.v[1] == 0);
  int maps = 0, pairs = 0, triples = 0;
  for (int m = 0; m <= 3; m++) for (int n = 0; n <= 3; n++) {
    enumerate(m,n);
    for (int t = 0; t < hom[m][n].count; ++t) {
      Dir f = graph(m,n,hom[m][n].a[t]);
      CHECK(dir_id(&id,m) && dir_after(&r,&f,&id) && dir_equal(&r,&f));
      CHECK(dir_id(&id,n) && dir_after(&r,&id,&f) && dir_equal(&r,&f));
      maps++;
    }
  }
  for (int m = 0; m <= 3; m++) for (int n = 0; n <= 3; n++)
    for (int t = 0; t < hom[m][n].count; ++t) {
      Dir g = graph(m,n,hom[m][n].a[t]);
      for (int k = 0; k <= 3; k++) for (int i = 0; i < hom[k][m].count; ++i) {
        Dir f = graph(k,m,hom[k][m].a[i]), gf, rw;
        char composed[D_MAX+1];
        CHECK(dir_after(&gf,&g,&f));
        for (int x = 0; x < (1 << k); ++x) CHECK(gf.v[x] == g.v[f.v[x]]);
        word_compose(composed,hom[m][n].a[t].label.s,hom[k][m].a[i].label.s);
        CHECK(dir_word(&rw,k,composed) && dir_equal(&gf,&rw));
        pairs++;
        for (int l = 0; l <= 3; l++) for (int j = 0; j < hom[l][k].count; ++j) {
          Dir h = graph(l,k,hom[l][k].a[j]), a,b,fh;
          CHECK(dir_after(&a,&gf,&h) && dir_after(&fh,&f,&h));
          CHECK(dir_after(&b,&g,&fh) && dir_equal(&a,&b));
          triples++;
        }
      }
    }
  CHECK(maps == 126 && pairs == 4822 && triples == 185635);
  printf("kernel graph maps=%d composites=%d triples=%d\n",maps,pairs,triples);
}

static Cover path_form(Form f) {
  Cover c = {0};
  for (int i = 0; i < 16; i++)
    if (f & (1u << i)) CHECK(cover_insert(&c,(Cell){0,(uint64_t)i}));
  return c;
}

static void compare_paths(void) {
  Form f[168];
  int n = normal_forms(3,f), count = 0;
  Cover a[20],got;
  CHECK(n == 20);
  for (int i = 0; i < n; i++) a[i] = path_form(f[i]);
  Subst s = { .src = 3, .dst = 3 };
  CHECK(dir_id(&s.d,0));
  for (int i = 0; i < n; i++) for (int j = 0; j < n; j++)
    for (int k = 0; k < n; k++) {
      s.p[0] = &a[i]; s.p[1] = &a[j]; s.p[2] = &a[k];
      for (int t = 0; t < n; t++) {
        CHECK(cover_pull(&got,&a[t],&s));
        for (int x = 0; x < 8; x++) {
          int y = holds(f[i],x) + 2*holds(f[j],x) + 4*holds(f[k],x);
          CHECK(cover_forced(&got,(Cell){0,(uint64_t)x}) == holds(f[t],y));
        }
        count++;
      }
    }
  CHECK(count == 160000);
  s.src = 2; s.p[0] = &a[0]; s.p[1] = &a[0];
  Cover outside = path_form(var(2)), zero = path_form(0);
  s.p[2] = &outside;
  CHECK(!cover_pull(&got,&zero,&s));
  s.p[2] = &zero;
  CHECK(cover_pull(&got,&zero,&s));
  s.dst = 2;
  CHECK(!cover_pull(&got,&outside,&s));
  printf("kernel simultaneous path substitutions=%d\n",count);
}

static Cell assignment(int k) {
  Cell f = {0,0};
  for (int i = 0; i < 2; i++, k /= 3) {
    if (k % 3 == 0) f.zero |= 1u << i;
    if (k % 3 == 1) f.one |= 1u << i;
  }
  return f;
}

static void compare_mixed(void) {
  Form f[168];
  CHECK(normal_forms(2,f) == 6);
  Cover target = {0}, out, boundary = {0};
  CHECK(cover_insert(&target,(Cell){D_BIT(0) | 1,0}));
  CHECK(cover_insert(&target,(Cell){D_BIT(1),2}));
  CHECK(cover_insert(&boundary,(Cell){1,0}) && cover_insert(&boundary,(Cell){0,1}));
  CHECK(!cover_forced(&boundary,(Cell){0,0}));
  CHECK(!cover_insert(&boundary,(Cell){1,1}));
  int count = 0, tests = 0;
  for (int i = 0; i < 6; i++) for (int j = 0; j < 6; ++j) {
    Cover a = path_form(f[i]), b = path_form(f[j]);
    Subst s = {.src=2, .dst=2, .p={&a,&b}};
    for (int m = 0; m <= 3; m++) for (int t = 0; t < hom[m][2].count; ++t) {
      Arrow u = hom[m][2].a[t];
      s.d = graph(m,2,u);
      CHECK(cover_pull(&out,&target,&s));
      for (int k = 0; k < 9; k++) {
        for (int v = 0; v < hom[m][m].count; v++) {
          Arrow w = hom[m][m].a[v];
          Cell c = assignment(k);
          for (int l = 0; l < m; l++) {
            if (w.label.s[l] == '0') c.zero |= D_BIT(l);
            if (w.label.s[l] == '1') c.one |= D_BIT(l);
          }
          int seen = 0;
          for (int x = 0; x < (1 << m); x++) seen |= u.map.v[w.map.v[x]];
          int expected = (!(seen & 1) && endpoint(f[i],k) == 0) ||
                         (!(seen & 2) && endpoint(f[j],k) == 1);
          CHECK(cover_forced(&out,c) == expected);
          tests++;
        }
        count++;
      }
    }
  }
  CHECK(count == 9720);
  printf("kernel mixed cases=%d forcing checks=%d\n", count,tests);
}

static void check_high_dim(void) {
  static const char *const w6[] = {
    "??????", "0?????", "1?0?1?", "00?1?0", "010101", "??0??1"
  };
  static const char *const w5[] = {
    "?????", "??0??", "0?1?0"
  };
  static const char *const w4[] = {
    "????", "0???", "?10?", "0011", "1?0?"
  };
  Dir id5, id6, f, g, gf, rw;
  char composed[D_MAX+1];
  CHECK(dir_id(&id5,5) && dir_id(&id6,D_MAX));
  int checks = 0;
  for (size_t i = 0; i < sizeof w6/sizeof *w6; i++) {
    int n = (int)strlen(w6[i]);
    CHECK(n == 6);
    CHECK(dir_word(&g,6,w6[i]));
    CHECK(dir_after(&gf,&id6,&g) && dir_equal(&gf,&g));
    CHECK(dir_after(&gf,&g,&id6) && dir_equal(&gf,&g));
    for (size_t j = 0; j < sizeof w4/sizeof *w4; j++) {
      CHECK(dir_word(&f,4,w4[j]));
      Dir g4;
      int q = 0;
      for (int c = 0; w6[i][c]; c++) if (w6[i][c] == '?') q++;
      if (q > 4) continue;
      CHECK(dir_word(&g4,4,w6[i]));
      CHECK(dir_after(&gf,&g4,&f));
      word_compose(composed,w6[i],w4[j]);
      CHECK(dir_word(&rw,4,composed) && dir_equal(&gf,&rw));
      checks++;
    }
  }
  for (size_t i = 0; i < sizeof w5/sizeof *w5; i++) {
    int n = (int)strlen(w5[i]);
    CHECK(n == 5);
    CHECK(dir_word(&g,5,w5[i]));
    CHECK(dir_after(&gf,&id5,&g) && dir_equal(&gf,&g));
    CHECK(dir_after(&gf,&g,&id5) && dir_equal(&gf,&g));
    for (size_t j = 0; j < sizeof w4/sizeof *w4; j++) {
      CHECK(dir_word(&f,4,w4[j]));
      Dir g4;
      int q = 0;
      for (int c = 0; w5[i][c]; c++) if (w5[i][c] == '?') q++;
      if (q > 4) continue;
      CHECK(dir_word(&g4,4,w5[i]));
      CHECK(dir_after(&gf,&g4,&f));
      word_compose(composed,w5[i],w4[j]);
      CHECK(dir_word(&rw,4,composed) && dir_equal(&gf,&rw));
      checks++;
    }
  }
  /* Functorial pullback and directed/path commutation across two steps. */
  Form f2[168];
  CHECK(normal_forms(2,f2) == 6);
  Cover target = {0}, step1, step2, both, p_then_d, d_then_p, id_got;
  CHECK(cover_insert(&target,(Cell){D_BIT(0) | 1,0}));
  CHECK(cover_insert(&target,(Cell){D_BIT(1),2}));
  Cover p0 = path_form(var(0)), p1 = path_form(var(1));
  Subst id = {.src=2, .dst=2, .p={&p0,&p1}};
  CHECK(dir_id(&id.d,2));
  CHECK(cover_pull(&id_got,&target,&id) && cover_equal(&id_got,&target,(Cell){0,0}));
  int functorial = 0;
  for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) {
    Cover a = path_form(f2[i]), b = path_form(f2[j]);
    Subst sp = {.src=2, .dst=2, .p={&a,&b}};
    CHECK(dir_id(&sp.d,2));
    for (int t = 0; t < hom[2][2].count; t++) {
      Dir d2 = graph(2,2,hom[2][2].a[t]);
      Subst sd = {.src=2, .dst=2, .d=d2, .p={&p0,&p1}};
      Subst s2 = {.src=2, .dst=2, .d=d2, .p={&a,&b}};
      CHECK(cover_pull(&both,&target,&s2));
      CHECK(cover_pull(&step1,&target,&sd) && cover_pull(&d_then_p,&step1,&sp));
      CHECK(cover_pull(&step2,&target,&sp) && cover_pull(&p_then_d,&step2,&sd));
      CHECK(cover_equal(&both,&d_then_p,(Cell){0,0}));
      CHECK(cover_equal(&both,&p_then_d,(Cell){0,0}));
      /* Compose with a second mixed substitution from (D 1, 2 paths) to (D 2, 2 paths). */
      Cover c0 = path_form(f2[j]), c1 = path_form(f2[i]);
      Dir d1;
      CHECK(dir_word(&d1,1,"0?"));
      Subst s1 = {.src=2, .dst=2, .d=d1, .p={&c0,&c1}};
      Cover ca, cb, nested, direct;
      CHECK(cover_pull(&ca,&a,&s1) && cover_pull(&cb,&b,&s1));
      Subst comp = {.src=2, .dst=2, .p={&ca,&cb}};
      CHECK(dir_after(&comp.d,&s2.d,&s1.d));
      CHECK(cover_pull(&nested,&both,&s1) && cover_pull(&direct,&target,&comp));
      CHECK(cover_equal(&nested,&direct,(Cell){0,0}));
      functorial++;
    }
  }
  CHECK(checks == 30 && functorial == 36 * hom[2][2].count);
  printf("kernel high-dim word checks=%d mixed functoriality=%d\n",checks,functorial);
}

int main(void) {
  compare_graphs();
  compare_paths();
  compare_mixed();
  check_high_dim();
  return 0;
}
