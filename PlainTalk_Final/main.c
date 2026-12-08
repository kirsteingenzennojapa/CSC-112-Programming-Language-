#include "parser.tab.h"
#include "plaintalk.h"
#include <stdlib.h>
#include <string.h>

typedef struct { char *name; PTType type; int initialized; long value; } Variable;
static Stmt *program_root = NULL;
static Variable variables[256];
static int variable_count = 0;

static void *checked_calloc(size_t n, size_t size) {
    void *p = calloc(n, size);
    if (!p) { fprintf(stderr, "Fatal error: out of memory\n"); exit(2); }
    return p;
}
static char *copy_text(const char *s) {
    size_t n = strlen(s) + 1; char *p = (char *)malloc(n);
    if (!p) { fprintf(stderr, "Fatal error: out of memory\n"); exit(2); }
    memcpy(p, s, n); return p;
}
Expr *pt_number(long v, int line) { Expr *e=checked_calloc(1,sizeof *e); e->kind=EX_NUMBER; e->number=v; e->line=line; return e; }
Expr *pt_character(char v, int line) { Expr *e=checked_calloc(1,sizeof *e); e->kind=EX_CHAR; e->number=(unsigned char)v; e->line=line; return e; }
Expr *pt_variable(char *n, int line) { Expr *e=checked_calloc(1,sizeof *e); e->kind=EX_VARIABLE; e->name=n; e->line=line; return e; }
Expr *pt_binary(char op, Expr *l, Expr *r, int line) { Expr *e=checked_calloc(1,sizeof *e); e->kind=EX_BINARY; e->op=op; e->left=l; e->right=r; e->line=line; return e; }
Stmt *pt_declaration(PTType t, char *n, int line) { Stmt *s=checked_calloc(1,sizeof *s); s->kind=ST_DECL; s->type=t; s->name=n; s->line=line; return s; }
Stmt *pt_assignment(char *n, Expr *e, int line) { Stmt *s=checked_calloc(1,sizeof *s); s->kind=ST_SET; s->name=n; s->expr=e; s->line=line; return s; }
Stmt *pt_show_expr(Expr *e, int line) { Stmt *s=checked_calloc(1,sizeof *s); s->kind=ST_SHOW_EXPR; s->expr=e; s->line=line; return s; }
Stmt *pt_show_string(char *v, int line) { Stmt *s=checked_calloc(1,sizeof *s); s->kind=ST_SHOW_STRING; s->string=v; s->line=line; return s; }
Stmt *pt_append(Stmt *list, Stmt *item) { if (!list) return item; Stmt *p=list; while (p->next) p=p->next; p->next=item; return list; }
void pt_set_program(Stmt *p) { program_root=p; }
void pt_error_at(int line, const char *msg) { fprintf(stderr,"Syntax error (line %d): %s\n",line,msg); }

static Variable *find_variable(const char *name) {
    for (int i=0;i<variable_count;i++) if (strcmp(variables[i].name,name)==0) return &variables[i];
    return NULL;
}
static int evaluate(Expr *e, long *result, PTType *type) {
    if (e->kind==EX_NUMBER) { *result=e->number; *type=PT_INT; return 1; }
    if (e->kind==EX_CHAR) { *result=e->number; *type=PT_CHAR; return 1; }
    if (e->kind==EX_VARIABLE) {
        Variable *v=find_variable(e->name);
        if (!v) { fprintf(stderr,"Semantic error (line %d): variable '%s' is not declared\n",e->line,e->name); return 0; }
        if (!v->initialized) { fprintf(stderr,"Semantic error (line %d): variable '%s' is used before initialization\n",e->line,e->name); return 0; }
        *result=v->value; *type=v->type; return 1;
    }
    long a,b; PTType ta,tb;
    if (!evaluate(e->left,&a,&ta) || !evaluate(e->right,&b,&tb)) return 0;
    (void)ta; (void)tb; *type=PT_INT;
    switch(e->op) {
        case '+': *result=a+b; return 1;
        case '-': *result=a-b; return 1;
        case '*': *result=a*b; return 1;
        case '/': if (b==0) { fprintf(stderr,"Runtime error (line %d): division by zero\n",e->line); return 0; } *result=a/b; return 1;
    }
    return 0;
}
int pt_run_program(void) {
    for (Stmt *s=program_root;s;s=s->next) {
        Variable *v; long value=0; PTType value_type=PT_INT;
        switch(s->kind) {
        case ST_DECL:
            if (find_variable(s->name)) { fprintf(stderr,"Semantic error (line %d): variable '%s' is already declared\n",s->line,s->name); return 1; }
            if (variable_count>=256) { fprintf(stderr,"Semantic error: variable limit (256) exceeded\n"); return 1; }
            variables[variable_count].name=copy_text(s->name); variables[variable_count].type=s->type; variables[variable_count].initialized=0; variable_count++; break;
        case ST_SET:
            v=find_variable(s->name);
            if (!v) { fprintf(stderr,"Semantic error (line %d): variable '%s' is not declared\n",s->line,s->name); return 1; }
            if (!evaluate(s->expr,&value,&value_type)) return 1;
            if (v->type==PT_CHAR && value_type!=PT_CHAR) { fprintf(stderr,"Semantic error (line %d): cannot assign an integer expression to char variable '%s'\n",s->line,s->name); return 1; }
            v->value=value; v->initialized=1; break;
        case ST_SHOW_STRING: puts(s->string); break;
        case ST_SHOW_EXPR:
            if (!evaluate(s->expr,&value,&value_type)) return 1;
            if (value_type==PT_CHAR) printf("%c\n",(char)value); else printf("%ld\n",value);
            break;
        }
    }
    return 0;
}

