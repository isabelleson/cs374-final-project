#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "ir.h"
#include "midi.h"
#include "parser.h"

int lexer_quiet = 0;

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
    }

    MusicSheet sheet;
    int parse_status = parse_music_sheet(in_fp, &sheet);

    if (in_fp != NULL) {
        fclose(in_fp);
    }

    if (parse_status != 0) {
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
