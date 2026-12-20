# cs374-final-project

A Flex/Bison C compiler that lexes, parses, semantically validates, and compiles text-based music notation (`.mus`) into playable **16-bit PCM WAV** audio and **Standard MIDI (`.mid`)** files with zero external dependencies.

## Documentation

- [Project Proposal](docs/Project_Proposal.md)
- [Semantics Specification](docs/semantics.md)
- [Proposed Schedule](docs/schedule.md)
- Reference archive: https://www.cs.cmu.edu/~music/cmp/archives/cmt/

## Project Structure

```text
.
├── Makefile                  # Build, test, and clean targets
├── src/
│   ├── main.c                # CLI driver
│   ├── parser.h              # Parser entry point interface
│   ├── music.l               # Flex lexer
│   ├── music.y               # Bison parser & semantic checks
│   ├── ir.h / ir.c           # Music IR, key signatures, accidental & pitch resolution
│   ├── audio.h / audio.c     # 44.1 kHz 16-bit PCM WAV synthesizer (ADSR + waveforms)
│   └── midi.h / midi.c       # Standard MIDI File (Format 0, 480 PPQ) writer
├── examples/                 # Playable example melodies (*.mus)
├── tests/
│   ├── valid/                # Valid sheet tests
│   ├── syntax_errors/        # Lexer/parser failure tests
│   ├── semantic_errors/      # Semantic failure tests
│   └── test_audio.py         # End-to-end WAV & MIDI verification suite
└── docs/                     # Project proposal, schedule, semantics spec
```

## Language Quick Reference

```text
tempo 120 key D time 4/4 | 4F5 4F5 4G5 4A5 | 4A5 4G5 4F5 4E5 ||
```

| Element | Syntax | Notes |
| :--- | :--- | :--- |
| Tempo (optional) | `tempo <bpm>` | Positive integer BPM; defaults to `120` |
| Key signature | `key <A-G>[#\|b\|n]` | All 15 standard major keys |
| Time signature | `time <num>/<den>` | `num > 0`, `den ∈ {1, 2, 4, 8, 16}` |
| Note | `<dur><A-G>[#\|b\|n]<oct>` | `dur ∈ {1, 2, 4, 8, 16}`; measure-scoped accidentals |
| Rest | `<dur>r` | `dur ∈ {1, 2, 4, 8, 16}` |
| Barlines | `\| ... \| ... \|\|` | Each measure must sum to the time signature; ends with `\|\|` |

## Building and Usage

```bash
# Build build/music
make

# Compile a sheet to WAV (auto-names examples/ode_to_joy.wav)
./build/music examples/ode_to_joy.mus

# Specify WAV or MIDI output explicitly
./build/music examples/twinkle.mus -o twinkle.wav
./build/music examples/twinkle.mus -o twinkle.mid

# Emit both WAV and MIDI in one run with a chosen waveform
# Waveforms: piano (default), sine, triangle, square
./build/music examples/ode_to_joy.mus --wav out.wav --midi out.mid --wave piano

# Validate from stdin without writing audio
./build/music < tests/valid/success.mus

# Run all parser, semantic, WAV, and MIDI tests
make test
```
