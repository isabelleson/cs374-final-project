
%{
#include <stdio.h>
#include <stdlib.h>
#include "music.tab.h"
%}

%option noyywrap noinput nounput

%%

"tempo"     { return TEMPO; }
"key"       { return KEY; }
"time"      { return TIME; }

[0-9]+      { yylval.number = atoi(yytext); return NUM; }

"r"         { return REST; }
[A-G]       { yylval.pitch = yytext[0]; return PITCH; }

"#"         { return '#'; }
"b"         { return 'b'; }
"n"       { return 'n'; }

"||"        { return DOUBLE_BAR; }
"|"         { return '|'; }

"/"         { return '/'; }

[ \t\n]+    { /* skip whitespace */ }

.           { fprintf(stderr, "unexpected character: %s\n", yytext); exit(1); }

%%
