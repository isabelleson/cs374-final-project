
%{
#include <stdio.h>
#include <stdlib.h>

int yylex(void);

void yyerror(const char *message) {
    fprintf(stderr, "error: %s\n", message);
}

%}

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
key_signature:
    KEY pitch accidental // accidental opt.
    ;

time_signature:
    TIME integer '/' integer
    ;

tempo:
      /* nothing */
    | TEMPO integer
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

int main(void) {
    return yyparse();
}
