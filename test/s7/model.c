/* Independent direct product of three keys with three cell values.
   0 is absent, 1 is the empty value, 2 is one byte. No sorting or merge. */
#include "checks.h"

static void number(V *x,unsigned n) {
  CHECK(n<256 && x->n<400);
  memset(x->p+x->n,0,7);
  x->n+=7;
  x->p[x->n++]=(uint8_t)n;
}
static void key(V *x,unsigned k) {
  number(x,1);
  x->p[x->n++]=(uint8_t)('a'+k);
}
static unsigned digit(unsigned index,unsigned k) {
  return index/(k==2?9:k==1?3:1)%3;
}
static void table(V *x,unsigned m,unsigned mask,int edits) {
  unsigned pos=x->n+7;
  number(x,0);
  for (unsigned k=0;k<3;k++) {
    unsigned v=digit(m,k);
    if (!(mask>>k&1) || (!v && !edits)) continue;
    x->p[pos]++;
    key(x,k);
    if (edits) x->p[x->n++]=v!=0;
    if (v) number(x,v-1);
    if (v==2) x->p[x->n++]=11;
  }
}
static void mode(V *x) { x->p[0]=MERKLE; x->n=1; }
static unsigned select_keys(unsigned mask,unsigned t,unsigned c) {
  unsigned m=0;
  for (int k=2;k>=0;k--) m=3*m+digit((mask>>k&1)?t:c,k);
  return m;
}
static void interval(V *x,unsigned lo,unsigned hi) {
  mode(x);
  x->p[x->n++]=1; key(x,lo);
  x->p[x->n++]=1; key(x,2);
  x->p[x->n++]=1; key(x,hi);
}
void model_cases(void) {
  V in,out;
  for (unsigned b=0;b<27;b++) for (unsigned t=0;t<27;t++) {
    unsigned changes=0;
    for (unsigned k=0;k<3;k++)
      if (digit(b,k)!=digit(t,k)) changes|=1u<<k;
    mode(&in); table(&in,b,7,0); table(&in,t,7,0);
    mode(&out); table(&out,t,changes,1);
    OK(DELTA,in,out); OK(CHANGES,in,out);
    unsigned n=in.n;
    for (unsigned c=0;c<27;c++) {
      in.n=n; table(&in,c,7,0);
      mode(&out); table(&out,select_keys(changes,t,c),7,0);
      OK(REBASE,in,out);
    }
    for (unsigned l=0;l<3;l++) for (unsigned r=l;r<3;r++) {
      unsigned span=(2u<<r)-(1u<<l);
      interval(&in,l,r); table(&in,b,7,0); table(&in,t,7,0);
      mode(&out); table(&out,t,changes&span,1);
      OK(MASK,in,out);
      interval(&in,l,r); table(&in,b,7,0);
      unsigned m=in.n;
      table(&in,t,span,0);
      mode(&out); table(&out,select_keys(span,t,b),7,0);
      OK(REPLACE,in,out);
      in.n=m; table(&in,t,changes&span,1);
      OK(APPLY,in,out); OK(LOGICAL,in,out);
    }
  }
}
