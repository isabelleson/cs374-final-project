#!/usr/bin/env python3
"""End-to-end verification tests for WAV and MIDI compilation."""

import math
import os
import struct
import subprocess
import sys
import tempfile
import wave
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
MUSIC_BIN = REPO_ROOT / "build" / "music"
VALID_DIR = REPO_ROOT / "tests" / "valid"
SYNTAX_ERR_DIR = REPO_ROOT / "tests" / "syntax_errors"
SEMANTIC_ERR_DIR = REPO_ROOT / "tests" / "semantic_errors"
EXAMPLES_DIR = REPO_ROOT / "examples"


def run_music(args, stdin_text=None):
    return subprocess.run(
        [str(MUSIC_BIN), *args],
        input=stdin_text,
        text=True,
        capture_output=True,
        check=False,
    )


def read_wav_samples(path):
    with wave.open(str(path), "rb") as wf:
        params = wf.getparams()
        raw = wf.readframes(params.nframes)
    samples = struct.unpack(f"<{params.nframes}h", raw)
    return params, samples


def rms(samples):
    if not samples:
        return 0.0
    return math.sqrt(sum(s * s for s in samples) / len(samples))


def goertzel_mag(samples, freq, sr=44100):
    """Compute DFT magnitude at exact frequency using Goertzel algorithm."""
    w = 2.0 * math.pi * freq / sr
    coeff = 2.0 * math.cos(w)
    s_prev = 0.0
    s_prev2 = 0.0
    for x in samples:
        s = x + coeff * s_prev - s_prev2
        s_prev2 = s_prev
        s_prev = s
    power = s_prev2 * s_prev2 + s_prev * s_prev - coeff * s_prev * s_prev2
    return math.sqrt(max(power, 0.0))


def detect_midi_note_from_sine(samples, sr=44100):
    """Find best-matching MIDI note (36..108) via Goertzel energy."""
    best_note = -1
    best_mag = -1.0
    for midi in range(36, 109):
        freq = 440.0 * (2.0 ** ((midi - 69) / 12.0))
        mag = goertzel_mag(samples, freq, sr)
        if mag > best_mag:
            best_mag = mag
            best_note = midi
    return best_note, best_mag


def read_vlq(buf, pos):
    val = 0
    while True:
        b = buf[pos]
        pos += 1
        val = (val << 7) | (b & 0x7F)
        if not (b & 0x80):
            return val, pos


def parse_midi(path):
    data = Path(path).read_bytes()
    assert data[:4] == b"MThd", f"Bad MThd magic: {data[:4]!r}"
    hdr_len, fmt, ntracks, division = struct.unpack(">IHHH", data[4:14])
    assert hdr_len == 6, f"Bad header len: {hdr_len}"
    assert fmt == 0 and ntracks == 1 and division == 480

    assert data[14:18] == b"MTrk", f"Bad MTrk magic: {data[14:18]!r}"
    trk_len = struct.unpack(">I", data[18:22])[0]
    track = data[22 : 22 + trk_len]
    assert len(track) == trk_len
    assert 22 + trk_len == len(data), "Trailing bytes after MTrk"

    pos = 0
    abs_tick = 0
    meta = {}
    notes = []
    active = {}
    eot_tick = None

    while pos < len(track):
        delta, pos = read_vlq(track, pos)
        abs_tick += delta
        status = track[pos]
        pos += 1

        if status == 0xFF:
            mtype = track[pos]
            pos += 1
            mlen, pos = read_vlq(track, pos)
            payload = track[pos : pos + mlen]
            pos += mlen
            if mtype == 0x51:
                meta["mpqn"] = (payload[0] << 16) | (payload[1] << 8) | payload[2]
            elif mtype == 0x58:
                meta["time_sig"] = tuple(payload)
            elif mtype == 0x59:
                sf = struct.unpack("b", payload[:1])[0]
                meta["key_sig"] = (sf, payload[1])
            elif mtype == 0x2F:
                eot_tick = abs_tick
                assert pos == len(track), "Bytes after End of Track"
        elif (status & 0xF0) == 0xC0:
            meta["program"] = track[pos]
            pos += 1
        elif (status & 0xF0) == 0x90:
            note, vel = track[pos], track[pos + 1]
            pos += 2
            active[note] = (abs_tick, vel)
        elif (status & 0xF0) == 0x80:
            note, _vel = track[pos], track[pos + 1]
            pos += 2
            start_tick, vel = active.pop(note)
            notes.append((note, start_tick, abs_tick - start_tick, vel))
        else:
            raise AssertionError(f"Unexpected MIDI status byte: 0x{status:02x}")

    assert eot_tick is not None, "Missing End of Track meta event"
    assert not active, f"Unclosed MIDI notes: {active}"
    return {"division": division, "meta": meta, "notes": notes, "eot_tick": eot_tick}


