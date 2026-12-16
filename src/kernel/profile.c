/* Lower a checked entry to the scalar evaluator. Work on raw syntax, so
   an unchosen branch, proof or call cannot bypass the admission rules. */
#include <stdio.h>
#include <string.h>
#include "kernel/profile.h"

typedef struct {
  Plan plan;
  N *param[M_INPUTS];
} Builder;

static MType scalar(Kernel *k, N *ty, int output) {
  N *t = whnf(k,ty);
  switch (t->tag) {
  case NAT: return (MType){M_WORD,UINT64_MAX};
  case FLAG: return (MType){M_BOOL,1};
  case UNIT: return (MType){M_UNIT,0};
  case FIN: {
    N *n = whnf(k,t->a[0]);
    if (n->tag != NUM || !n->val) refuse(k,"REFUSE_INDEX","need a positive static Fin bound");
    return (MType){M_INDEX,n->val-1};
  }
  case OPTION:
    if (output && whnf(k,t->a[0])->tag == NAT) return (MType){M_MAYBE,UINT64_MAX};
    break;
  }
  refuse(k,"REFUSE_TYPE","entry requires an unsupported input or output type");
  return (MType){0,0};
}

static unsigned lower(Kernel *k, Builder *b, N *x);

/* Follow aliases of proofs already checked against the exact operands.
   The independent range pass also proves the machine operation safe. */
static void fit(Kernel *k, N *p) {
  enter_kernel(k);
  if (p->tag == REF) fit(k,k->defs[p->val].value.x);
  else if (p->tag != FIT) refuse(k,"REFUSE_TRAP","noncanonical fit evidence at entry");
  leave_kernel(k);
}

static Step instruction(Kernel *k, Builder *b, N *x) {
  Step s = {0};
  switch (x->tag) {
  case VAR:
    for (unsigned i = 0; i < b->plan.inputs; i++)
      if (b->param[i] == x) return (Step){M_ARG,i,0,0,0};
    refuse(k,"REFUSE_PLAN","free entry variable");
    return s;
  case NUM: return (Step){M_NUM,0,0,0,x->val};
  case BIT: return (Step){M_FLAG,0,0,0,x->val};
  case FIN_LIT: return (Step){M_INDEX_LIT,0,0,0,x->val};
  case STAR: return (Step){M_STAR,0,0,0,0};
  case NONE: return (Step){M_NONE,0,0,0,0};
  case SOME: case FIN_VAL:
    s.op = x->tag == SOME ? M_SOME : M_VALUE;
    s.x = lower(k,b,x->a[0]);
    return s;
  case IF:
    s.op = M_IF;
    s.x = lower(k,b,x->a[0]);
    s.y = lower(k,b,x->a[1]);
    s.z = lower(k,b,x->a[2]);
    return s;
  case ADD: fit(k,x->a[2]); s.op = M_ADD; break;
  case MUL: fit(k,x->a[2]); s.op = M_MUL; break;
  case LE: s.op = M_LE; break;
  case EQ: s.op = M_EQ; break;
  case SUB: s.op = M_SUB; break;
  case TRY_ADD: s.op = M_TRY_ADD; break;
  case TRY_MUL: s.op = M_TRY_MUL; break;
  case TRY_DIV: s.op = M_DIV; break;
  case TRY_MOD: s.op = M_MOD; break;
  default: refuse(k,"REFUSE_DEMAND","no bounded scalar translation for this expression");
  }
  s.x = lower(k,b,x->a[0]);
  s.y = lower(k,b,x->a[1]);
  return s;
}

static unsigned lower(Kernel *k, Builder *b, N *x) {
  enter_kernel(k);
  unsigned n;
  if (x->tag == REF) n = lower(k,b,k->defs[x->val].value.x);
  else {
    Step s = instruction(k,b,x);
    if (b->plan.count == M_STEPS) refuse(k,"REFUSE_STEPS","expanded code exceeds 256 steps");
    n = b->plan.count++;
    b->plan.code[n] = s;
  }
  leave_kernel(k);
  return n;
}

static Plan *translate(Kernel *k, Judgement j) {
  Builder *b = allocate(k,sizeof *b);
  Plan *p = &b->plan;
  N *t = whnf(k,j.ty), *term = j.x;
  while (t->tag == PI) {
    if (p->inputs == M_INPUTS) refuse(k,"REFUSE_ARGS","at most eight scalar inputs");
    if (term->tag != LAM) refuse(k,"REFUSE_DEMAND","entry must bind its inputs explicitly");
    if (mentions(k,t->a[2],t->a[1])) refuse(k,"REFUSE_TYPE","dependent entry layout");
    b->param[p->inputs] = term->a[1];
    p->arg[p->inputs++] = scalar(k,t->a[0],0);
    t = whnf(k,t->a[2]);
    term = term->a[2];
  }
  p->result = scalar(k,t,1);
  lower(k,b,term);
  return p;
}