static void dump_expr(Expr *e) {
    if (!e) return;
    switch (e->kind) {
        case EX_NUMBER: printf("NUMBER(%ld)", e->number); break;
        case EX_CHAR: printf("CHAR('%c')", (char)e->number); break;
        case EX_VARIABLE: printf("VARIABLE(%s)", e->name); break;
        case EX_BINARY:
            printf("BINARY(%c, ", e->op);
            dump_expr(e->left);
            printf(", ");
            dump_expr(e->right);
            printf(")");
            break;
    }
}

void pt_dump_ast(void) {
    if (!program_root) { puts("(empty program)"); return; }
    puts("PROGRAM");
    for (Stmt *s=program_root; s; s=s->next) {
        printf("  LINE %d: ", s->line);
        switch (s->kind) {
            case ST_DECL:
                printf("DECLARE %s %s\n", s->type == PT_INT ? "int" : "char", s->name);
                break;
            case ST_SET:
                printf("SET %s = ", s->name);
                dump_expr(s->expr);
                printf("\n");
                break;
            case ST_SHOW_EXPR:
                printf("SHOW ");
                dump_expr(s->expr);
                printf("\n");
                break;
            case ST_SHOW_STRING:
                printf("SHOW_STRING(\"%s\")\n", s->string);
                break;
        }
    }
}

void pt_dump_tokens(void) {
    int token;
    while ((token=yylex()) != 0) {
        switch (token) {
            case BEGIN_K: puts("BEGIN_K"); break;
            case END_K: puts("END_K"); break;
            case INT_K: puts("INT_K"); break;
            case CHAR_K: puts("CHAR_K"); break;
            case SET_K: puts("SET_K"); break;
            case TO_K: puts("TO_K"); break;
            case SHOW_K: puts("SHOW_K"); break;
            case NUMBER: printf("NUMBER(%ld)\n", yylval.number); break;
            case CHAR_LITERAL: printf("CHAR_LITERAL('%c')\n", yylval.character); break;
            case STRING_LITERAL: printf("STRING_LITERAL(\"%s\")\n", yylval.text); break;
            case NAME: printf("NAME(%s)\n", yylval.text); break;
            case DOT: puts("DOT"); break;
            case PLUS: puts("PLUS"); break;
            case MINUS: puts("MINUS"); break;
            case STAR: puts("STAR"); break;
            case SLASH: puts("SLASH"); break;
            case LPAREN: puts("LPAREN"); break;
            case RPAREN: puts("RPAREN"); break;
            case INVALID: puts("INVALID"); break;
            default: printf("TOKEN(%d)\n", token); break;
        }
    }
}
int main(int argc,char **argv) {
    if (argc>3) { fprintf(stderr,"Usage: %s [--tokens|--ast] [source.pt]\n",argv[0]); return 2; }
    const char *mode = NULL;
    const char *source = NULL;
    if (argc==2) source=argv[1];
    if (argc==3) { mode=argv[1]; source=argv[2]; }
    if (source) { yyin=fopen(source,"r"); if (!yyin) { perror(source); return 2; } }
    if (mode && strcmp(mode,"--tokens")==0) { pt_dump_tokens(); return 0; }
    if (yyparse()!=0) return 1;
    if (mode && strcmp(mode,"--ast")==0) { pt_dump_ast(); return 0; }
    if (mode) { fprintf(stderr,"Unknown mode: %s\n", mode); return 2; }
    return pt_run_program();
}
