
%{
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "ir.h"
#include "midi.h"

extern int yylex(void);
extern FILE *yyin;
void yyerror(const char *s);

int lexer_quiet = 0;

static MusicSheet sheet;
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

static int has_ext_ci(const char *path, const char *ext) {
    size_t plen = strlen(path);
    size_t elen = strlen(ext);
    if (plen < elen) return 0;
    const char *tail = path + (plen - elen);
    for (size_t i = 0; i < elen; i++) {
        if (tolower((unsigned char)tail[i]) != tolower((unsigned char)ext[i])) {
            return 0;
        }
    }
    return 1;
}

static char *derive_wav_path(const char *input_path) {
    const char *last_slash = strrchr(input_path, '/');
    const char *last_dot = strrchr(input_path, '.');
    size_t stem_len = strlen(input_path);

    if (last_dot != NULL &&
        (last_slash == NULL || last_dot > last_slash) &&
        last_dot != input_path &&
        (last_slash == NULL || last_dot != last_slash + 1)) {
        stem_len = (size_t)(last_dot - input_path);
    }

    char *out = (char *)malloc(stem_len + 9);
    if (!out) return NULL;
    memcpy(out, input_path, stem_len);
    strcpy(out + stem_len, ".wav");

    if (strcmp(out, input_path) == 0) {
        memcpy(out, input_path, stem_len);
        strcpy(out + stem_len, ".out.wav");
    }
    return out;
}

static void print_usage(FILE *stream, const char *prog) {
    fprintf(stream,
            "Usage: %s [options] [input_file]\n"
            "\n"
            "Options:\n"
            "  -o <file>       Output file (.mid/.midi for MIDI; otherwise WAV)\n"
            "  --wav <file>    Write WAV audio output to <file>\n"
            "  --midi <file>   Write Standard MIDI output to <file>\n"
            "  --wave <type>   WAV waveform: piano (default), sine, triangle, square\n"
            "  -q, --quiet     Suppress lexer token output on stdout\n"
            "  -h, --help      Show this help message\n"
            "\n"
            "Behavior:\n"
            "  - With [input_file] and no output flag, writes <input_stem>.wav\n"
            "  - With stdin and no output flag, validates syntax and semantics only\n",
            prog);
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
          sheet.tempo = DEFAULT_TEMPO;
          sheet.has_tempo = 0;
      }
    | TEMPO integer
      {
          if ($2 <= 0) {
              fprintf(stderr,
                      "Semantic error at line %d, column %d: tempo must be positive (got %d)\n",
                      @2.first_line, @2.first_column, $2);
              semantic_errors++;
          } else {
              sheet.tempo = $2;
              sheet.has_tempo = 1;
          }
      }
    ;

key_signature:
    KEY pitch accidental // accidental opt.
    {
        if (sheet_set_key(&sheet, $2, $3) != 0) {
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
            sheet.time_num = time_num;
            sheet.time_den = time_den;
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
            if (sheet_add_note(&sheet, measure_count + 1, $1, $2, $3, $4,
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
            if (sheet_add_rest(&sheet, measure_count + 1, $1,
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

int main(int argc, char **argv) {
    const char *input_path = NULL;
    const char *wav_out = NULL;
    const char *midi_out = NULL;
    char *auto_wav = NULL;
    WaveformType wave = WAVE_PIANO;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            print_usage(stdout, argv[0]);
            return 0;
        } else if (strcmp(argv[i], "-q") == 0 || strcmp(argv[i], "--quiet") == 0) {
            lexer_quiet = 1;
        } else if (strcmp(argv[i], "-o") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: -o requires an output path\n");
                return 1;
            }
            const char *out = argv[++i];
            if (has_ext_ci(out, ".mid") || has_ext_ci(out, ".midi")) {
                midi_out = out;
            } else {
                wav_out = out;
            }
        } else if (strcmp(argv[i], "--wav") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --wav requires an output path\n");
                return 1;
            }
            wav_out = argv[++i];
        } else if (strcmp(argv[i], "--midi") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --midi requires an output path\n");
                return 1;
            }
            midi_out = argv[++i];
        } else if (strcmp(argv[i], "--wave") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "Error: --wave requires a waveform name\n");
                return 1;
            }
            const char *wname = argv[++i];
            if (parse_waveform(wname, &wave) != 0) {
                fprintf(stderr,
                        "Error: unknown waveform '%s' (expected piano, sine, triangle, or square)\n",
                        wname);
                return 1;
            }
        } else if (argv[i][0] == '-' && argv[i][1] != '\0') {
            fprintf(stderr, "Error: unknown option '%s'\n", argv[i]);
            print_usage(stderr, argv[0]);
            return 1;
        } else {
            if (input_path != NULL) {
                fprintf(stderr, "Error: multiple input files specified ('%s' and '%s')\n",
                        input_path, argv[i]);
                return 1;
            }
            input_path = argv[i];
        }
    }

    if (input_path != NULL && wav_out == NULL && midi_out == NULL) {
        auto_wav = derive_wav_path(input_path);
        if (!auto_wav) {
            fprintf(stderr, "Error: out of memory deriving output path\n");
            return 1;
        }
        wav_out = auto_wav;
    }

    FILE *in_fp = NULL;
    if (input_path != NULL) {
        in_fp = fopen(input_path, "r");
        if (!in_fp) {
            perror(input_path);
            free(auto_wav);
            return 1;
        }
        yyin = in_fp;
    }

    sheet_init(&sheet);
    int parse_result = yyparse();

    if (in_fp != NULL) {
        fclose(in_fp);
    }

    if (parse_result == 0) {
        sheet_resolve(&sheet, &semantic_errors);
    }

    if (parse_result != 0 || semantic_errors > 0) {
        sheet_free(&sheet);
        free(auto_wav);
        return 1;
    }

    int status = 0;
    if (wav_out != NULL) {
        double duration_sec = 0.0;
        if (write_wav(&sheet, wav_out, wave, &duration_sec) != 0) {
            status = 1;
        } else {
            fprintf(stderr, "Wrote WAV: %s (%.2f s, %d BPM, wave=%s)\n",
                    wav_out, duration_sec, sheet.tempo, waveform_name(wave));
        }
    }

    if (midi_out != NULL && status == 0) {
        if (write_midi(&sheet, midi_out) != 0) {
            status = 1;
        } else {
            fprintf(stderr, "Wrote MIDI: %s (%d BPM, %d/%d)\n",
                    midi_out, sheet.tempo, sheet.time_num, sheet.time_den);
        }
    }

    sheet_free(&sheet);
    free(auto_wav);
    return status;
}
