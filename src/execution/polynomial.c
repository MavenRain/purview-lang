#include "polynomial.h"

static XExt scale(XExt z,XBase t) {
  return (XExt){xf_mul(z.a,t),xf_mul(z.b,t)};
}

static XExt minus(XExt z,XExt w) {
  return (XExt){xf_sub(z.a,w.a),xf_sub(z.b,w.b)};
}

/* In-place radix-two transform. Inputs and outputs in natural order. */
static void transform(XExt *f,unsigned n,int inverse) {
  for (unsigned i=1,j=0;i<n;i++) {
    unsigned bit=n/2;
    while (j&bit) {
      j^=bit;
      bit/=2;
    }
    j^=bit;
    if (i<j) {
      XExt saved=f[i];
      f[i]=f[j];
      f[j]=saved;
    }
  }
  for (unsigned len=2;len<=n;len*=2) {
    XBase root=xf_pow(XP_G,(XP_P-1)/len);
    if (inverse) root=xf_pow(root,XP_P-2);
    for (unsigned i=0;i<n;i+=len) {
      XBase w=1;
      for (unsigned j=i;j<i+len/2;j++) {
        XExt a=f[j],b=scale(f[j+len/2],w);
        f[j]=xe_add(a,b);
        f[j+len/2]=minus(a,b);
        w=xf_mul(w,root);
      }
    }
  }
}

void xp_evaluate(XExt *f,unsigned n,XBase offset) {
  XBase w=1;
  for (unsigned i=0;i<n;i++) {
    f[i]=scale(f[i],w);
    w=xf_mul(w,offset);
  }
  transform(f,n,0);
}

void xp_interpolate(XExt *f,unsigned n,XBase offset) {
  transform(f,n,1);
  XBase inverse=xf_pow(offset,XP_P-2),w=xf_pow(n,XP_P-2);
  for (unsigned i=0;i<n;i++) {
    f[i]=scale(f[i],w);
    w=xf_mul(w,inverse);
  }
}

void xp_fold(const XExt *src,XExt *dst,unsigned n,XBase offset,XExt beta) {
  XBase inv=xf_pow(offset,XP_P-2);
  XBase step=xf_pow(XP_G,(XP_P-1)-(XP_P-1)/n);
  for (unsigned i=0;i<n/2;i++) {
    XExt lo=src[i],hi=src[i+n/2];
    XExt odd=scale(minus(lo,hi),inv);
    dst[i]=scale(xe_add(xe_add(lo,hi),xe_mul(beta,odd)),(XP_P+1)/2);
    inv=xf_mul(inv,step);
  }
}

int xp_finish(XExt final[32],XBase offset) {
  xp_interpolate(final,32,offset);
  for (unsigned i=XP_FINAL;i<32;i++) if (final[i].a || final[i].b) return 0;
  return 1;
}
