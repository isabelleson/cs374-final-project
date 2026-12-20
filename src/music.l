
%{
#include <stdio.h>
#include <stdlib.h>
#include "music.tab.h"

extern int lexer_quiet;

#define LEX_ECHO(...) do { if (!lexer_quiet) printf(__VA_ARGS__); } while (0)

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

"tempo"     { LEX_ECHO("TEMPO"); return TEMPO; }
"key"       { LEX_ECHO("KEY"); return KEY; }
"time"      { LEX_ECHO("TIME"); return TIME; }

[0-9]+      { LEX_ECHO("%s", yytext); yylval.number = atoi(yytext); return NUM; }

"r"         { LEX_ECHO("REST"); return REST; }
[A-G]       { LEX_ECHO("%s", yytext); yylval.pitch = yytext[0]; return PITCH; }

"#"         { LEX_ECHO("SHARP"); return '#'; }
"b"         { LEX_ECHO("FLAT"); return 'b'; }
"n"         { LEX_ECHO("NATURAL"); return 'n'; }

"||"        { LEX_ECHO("DOUBLE_BAR\n"); return DOUBLE_BAR; }
"|"         { LEX_ECHO("BAR"); return '|'; }

"/"         { LEX_ECHO("/"); return '/'; }

\r          { /* ignore carriage returns */ }

\n          { LEX_ECHO("\n"); yycolumn = 1; /* Reset column on newline */ }

[ ]         { LEX_ECHO(" "); }

[\t]+       { /* skip whitespace */ }

.           { fprintf(stderr, "unexpected character: %s\n", yytext); exit(1); }

%%
