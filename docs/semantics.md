# Semantics Specification

This document defines the static semantic rules enforced by the music notation parser ([src/music.y](../src/music.y)) and IR pitch resolver ([src/ir.c](../src/ir.c)).

## 1. Duration Encoding

Durations for notes, rests, and time-signature denominators use **standard musical note-value denominators**:

| Token Value | Musical Note / Rest | Whole-Note Fraction | Internal Units (16th-notes) |
| :--- | :--- | :--- | :--- |
| `1` | Whole | `1/1` | `16` |
| `2` | Half | `1/2` | `8` |
| `4` | Quarter | `1/4` | `4` |
| `8` | Eighth | `1/8` | `2` |
| `16` | Sixteenth | `1/16` | `1` |

Internally, every valid duration `d` is converted to `16 / d` sixteenth-note units so all measure arithmetic is exact integer math with no floating-point rounding error.

## 2. Semantic Rules

### Rule 1: Tempo
- `tempo <n>` is optional.
- When present, `<n>` must be strictly positive (`n > 0`).
- Example error: `tempo 0` reports:
  ```
  Semantic error at line 1, column 7: tempo must be positive (got 0)
  ```

### Rule 2: Time Signature
- `time <num>/<den>` is required.
- `<num>` must be strictly positive (`num > 0`).
- `<den>` must be a valid note-value denominator (`den ∈ {1, 2, 4, 8, 16}`).
- When valid, the expected duration of each measure is:
  $$\text{expected\_units} = \text{num} \times \frac{16}{\text{den}}$$
  For example:
  - `4/4` → `4 × 4 = 16` sixteenth-note units (4 quarter-note beats)
  - `3/4` → `3 × 4 = 12` sixteenth-note units (3 quarter-note beats)
  - `6/8` → `6 × 2 = 12` sixteenth-note units (6 eighth-note beats)
- If the time signature itself is invalid, measure-duration comparisons are skipped so errors do not cascade.

### Rule 3: Note and Rest Durations
- Every note (`<dur><pitch>[#|b|n]<octave>`) and rest (`<dur>r`) must have `dur ∈ {1, 2, 4, 8, 16}`.
- Example error: `3C5` reports:
  ```
  Semantic error at line 1, column 28: invalid duration '3' (expected 1, 2, 4, 8, or 16)
  ```

### Rule 4: Measure Duration Balance
- Measures are numbered starting from `1` in left-to-right order.
- In each measure, the sum of all note and rest durations (in 16th-note units) must equal `expected_units`.
- If a measure contains an invalid duration (Rule 3), its duration balance check is skipped to avoid duplicate cascading errors for the same measure.
- On mismatch, the parser reports the measure's start location, 1-based measure number, actual duration (as a reduced fraction of a whole note and in beats of the time signature), and expected duration:
  ```
  Semantic error at line 1, column 28 (measure 1): measure duration is 5/4 (5 beats), expected 4/4 (4 beats)
  ```

### Rule 5: Key Signature
- `key <pitch>[#|b|n]` must name one of the 15 standard major key signatures:
  - Natural / sharp keys: `C` (0), `G` (+1#), `D` (+2#), `A` (+3#), `E` (+4#), `B` (+5#), `F#` (+6#), `C#` (+7#)
  - Flat keys: `F` (-1b), `Bb` (-2b), `Eb` (-3b), `Ab` (-4b), `Db` (-5b), `Gb` (-6b), `Cb` (-7b)
  - A trailing natural `n` (e.g., `Cn`) is treated as unmodified.
- Unsupported theoretical keys (such as `G#` or `Fb`) report a semantic error.

### Rule 6: Pitch Range & Accidental Resolution
- Each note's accidental is resolved using standard Western notation rules:
  1. Unmarked notes inherit the active key signature's accidental for that pitch letter (e.g., `4E5` in `key Bb` resolves to `Eb5`).
  2. Explicit accidentals (`#`, `b`, `n`) override the accidental for that pitch letter and octave for the remainder of the current measure, then reset to the key signature at the next barline `|`.
- Resolved notes are converted to MIDI numbers via $\text{midi} = (\text{octave} + 1) \times 12 + \text{base\_semitone} + \text{accidental}$ and must lie within the standard MIDI range `[0, 127]` (`C-1` to `G9`).
- Frequencies use 12-tone equal temperament referenced to `A4 = 440 Hz` (MIDI `69`).

## 3. Audio & MIDI Compilation Semantics

When compiling a valid sheet to playable audio (`.wav`) or Standard MIDI (`.mid`):
- **Default Tempo:** When `tempo <n>` is omitted, the compiler defaults to **120 BPM**.
- **Tempo Basis:** `tempo N` specifies quarter notes per minute, so one 16th-note unit lasts $15 / N$ seconds (`120` MIDI ticks at `480` PPQ).
- **WAV Output:** 44.1 kHz, 16-bit signed mono PCM with click-free ADSR envelopes and selectable timbre (`--wave piano|sine|triangle|square`, defaulting to `piano`).
- **MIDI Output:** Standard MIDI File Format 0 (`480` PPQ) encoding Set Tempo, Time Signature, Key Signature, Program Change (Acoustic Grand Piano), Note On/Off events, and End of Track.

## 4. Error Recovery and Exit Status

- Semantic checks run during parsing and pitch resolution using Bison location tracking (`%locations`).
- All semantic errors across the entire sheet are collected and printed to `stderr` in a single pass rather than stopping at the first error.
- On any syntax or semantic error, no `.wav` or `.mid` output files are written.
- Exit status:
  - `0` — valid syntax and all semantic checks pass (and any requested audio/MIDI outputs were written).
  - `1` — one or more syntax, semantic, CLI, or I/O errors occurred.

## 5. Examples

### Valid Sheets
```
tempo 120 key Bb time 4/4 | 4Cn5 4Db5 4E5 4r | 4F5 2G#5 4A5 ||
```
- Measure 1: `4 + 4 + 4 + 4 = 16` sixteenth-note units (`4/4`) — valid.
- Measure 2: `4 + 8 + 4 = 16` sixteenth-note units (`4/4`) — valid.

```
key G time 6/8
| 8G4 8A4 8B4 8C5 8D5 8r | 4E5 8F#5 4G5 16A5 16B5 ||
```
- Measure 1: `6 × 2 = 12` sixteenth-note units (`6/8`) — valid.
- Measure 2: `4 + 2 + 4 + 1 + 1 = 12` sixteenth-note units (`6/8`) — valid.

### Test Suite
See `tests/` for the full categorized test suite (auto-discovered by `make test`):
- **Valid (`tests/valid/`):** `success.mus`, `multiline.mus`, `mixed_durations.mus`, `compound_6_8.mus`
- **Examples (`examples/`):** `ode_to_joy.mus`, `twinkle.mus`
- **Semantic errors (`tests/semantic_errors/`):** `measure_long.mus`, `measure_short.mus`, `bad_duration.mus`, `bad_time_sig.mus`, `bad_tempo.mus`, `bad_key.mus`, `bad_octave.mus`, `multi_errors.mus`
- **Syntax errors (`tests/syntax_errors/`):** `missing_double_bar.mus`, `trailing_tokens.mus`, `invalid_pitch.mus`, `invalid_tempo_token.mus`
- **Audio/MIDI verification:** `tests/test_audio.py` (run automatically by `make test`)
