#ifndef MUSIC_MIDI_H
#define MUSIC_MIDI_H

#include "ir.h"

#define MIDI_PPQ 480
#define MIDI_TICKS_PER_16TH (MIDI_PPQ / 4)

int write_midi(const MusicSheet *sheet, const char *output_path);

#endif /* MUSIC_MIDI_H */
