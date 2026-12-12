/* deffing the lexer for the final*/
%%
[0-4](r|[a-g][1-8](#|b)?)  printf("NOTE: %s\n", yytext);
[1-9]\\[1-9]                     printf("time signiture: %s\n",   yytext);
[a-g](#|b)?                         printf("key signiture: %s\n",   yytext);
[0-9]{3}                               printf("tempo: %s\n",   yytext);
[a-z]+                              printf("WORD: %s\n",   yytext);
\|\|                                printf("end of piece: %s\n",   yytext);
\|                                  printf("end of measure: %s\n",   yytext);
.                   /* ignore everything else */
%%
int main() { return yylex(); }