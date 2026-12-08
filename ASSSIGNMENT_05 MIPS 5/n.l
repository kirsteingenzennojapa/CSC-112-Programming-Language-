%{
//Scanner or tokenizer
//Definitions Section
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
%}


%%
[a-z]+		{	
			//#1
			printf("Recognized integers: %s\n", yytext);
			
			//#2
			if(strcmp(yytext, "int")==0){
				printf("Recognized Keyword: %s\n", yytext);
			}else{
				if (strcmp(yytext, "char")==0){
				printf("Recognized Keyword: %s\n", yytext);
				}
			}
		}

[0-9]+		{
			printf("Recognized integers: %s\n", yytext);
			
		}

[\t]		{
			; /* skip whitespace */
		}

[-+*/]	 	{
			printf("OPERATOR: %s\n", yytext);
		}

.		{
			printf("Unexpected Character %s\n", yytext);
		}
%%

//C Section
int yywrap(void) {
    return 1;
}

int main(void) {
    yylex();      // run the lexical analyzer
    return 0;
}
