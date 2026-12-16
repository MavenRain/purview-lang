/* Directly compare the manager's internal option tags. Control the
   bytes independently of the tags, including an artificial collision. */
#include <stdio.h>
#include "bytes/commands.c"

int main(void) {
  unsigned checks=0;
  World w={0};
  for (unsigned mode=0;mode<2;mode++) {
    w.mode=mode;
    for (unsigned x=0;x<2;x++) for (unsigned y=0;y<2;y++) {
      for (unsigned distinct=0;distinct<2;distinct++) {
        Snapshot a={0},b={0};
        a.n=(uint8_t)x;
        b.n=(uint8_t)y;
        a.hash[WIDTH-1]=(uint8_t)distinct;
        int want=x==y && (!x || !distinct);
        if (same_root(&w,&a,&b)!=want ||
            has_digest(&w,&a)!=(x || mode==ETHEREUM)) {
          fprintf(stderr,"root tags mode %u first %u second %u distinct %u\n",mode,x,y,distinct);
          return 1;
        }
        checks++;
      }
    }
  }
  printf("S8 manager %u internal and public root comparisons\n",checks);
  return 0;
}
