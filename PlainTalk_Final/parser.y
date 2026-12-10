%{
#include "plaintalk.h"
#include <stdlib.h>
#include <string.h>
void yyerror(const char *message);
%}

%locations
%code requires {
#include "plaintalk.h"
}
%union {
    long number;
    char character;
    char *text;
    Expr *expr;
    Stmt *stmt;
}
%token BEGIN_K END_K INT_K CHAR_K SET_K TO_K SHOW_K
%token DOT PLUS MINUS STAR SLASH LPAREN RPAREN
%token <number> NUMBER
%token <character> CHAR_LITERAL
%token <text> NAME STRING_LITERAL
%token INVALID
%type <stmt> statement statement_list
%type <expr> expression term factor
%start program

%%
program
    : BEGIN_K statement_list END_K { pt_set_program($2); }
    ;

statement_list
    : /* empty */                  { $$ = NULL; }
    | statement_list statement     { $$ = pt_append($1, $2); }
    ;

statement
    : INT_K NAME DOT               { $$ = pt_declaration(PT_INT, $2, @1.first_line); }
    | CHAR_K NAME DOT              { $$ = pt_declaration(PT_CHAR, $2, @1.first_line); }
    | SET_K NAME TO_K expression DOT
                                   { $$ = pt_assignment($2, $4, @1.first_line); }
    | SHOW_K expression DOT        { $$ = pt_show_expr($2, @1.first_line); }
    | SHOW_K STRING_LITERAL DOT    { $$ = pt_show_string($2, @1.first_line); }
    ;

expression
    : expression PLUS term         { $$ = pt_binary('+', $1, $3, @2.first_line); }
    | expression MINUS term        { $$ = pt_binary('-', $1, $3, @2.first_line); }
    | term                         { $$ = $1; }
    ;

term
    : term STAR factor             { $$ = pt_binary('*', $1, $3, @2.first_line); }
    | term SLASH factor            { $$ = pt_binary('/', $1, $3, @2.first_line); }
    | factor                       { $$ = $1; }
    ;

factor
    : NUMBER                       { $$ = pt_number($1, @1.first_line); }
    | NAME                         { $$ = pt_variable($1, @1.first_line); }
    | CHAR_LITERAL                 { $$ = pt_character($1, @1.first_line); }
    | LPAREN expression RPAREN     { $$ = $2; }
    ;
%%

void yyerror(const char *message)
{
    pt_error_at(yylloc.first_line, message);
}
