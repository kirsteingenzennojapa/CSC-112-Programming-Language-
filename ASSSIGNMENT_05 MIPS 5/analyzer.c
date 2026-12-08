#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

#define MAX_LINE  512
#define MAX_VARS  64
#define MAX_OUT   32
#define MAX_NODES 64
#define MAX_REG   25

typedef struct Node {
    char kind;
    char op;
    long val;
    struct Node *l, *r;
} Node;

static char vars[MAX_VARS][32];
static int  nvars;
static char dlines[MAX_OUT][96], clines[MAX_OUT][96];
static int  ndata, ncode;
static Node pool[MAX_NODES];
static int  npool;
static int  nreg;
static const char *p;
static int  err;


static void skip(void) { while (isspace((unsigned char)*p)) p++; }
static int is_id_start(int c) { return isalpha(c) || c == '_'; }
static int is_id_char(int c)  { return isalnum(c) || c == '_'; }
static int at_end(void) { skip(); return *p == '\0'; }

static int kw(const char *w) {
    size_t n = strlen(w);
    return strncmp(p, w, n) == 0 && !is_id_char((unsigned char)p[n]);
}

static int read_ident(char *buf, size_t sz) {
    size_t n = 0;
    skip();
    if (!is_id_start((unsigned char)*p)) return 0;
    while (is_id_char((unsigned char)*p)) {
        if (n + 1 < sz) buf[n++] = *p; else err = 1;
        p++;
    }
    buf[n] = '\0';
    return 1;
}

static int is_reserved(const char *s) {
    static const char *k[] = {"int", "return", "printf", "if", "else", "while",
                              "for", "char", "float", "double", "void", "long",
                              "short"};
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++)
        if (strcmp(s, k[i]) == 0) return 1;
    return 0;
}

static int find_var(const char *s) {
    for (int i = 0; i < nvars; i++)
        if (strcmp(vars[i], s) == 0) return i;
    return -1;
}

static void add_line(char (*arr)[96], int *count, const char *fmt, ...) {
    va_list ap;
    if (*count >= MAX_OUT) { err = 1; return; }
    va_start(ap, fmt);
    vsnprintf(arr[*count], 96, fmt, ap);
    va_end(ap);
    (*count)++;
}
#define DATA(...) add_line(dlines, &ndata, __VA_ARGS__)
#define CODE(...) add_line(clines, &ncode, __VA_ARGS__)

static int new_reg(void) {
    if (nreg > MAX_REG) { err = 1; return 0; }
    return nreg++;
}


static Node *mk(char kind, long val, Node *l, Node *r) {
    Node *n;
    if (npool >= MAX_NODES) { err = 1; return NULL; }
    n = &pool[npool++];
    n->kind = kind; n->op = 0; n->val = val; n->l = l; n->r = r;
    return n;
}

static Node *parse_expr(void);

static Node *parse_factor(void) {
    char name[32];
    int v;
    skip();
    if (*p == '(') {
        Node *e;
        p++;
        e = parse_expr();
        if (err) return NULL;
        skip();
        if (*p != ')') { err = 1; return NULL; }
        p++;
        return e;
    }
    if (*p == '-') {
        Node *e;
        p++;
        e = parse_factor();
        if (err) return NULL;
        if (e->kind == 'n') { e->val = -e->val; return e; }
        return mk('u', 0, e, NULL);
    }
    if (*p == '+') { p++; return parse_factor(); }
    if (isdigit((unsigned char)*p)) {
        char *end;
        long val = strtol(p, &end, 10);
        if (is_id_char((unsigned char)*end) || *end == '.') { err = 1; return NULL; }
        p = end;
        return mk('n', val, NULL, NULL);
    }
    if (is_id_start((unsigned char)*p)) {
        read_ident(name, sizeof name);
        if (err) return NULL;
        v = find_var(name);
        if (v < 0) { err = 1; return NULL; }
        return mk('v', v, NULL, NULL);
    }
    err = 1;
    return NULL;
}

static Node *parse_binary(int level) {
    Node *l = level ? parse_binary(level - 1) : parse_factor();
    if (err) return NULL;
    for (;;) {
        Node *r, *b;
        char op;
        skip();
        if (level == 0 ? (*p != '*' && *p != '/') : (*p != '+' && *p != '-')) break;
        op = *p++;
        r = level ? parse_binary(level - 1) : parse_factor();
        if (err) return NULL;
        b = mk('b', 0, l, r);
        if (err) return NULL;
        b->op = op;
        l = b;
    }
    return l;
}

static Node *parse_expr(void) { return parse_binary(1); }

