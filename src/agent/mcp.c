/* Single-threaded MCP over bounded newline-delimited JSON-RPC on stdio. */
#define _POSIX_C_SOURCE 200809L
#ifdef __APPLE__
#define _DARWIN_C_SOURCE 1
#endif
#include <stdlib.h>
#include "agent/agent.h"
#include "agent/rpc.h"

static const char description[]=
  "{\"tools\":[{\"name\":\"check\",\"description\":\"Check up to 8192 source bytes in memory.\","
  "\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"source\"],"
  "\"properties\":{\"source\":{\"type\":\"string\",\"maxLength\":8192}}}},"
  "{\"name\":\"inspect\",\"description\":\"Check a source and report one type, direct references and callers.\","
  "\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"source\",\"name\"],"
  "\"properties\":{\"source\":{\"type\":\"string\",\"maxLength\":8192},"
  "\"name\":{\"type\":\"string\",\"minLength\":1,\"maxLength\":63}}}},"
  "{\"name\":\"page\",\"description\":\"Check a supplied S8 finite fixture under a trusted mode, root and "
  "request. Assumes binding and canonical inputs. Supply P and Wr or Wc as lowercase 0x hex. "
  "At most 16 rows and 8192 assembled bytes. No raw proofs.\","
  "\"inputSchema\":{\"type\":\"object\",\"additionalProperties\":false,"
  "\"required\":[\"profile\",\"mode\",\"root\",\"claim\",\"lower\",\"upper\",\"limit\",\"receiver\","
  "\"format\",\"witness\"],\"properties\":{\"profile\":{\"const\":\"s8-v6\"},"
  "\"mode\":{\"enum\":[\"MerkleDB\",\"Ethereum\"]},\"root\":{\"type\":[\"string\",\"null\"]},"
  "\"claim\":{\"enum\":[\"range\",\"change\"]},\"lower\":{\"type\":[\"string\",\"null\"]},"
  "\"upper\":{\"type\":[\"string\",\"null\"]},\"limit\":{\"type\":\"integer\",\"minimum\":1,\"maximum\":16},"
  "\"receiver\":{\"type\":\"string\"},\"format\":{\"const\":\"finite\"},"
  "\"witness\":{\"type\":\"string\"}}}}]}";

static void header(FILE *out,const Json *id) {
  fputs("{\"jsonrpc\":\"2.0\",\"id\":",out);
  if (!id) fputs("null",out);
  else if (id->kind=='"') json_string(out,id->s);
  else fputs(id->s,out);
}
static void error(FILE *out,const Json *id,int code) {
  const char *message=code==-32700 ? "Parse error" : code==-32600 ? "Invalid request" :
    code==-32601 ? "Method not found" : code==-32602 ? "Invalid params" :
    code==-32001 ? "Resource limit" : code==-32002 ? "Not initialized" : "Internal error";
  header(out,id);
  fprintf(out,",\"error\":{\"code\":%d,\"message\":\"%s\"}}\n",code,message);
}
static void success(FILE *out,const Json *id,const char *body) {
  header(out,id);
  fprintf(out,",\"result\":%s}\n",body);
}
/* A tool reply holds the body twice: escaped in content[0].text and raw
   in structuredContent. Tool bodies are JSON whose strings all come from
   json_string, so escaping at most doubles a body byte. The envelope is
   the header with a string id of at most 128 bytes (at most 770 bytes
   escaped), the fixed keys and the closing bytes. */
enum { RPC_ENVELOPE=22+770+44+2+23+19 };
_Static_assert(RPC_ENVELOPE+3*RPC_RESULT<=RPC_OUTPUT,"a tool reply can exceed RPC_OUTPUT");
static void call(FILE *out,const Json *id,const Json *params) {
  const char *tool=string_field(params,"name");
  const Json *args=member(params,"arguments");
  const char *source=string_field(args,"source"),*name=string_field(args,"name");
  if (!tool || !args || args->kind!='{' || !ONLY(params,"name","arguments","_meta")) {
    error(out,id,-32602); return;
  }
  int page=!strcmp(tool,"page"),inspect=!strcmp(tool,"inspect");
  if (!page && (!source || (inspect ? !name || !ONLY(args,"source","name") :
                            strcmp(tool,"check") || !ONLY(args,"source")))) {
    error(out,id,-32602); return;
  }
  char *body=NULL;
  size_t size=0;
  FILE *f=open_memstream(&body,&size);
  if (!f) { error(out,id,-32603); return; }
  int status=page ? page_tool(args,f) : source_tool(source,name,f);
  int failed=ferror(f);
  if (fclose(f) || failed || !body || !size) {
    free(body); error(out,id,-32603); return;
  }
  if (size>RPC_RESULT) {
    free(body); error(out,id,-32001); return;
  }
  if (body[size-1]=='\n') body[--size]=0;
  header(out,id);
  fputs(",\"result\":{\"content\":[{\"type\":\"text\",\"text\":",out);
  json_string(out,body);
  fprintf(out,"}],\"structuredContent\":%s,\"isError\":%s}}\n",body,status ? "true" : "false");
  free(body);
}

