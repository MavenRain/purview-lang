/* One bounded tree per stdio request. Keys are compared after decoding. */
#include "agent/rpc.h"
typedef struct {
  const unsigned char *at;
  char *dst;
  unsigned used;
  int error;
  Json node[RPC_NODES];
  char pool[RPC_LINE+RPC_NODES+1];
} Reader;

static void space(Reader *r) {
  r->at+=strspn((const char *)r->at," \t\r\n");
}
static int code_unit(Reader *r) {
  int u=0;
  for (int i=0;i<4;i++) {
    int c=*r->at;
    int d=(c>='A' && c<='F') ? c-'A'+10 : digit16(c);
    if (d<0) return -1;
    u=u*16+d;
    r->at++;
  }
  return u;
}
static int unicode_escape(Reader *r) {
  int u=code_unit(r);
  if (u<=0 || (u>=0xdc00 && u<=0xdfff)) return 0;
  if (u>=0xd800 && u<=0xdbff) {
    if (*r->at!='\\' || r->at[1]!='u') return 0;
    r->at+=2;
    int v=code_unit(r);
    if (v<0xdc00 || v>0xdfff) return 0;
    u=65536+(u-0xd800)*1024+(v-0xdc00);
  }
  if (u<128) { *r->dst++=(char)u; return 1; }
  if (u<2048) *r->dst++=(char)(192+(u>>6));
  else {
    if (u<65536) *r->dst++=(char)(224+(u>>12));
    else {
      *r->dst++=(char)(240+(u>>18));
      *r->dst++=(char)(128+((u>>12)&63));
    }
    *r->dst++=(char)(128+((u>>6)&63));
  }
  *r->dst++=(char)(128+(u&63));
  return 1;
}

/* Decoding never expands a string. Each node can also use one extra
   terminator for a primitive value, so pool never exceeds LINE+NODES. */
static const char *string(Reader *r) {
  char *s=r->dst;
  if (*r->at!='"') return NULL;
  r->at++;
  while (*r->at!='"') {
    unsigned c=*r->at;
    if (c<32) return NULL;
    r->at++;
    if (c=='\\') {
      static const char escapes[]="\"\\/bfnrt";
      if (!*r->at) return NULL;
      const char *e=strchr(escapes,*r->at);
      if (*r->at++=='u') {
        if (!unicode_escape(r)) return NULL;
      } else if (e) *r->dst++="\"\\/\b\f\n\r\t"[e-escapes];
      else return NULL;
    } else {
      *r->dst++=(char)c;
      if (c>=128) {
        if (c<194 || c>244 || (c==224 && *r->at<160) ||
            (c==237 && *r->at>=160) || (c==240 && *r->at<144) ||
            (c==244 && *r->at>=144)) return NULL;
        unsigned n=c<224 ? 1 : c<240 ? 2 : 3;
        while (n--) {
          if ((*r->at&192)!=128) return NULL;
          *r->dst++=(char)*r->at++;
        }
      }
    }
  }
  r->at++;
  *r->dst++=0;
  return s;
}
static int digits(Reader *r) {
  size_t n=strspn((const char *)r->at,"0123456789");
  r->at+=n;
  return n!=0;
}
static int number(Reader *r) {
  if (*r->at=='-') r->at++;
  if (*r->at=='0') r->at++;
  else if (!digits(r)) return 0;
  if (*r->at=='.') { r->at++; if (!digits(r)) return 0; }
  if (*r->at=='e' || *r->at=='E') {
    r->at++;
    if (*r->at=='+' || *r->at=='-') r->at++;
    if (!digits(r)) return 0;
  }
  return 1;
}
static Json *value(Reader *r,unsigned depth) {
  if (depth>RPC_DEPTH || r->used==RPC_NODES) { r->error=-32001; return NULL; }
  Json *v=&r->node[r->used++];
  space(r);
  v->kind=(char)*r->at;
  if (v->kind=='"') {
    v->s=string(r);
    if (!v->s) return NULL;
  } else if (v->kind=='{' || v->kind=='[') {
    unsigned end=v->kind=='{' ? '}' : ']';
    Json **next=&v->child;
    r->at++;
    space(r);
    if (*r->at!=end) for (;;) {
      const char *key=NULL;
      if (end=='}') {
        key=string(r);
        if (!key) return NULL;
        if (member(v,key)) { r->error=-32600; return NULL; }
        space(r);
        if (*r->at!=':') return NULL;
        r->at++;
      }
      Json *item=value(r,depth+1);
      if (!item) return NULL;
      item->key=key;
      *next=item;
      next=&item->next;
      space(r);
      if (*r->at==end) break;
      if (*r->at!=',') return NULL;
      r->at++;
      space(r);
    }
    r->at++;
  } else {
    const unsigned char *start=r->at;
    const char *token=v->kind=='n' ? "null" : v->kind=='t' ? "true" : v->kind=='f' ? "false" : NULL;
    if (token) {
      if (strncmp((const char *)r->at,token,strlen(token))) return NULL;
      r->at+=strlen(token);
    } else {
      if (!number(r)) return NULL;
      v->kind='0';
    }
    v->s=r->dst;
    while (start<r->at) *r->dst++=(char)*start++;
    *r->dst++=0;
  }
  return v;
}
int parse_json(const char *line,const Json **out) {
  static Reader r;
  if (strlen(line)>RPC_LINE) return -32001;
  memset(&r,0,sizeof r);
  r.dst=r.pool;
  r.at=(const unsigned char *)line;
  r.error=-32700;
  *out=value(&r,0);
  if (!*out) return r.error;
  space(&r);
  return *r.at ? -32700 : 0;
}
