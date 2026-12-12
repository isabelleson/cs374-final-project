
%{
#include <stdio.h>
#include <stdlib.h>

extern int yylex(void);
void yyerror(const char *s);

%}

%define parse.error detailed

%locations

%union {
    int number;
    char pitch;
}

%token KEY TIME TEMPO DOUBLE_BAR REST
%token <number> NUM
%token <pitch> PITCH

%type <number> integer

%%

/* Music sheet */
sheet:
    tempo key_signature time_signature measure_list DOUBLE_BAR // tempo can be optional
    ;

/* Header */
tempo:
      /* nothing */
    | TEMPO integer
    ;

key_signature:
    KEY pitch accidental // accidental opt.
    ;

time_signature:
    TIME integer '/' integer
    ;

/* Measures */
measure_list:
      '|' measure
    | measure_list '|' measure
    ;

measure:
    event_list
    ;

event_list:
      event
    | event_list event
    ;

event:
      note
    | rest
    ;

/* Notes and rests */
note:
    duration pitch accidental octave //accidental opt.
    ;

rest:
    duration REST
    ;

duration:
    NUM
    ;

pitch:
    PITCH
    ;

octave:
    NUM
    ;

accidental:
      /* nothing */
    | '#'
    | 'b'
    | 'n'
    ;

/* Numbers */
integer:
    NUM
    ;

%%

void yyerror(const char *s) {
    fprintf(stderr, "Error at line %d, column %d: %s\n",
            yylloc.first_line, yylloc.first_column, s);
}

int main(void) {
    return yyparse();
}
