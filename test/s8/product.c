#include "model.h"

/* Two coordinates with three possible cells. Build expected pages by
   projection from the product. There is no sorted merge in this oracle. */
static const V key[2]={{{1},1},{{2},1}},value[2]={{{0},0},{{33},1}};
static const V *cell(int m,int i) {
  int d=(i?m/3:m%3);
  return d?value+d-1:NULL;
}
static void rows8(V *v,int m,int mask) {
  const V *a=mask&1?cell(m,0):NULL,*b=mask&2?cell(m,1):NULL;
  num(v,(a!=NULL)+(b!=NULL));
  if (a) pair8(v,key,a);
  if (b) pair8(v,key+1,b);
}
static void diff8(V *v,int b,int t,int mask) {
  int a=(mask&1) && cell(t,0)!=cell(b,0),z=(mask&2) && cell(t,1)!=cell(b,1);
  num(v,a+z);
  if (a) { field8(v,key); present(v,cell(t,0)); }
  if (z) { field8(v,key+1); present(v,cell(t,1)); }
}
static void product(int b,int t,int mask,const V *hash,int change) {
  V in,w,out,items={{0},0};
  const V *lo=key+(mask==2),*hi=key+(mask!=1);
  tagged8(&in,MERKLE); query8(&in,lo,hi,-1);
  if (change) octet(&in,1);
  rows8(&in,t,3);
  if (change) { octet(&in,1); rows8(&in,b,3); diff8(&items,b,t,mask); }
  else rows8(&items,t,mask);
  tagged8(&w,MERKLE); present(&w,hi); join(&w,&items);
  boundary(&w,MERKLE,lo,cell(t,mask==2)); boundary(&w,MERKLE,hi,cell(t,mask!=1));
  rows8(&w,t,3-mask); num(&w,0);
  tagged8(&out,0); join(&out,&w); OK(change?GEN_CHANGES:GEN_RANGE,in,out);
  trust(&in,MERKLE,hash); query8(&in,lo,hi,-1);
  tagged8(&out,0); octet(&out,MERKLE); present(&out,lo); present(&out,hi);
  if (change) { V tmp=in; join(&tmp,&w); OK(CHECK_SHAPE8,tmp,out); }
  rows8(&in,b,3); join(&in,&w);
  int merged=(mask&1?t:b)%3+3*((mask&2?t:b)/3);
  join(&out,&items); rows8(&out,merged,3); next8(&out,NULL,NULL);
  OK(change?READ_CHANGES:READ_RANGE,in,out);
  if (change) {
    /* Success on a different receiver if and only if its remaining
       covered coordinates match. A different exterior never hurts. */
    for (int r=0;r<9;r++) {
      int wrong=0;
      for (int i=0;i<2;i++) if (((mask>>i)&1) && cell(b,i)==cell(t,i))
        wrong|=cell(r,i)!=cell(t,i);
      trust(&in,MERKLE,hash); query8(&in,lo,hi,-1); rows8(&in,r,3); join(&in,&w);
      if (wrong) { STATUS(READ_CHANGES,in,WRONG_HASH); continue; }
      tagged8(&out,0); octet(&out,MERKLE); present(&out,lo); present(&out,hi);
      join(&out,&items); rows8(&out,(mask&1?t:r)%3+3*((mask&2?t:r)/3),3);
      next8(&out,NULL,NULL); OK(READ_CHANGES,in,out);
    }
  }
}
void product_cases(void) {
  for (int t=0;t<9;t++) {
    V h,k[2],v[2];
    unsigned n=0;
    for (int i=0;i<2;i++) if (cell(t,i)) { k[n]=key[i]; v[n++]=*cell(t,i); }
    if (n) reference_root(MERKLE,k,v,n,&h);
    for (int b=0;b<9;b++) for (int mask=1;mask<=3;mask++)
      for (int change=0;change<=1;change++) product(b,t,mask,n?&h:NULL,change);
  }
}
