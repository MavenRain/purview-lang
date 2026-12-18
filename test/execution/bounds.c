/* Arithmetic for the ideal public-coin argument. See EXECUTION.md.
   This does not measure the security of any hash or transform. */
#include "ideal.h"

int interaction(unsigned threshold,unsigned shift,unsigned rounds,Estimate *e) {
  if (!e || !threshold || threshold>XP_N/2 || rounds!=XP_ROUNDS ||
      shift!=XP_BOUND-XP_TRACE_DEG) return 0;
  e->visited=threshold*2;
  if (e->visited<XP_N/2 || e->visited<XP_BOUND+shift) return 0;
  e->paired=2*e->visited-XP_N;
  e->air_degree=3*(XP_TRACE_DEG-1)+(XP_H-1);
  e->identity_degree=XP_BOUND-1+XP_H;
  if (e->air_degree>e->identity_degree || e->paired<=e->identity_degree) return 0;
  e->points=4*XP_QUERIES;
  if (!e->points || e->points>XP_MASK) return 0;
  e->challenges=(uint64_t)XP_P*(XP_P-1);
  e->exceptions=XP_CONSTRAINTS-1;
  for (unsigned i=0;i<=rounds;i++) {
    unsigned n=XP_N>>i,d=XP_BOUND>>i;
    unsigned errors=(XP_N-e->visited)>>i;
    unsigned degree=i?1:1+2*XP_WIDTH;
    if (n<d+2*errors || (d<<i)!=XP_BOUND) return 0;
    /* Simultaneous interpolation, then agreement at each coordinate. */
    e->exceptions+=((uint64_t)(d+1)*(errors+1)+n)*degree;
  }
  return (XP_BOUND>>rounds)==XP_FINAL && e->exceptions<e->challenges;
}
