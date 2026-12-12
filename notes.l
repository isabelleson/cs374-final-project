/* deffing the lexer for the final*/
%%
[0-4]((r)|([a-g][1-8](#|b|nat)?) )  printf("NOTE: %s\n", yytext);
[a-z]+                              printf("WORD: %s\n",   yytext);
\d \\ \d                            printf("time signiture: %s\n",   yytext);
[a-g](#|b)?                         printf("key signiture: %s\n",   yytext);
\d{3}                               printf("tempo: %s\n",   yytext);
.                                   /* ignore everything else */
%%
int main() { return yylex(); }