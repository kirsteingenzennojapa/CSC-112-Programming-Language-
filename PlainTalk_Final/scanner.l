%{
#include "parser.tab.h"
#include "plaintalk.h"
#include <stdlib.h>
#include <string.h>
#define YY_USER_ACTION do { yylloc.first_line = yylineno; yylloc.last_line = yylineno; } while (0);
%}
%option noyywrap yylineno
DIGIT   [0-9]
LETTER  [A-Za-z]
ID      {LETTER}({LETTER}|{DIGIT})*
%%
[ \t\r]+                  ;
\n                        ;
"begin"                   return BEGIN_K;
"end"                     return END_K;
"int"                     return INT_K;
"char"                    return CHAR_K;
"set"                     return SET_K;
"to"                      return TO_K;
"show"                    return SHOW_K;
{DIGIT}+                  { yylval.number = strtol(yytext, NULL, 10); return NUMBER; }
'[^'\n]'                 { yylval.character = yytext[1]; return CHAR_LITERAL; }
\"[^\"\n]*\"            { size_t n = (size_t)yyleng - 2; yylval.text = (char *)malloc(n + 1); if (!yylval.text) exit(2); memcpy(yylval.text, yytext + 1, n); yylval.text[n] = '\0'; return STRING_LITERAL; }
{ID}                      { yylval.text = strdup(yytext); if (!yylval.text) exit(2); return NAME; }
"."                      return DOT;
"+"                      return PLUS;
"-"                      return MINUS;
"*"                      return STAR;
"/"                      return SLASH;
"("                      return LPAREN;
")"                      return RPAREN;
.                         { fprintf(stderr, "Lexical error (line %d): illegal character '%s'\n", yylineno, yytext); return INVALID; }
%%
