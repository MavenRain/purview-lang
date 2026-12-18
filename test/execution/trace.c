#include "test.h"

static XTrace trace;

static unsigned check_row(const XClaim *c,unsigned i) {
  XBase selector[XP_H]={0};
  XResiduals out;
  selector[i]=1;
  xp_air(c,&trace.row[i],&trace.row[(i+1)%XP_H],selector,&out);
  REQUIRE(out.count==XP_CONSTRAINTS && out.count<=XP_MAX_RESIDUALS);
  static unsigned fixed;
  if (!fixed) fixed=out.count;
  REQUIRE(fixed==out.count);
  for (unsigned j=0;j<out.count;j++) if (out.v[j]) return j+1;
  return 0;
}

static void single_changes(const XClaim *c) {
  /* This exercises both ends of every edge, including the disabled
     wraparound at the last row. A single bad cell must be visible. */
  for (unsigned i=0;i<XP_H;i++) for (unsigned j=0;j<XP_WIDTH;j++) {
    XBase *p=&trace.row[i].v[j],saved=*p;
    *p=(saved+1)%XP_P;
    if (!check_row(c,i) && !check_row(c,(i+XP_H-1)%XP_H)) {
      fprintf(stderr,"unconstrained cell at row %u column %u\n",i,j);
      exit(1);
    }
    *p=saved;
  }
}

static void valid(const XClaim *c,const XOpening *w) {
  REQUIRE(xp_trace(c,w,&trace));
  for (unsigned t=0;t<XP_H;t++) {
    const XBase *r=trace.row[t].v;
    for (unsigned j=0;j<XP_WIDTH;j++) REQUIRE(r[j]<XP_P);
    REQUIRE(r[X_PC]==(t<=64?0:t<=66?t-64:3));
    REQUIRE(r[X_OP]==(t==66?14u:0u) && r[X_A]==(t==65) && r[X_B]==(t==66));
    REQUIRE(r[X_HALT]==(t>=67));
    REQUIRE(r[X_SOME]==(t>=67 && c->written==10));
    REQUIRE(!r[X_STATUS] && r[X_LENGTH]==(t>=67?c->written:0));
    if (t>67) REQUIRE(!memcmp(r,trace.row[67].v,sizeof trace.row[67].v));
    unsigned carry=0;
    for (unsigned j=0;j<4;j++) {
      unsigned a=(c->x>>(16*j))&65535,b=(w->y>>(16*j))&65535;
      unsigned v=a+b+carry;
      carry=v>>16;
      REQUIRE(r[X_LEFT+j]==a && r[X_RIGHT+j]==b);
      REQUIRE(r[X_REG0+j]==(t>=65?a:0) && r[X_REG1+j]==(t>=66?b:0));
      REQUIRE(r[X_CARRY+j]==(t>=67?carry:0));
      REQUIRE(r[X_PAYLOAD+j]==(r[X_SOME]?v&65535:0));
      for (unsigned k=0;k<16;k++) REQUIRE(r[X_SUM+16*j+k]==(t>=67?((v>>k)&1):0));
    }
    unsigned bad=check_row(c,t);
    if (bad) {
      fprintf(stderr,"row %u fails constraint %u\n",t,bad);
      exit(1);
    }
  }
}

void test_trace(void) {
  XClaim c;
  XOpening w;
  REQUIRE(XP_H==128 && XP_WIDTH==480);
  example(&c,&w,0x1234ffffffffffffULL,0x3456000000000001ULL);
  valid(&c,&w);
  single_changes(&c);
  XClaim wrong=c;
  wrong.commitment[0]^=1;
  REQUIRE(check_row(&wrong,64));
  wrong=c;
  wrong.answer[9]^=1;
  REQUIRE(check_row(&wrong,127));
  wrong=c;
  wrong.x^=1;
  REQUIRE(check_row(&wrong,0));
  for (unsigned i=0;i<32;i++) {
    w.nonce[i]^=1;
    REQUIRE(!xp_trace(&c,&w,&trace));
    w.nonce[i]^=1;
  }
  w.y++;
  REQUIRE(!xp_trace(&c,&w,&trace));
  example(&c,&w,UINT64_MAX,1);
  valid(&c,&w);
  /* Change the whole padding suffix, or the whole immutable input.
     Checking only adjacent padded rows or just one read would miss it. */
  for (unsigned i=68;i<128;i++) trace.row[i].v[X_REG1]^=1;
  REQUIRE(check_row(&c,67));
  example(&c,&w,0,0);
  valid(&c,&w);
  for (unsigned i=0;i<128;i++) trace.row[i].v[X_RIGHT]^=1;
  REQUIRE(check_row(&c,0));
  for (unsigned i=0;i<128;i++) {
    uint64_t a=UINT64_C(0x9e3779b97f4a7c15)*(i+1);
    example(&c,&w,a,i%2?UINT64_MAX-a:0-a);
    w.nonce[i%32]^=(uint8_t)(i+1);
    xp_commit(&w,c.commitment);
    valid(&c,&w);
  }
  puts("execution: 131 traces, 61440 single-cell changes and linked suffix/input changes");
}
