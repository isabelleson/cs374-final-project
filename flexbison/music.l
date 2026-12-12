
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

"tempo"     { return TEMPO; }
"key"       { return KEY; }
"time"      { return TIME; }

[0-9]+      { yylval.number = atoi(yytext); return NUM; }

"r"         { return REST; }
[A-G]       { yylval.pitch = yytext[0]; return PITCH; }

"#"         { return '#'; }
"b"         { return 'b'; }
"n"         { return 'n'; }

"||"        { return DOUBLE_BAR; }
"|"         { return '|'; }

"/"         { return '/'; }

\n          { yycolumn = 1; /* Reset column on newline */ }

[ \t]+      { /* skip whitespace */ }

.           { fprintf(stderr, "unexpected character: %s\n", yytext); exit(1); }

%%
