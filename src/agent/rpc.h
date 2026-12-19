#ifndef PURVIEW_AGENT_RPC_H
#define PURVIEW_AGENT_RPC_H
#include <stdio.h>
#include <string.h>
enum { RPC_LINE=32768, RPC_NODES=256, RPC_DEPTH=12, RPC_CALLS=64,
       RPC_SOURCE=8192, RPC_RESULT=21504, RPC_OUTPUT=65536 };
typedef struct Json Json;
struct Json {
  char kind; /* { [ " n t f or 0 for a number */
  const char *key,*s;
  Json *child,*next;
};
static inline const Json *member(const Json *o,const char *key) {
  if (o && o->kind=='{')
    for (const Json *v=o->child;v;v=v->next) if (!strcmp(key,v->key)) return v;
  return NULL;
}
static inline const char *string_field(const Json *o,const char *key) {
  const Json *v=member(o,key);
  return v && v->kind=='"' ? v->s : NULL;
}
static inline int fields(const Json *o,const char *const *names) {
  if (!o || o->kind!='{') return 0;
  for (const Json *v=o->child;v;v=v->next) {
    const char *const *p=names;
    while (*p && strcmp(v->key,*p)) p++;
    if (!*p) return 0;
  }
  return 1;
}
#define ONLY(o,...) fields(o,(const char *const[]){__VA_ARGS__,NULL})
static inline int digit16(unsigned c) {
  if (c>='a' && c<='f') return c-'a'+10;
  if (c>='0' && c<='9') return c-'0';
  return -1;
}
static inline int refused(FILE *f,const char *code) {
  fprintf(f,"{\"ok\":false,\"code\":\"%s\"}",code);
  return 1;
}
int parse_json(const char *line,const Json **out);
int page_tool(const Json *args,FILE *out);
int source_tool(const char *source,const char *name,FILE *out);
#endif
