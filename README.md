# cs374-final-project

[Project Proposal](docs/Project_Proposal.md)

[Preposed Scedual](docs/schedule.md)

[Semantics Specification](SEMANTICS.md)

https://www.cs.cmu.edu/~music/cmp/archives/cmt/

## Building and Compiling Music Sheets to Audio

```bash
cd flexbison
make
```

### Usage

```bash
# Compile an input file to playable WAV audio (auto-names test_cases/Success.wav)
./music test_cases/Success.txt

# Specify WAV or MIDI output path explicitly
./music test_cases/Success.txt -o song.wav
./music test_cases/Success.txt -o song.mid

# Emit both WAV and MIDI in one run with a custom waveform
./music test_cases/Success.txt --wav song.wav --midi song.mid --wave piano

# Available waveforms: piano (default), sine, triangle, square
# Validate from stdin without writing audio
./music < test_cases/Success.txt

# Run the full parser, semantic, WAV, and MIDI test suite
make test
```
