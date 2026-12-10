#include "parser.tab.h"
#include "plaintalk.h"
#include <stdarg.h>
#include <stdint.h>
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
static int run_program(int emit_output) {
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
        case ST_SHOW_STRING: if (emit_output) puts(s->string); break;
        case ST_SHOW_EXPR:
            if (!evaluate(s->expr,&value,&value_type)) return 1;
            if (emit_output) {
                if (value_type==PT_CHAR) printf("%c\n",(char)value); else printf("%ld\n",value);
            }
            break;
        }
    }
    return 0;
}

int pt_run_program(void) { return run_program(1); }

#define MIPS_TEMP_FIRST 5
#define MIPS_TEMP_LAST 25
#define MIPS_MAX_VARIABLES 256

static FILE *mips_output;
static int mips_offsets[MIPS_MAX_VARIABLES];
static int mips_next_register;
static int mips_error;

static void emit_mips(const char *format, ...) {
    va_list args;
    va_start(args, format);
    if (vfprintf(mips_output, format, args) < 0) mips_error = 1;
    va_end(args);
}

static int allocate_mips_register(void) {
    if (mips_next_register > MIPS_TEMP_LAST) {
        mips_error = 1;
        return 0;
    }
    return mips_next_register++;
}

static void emit_mips_constant(int target, long value) {
    uint64_t bits = (uint64_t)(int64_t)value;
    if (value >= -32768 && value <= 32767) {
        emit_mips("daddiu r%d,r0,%ld\n", target, value);
        return;
    }

    int shift = 48;
    while (shift > 0 && ((bits >> shift) & UINT64_C(0xffff)) == 0) shift -= 16;
    emit_mips("ori r%d,r0,%llu\n", target,
              (unsigned long long)((bits >> shift) & UINT64_C(0xffff)));
    for (shift -= 16; shift >= 0; shift -= 16) {
        emit_mips("dsll r%d,r%d,16\n", target, target);
        emit_mips("ori r%d,r%d,%llu\n", target, target,
                  (unsigned long long)((bits >> shift) & UINT64_C(0xffff)));
    }
}

static int compile_expression(Expr *expression, PTType *type) {
    int left, right;
    PTType left_type, right_type;
    Variable *variable;

    switch (expression->kind) {
    case EX_NUMBER:
    case EX_CHAR:
        *type = expression->kind == EX_CHAR ? PT_CHAR : PT_INT;
        left = allocate_mips_register();
        emit_mips_constant(left, expression->number);
        return left;
    case EX_VARIABLE:
        variable = find_variable(expression->name);
        if (!variable) {
            fprintf(stderr, "MIPS64 translation error: unknown variable '%s'\n", expression->name);
            mips_error = 1;
            return 0;
        }
        {
            int index = (int)(variable - variables);
            left = allocate_mips_register();
            emit_mips("%s r%d,%d(r28)\n",
                      variable->type == PT_CHAR ? "lbu" : "ld",
                      left, mips_offsets[index]);
            *type = variable->type;
            return left;
        }
    case EX_BINARY:
        left = compile_expression(expression->left, &left_type);
        right = compile_expression(expression->right, &right_type);
        (void)left_type;
        (void)right_type;
        *type = PT_INT;
        if (expression->op == '+') {
            emit_mips("daddu r%d,r%d,r%d\n", left, left, right);
        } else if (expression->op == '-') {
            emit_mips("dsubu r%d,r%d,r%d\n", left, left, right);
        } else if (expression->op == '*') {
            emit_mips("dmult r%d,r%d\nmflo r%d\n", left, right, left);
        } else if (expression->op == '/') {
            emit_mips("ddiv r%d,r%d\nmflo r%d\n", left, right, left);
        } else {
            fprintf(stderr, "MIPS64 translation error: unsupported arithmetic operator '%c'\n",
                    expression->op);
            mips_error = 1;
        }
        mips_next_register = left + 1;
        return left;
    }
    mips_error = 1;
    return 0;
}

static void emit_syscall(int service) {
    emit_mips("daddiu r2,r0,%d\nsyscall\n", service);
}

static void emit_newline(void) {
    emit_mips("daddiu r4,r0,10\n");
    emit_syscall(11);
}