uint64_t scalar_decimal(Kernel *k, const char *s) {
  if (!*s || (s[0] == '0' && s[1])) refuse(k,"REFUSE_ENCODING","noncanonical number");
  uint64_t n = 0;
  for (unsigned i = 0; s[i]; i++) {
    if (i == 20 || s[i] < '0' || s[i] > '9')
      refuse(k,"REFUSE_ENCODING","expected a decimal word");
    unsigned digit = (unsigned)(s[i]-'0');
    if (n > (UINT64_MAX-digit)/10) refuse(k,"REFUSE_ENCODING","word out of range");
    n = n*10+digit;
  }
  return n;
}

static void arguments(Kernel *k, const Plan *p, int argc, char **argv, uint8_t *buf) {
  if (argc != (int)p->inputs) refuse(k,"REFUSE_ARGS","wrong number of arguments");
  for (unsigned i = 0; i < p->inputs; i++) {
    unsigned kind = p->arg[i].kind;
    if (kind == M_UNIT) {
      if (strcmp(argv[i],"unit")) refuse(k,"REFUSE_ENCODING","expected unit");
      continue;
    }
    uint64_t n = scalar_decimal(k,argv[i]);
    if (kind == M_BOOL) {
      if (n > 1) refuse(k,"REFUSE_TAG","flag tag must be 0 or 1");
      *buf++ = (uint8_t)n;
    } else {
      for (unsigned j = 8; j; j--) *buf++ = (uint8_t)(n >> (8*(j-1)));
    }
  }
}

static unsigned digit(Kernel *k, char c) {
  if (c >= '0' && c <= '9') return (unsigned)(c-'0');
  if (c >= 'a' && c <= 'f') return (unsigned)(c-'a'+10);
  refuse(k,"REFUSE_ENCODING","expected complete lower-case hex bytes");
  return 0;
}

void scalar_hex(Kernel *k, const char *s, uint8_t *buf, unsigned len) {
  if (s[0] != '0' || s[1] != 'x') refuse(k,"REFUSE_ENCODING","expected a 0x prefix");
  s += 2;
  for (unsigned i = 0; i < len; i++) {
    unsigned h = digit(k,*s++);
    unsigned l = digit(k,*s++);
    buf[i] = (uint8_t)(h*16+l);
  }
  if (*s) refuse(k,"REFUSE_ENCODING","surplus input");
}

void print_hex(const uint8_t *bytes, size_t n) {
  fputs("0x",stdout);
  for (size_t i = 0; i < n; i++) printf("%02x",(unsigned)bytes[i]);
  putchar('\n');
}

static void display(const Plan *p, const Frame *f, int hex) {
  if (hex) {
    print_hex(f->output,f->written);
    return;
  }
  Value v = f->reg[p->count-1];
  if (p->result.kind == M_UNIT) puts("ok unit");
  else if (p->result.kind == M_MAYBE && !v.some) puts("ok none");
  else printf("ok %s%llu\n",v.some ? "some " : "",(unsigned long long)v.n);
}

const Plan *scalar_plan(Kernel *k, Judgement entry, Certificate *cert) {
  Event *saved = k->trace;
  Plan *p = translate(k,entry);
  k->trace = saved;
  const char *e = inspect_plan(p,cert);
  if (e) refuse(k,e,"scalar verification failed");
  record(k,EV_PROFILE,entry.ty,entry.x,NULL,cert->instructions)->rule = "scalar-v1";
  k->admitted = p;
  return p;
}

void profile(Kernel *k, Judgement entry, const char *cmd, int argc, char **argv) {
  Certificate cert;
  const Plan *p = scalar_plan(k,entry,&cert);
  if (!strcmp(cmd,"certify")) {
    if (argc) refuse(k,"REFUSE_ARGS","certify expects one entry name");
    printf("scalar-v1 inputs=%u instructions=%u frames=1 frame_bytes=%zu "
           "code_bytes=%zu input_bytes=%u output_max=%u\n",
           p->inputs,cert.instructions,cert.frame_bytes,sizeof *p,
           cert.input_bytes,cert.output_bytes);
    return;
  }
  int hex = !strcmp(cmd,"eval-hex");
  uint8_t buf[M_BYTES] = {0};
  if (hex) {
    if (argc != 1) refuse(k,"REFUSE_ARGS","expected one hex string");
    scalar_hex(k,argv[0],buf,cert.input_bytes);
  } else arguments(k,p,argc,argv,buf);
  Frame *f = allocate(k,sizeof *f);
  const char *e = machine_run(p,f,sizeof *f,1,M_STEPS,buf,cert.input_bytes);
  if (e) refuse(k,e,"entry refused by the scalar loader");
  display(p,f,hex);
}