def test_success_wav_and_midi(tmpdir):
    wav_path = tmpdir / "success_sine.wav"
    mid_path = tmpdir / "success.mid"

    res = run_music([
        "-q",
        str(VALID_DIR / "success.mus"),
        "--wav", str(wav_path),
        "--midi", str(mid_path),
        "--wave", "sine",
    ])
    assert res.returncode == 0, f"Failed: {res.stderr}"
    assert res.stdout == "", f"Expected quiet stdout, got: {res.stdout!r}"

    # Verify WAV structure and exact 4.000s duration
    params, samples = read_wav_samples(wav_path)
    assert params.nchannels == 1
    assert params.sampwidth == 2
    assert params.framerate == 44100
    assert params.nframes == 44100 * 4, f"Expected 176400 frames, got {params.nframes}"

    # Success.txt: tempo 120 key Bb time 4/4 | 4Cn5 4Db5 4E5 4r | 4F5 2G#5 4A5 ||
    # Expected MIDI notes: C5=72, Db5=73, Eb5=75 (from key Bb!), rest, F5=77, G#5=80, A5=81
    expected_segments = [
        (0.05, 0.40, 72),   # 4Cn5
        (0.55, 0.90, 73),   # 4Db5
        (1.05, 1.40, 75),   # 4E5 -> Eb5 due to key Bb
        (1.50, 2.00, None), # 4r (rest)
        (2.05, 2.40, 77),   # 4F5
        (2.55, 3.40, 80),   # 2G#5
        (3.55, 3.90, 81),   # 4A5
    ]
    for start_s, end_s, exp_midi in expected_segments:
        seg = samples[int(start_s * 44100) : int(end_s * 44100)]
        if exp_midi is None:
            assert max(abs(x) for x in seg) == 0, "Expected exact silence during rest"
        else:
            assert rms(seg) > 5000, f"Expected audible signal for MIDI {exp_midi}"
            got_midi, _ = detect_midi_note_from_sine(seg)
            assert got_midi == exp_midi, f"At {start_s}s: expected MIDI {exp_midi}, got {got_midi}"

    # Verify MIDI structure, meta events, notes, and timings
    mid = parse_midi(mid_path)
    assert mid["meta"]["mpqn"] == 500000
    assert mid["meta"]["time_sig"] == (4, 2, 24, 8)
    assert mid["meta"]["key_sig"] == (-2, 0)  # Bb major = 2 flats
    assert mid["meta"]["program"] == 0
    assert mid["notes"] == [
        (72, 0,    480, 100),  # 4Cn5
        (73, 480,  480, 100),  # 4Db5
        (75, 960,  480, 100),  # 4E5 -> Eb5
        # 4r: 1440..1920
        (77, 1920, 480, 100),  # 4F5
        (80, 2400, 960, 100),  # 2G#5
        (81, 3360, 480, 100),  # 4A5
    ], f"Unexpected MIDI notes: {mid['notes']}"
    assert mid["eot_tick"] == 3840


def test_default_tempo_and_6_8(tmpdir):
    wav_path = tmpdir / "valid_6_8.wav"
    mid_path = tmpdir / "valid_6_8.mid"

    res = run_music([
        "-q",
        str(VALID_DIR / "compound_6_8.mus"),
        "--wav", str(wav_path),
        "--midi", str(mid_path),
    ])
    assert res.returncode == 0, f"Failed: {res.stderr}"

    params, _ = read_wav_samples(wav_path)
    # 2 measures of 6/8 = 24 sixteenth units at default 120 BPM = 3.000 s
    assert params.nframes == 44100 * 3, f"Expected 132300 frames, got {params.nframes}"

    mid = parse_midi(mid_path)
    assert mid["meta"]["mpqn"] == 500000
    assert mid["meta"]["time_sig"] == (6, 3, 24, 8)
    assert mid["meta"]["key_sig"] == (1, 0)  # G major = 1 sharp
    assert mid["eot_tick"] == 24 * 120


def test_mixed_durations_tempo_100(tmpdir):
    wav_path = tmpdir / "mixed.wav"
    mid_path = tmpdir / "mixed.mid"

    res = run_music([
        "-q",
        str(VALID_DIR / "mixed_durations.mus"),
        "--wav", str(wav_path),
        "--midi", str(mid_path),
    ])
    assert res.returncode == 0, f"Failed: {res.stderr}"

    params, _ = read_wav_samples(wav_path)
    # 3 measures of 4/4 = 48 sixteenth units at 100 BPM = 7.200 s
    expected_frames = round(7.2 * 44100)
    assert params.nframes == expected_frames, f"Expected {expected_frames}, got {params.nframes}"

    # Ends with 16r rest: verify EOT tick preserves trailing rest!
    mid = parse_midi(mid_path)
    assert mid["meta"]["mpqn"] == 600000
    assert mid["eot_tick"] == 48 * 120