static void emit_string(const char *text) {
    const unsigned char *byte = (const unsigned char *)text;
    for (; *byte; byte++) {
        emit_mips("daddiu r4,r0,%u\n", (unsigned int)*byte);
        emit_syscall(11);
    }
    emit_newline();
}

static void emit_mips_program(void) {
    int offset = 0;
    emit_mips(".data 0x10010000\n");
    for (int i = 0; i < variable_count; i++) {
        if (variables[i].type == PT_INT) {
            offset = (offset + 7) & ~7;
            mips_offsets[i] = offset;
            emit_mips(".align 3\n%s: .dword 0\n", variables[i].name);
            offset += 8;
        } else {
            mips_offsets[i] = offset++;
            emit_mips("%s: .byte 0\n", variables[i].name);
        }
    }
    emit_mips(".code\nlui r28,4097\n");

    for (Stmt *statement = program_root; statement && !mips_error; statement = statement->next) {
        int reg;
        PTType type;
        Variable *variable;
        switch (statement->kind) {
        case ST_DECL:
            break;
        case ST_SET:
            variable = find_variable(statement->name);
            if (!variable) {
                fprintf(stderr, "MIPS64 translation error: unknown variable '%s'\n", statement->name);
                mips_error = 1;
                break;
            }
            mips_next_register = MIPS_TEMP_FIRST;
            reg = compile_expression(statement->expr, &type);
            if (mips_error) break;
            if (variable->type == PT_CHAR && type != PT_CHAR) {
                fprintf(stderr, "MIPS64 translation error: integer expression assigned to char '%s'\n",
                        statement->name);
                mips_error = 1;
                break;
            }
            emit_mips("%s r%d,%d(r28)\n",
                      variable->type == PT_CHAR ? "sb" : "sd",
                      reg, mips_offsets[(int)(variable - variables)]);
            break;
        case ST_SHOW_EXPR:
            mips_next_register = MIPS_TEMP_FIRST;
            reg = compile_expression(statement->expr, &type);
            if (mips_error) break;
            emit_mips("daddu r4,r%d,r0\n", reg);
            emit_syscall(type == PT_CHAR ? 11 : 1);
            emit_newline();
            break;
        case ST_SHOW_STRING:
            emit_string(statement->string);
            break;
        }
    }
    if (!mips_error) emit_syscall(10);
}

int pt_compile_mips64(void) {
    if (run_program(0) != 0) return 1;

    mips_output = tmpfile();
    if (!mips_output) {
        fprintf(stderr, "MIPS64 translation error: could not create temporary output\n");
        return 1;
    }
    mips_error = 0;
    memset(mips_offsets, 0, sizeof mips_offsets);
    emit_mips_program();
    if (fflush(mips_output) != 0) mips_error = 1;

    if (!mips_error) {
        rewind(mips_output);
        char buffer[4096];
        size_t count;
        while ((count = fread(buffer, 1, sizeof buffer, mips_output)) > 0) {
            if (fwrite(buffer, 1, count, stdout) != count) {
                mips_error = 1;
                break;
            }
        }
        if (ferror(mips_output)) mips_error = 1;
    }
    fclose(mips_output);
    mips_output = NULL;

    if (mips_error) {
        fprintf(stderr, "MIPS64 translation error: expression exceeds the supported register or output limit\n");
        return 1;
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
    if (argc>3) { fprintf(stderr,"Usage: %s [--tokens|--ast|--mips] [source.pt]\n",argv[0]); return 2; }
    const char *mode = NULL;
    const char *source = NULL;
    if (argc==2) source=argv[1];
    if (argc==3) { mode=argv[1]; source=argv[2]; }
    if (source) { yyin=fopen(source,"r"); if (!yyin) { perror(source); return 2; } }
    if (mode && strcmp(mode,"--tokens")==0) { pt_dump_tokens(); return 0; }
    if (yyparse()!=0) return 1;
    if (mode && strcmp(mode,"--ast")==0) { pt_dump_ast(); return 0; }
    if (mode && strcmp(mode,"--mips")==0) return pt_compile_mips64();
    if (mode) { fprintf(stderr,"Unknown mode: %s\n", mode); return 2; }
    return pt_run_program();
}
