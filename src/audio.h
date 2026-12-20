#ifndef MUSIC_AUDIO_H
#define MUSIC_AUDIO_H

#include "ir.h"

#define WAV_SAMPLE_RATE 44100

typedef enum {
    WAVE_PIANO = 0,
    WAVE_SINE,
    WAVE_TRIANGLE,
    WAVE_SQUARE
} WaveformType;

int parse_waveform(const char *name, WaveformType *out);
const char *waveform_name(WaveformType wave);
int write_wav(const MusicSheet *sheet, const char *output_path,
              WaveformType wave, double *out_duration_sec);

#endif /* MUSIC_AUDIO_H */