def test_measure_accidental_carryover_and_reset(tmpdir):
    sheet = "tempo 120 key C time 4/4 | 4F#5 4F5 4Fn5 4F5 | 4F5 4r 2r ||\n"
    wav_path = tmpdir / "acc.wav"
    mid_path = tmpdir / "acc.mid"

    res = run_music(
        ["-q", "--wav", str(wav_path), "--midi", str(mid_path), "--wave", "sine"],
        stdin_text=sheet,
    )
    assert res.returncode == 0, f"Failed: {res.stderr}"

    # Expected: F#5(78), F#5(78 carry), F5(77 natural), F5(77 carry) | F5(77 barline reset)
    expected_midi = [78, 78, 77, 77, 77]
    mid = parse_midi(mid_path)
    got_midi = [n[0] for n in mid["notes"]]
    assert got_midi == expected_midi, f"Expected {expected_midi}, got {got_midi}"
    assert mid["eot_tick"] == 3840  # trailing 4r + 2r preserved

    _, samples = read_wav_samples(wav_path)
    for idx, exp in enumerate(expected_midi):
        t0 = idx * 0.5 + 0.05
        t1 = idx * 0.5 + 0.40
        seg = samples[int(t0 * 44100) : int(t1 * 44100)]
        got, _ = detect_midi_note_from_sine(seg)
        assert got == exp, f"Note {idx}: WAV pitch expected {exp}, got {got}"


def test_waveforms_and_cli_modes(tmpdir):
    wave_samples = {}
    for w in ("piano", "sine", "triangle", "square"):
        out = tmpdir / f"wave_{w}.wav"
        res = run_music(["-q", str(VALID_DIR / "success.mus"), "-o", str(out), "--wave", w])
        assert res.returncode == 0, f"Waveform {w} failed: {res.stderr}"
        _, samples = read_wav_samples(out)
        assert rms(samples[:22050]) > 2000, f"Waveform {w} too quiet"
        wave_samples[w] = samples[:4410]

    # Confirm waveforms are actually distinct
    assert wave_samples["piano"] != wave_samples["sine"]
    assert wave_samples["sine"] != wave_samples["triangle"]
    assert wave_samples["triangle"] != wave_samples["square"]

    # Positional input auto-names <stem>.wav
    inp = tmpdir / "my_song.mus"
    inp.write_text((VALID_DIR / "success.mus").read_text())
    res = run_music(["-q", str(inp)])
    assert res.returncode == 0, f"Auto-name failed: {res.stderr}"
    auto_wav = tmpdir / "my_song.wav"
    assert auto_wav.exists() and auto_wav.stat().st_size > 44

    # -o with .mid extension writes MIDI
    mid_out = tmpdir / "inferred.mid"
    res = run_music(["-q", str(inp), "-o", str(mid_out)])
    assert res.returncode == 0
    assert mid_out.read_bytes()[:4] == b"MThd"


def test_examples_compile(tmpdir):
    for ex in sorted(EXAMPLES_DIR.glob("*.mus")):
        wav_out = tmpdir / f"{ex.stem}.wav"
        mid_out = tmpdir / f"{ex.stem}.mid"
        res = run_music(["-q", str(ex), "--wav", str(wav_out), "--midi", str(mid_out)])
        assert res.returncode == 0, f"Example {ex.name} failed: {res.stderr}"
        params, _ = read_wav_samples(wav_out)
        assert params.nframes > 0
        mid = parse_midi(mid_out)
        assert len(mid["notes"]) > 0


def test_errors_produce_no_output(tmpdir):
    bad_cases = [
        SEMANTIC_ERR_DIR / "measure_long.mus",
        SYNTAX_ERR_DIR / "invalid_pitch.mus",
        SEMANTIC_ERR_DIR / "bad_key.mus",
        SEMANTIC_ERR_DIR / "bad_octave.mus",
    ]
    for case in bad_cases:
        wav_out = tmpdir / f"{case.stem}.wav"
        mid_out = tmpdir / f"{case.stem}.mid"
        res = run_music(["-q", str(case), "--wav", str(wav_out), "--midi", str(mid_out)])
        assert res.returncode != 0, f"Expected failure for {case.name}"
        assert not wav_out.exists(), f"Should not create WAV on error ({case.name})"
        assert not mid_out.exists(), f"Should not create MIDI on error ({case.name})"


def main():
    tests = [
        test_success_wav_and_midi,
        test_default_tempo_and_6_8,
        test_mixed_durations_tempo_100,
        test_measure_accidental_carryover_and_reset,
        test_waveforms_and_cli_modes,
        test_examples_compile,
        test_errors_produce_no_output,
    ]
    with tempfile.TemporaryDirectory() as td:
        tmpdir = Path(td)
        for fn in tests:
            fn(tmpdir)
            print(f"PASS (audio/midi): {fn.__name__}")
    print(f"All {len(tests)} audio/MIDI verification tests passed.")


if __name__ == "__main__":
    main()
