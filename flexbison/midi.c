#include "midi.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t len;
    size_t cap;
} ByteBuf;

static int buf_push(ByteBuf *b, uint8_t byte) {
    if (b->len + 1 > b->cap) {
        size_t next_cap = (b->cap == 0) ? 256 : b->cap * 2;
        uint8_t *next = (uint8_t *)realloc(b->data, next_cap);
        if (!next) {
            fprintf(stderr, "Error: out of memory allocating MIDI buffer\n");
            return -1;
        }
        b->data = next;
        b->cap = next_cap;
    }
    b->data[b->len++] = byte;
    return 0;
}

static int buf_write_vlq(ByteBuf *b, uint32_t value) {
    uint8_t tmp[5];
    int count = 0;

    tmp[count++] = (uint8_t)(value & 0x7Fu);
    value >>= 7;
    while (value > 0) {
        tmp[count++] = (uint8_t)((value & 0x7Fu) | 0x80u);
        value >>= 7;
    }

    for (int i = count - 1; i >= 0; i--) {
        if (buf_push(b, tmp[i]) != 0) return -1;
    }
    return 0;
}

static int buf_write_bytes(ByteBuf *b, const uint8_t *src, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (buf_push(b, src[i]) != 0) return -1;
    }
    return 0;
}

static void put_u16_be(uint8_t *dst, uint16_t v) {
    dst[0] = (uint8_t)((v >> 8) & 0xFFu);
    dst[1] = (uint8_t)(v & 0xFFu);
}

static void put_u32_be(uint8_t *dst, uint32_t v) {
    dst[0] = (uint8_t)((v >> 24) & 0xFFu);
    dst[1] = (uint8_t)((v >> 16) & 0xFFu);
    dst[2] = (uint8_t)((v >> 8) & 0xFFu);
    dst[3] = (uint8_t)(v & 0xFFu);
}

static uint8_t denom_to_midi_dd(int den) {
    switch (den) {
        case 1:  return 0;
        case 2:  return 1;
        case 4:  return 2;
        case 8:  return 3;
        case 16: return 4;
        default: return 2;
    }
}

int write_midi(const MusicSheet *sheet, const char *output_path) {
    if (!sheet || !output_path || sheet->tempo <= 0) {
        return -1;
    }

    ByteBuf track = {NULL, 0, 0};

    /* Meta Event: Set Tempo (FF 51 03 tt tt tt) */
    long long mpqn_ll = llround(60000000.0 / (double)sheet->tempo);
    if (mpqn_ll < 1) mpqn_ll = 1;
    if (mpqn_ll > 0xFFFFFFLL) mpqn_ll = 0xFFFFFFLL;
    uint32_t mpqn = (uint32_t)mpqn_ll;
    uint8_t tempo_ev[7] = {
        0x00, 0xFF, 0x51, 0x03,
        (uint8_t)((mpqn >> 16) & 0xFFu),
        (uint8_t)((mpqn >> 8) & 0xFFu),
        (uint8_t)(mpqn & 0xFFu)
    };
    if (buf_write_bytes(&track, tempo_ev, sizeof(tempo_ev)) != 0) goto fail;

    /* Meta Event: Time Signature (FF 58 04 nn dd cc bb) */
    uint8_t nn = (sheet->time_num > 255) ? 255u : (uint8_t)sheet->time_num;
    uint8_t dd = denom_to_midi_dd(sheet->time_den);
    uint8_t timesig_ev[8] = {0x00, 0xFF, 0x58, 0x04, nn, dd, 24, 8};
    if (buf_write_bytes(&track, timesig_ev, sizeof(timesig_ev)) != 0) goto fail;

    /* Meta Event: Key Signature (FF 59 02 sf mi) */
    uint8_t sf = (uint8_t)(int8_t)sheet->key_sf;
    uint8_t keysig_ev[6] = {0x00, 0xFF, 0x59, 0x02, sf, 0x00};
    if (buf_write_bytes(&track, keysig_ev, sizeof(keysig_ev)) != 0) goto fail;

    /* Program Change: Channel 0 -> Acoustic Grand Piano (0) */
    uint8_t prog_ev[3] = {0x00, 0xC0, 0x00};
    if (buf_write_bytes(&track, prog_ev, sizeof(prog_ev)) != 0) goto fail;

    /* Notes and Rests */
    uint32_t pending_delta = 0;
    for (size_t i = 0; i < sheet->count; i++) {
        const MusicEvent *ev = &sheet->events[i];
        uint32_t dur_ticks = (uint32_t)ev->duration_units * (uint32_t)MIDI_TICKS_PER_16TH;

        if (ev->is_rest) {
            pending_delta += dur_ticks;
        } else {
            uint8_t note = (uint8_t)(ev->midi_note & 0x7F);
            uint8_t note_on[3] = {0x90, note, 0x64};  /* velocity 100 */
            uint8_t note_off[3] = {0x80, note, 0x00};

            if (buf_write_vlq(&track, pending_delta) != 0) goto fail;
            if (buf_write_bytes(&track, note_on, sizeof(note_on)) != 0) goto fail;
            pending_delta = 0;

            if (buf_write_vlq(&track, dur_ticks) != 0) goto fail;
            if (buf_write_bytes(&track, note_off, sizeof(note_off)) != 0) goto fail;
        }
    }

    /* Meta Event: End of Track (FF 2F 00) */
    uint8_t eot_ev[3] = {0xFF, 0x2F, 0x00};
    if (buf_write_vlq(&track, pending_delta) != 0) goto fail;
    if (buf_write_bytes(&track, eot_ev, sizeof(eot_ev)) != 0) goto fail;

    if (track.len > UINT32_MAX) {
        fprintf(stderr, "Error: MIDI track exceeds maximum size\n");
        goto fail;
    }

    FILE *fp = fopen(output_path, "wb");
    if (!fp) {
        perror(output_path);
        goto fail;
    }

    /* MThd header (14 bytes): Format 0, 1 track, 480 PPQ */
    uint8_t mthd[14];
    memcpy(mthd + 0, "MThd", 4);
    put_u32_be(mthd + 4, 6u);
    put_u16_be(mthd + 8, 0u);
    put_u16_be(mthd + 10, 1u);
    put_u16_be(mthd + 12, (uint16_t)MIDI_PPQ);

    /* MTrk header (8 bytes) */
    uint8_t mtrk[8];
    memcpy(mtrk + 0, "MTrk", 4);
    put_u32_be(mtrk + 4, (uint32_t)track.len);

    if (fwrite(mthd, 1, sizeof(mthd), fp) != sizeof(mthd) ||
        fwrite(mtrk, 1, sizeof(mtrk), fp) != sizeof(mtrk) ||
        fwrite(track.data, 1, track.len, fp) != track.len) {
        perror(output_path);
        fclose(fp);
        goto fail;
    }

    if (fclose(fp) != 0) {
        perror(output_path);
        goto fail;
    }

    free(track.data);
    return 0;

fail:
    free(track.data);
    return -1;
}