enum { START, WAIT_READY, ACTIVE };
static int nonempty(const Json *obj,const char *key) {
  const char *s=string_field(obj,key);
  return s && *s;
}
static void dispatch(FILE *out,const char *line,int *phase) {
  const Json *root=NULL;
  int rc=parse_json(line,&root);
  if (rc) { error(out,NULL,rc); return; }
  const Json *id=member(root,"id"),*params=member(root,"params");
  const char *version=string_field(root,"jsonrpc"),*method=string_field(root,"method");
  if (!version || strcmp(version,"2.0") || !method ||
      !ONLY(root,"jsonrpc","id","method","params") ||
      (id && !((id->kind=='"' && strlen(id->s)<=128) ||
               (id->kind=='0' && strlen(id->s)<=16 && !strpbrk(id->s,".eE"))))) {
    error(out,NULL,-32600); return;
  }
  const Json *meta=member(params,"_meta");
  int valid=(!params || params->kind=='{') && (!meta || meta->kind=='{');
  if (!id) {
    if (!strcmp(method,"notifications/initialized") && *phase==WAIT_READY &&
        valid && (!params || ONLY(params,"_meta"))) *phase=ACTIVE;
    return;
  }
  if (!valid) { error(out,id,-32602); return; }
  if (!strcmp(method,"initialize")) {
    const Json *caps=member(params,"capabilities"),*info=member(params,"clientInfo");
    if (*phase!=START || !nonempty(params,"protocolVersion") ||
        !caps || caps->kind!='{' || !nonempty(info,"name") || !nonempty(info,"version")) {
      error(out,id,-32602); return;
    }
    *phase=WAIT_READY;
    success(out,id,"{\"protocolVersion\":\"2025-06-18\",\"capabilities\":{\"tools\":{}},"
            "\"serverInfo\":{\"name\":\"purview-lang\",\"version\":\"s12\"}}");
  } else if (!strcmp(method,"ping")) success(out,id,"{}");
  else if (*phase!=ACTIVE) error(out,id,-32002);
  else if (!strcmp(method,"tools/list")) {
    if (params && !ONLY(params,"_meta")) error(out,id,-32602);
    else success(out,id,description);
  } else if (!strcmp(method,"tools/call")) call(out,id,params);
  else error(out,id,-32601);
}

int serve_mcp(void) {
  int phase=START;
  char line[RPC_LINE+1];
  for (unsigned request=0;request<RPC_CALLS;request++) {
    unsigned n=0;
    int c;
    while ((c=fgetc(stdin))!=EOF && c!='\n') {
      if (n==RPC_LINE) {
        error(stdout,NULL,-32001);
        return fflush(stdout) || ferror(stdout) ? 2 : 1;
      }
      line[n++]=(char)c;
    }
    if (ferror(stdin)) return 2;
    if (c==EOF && !n) return 0;
    line[n]=0;
    char *response=NULL;
    size_t size=0;
    FILE *out=open_memstream(&response,&size);
    if (!out) return 2;
    if (memchr(line,0,n) || c==EOF) error(out,NULL,-32700);
    else dispatch(out,line,&phase);
    int failed=ferror(out);
    if (fclose(out) || failed) { free(response); return 2; }
    if (size>RPC_OUTPUT) error(stdout,NULL,-32001);
    else if (size && fwrite(response,1,size,stdout)!=size) { free(response); return 2; }
    free(response);
    if (fflush(stdout) || ferror(stdout)) return 2;
    if (c==EOF) return 1;
  }
  return 0;
}
