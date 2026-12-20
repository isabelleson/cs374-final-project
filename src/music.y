%{
#include <stdio.h>
#include <stdlib.h>

#include "ir.h"
#include "parser.h"

extern int yylex(void);
extern FILE *yyin;
void yyerror(const char *s);

static MusicSheet *active_sheet = NULL;
static int time_num = 0;
static int time_den = 0;
static int time_sig_valid = 0;
static int expected_measure_units = 0; /* measured in 16th-note units */
static int measure_count = 0;
static int semantic_errors = 0;

static int is_valid_duration(int d) {
    return d == 1 || d == 2 || d == 4 || d == 8 || d == 16;
}

static int duration_to_units(int d) {
    return 16 / d;
}

static int gcd(int a, int b) {
    while (b != 0) {
        int t = a % b;
        a = b;
        b = t;
    }
    return a;
}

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

%type <number> integer duration octave note rest event event_list
%type <pitch> pitch accidental

%%

/* Music sheet */
sheet:
    tempo key_signature time_signature measure_list DOUBLE_BAR // tempo can be optional
    ;

/* Header */
tempo:
      /* nothing */
      {
          active_sheet->tempo = DEFAULT_TEMPO;
          active_sheet->has_tempo = 0;
      }
    | TEMPO integer
      {
          if ($2 <= 0) {
              fprintf(stderr,
                      "Semantic error at line %d, column %d: tempo must be positive (got %d)\n",
                      @2.first_line, @2.first_column, $2);
              semantic_errors++;
          } else {
              active_sheet->tempo = $2;
              active_sheet->has_tempo = 1;
          }
      }
    ;

key_signature:
    KEY pitch accidental // accidental opt.
    {
        if (sheet_set_key(active_sheet, $2, $3) != 0) {
            char acc_str[2] = {$3, '\0'};
            fprintf(stderr,
                    "Semantic error at line %d, column %d: unsupported key signature '%c%s' (expected C, G, D, A, E, B, F#, C#, F, Bb, Eb, Ab, Db, Gb, or Cb)\n",
                    @2.first_line, @2.first_column, $2, acc_str);
            semantic_errors++;
        }
    }
    ;

time_signature:
    TIME integer '/' integer
    {
        time_num = $2;
        time_den = $4;
        time_sig_valid = 1;

        if (time_num <= 0) {
            fprintf(stderr,
                    "Semantic error at line %d, column %d: time signature numerator must be positive (got %d)\n",
                    @2.first_line, @2.first_column, time_num);
            semantic_errors++;
            time_sig_valid = 0;
        }
        if (!is_valid_duration(time_den)) {
            fprintf(stderr,
                    "Semantic error at line %d, column %d: invalid time signature denominator '%d' (expected 1, 2, 4, 8, or 16)\n",
                    @4.first_line, @4.first_column, time_den);
            semantic_errors++;
            time_sig_valid = 0;
        }
        if (time_sig_valid) {
            expected_measure_units = time_num * duration_to_units(time_den);
            active_sheet->time_num = time_num;
            active_sheet->time_den = time_den;
        }
    }
    ;

/* Measures */
measure_list:
      '|' measure
    | measure_list '|' measure
    ;

measure:
    event_list
    {
        measure_count++;
        if (time_sig_valid && $1 >= 0 && $1 != expected_measure_units) {
            int g = gcd($1, 16);
            int actual_num = $1 / g;
            int actual_den = 16 / g;
            double actual_beats = (double)$1 / (16.0 / time_den);
            fprintf(stderr,
                    "Semantic error at line %d, column %d (measure %d): measure duration is %d/%d (%g %s), expected %d/%d (%d %s)\n",
                    @$.first_line, @$.first_column, measure_count,
                    actual_num, actual_den,
                    actual_beats, actual_beats == 1.0 ? "beat" : "beats",
                    time_num, time_den,
                    time_num, time_num == 1 ? "beat" : "beats");
            semantic_errors++;
        }
    }
    ;

event_list:
      event
      { $$ = $1; }
    | event_list event
      {
          if ($1 < 0 || $2 < 0) {
              $$ = -1;
          } else {
              $$ = $1 + $2;
          }
      }
    ;

event:
      note { $$ = $1; }
    | rest { $$ = $1; }
    ;

/* Notes and rests */
note:
    duration pitch accidental octave //accidental opt.
    {
        if ($1 > 0) {
            if (sheet_add_note(active_sheet, measure_count + 1, $1, $2, $3, $4,
                               @2.first_line, @2.first_column) != 0) {
                semantic_errors++;
            }
        }
        $$ = $1;
    }
    ;

rest:
    duration REST
    {
        if ($1 > 0) {
            if (sheet_add_rest(active_sheet, measure_count + 1, $1,
                               @1.first_line, @1.first_column) != 0) {
                semantic_errors++;
            }
        }
        $$ = $1;
    }
    ;

duration:
    NUM
    {
        if (!is_valid_duration($1)) {
            fprintf(stderr,
                    "Semantic error at line %d, column %d: invalid duration '%d' (expected 1, 2, 4, 8, or 16)\n",
                    @1.first_line, @1.first_column, $1);
            semantic_errors++;
            $$ = -1;
        } else {
            $$ = duration_to_units($1);
        }
    }
    ;

pitch:
    PITCH { $$ = $1; }
    ;

octave:
    NUM { $$ = $1; }
    ;

accidental:
      /* nothing */ { $$ = '\0'; }
    | '#'           { $$ = '#'; }
    | 'b'           { $$ = 'b'; }
    | 'n'           { $$ = 'n'; }
    ;

/* Numbers */
integer:
    NUM { $$ = $1; }
    ;

%%

void yyerror(const char *s) {
    fprintf(stderr, "Error at line %d, column %d: %s\n",
            yylloc.first_line, yylloc.first_column, s);
}

int parse_music_sheet(FILE *in, MusicSheet *out_sheet) {
    time_num = 0;
    time_den = 0;
    time_sig_valid = 0;
    expected_measure_units = 0;
    measure_count = 0;
    semantic_errors = 0;

    active_sheet = out_sheet;
    sheet_init(active_sheet);
    yyin = (in != NULL) ? in : stdin;

    int parse_result = yyparse();
    if (parse_result == 0) {
        sheet_resolve(active_sheet, &semantic_errors);
    }

    return (parse_result != 0 || semantic_errors > 0) ? 1 : 0;
}
