#include "ir.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Base semitone offsets within an octave, indexed by (pitch - 'A'):
 * A=9, B=11, C=0, D=2, E=4, F=5, G=7 */
static const int BASE_SEMITONE[7] = {9, 11, 0, 2, 4, 5, 7};

/* Order of sharps and flats in standard major key signatures */
static const char SHARP_ORDER[7] = {'F', 'C', 'G', 'D', 'A', 'E', 'B'};
static const char FLAT_ORDER[7]  = {'B', 'E', 'A', 'D', 'G', 'C', 'F'};

typedef struct {
    char pitch;
    char accidental;
    int sf;
} KeyEntry;

static const KeyEntry MAJOR_KEYS[] = {
    {'C', '\0',  0},
    {'G', '\0',  1},
    {'D', '\0',  2},
    {'A', '\0',  3},
    {'E', '\0',  4},
    {'B', '\0',  5},
    {'F', '#',   6},
    {'C', '#',   7},
    {'F', '\0', -1},
    {'B', 'b',  -2},
    {'E', 'b',  -3},
    {'A', 'b',  -4},
    {'D', 'b',  -5},
    {'G', 'b',  -6},
    {'C', 'b',  -7},
};

void sheet_init(MusicSheet *sheet) {
    memset(sheet, 0, sizeof(*sheet));
    sheet->tempo = DEFAULT_TEMPO;
    sheet->key_pitch = 'C';
    sheet->key_accidental = '\0';
    sheet->key_sf = 0;
    sheet->key_valid = 1;
}

void sheet_free(MusicSheet *sheet) {
    free(sheet->events);
    sheet->events = NULL;
    sheet->count = 0;
    sheet->capacity = 0;
}

int sheet_set_key(MusicSheet *sheet, char pitch, char accidental) {
    char norm_acc = (accidental == 'n') ? '\0' : accidental;
    size_t n = sizeof(MAJOR_KEYS) / sizeof(MAJOR_KEYS[0]);

    sheet->key_pitch = pitch;
    sheet->key_accidental = accidental;

    for (size_t i = 0; i < n; i++) {
        if (MAJOR_KEYS[i].pitch == pitch && MAJOR_KEYS[i].accidental == norm_acc) {
            sheet->key_sf = MAJOR_KEYS[i].sf;
            sheet->key_valid = 1;
            return 0;
        }
    }

    sheet->key_sf = 0;
    sheet->key_valid = 0;
    return -1;
}

static int sheet_reserve(MusicSheet *sheet, size_t needed) {
    if (needed <= sheet->capacity) {
        return 0;
    }
    size_t new_cap = (sheet->capacity == 0) ? 64 : sheet->capacity * 2;
    while (new_cap < needed) {
        new_cap *= 2;
    }
    MusicEvent *next = (MusicEvent *)realloc(sheet->events, new_cap * sizeof(MusicEvent));
    if (!next) {
        fprintf(stderr, "Error: out of memory allocating music events\n");
        return -1;
    }
    sheet->events = next;
    sheet->capacity = new_cap;
    return 0;
}

int sheet_add_note(MusicSheet *sheet, int measure_index, int duration_units,
                   char pitch, char accidental, int octave,
                   int line, int column) {
    if (sheet_reserve(sheet, sheet->count + 1) != 0) {
        return -1;
    }
    MusicEvent *ev = &sheet->events[sheet->count++];
    memset(ev, 0, sizeof(*ev));
    ev->is_rest = 0;
    ev->measure_index = measure_index;
    ev->duration_units = duration_units;
    ev->pitch = pitch;
    ev->accidental = accidental;
    ev->octave = octave;
    ev->line = line;
    ev->column = column;
    ev->midi_note = -1;
    ev->frequency_hz = 0.0;
    return 0;
}

int sheet_add_rest(MusicSheet *sheet, int measure_index, int duration_units,
                   int line, int column) {
    if (sheet_reserve(sheet, sheet->count + 1) != 0) {
        return -1;
    }
    MusicEvent *ev = &sheet->events[sheet->count++];
    memset(ev, 0, sizeof(*ev));
    ev->is_rest = 1;
    ev->measure_index = measure_index;
    ev->duration_units = duration_units;
    ev->line = line;
    ev->column = column;
    ev->midi_note = -1;
    ev->frequency_hz = 0.0;
    return 0;
}

static void build_key_accidentals(int key_sf, int key_acc[7]) {
    for (int i = 0; i < 7; i++) {
        key_acc[i] = 0;
    }
    if (key_sf > 0) {
        for (int i = 0; i < key_sf && i < 7; i++) {
            key_acc[SHARP_ORDER[i] - 'A'] = 1;
        }
    } else if (key_sf < 0) {
        for (int i = 0; i < -key_sf && i < 7; i++) {
            key_acc[FLAT_ORDER[i] - 'A'] = -1;
        }
    }
}

static void reset_measure_accidentals(int measure_acc[7][12], const int key_acc[7]) {
    for (int p = 0; p < 7; p++) {
        for (int o = 0; o < 12; o++) {
            measure_acc[p][o] = key_acc[p];
        }
    }
}

int sheet_resolve(MusicSheet *sheet, int *semantic_errors) {
    int key_acc[7];
    int measure_acc[7][12];
    int current_measure = -1;
    int had_error = 0;

    build_key_accidentals(sheet->key_valid ? sheet->key_sf : 0, key_acc);

    for (size_t i = 0; i < sheet->count; i++) {
        MusicEvent *ev = &sheet->events[i];

        if (ev->measure_index != current_measure) {
            reset_measure_accidentals(measure_acc, key_acc);
            current_measure = ev->measure_index;
        }

        if (ev->is_rest) {
            ev->midi_note = -1;
            ev->frequency_hz = 0.0;
            continue;
        }

        int pidx = ev->pitch - 'A';
        if (pidx < 0 || pidx >= 7) {
            fprintf(stderr, "Semantic error at line %d, column %d: invalid pitch '%c'\n",
                    ev->line, ev->column, ev->pitch);
            if (semantic_errors) (*semantic_errors)++;
            had_error = 1;
            continue;
        }

        int acc = 0;
        if (ev->accidental == '#') {
            acc = 1;
            if (ev->octave >= 0 && ev->octave < 12) {
                measure_acc[pidx][ev->octave] = acc;
            }
        } else if (ev->accidental == 'b') {
            acc = -1;
            if (ev->octave >= 0 && ev->octave < 12) {
                measure_acc[pidx][ev->octave] = acc;
            }
        } else if (ev->accidental == 'n') {
            acc = 0;
            if (ev->octave >= 0 && ev->octave < 12) {
                measure_acc[pidx][ev->octave] = acc;
            }
        } else {
            acc = (ev->octave >= 0 && ev->octave < 12)
                      ? measure_acc[pidx][ev->octave]
                      : key_acc[pidx];
        }

        long long midi = ((long long)ev->octave + 1) * 12 + BASE_SEMITONE[pidx] + acc;
        if (midi < 0 || midi > 127) {
            char acc_str[2] = {ev->accidental, '\0'};
            fprintf(stderr,
                    "Semantic error at line %d, column %d: note '%c%s%d' is out of valid MIDI range (0-127, got %lld)\n",
                    ev->line, ev->column, ev->pitch, acc_str, ev->octave, midi);
            if (semantic_errors) (*semantic_errors)++;
            had_error = 1;
            continue;
        }

        ev->midi_note = (int)midi;
        ev->frequency_hz = 440.0 * pow(2.0, ((double)midi - 69.0) / 12.0);
    }

    return had_error ? -1 : 0;
}
