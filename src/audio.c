#include "audio.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

int parse_waveform(const char *name, WaveformType *out) {
    if (!name || !out) return -1;
    if (strcmp(name, "piano") == 0) {
        *out = WAVE_PIANO;
        return 0;
    }
    if (strcmp(name, "sine") == 0) {
        *out = WAVE_SINE;
        return 0;
    }
    if (strcmp(name, "triangle") == 0) {
        *out = WAVE_TRIANGLE;
        return 0;
    }
    if (strcmp(name, "square") == 0) {
        *out = WAVE_SQUARE;
        return 0;
    }
    return -1;
}

const char *waveform_name(WaveformType wave) {
    switch (wave) {
        case WAVE_PIANO:    return "piano";
        case WAVE_SINE:     return "sine";
        case WAVE_TRIANGLE: return "triangle";
        case WAVE_SQUARE:   return "square";
    }
    return "piano";
}

static void put_u16_le(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void put_u32_le(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)(v & 0xFFu);
    dst[1] = (uint8_t)((v >> 8) & 0xFFu);
    dst[2] = (uint8_t)((v >> 16) & 0xFFu);
    dst[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static int write_wav_header(FILE *fp, uint32_t data_bytes) {
    uint8_t hdr[44];
    const uint16_t num_channels = 1;
    const uint16_t bits_per_sample = 16;
    const uint32_t sample_rate = WAV_SAMPLE_RATE;
    const uint16_t block_align = (uint16_t)(num_channels * (bits_per_sample / 8));
    const uint32_t byte_rate = sample_rate * block_align;

    memcpy(hdr + 0, "RIFF", 4);
    put_u32_le(hdr + 4, 36u + data_bytes);
    memcpy(hdr + 8, "WAVE", 4);

    memcpy(hdr + 12, "fmt ", 4);
    put_u32_le(hdr + 16, 16u);
    put_u16_le(hdr + 20, 1u); /* PCM */
    put_u16_le(hdr + 22, num_channels);
    put_u32_le(hdr + 24, sample_rate);
    put_u32_le(hdr + 28, byte_rate);
    put_u16_le(hdr + 32, block_align);
    put_u16_le(hdr + 34, bits_per_sample);

    memcpy(hdr + 36, "data", 4);
    put_u32_le(hdr + 40, data_bytes);

    return (fwrite(hdr, 1, sizeof(hdr), fp) == sizeof(hdr)) ? 0 : -1;
}

static double synth_sample(WaveformType wave, double freq, double t) {
    const double nyquist_limit = (double)WAV_SAMPLE_RATE * 0.45;
    const double phase = 2.0 * M_PI * freq * t;

    switch (wave) {
        case WAVE_SINE:
            return sin(phase);

        case WAVE_TRIANGLE:
            return (2.0 / M_PI) * asin(sin(phase));

        case WAVE_SQUARE: {
            /* Band-limited odd harmonics to prevent digital aliasing */
            double sum = 0.0;
            for (int h = 1; h <= 9; h += 2) {
                if ((double)h * freq >= nyquist_limit) break;
                sum += (1.0 / (double)h) * sin((double)h * phase);
            }
            return sum * (4.0 / M_PI) * 0.85;
        }

        case WAVE_PIANO:
        default: {
            /* Warm additive harmonic tone with faster upper-harmonic decay */
            static const double weights[5] = {1.00, 0.45, 0.22, 0.10, 0.05};
            double sum = 0.0;
            double weight_sum = 0.0;
            for (int h = 1; h <= 5; h++) {
                if ((double)h * freq >= nyquist_limit) break;
                double w = weights[h - 1];
                double h_decay = exp(-0.6 * (double)(h - 1) * t);
                sum += w * h_decay * sin((double)h * phase);
                weight_sum += w;
            }
            return (weight_sum > 0.0) ? (sum / weight_sum) : 0.0;
        }
    }
}

static double note_envelope(WaveformType wave, double t, double active_dur) {
    if (t < 0.0 || t >= active_dur) {
        return 0.0;
    }

    double attack = 0.008;
    if (attack > active_dur * 0.25) attack = active_dur * 0.25;

    double release = 0.025;
    if (release > active_dur * 0.35) release = active_dur * 0.35;

    double env = 1.0;
    if (attack > 0.0 && t < attack) {
        env *= t / attack;
    }
    if (release > 0.0 && t > active_dur - release) {
        env *= (active_dur - t) / release;
    }

    if (wave == WAVE_PIANO) {
        env *= 0.25 + 0.75 * exp(-2.8 * t);
    } else {
        env *= 0.85;
    }

    return env;
}

int write_wav(const MusicSheet *sheet, const char *output_path,
              WaveformType wave, double *out_duration_sec) {
    if (!sheet || !output_path || sheet->tempo <= 0) {
        return -1;
    }

    const double sec_per_unit = 15.0 / (double)sheet->tempo;
    unsigned long long total_units = 0;
    for (size_t i = 0; i < sheet->count; i++) {
        total_units += (unsigned long long)sheet->events[i].duration_units;
    }

    const double total_sec = (double)total_units * sec_per_unit;
    const unsigned long long total_samples =
        (unsigned long long)llround(total_sec * (double)WAV_SAMPLE_RATE);

    if (total_samples > (unsigned long long)(UINT32_MAX - 36u) / 2u) {
        fprintf(stderr, "Error: audio output exceeds maximum WAV file size\n");
        return -1;
    }

    FILE *fp = fopen(output_path, "wb");
    if (!fp) {
        perror(output_path);
        return -1;
    }

    if (write_wav_header(fp, (uint32_t)(total_samples * 2u)) != 0) {
        perror(output_path);
        fclose(fp);
        return -1;
    }

    uint8_t *chunk_buf = NULL;
    size_t chunk_cap_samples = 0;
    unsigned long long cum_units = 0;
    const double master_gain = 0.8 * 32767.0;

    for (size_t i = 0; i < sheet->count; i++) {
        const MusicEvent *ev = &sheet->events[i];
        unsigned long long start_sample =
            (unsigned long long)llround((double)cum_units * sec_per_unit * (double)WAV_SAMPLE_RATE);
        cum_units += (unsigned long long)ev->duration_units;
        unsigned long long end_sample =
            (unsigned long long)llround((double)cum_units * sec_per_unit * (double)WAV_SAMPLE_RATE);

        if (end_sample <= start_sample) {
            continue;
        }
        size_t n_samples = (size_t)(end_sample - start_sample);

        if (n_samples > chunk_cap_samples) {
            uint8_t *next = (uint8_t *)realloc(chunk_buf, n_samples * 2u);
            if (!next) {
                fprintf(stderr, "Error: out of memory allocating audio buffer\n");
                free(chunk_buf);
                fclose(fp);
                return -1;
            }
            chunk_buf = next;
            chunk_cap_samples = n_samples;
        }

        if (ev->is_rest) {
            memset(chunk_buf, 0, n_samples * 2u);
        } else {
            double dur = (double)n_samples / (double)WAV_SAMPLE_RATE;
            double gap = dur * 0.06;
            if (gap > 0.012) gap = 0.012;
            double active_dur = dur - gap;

            for (size_t s = 0; s < n_samples; s++) {
                double t = (double)s / (double)WAV_SAMPLE_RATE;
                double val = 0.0;
                if (t < active_dur) {
                    val = synth_sample(wave, ev->frequency_hz, t)
                          * note_envelope(wave, t, active_dur);
                }
                double scaled = val * master_gain;
                if (scaled > 32767.0) scaled = 32767.0;
                if (scaled < -32768.0) scaled = -32768.0;
                int16_t pcm = (int16_t)llround(scaled);
                put_u16_le(chunk_buf + s * 2u, (uint16_t)pcm);
            }
        }

        if (fwrite(chunk_buf, 1, n_samples * 2u, fp) != n_samples * 2u) {
            perror(output_path);
            free(chunk_buf);
            fclose(fp);
            return -1;
        }
    }

    free(chunk_buf);
    if (fclose(fp) != 0) {
        perror(output_path);
        return -1;
    }

    if (out_duration_sec) {
        *out_duration_sec = total_sec;
    }
    return 0;
}
