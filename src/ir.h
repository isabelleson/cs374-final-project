#ifndef MUSIC_IR_H
#define MUSIC_IR_H

#include <stddef.h>

#define DEFAULT_TEMPO 120

typedef struct {
    int is_rest;
    int measure_index;   /* 1-based measure number */
    int duration_units;  /* in 16th-note units: 1, 2, 4, 8, or 16 */
    char pitch;          /* 'A'..'G' (0 for rest) */
    char accidental;     /* '\0', '#', 'b', 'n' */
    int octave;          /* scientific octave number */
    int line;
    int column;

    /* Populated by sheet_resolve() */
    int midi_note;       /* 0..127 (-1 for rest) */
    double frequency_hz; /* 0.0 for rest */
} MusicEvent;

typedef struct {
    int tempo;           /* BPM (quarter notes per minute), defaults to 120 */
    int has_tempo;
    char key_pitch;      /* 'A'..'G' */
    char key_accidental; /* '\0', '#', 'b', 'n' */
    int key_sf;          /* -7..+7 (negative = flats, positive = sharps) */
    int key_valid;
    int time_num;
    int time_den;

    MusicEvent *events;
    size_t count;
    size_t capacity;
} MusicSheet;

void sheet_init(MusicSheet *sheet);
void sheet_free(MusicSheet *sheet);
int sheet_set_key(MusicSheet *sheet, char pitch, char accidental);
int sheet_add_note(MusicSheet *sheet, int measure_index, int duration_units,
                   char pitch, char accidental, int octave,
                   int line, int column);
int sheet_add_rest(MusicSheet *sheet, int measure_index, int duration_units,
                   int line, int column);
int sheet_resolve(MusicSheet *sheet, int *semantic_errors);

#endif /* MUSIC_IR_H */
