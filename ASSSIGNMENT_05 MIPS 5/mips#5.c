#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define EMIT(a, n, ...) do { if (n < 32) snprintf(a[n++], 96, __VA_ARGS__); else err = 1; } while (0)
#define CODE(...) EMIT(cl, nc, __VA_ARGS__)

char vars[64][32], dl[32][96], cl[32][96];
int nv, nd, nc, nr, err, isz;
const char *p;

void sk(void) { while (isspace((unsigned char)*p)) p++; }
int idc(int c) { return isalnum(c) || c == '_'; }
int reg(void) { if (nr > 25) err = 1; return nr++; }

int ident(char *b) {
    int n = 0;
    sk();
    if (!isalpha((unsigned char)*p) && *p != '_') return 0;
    for (; idc((unsigned char)*p); p++) if (n < 31) b[n++] = *p; else err = 1;
    b[n] = 0;
    return 1;
}

int find(const char *s) {
    for (int i = 0; i < nv; i++) if (!strcmp(vars[i], s)) return i;
    return -1;
}

int expr(void);

int factor(void) {
    char n[32], *e;
    int r, v;
    sk();
    isz = 0;
    if (*p == '(') {
        p++; r = expr(); sk();
        if (*p++ != ')') err = 1;
        return r;
    }
    if (isdigit((unsigned char)*p) || (*p == '-' && isdigit((unsigned char)p[1]))) {
        long k = strtol(p, &e, 10);
        if (idc((unsigned char)*e) || *e == '.' || k < -2147483648L || k > 2147483647L) err = 1;
        p = e; r = reg(); isz = (k == 0);
        if (k >= -32768 && k <= 32767) CODE("daddiu r%d,r0,%ld", r, k);
        else { CODE("lui r%d,%ld", r, (k >> 16) & 0xFFFF); CODE("ori r%d,r%d,%ld", r, r, k & 0xFFFF); }
        return r;
    }
    if (*p == '-') {
        p++; r = factor(); CODE("dsubu r%d,r0,r%d", r, r);
        return r;
    }
    if (ident(n) && (v = find(n)) >= 0) { r = reg(); CODE("ld r%d,%s(r0)", r, n); return r; }
    err = 1;
    return 0;
}

int bin(int lv) {
    int a = lv ? bin(0) : factor(), b;
    for (;;) {
        char o;
        sk();
        o = *p;
        if (err || !(lv ? (o == '+' || o == '-') : (o == '*' || o == '/'))) break;
        p++;
        b = lv ? bin(0) : factor();
        if (o == '/' && isz) err = 1;
        CODE("%s r%d,r%d,r%d", o == '+' ? "daddu" : o == '-' ? "dsubu" : o == '*' ? "dmul" : "ddiv", a, a, b);
        nr = b; isz = 0;
    }
    return a;
}
int expr(void) { return bin(1); }

int analyze(const char *raw) {
    char s[512], n[32], t[40], *c;
    int sv = nv, v, r;
    nd = nc = err = 0; nr = 1;
    snprintf(s, sizeof s, "%s", raw);
    if ((c = strstr(s, "//")) != NULL) *c = 0;
    p = s; sk();
    if (!strncmp(p, "int", 3) && isspace((unsigned char)p[3])) {
        for (p += 3;;) {
            snprintf(t, sizeof t, " %s ", ident(n) ? n : "");
            if (!*n || find(n) >= 0 || nv >= 64 ||
                strstr(" int return printf if else while for char float double void long short ", t)) { err = 1; break; }
            EMIT(dl, nd, "%s: .dword", n);
            sk();
            if (*p == '=' && p[1] != '=') {
                p++; nr = 1; r = expr();
                if (err) break;
                CODE("sd r%d,%s(r0)", r, n);
            }
            strcpy(vars[nv++], n);
            sk();
            if (*p != ',') break;
            p++;
        }
    } else if (ident(n) && (v = find(n)) >= 0) {
        sk();
        if (*p != '=' || p[1] == '=') err = 1;
        else { p++; r = expr(); CODE("sd r%d,%s(r0)", r, n); }
    } else err = 1;
    if (!err) { sk(); if (*p++ != ';') err = 1; else { sk(); err = *p != 0; } }
    if (err) { nv = sv; nd = nc = 0; return 0; }
    return nd + nc > 0;
}

int main(int argc, char **argv) {
    const char *path = argc > 1 ? argv[1] : "input.txt";
    FILE *f = fopen(path, "r");
    char s[512];
    int ln = 0;
    if (!f) { printf("Error: Cannot open %s\n", path); return 1; }
    while (fgets(s, sizeof s, f)) {
        if (strlen(s) == sizeof s - 1 && s[sizeof s - 2] != '\n')
            for (int c; (c = fgetc(f)) != EOF && c != '\n'; ) ;
        if (!analyze(s)) { printf("Line %d: No Transformation\n", ++ln); continue; }
        printf("Line %d: Has Transformation\n", ++ln);
        if (nd) puts(".data");
        for (int i = 0; i < nd; i++) puts(dl[i]);
        if (nc) puts(".code");
        for (int i = 0; i < nc; i++) puts(cl[i]);
    }
    fclose(f);
    return 0;
}