static const char *mnemonic(char op) {
    switch (op) {
    case '+': return "daddu";
    case '-': return "dsubu";
    case '*': return "dmul";
    default:  return "ddiv";
    }
}


static int gen(Node *n) {
    int a, b;
    if (err) return 0;
    switch (n->kind) {
    case 'n':
        if (n->val < -2147483648L || n->val > 2147483647L) { err = 1; return 0; }
        a = new_reg();
        if (n->val >= -32768 && n->val <= 32767) {
            CODE("daddiu r%d,r0,%ld", a, n->val);
        } else {
            CODE("lui r%d,%ld", a, (n->val >> 16) & 0xFFFF);
            CODE("ori r%d,r%d,%ld", a, a, n->val & 0xFFFF);
        }
        return a;
    case 'v':
        a = new_reg();
        CODE("ld r%d,%s(r0)", a, vars[n->val]);
        return a;
    case 'u':
        a = gen(n->l);
        CODE("dsubu r%d,r0,r%d", a, a);
        return a;
    default:
        if (n->op == '/' && n->r->kind == 'n' && n->r->val == 0) { err = 1; return 0; }
        a = gen(n->l);
        b = gen(n->r);
        if (err) return 0;
        CODE("%s r%d,r%d,r%d", mnemonic(n->op), a, a, b);
        nreg = b;
        return a;
    }
}


static int finish_statement(void) {
    skip();
    if (*p != ';') { err = 1; return 0; }
    p++;
    if (!at_end()) { err = 1; return 0; }
    return 1;
}

static int stmt_decl(void) {
    char name[32];
    p += 3;
    for (;;) {
        if (!read_ident(name, sizeof name) || err || is_reserved(name) ||
            find_var(name) >= 0 || nvars >= MAX_VARS) { err = 1; return 0; }
        DATA("%s: .dword", name);
        skip();
        if (*p == '=' && p[1] != '=') {
            Node *e;
            int r;
            p++;
            npool = 0; nreg = 1;
            e = parse_expr();
            if (err) return 0;
            r = gen(e);
            if (err) return 0;
            CODE("sd r%d,%s(r0)", r, name);
        }
        strcpy(vars[nvars++], name);
        skip();
        if (*p == ',') { p++; continue; }
        break;
    }
    return finish_statement();
}

static int stmt_assign(void) {
    char name[32];
    int v, r;
    Node *e;
    read_ident(name, sizeof name);
    if (err) return 0;
    v = find_var(name);
    if (v < 0) { err = 1; return 0; }
    skip();
    if (*p != '=' || p[1] == '=') { err = 1; return 0; }
    p++;
    npool = 0; nreg = 1;
    e = parse_expr();
    if (err) return 0;
    r = gen(e);
    if (err) return 0;
    CODE("sd r%d,%s(r0)", r, vars[v]);
    return finish_statement();
}

static void strip_comment(char *s) {
    int in = 0;
    for (; *s; s++) {
        if (*s == '"') in = !in;
        else if (!in && s[0] == '/' && s[1] == '/') { *s = '\0'; return; }
    }
}


static int analyze(const char *raw) {
    char buf[MAX_LINE];
    int saved_vars = nvars, ok = 0;

    ndata = ncode = 0; err = 0; npool = 0; nreg = 1;
    snprintf(buf, sizeof buf, "%s", raw);
    strip_comment(buf);
    p = buf;
    skip();
    if (*p == '\0') return 0;

    if (kw("int"))                            ok = stmt_decl();
    else if (kw("return") || kw("printf"))    err = 1;
    else if (is_id_start((unsigned char)*p))  ok = stmt_assign();
    else                                      err = 1;

    if (err || !ok) {
        nvars = saved_vars;
        ndata = ncode = 0;
        return 0;
    }
    return ndata + ncode > 0;
}

static void report(int ln, const char *line) {
    if (analyze(line)) {
        printf("Line %d: Has Transformation\n", ln);
        if (ndata > 0) {
            printf(".data\n");
            for (int i = 0; i < ndata; i++) printf("%s\n", dlines[i]);
        }
        if (ncode > 0) {
            printf(".code\n");
            for (int i = 0; i < ncode; i++) printf("%s\n", clines[i]);
        }
    } else {
        printf("Line %d: No Transformation\n", ln);
    }
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "input.txt";
    FILE *f = fopen(path, "r");
    char line[MAX_LINE];
    int ln = 0;

    if (f == NULL) {
        printf("Error: Cannot open %s\n", path);
        return 1;
    }

    while (fgets(line, sizeof line, f) != NULL) {
        size_t n = strlen(line);
        if (n == sizeof line - 1 && line[n - 1] != '\n') {
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') { }
        }
        report(++ln, line);
    }
    fclose(f);
    return 0;
}
