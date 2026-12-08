/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FMPC-1 contributors */
/* Host fixture slots: valid user sample slots (eng_sample.c's FSMP layout: 32-byte header, 16 x 28-byte zones, IMA ADPCM
 * data at +512, CRC32) written into the host flash image. The firmware has no built-in samples, so every test that
 * needs a sound loads these. Chop i of a slot is a zone of its own on key 60 + i (one key per chop), a decaying (to a quarter) triangle
 * tone of its own pitch (distinct per chop and per slot), made in integer arithmetic only (the same bytes on every host),
 * encoded by the IMA rule of sample_next.
 * Include after the firmware (smp_user_hdr_t, smp_user_scan, smp_slots_sync) and after SMP_USER_XIP is defined. */

#ifndef FIXTURE_SLOTS_H
#define FIXTURE_SLOTS_H
#define FX_RATE_HZ 22050u
#define FX_CHOP_LEN 4410u
#define FX_DRUM_LEN 1960u                         /* SAMPLE3 is 16 KiB: 16 chops of 980 bytes fill 15,680 of its 15,872 */

static uint32_t fx_crc32(const uint8_t *d, uint32_t n)
{
    uint32_t c = 0xFFFFFFFFu, i, b;
    for (i = 0; i < n; i++) {
        c ^= d[i];
        for (b = 0; b < 8u; b++)
            c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

/* IMA ADPCM, the decoder's rule (sample_next): state 0 / 0 at the zone's start; returns bytes written (n / 2, n even) */
static uint32_t fx_ima(const int16_t *x, uint32_t n, uint8_t *out)
{
    int32_t pred = 0, idx = 0;
    uint32_t i;
    for (i = 0; i < n; i++) {
        int32_t step = IMA_STEP[idx], d = x[i] - pred, vd = step >> 3, code = 0;
        if (d < 0) {
            code = 8;
            d = -d;
        }
        if (d >= step) {
            code |= 4;
            d -= step;
            vd += step;
        }
        if (d >= step >> 1) {
            code |= 2;
            d -= step >> 1;
            vd += step >> 1;
        }
        if (d >= step >> 2) {
            code |= 1;
            vd += step >> 2;
        }
        pred = clamp(pred + ((code & 8) ? -vd : vd), -32768, 32767);
        idx = clamp(idx + IMA_IDX[code & 7], 0, 88);
        if (i & 1u)
            out[i >> 1] |= (uint8_t)(code << 4);
        else
            out[i >> 1] = (uint8_t)code;
    }
    return n / 2u;
}

/* slot k = name, nchops (1..16) chops of chop_len samples (even) at rate_hz, on keys 60 .. 60 + nchops - 1; then the
 * firmware's scan and the main loop's list sync, as after an upload */
static void fx_slot_load(uint32_t k, const char *name, uint32_t nchops, uint32_t chop_len, uint32_t rate_hz)
{
    static int16_t x[8192];
    uint8_t *s = (uint8_t *)SMP_USER_XIP(k);
    smp_user_hdr_t h;
    uint32_t i, j, off = 0;
    memset(s, 0xFF, smp_user_size(k));
    memset(&h, 0, sizeof h);
    h.magic = SMP_USER_MAGIC;
    h.version = 1;
    h.nz = (uint8_t)nchops;
    for (i = 0; i < 8u && name[i]; i++)
        h.name[i] = name[i];
    for (i = 0; i < nchops; i++) {
        uint32_t step = 400u + 37u * (i + 3u * k), nb;     /* phase increment, 1/65536 cycle a sample */
        for (j = 0; j < chop_len; j++) {
            int32_t ph = (int32_t)((j * step) & 0xFFFFu), tri = (ph < 0x8000 ? ph : 0xFFFF - ph) * 2 - 0x8000;   /* +-32768 */
            int64_t left = (int64_t)(chop_len - j);
            x[j] = (int16_t)((int64_t)tri * 20000 / 32768 * (left * 3 + chop_len) / (4 * (int64_t)chop_len));
        }
        nb = fx_ima(x, chop_len, s + SMP_USER_DATA + off);
        h.zone[i].off = off;
        h.zone[i].n = chop_len;
        h.zone[i].ls = 0;
        h.zone[i].le = chop_len - 1u;
        h.zone[i].rate = (uint32_t)(((uint64_t)rate_hz << 16) / 44100u);
        h.zone[i].root16 = (int16_t)((60u + i) * 16u);
        h.zone[i].lo = h.zone[i].hi = (uint8_t)(60u + i);
        off += nb;
    }
    h.data_len = off;
    h.crc = fx_crc32(s + SMP_USER_DATA, off);
    memset(s, 0, SMP_USER_DATA);
    memcpy(s, &h, sizeof h);
    smp_user_scan(k);
    smp_slots_sync();
}

/* SAMPLE1 "CHORDS" 8 chops, SAMPLE2 "BASS" 8 (4410 samples a chop), SAMPLE3 "DRUMS" 16 (1960 a chop): 22050 Hz; SAMPLE4 empty */
static void fx_slots_default(void)
{
    fx_slot_load(0, "CHORDS", 8, FX_CHOP_LEN, FX_RATE_HZ);
    fx_slot_load(1, "BASS", 8, FX_CHOP_LEN, FX_RATE_HZ);
    fx_slot_load(2, "DRUMS", 16, FX_DRUM_LEN, FX_RATE_HZ);
}

/* every slot empty again (a test that needs "nothing uploaded") */
static void fx_none(void)
{
    uint32_t k;
    for (k = 0; k < SMP_USER_SLOTS; k++) {
        memset((uint8_t *)SMP_USER_XIP(k), 0xFF, smp_user_size(k));
        smp_user_scan(k);
    }
    smp_slots_sync();
}
#endif
