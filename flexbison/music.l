
%{
#include <stdio.h>
#include <stdlib.h>
#include "music.tab.h"

/* Track column position across lines */
int yycolumn = 1;

/* Runs before every token action */
#define YY_USER_ACTION \
    yylloc.first_line = yylloc.last_line = yylineno; \
    yylloc.first_column = yycolumn; \
    yylloc.last_column = yycolumn + yyleng - 1; \
    yycolumn += yyleng;

%}

%option noyywrap noinput nounput yylineno

%%

"tempo"     { printf("TEMPO"); return TEMPO; }
"key"       { printf("KEY"); return KEY; }
"time"      { printf("TIME"); return TIME; }

[0-9]+      { printf("%s", yytext); yylval.number = atoi(yytext); return NUM; }

"r"         { printf("REST"); return REST; }
[A-G]       { printf("%s", yytext); yylval.pitch = yytext[0]; return PITCH; }

"#"         { printf("SHARP"); return '#'; }
"b"         { printf("FLAT"); return 'b'; }
"n"         { printf("NATURAL"); return 'n'; }

"||"        { printf("DOUBLE_BAR\n"); return DOUBLE_BAR; }
"|"         { printf("BAR"); return '|'; }

"/"         { printf("/"); return '/'; }

\n          { printf("\n"); yycolumn = 1; /* Reset column on newline */ }

[ ]         { printf(" "); }

[\t]+       { /* skip whitespace */ }

.           { fprintf(stderr, "unexpected character: %s\n", yytext); exit(1); }

%%
