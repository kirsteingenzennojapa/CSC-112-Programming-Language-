#ifndef PLAINTALK_H
#define PLAINTALK_H
#include <stdio.h>

typedef enum { PT_INT, PT_CHAR } PTType;
typedef enum { EX_NUMBER, EX_CHAR, EX_VARIABLE, EX_BINARY } ExprKind;
typedef struct Expr {
    ExprKind kind;
    int line;
    long number;
    char *name;
    char op;
    struct Expr *left, *right;
} Expr;
typedef enum { ST_DECL, ST_SET, ST_SHOW_EXPR, ST_SHOW_STRING } StmtKind;
typedef struct Stmt {
    StmtKind kind;
    int line;
    PTType type;
    char *name;
    char *string;
    Expr *expr;
    struct Stmt *next;
} Stmt;

Expr *pt_number(long value, int line);
Expr *pt_character(char value, int line);
Expr *pt_variable(char *name, int line);
Expr *pt_binary(char op, Expr *left, Expr *right, int line);
Stmt *pt_declaration(PTType type, char *name, int line);
Stmt *pt_assignment(char *name, Expr *expr, int line);
Stmt *pt_show_expr(Expr *expr, int line);
Stmt *pt_show_string(char *value, int line);
Stmt *pt_append(Stmt *list, Stmt *item);
void pt_set_program(Stmt *program);
int pt_run_program(void);
int pt_compile_mips64(void);
void pt_error_at(int line, const char *message);
void pt_dump_tokens(void);
void pt_dump_ast(void);
extern int yylineno;
extern FILE *yyin;
int yylex(void);
int yyparse(void);
#endif
