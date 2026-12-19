#ifndef PURVIEW_AGENT_H
#define PURVIEW_AGENT_H
#include "kernel/kernel.h"

int parse_program(Kernel *k,const char *source,size_t n);
int check_report(Kernel *k,const char *path,int status,FILE *out);
int format_program(Kernel *k,const char *source,size_t n,int compare);
void json_string(FILE *out,const char *s);
int serve_mcp(void);

#endif
