%code requires {
    #include "ast.h"
}

%{
#include <stdio.h>
#include <stdlib.h>
#include "ast.h"

extern int yylex(void);
void yyerror(const char *s);

static ASTNode *root = NULL;

%}

%define parse.error detailed

%locations

%union {
    int number;
    char pitch;
    ASTNode *node;
}

%token KEY TIME TEMPO DOUBLE_BAR REST
%token <number> NUM
%token <pitch> PITCH


%type <number> integer duration octave


%type <pitch> pitch accidental


%type <node> tempo key_signature time_signature
%type <node> measure_list measure
%type <node> event_list event note rest

%destructor { freeAST($$); } <node>

%%

/* Music sheet */
sheet:
    tempo key_signature time_signature measure_list DOUBLE_BAR // tempo can be optional
    {
        root = createNode(NODE_SHEET);

        root->child = $1;

        $1->sibling = $2;
        $2->sibling = $3;
        $3->sibling = $4;
    }
    ;

/* Header */
tempo:
      %empty
      {
          $$ = createNode(NODE_TEMPO);
          $$->tempo = 120;
      }
    | TEMPO integer
      {
          $$ = createNode(NODE_TEMPO);
          $$->tempo = $2;
      }
    ;

key_signature:
    KEY pitch accidental
    {
        $$ = createNode(NODE_KEY);

        $$->pitch = $2;
        $$->accidental = $3;
    }
    ;

time_signature:
    TIME integer '/' integer
    {
        $$ = createNode(NODE_TIME);

        $$->numerator = $2;
        $$->denominator = $4;
    }
    ;

/* Measures */
measure_list:
      '|' measure
      {
          $$ = $2;
      }
    | '|' measure measure_list
      {
          $$ = $2;
          $$->sibling = $3;
      }
    ;
    ;

measure:
    event_list
    {
        $$ = createNode(NODE_MEASURE);

        $$->child = $1;
    }
    ;

event_list:
      event
      {
          $$ = $1;
      }
    | event event_list
      {
          $$ = $1;
          $$->sibling = $2;
      }
    ;

event:
      note
    | rest
    ;

/* Notes and rests */
note:
    duration pitch accidental octave
    {
        $$ = createNode(NODE_NOTE);

        $$->duration = $1;
        $$->pitch = $2;
        $$->accidental = $3;
        $$->octave = $4;
    }
    ;

rest:
    duration REST
    {
        $$ = createNode(NODE_REST);

        $$->duration = $1;
    }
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
      %empty { $$ = '\0'; }
    | '#'    { $$ = '#'; }
    | 'b'    { $$ = 'b'; }
    | 'n'    { $$ = 'n'; }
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

    int status = yyparse();

    if (status == 0) {
        printAST(root, 0);
    }

    freeAST(root);

    return status;
}
