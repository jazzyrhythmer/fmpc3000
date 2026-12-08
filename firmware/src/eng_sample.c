/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments */
/* SAMPLE: IMA ADPCM sample sets. */
/* IMA ADPCM sample sets (user slots only), native rates, zones across
 * the keyboard, loops with the ADPCM state stored at the loop start.
 * SET is P_E0 (EDIT 1, KNOB 1). */
typedef struct {
    uint32_t off, n, ls, le;     /* byte offset, samples, loop start / end (sample index) */
    uint32_t rate;               /* source rate / 44100, Q16 */
    int16_t root16;              /* root pitch in 1/16 semitone */
    int16_t pred;                /* ADPCM state at the loop start */
    uint8_t idx, lo, hi, looped;
} smp_zone_t;

static const int16_t IMA_STEP[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97,
    107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,
    4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350,
    22385, 24623, 27086, 29794, 32767};
static const int8_t IMA_IDX[8] = {-1, -1, -1, -1, 2, 4, 6, 8};
/* 2^(i/192), Q16: pitch ratios in 1/16 semitones, d16 >= -3072 (16 octaves down) */
static uint32_t pow2_q16(int32_t d16)
{
    uint32_t u = (uint32_t)(d16 + 192 * 16), oct = u / 192u;     /* no loop for negative d16 */
    uint32_t r = PITCH_INC[1600 + u % 192u] / (PITCH_INC[1600] >> 16);   /* 2^(d/192) via the pitch table */
    return oct >= 16u ? r << (oct - 16u) : r >> (16u - oct);
}

/* ---- user sample slots (loaded from the web editor into flash, see web/EDITOR_PROTOCOL.md)
 * 4 slots in the Felucca data region, read through the plain XIP window (SMP_SLOT; slot order is not address order):
 * USR1 44 KiB 0xA0000, USR3 16 KiB 0xAB000, USR4 68 KiB 0xAF000..0xBFFFF (the variations after it, storage.c OBJ_VAR0..3
 * at 0xC0000, spec 2026-10-26 cue / variations), USR2 48 KiB 0xC8000..0xD3FFF (the lock banks after it, storage.c
 * OBJ_LOCKS0..3 at 0xD4000, spec 2026-10-24 parameter locks); project.c smp_usr_clamp shortens a longer upload in
 * USR4 / USR2 once (SMP_VAR_SLOT, SMP_LK_SLOT: the guards follow these two regions).
 * Slot = header (magic, count, name, data length, CRC32) + up to 16 zones in the
 * smp_zone_t layout (off relative to the slot's data at +512) + IMA ADPCM data. */
#include "../hal/fm1_xip.h"   /* relative: hostsim includes this file too */
#define SMP_USER_SLOTS 4
#define SMP_USER_DATA 512u
#define SMP_VAR_SLOT 3u                             /* USR4: ends where the variations start (0xC0000) */
#define SMP_LK_SLOT 1u                              /* USR2: ends where the lock banks start (0xD4000) */
#define SMP_USER_MAGIC 0x504D5346u                  /* "FSMP" */
#define SMP_NALL SMP_USER_SLOTS
static const struct { uint32_t base, size; } SMP_SLOT[SMP_USER_SLOTS] = {
    {0xA0000u, 0xB000u}, {0xC8000u, 0xC000u}, {0xAB000u, 0x4000u}, {0xAF000u, 68u * 1024u}};   /* (68 KiB as a product: 0x11000 reads as a register address to tools/build.py) */
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint8_t nz, rsv;
    char name[8];
    uint32_t data_len, crc, rsv2[2];
    smp_zone_t zone[16];
} smp_user_hdr_t;                                   /* 32 + 16 x 28 = 480 B, data at +512 */
static smp_zone_t usr_zone[SMP_USER_SLOTS][16];     /* RAM copy; off stays relative to the slot's data */
static uint8_t usr_nz[SMP_USER_SLOTS];
static const char *const SMP_ALL_NAMES[SMP_NALL] = {"SAMPLE1", "SAMPLE2", "SAMPLE3", "SAMPLE4"};

static uint32_t smp_user_base(uint32_t k) { return SMP_SLOT[k].base; }   /* slot k's flash address */
static uint32_t smp_user_size(uint32_t k) { return SMP_SLOT[k].size; }   /* slot k's room */
#ifndef SMP_USER_XIP                                /* host tests: a RAM image of the slots */
#define SMP_USER_XIP(k) fm1_xip_ptr(smp_user_base(k))
#endif
static const uint8_t *smp_user_xip(uint32_t k) { return SMP_USER_XIP(k); }
/* slot k's ADPCM data (after the 512-byte header); the one place that maps a slot to its base */
static const uint8_t *smp_slot_base(uint32_t k) { return smp_user_xip(k) + SMP_USER_DATA; }
#if FELUCCA_SLICE
static void slc_user_scan(uint32_t k, int valid);   /* eng_slice.c: SLICE's slice table of the slot */
#else
#define slc_user_scan(k, valid) ((void)0)
#endif
static uint32_t smp_user_gen;                       /* + 1 per slot scan (GRAIN: its seek index follows uploads) */
/* the device's cuts (Plan 2 R8, dm_sample.c chop_span): the slot's zones joined in stored order are one timeline (a
 * zone from off * 2, each its own stream from 0 / 0); N chops (1..16, 0: none, the chops are the zones), chop i from
 * cut[i - 1] (0 for chop 0) to cut[i] (the timeline's end for the last), samples. Stored in the header's 32 spare bytes
 * (480..511): N, flags, 15 x u16 cut (timeline x 65536, little-endian); N not 1..16 (0xFF: an upload's), cuts not
 * increasing or past the end: none. p / x: the decoder's state at each chop's start (the main loop's, ok) */
#define SMP_CUTS_OFF 480u
typedef struct {
    uint8_t n, ok, dirty, rsv;                      /* N; p / x hold; RAM differs from the header (CHOP EDIT) */
    uint32_t cut[15];
    int16_t p[16];
    uint8_t x[16];
} smp_cuts_t;
#if defined(FELUCCA_BLE) && FELUCCA_BLE             /* (the Bluetooth build's .bss is full: as usr_seek, dm_sample.c) */
static smp_cuts_t usr_cuts[SMP_USER_SLOTS] __attribute__((section(".ram_bss"), aligned(4)));
#else
static smp_cuts_t usr_cuts[SMP_USER_SLOTS];
#endif
static uint32_t usr_cuts_gen;                       /* + 1 per change of any slot's cuts (the screens' signature) */
/* slot k's cuts from its header's spare bytes b (its nz zones just read) */
static void smp_cuts_load(uint32_t k, const uint8_t *b, uint32_t nz)
{
    smp_cuts_t *c = &usr_cuts[k];
    uint32_t i, tl = 0, prev = 0, n = b[0];
    for (i = 0; i < nz; i++) {
        uint32_t e = usr_zone[k][i].off * 2u + usr_zone[k][i].n;
        tl = e > tl ? e : tl;
    }
    if (n < 1u || n > 16u)
        return;
    for (i = 0; i + 1u < n; i++) {
        uint32_t f = b[2u + 2u * i] | (uint32_t)b[3u + 2u * i] << 8, j;
        uint32_t pos = (uint32_t)(((uint64_t)tl * f + 32768u) >> 16);   /* (rounded, as WRITE rounds: the cut exactly up
                                                     * to a timeline of 65,536 samples, within 1 above) */
        for (j = 0; tl > 65536u && j < nz; j++) {  /* above: a zone's start 1 sample away is that start (a cut at a
                                                     * join stays there: the chop never crosses it) */
            uint32_t zs = usr_zone[k][j].off * 2u, d = zs > pos ? zs - pos : pos - zs;
            if (usr_zone[k][j].n && d <= 1u) {
                pos = zs;
                break;
            }
        }
        if (pos <= prev || pos >= tl)
            return;
        c->cut[i] = prev = pos;
    }
    c->n = (uint8_t)n;
}

/* (re)read slot k from flash: valid header -> zones usable; call after boot and after an upload
 * (main loop: SLICE scans the slot's audio here) */
/* not inlined: the boot path then calls it as upstream Felucca does (H2 compares that path with upstream) */
__attribute__((noinline)) static void smp_user_scan(uint32_t k)
{
    const smp_user_hdr_t *h = (const smp_user_hdr_t *)smp_user_xip(k);
    uint32_t i;
    smp_user_gen++;
    usr_nz[k] = 0;
    usr_cuts[k].n = usr_cuts[k].ok = usr_cuts[k].dirty = 0;
    usr_cuts_gen++;
    slc_user_scan(k, 0);
    if (h->magic != SMP_USER_MAGIC || h->version != 1 || !h->nz || h->nz > 16u ||
        h->data_len > smp_user_size(k) - SMP_USER_DATA)
        return;
    for (i = 0; i < h->nz; i++) {
        smp_zone_t *z = &usr_zone[k][i];
        *z = h->zone[i];
        if (z->off > h->data_len || z->n > 2u * smp_user_size(k) || z->off + (z->n + 1u) / 2u > h->data_len ||
            z->idx > 88u || !z->rate || z->rate > 4u << 16 || z->ls > z->le || z->le >= z->n || z->lo > z->hi)
            return;                                 /* zone outside the data or malformed: slot unusable */
    }
    usr_nz[k] = h->nz;
    smp_cuts_load(k, (const uint8_t *)h + SMP_CUTS_OFF, h->nz);
    slc_user_scan(k, 1);
}

/* zone z's ADPCM data: its slot's base + off (z points into usr_zone, whose row is the slot) */
static inline const uint8_t *smp_zone_data(const smp_zone_t *z)
{
    return smp_slot_base((uint32_t)(z - &usr_zone[0][0]) / 16u) + z->off;
}

/* zone index in a voice: 0x8000 | slot << 5 | zone */
static inline const smp_zone_t *smp_zone(uint32_t zi)
{
    return &usr_zone[(zi >> 5) & 3u][zi & 31u];
}

/* voice: ph[0] position (samples), ph[1] fraction Q16, s[0] predictor, s[1] step
 * index, s[2] previous sample, s[3] current sample, s[4] zone, s[5] step Q16 */
static inline int32_t sample_next(const smp_zone_t *z, voice_t *v, int loop)
{
    uint32_t pos = v->ph[0], b = smp_zone_data(z)[pos >> 1];
    uint32_t code = (pos & 1u) ? (b >> 4) : (b & 15u);
    int32_t step = IMA_STEP[(uint32_t)v->s[1] <= 88u ? v->s[1] : 88], vd = step >> 3;
    if (code & 4u)
        vd += step;
    if (code & 2u)
        vd += step >> 1;
    if (code & 1u)
        vd += step >> 2;
    v->s[0] = clamp(v->s[0] + ((code & 8u) ? -vd : vd), -32768, 32767);
    v->s[1] = clamp(v->s[1] + IMA_IDX[code & 7u], 0, 88);
    pos++;
    if (pos > z->le && z->looped && loop) {
        pos = z->ls;
        v->s[0] = z->pred;
        v->s[1] = z->idx;
    }
    v->ph[0] = pos;
    return v->s[0];
}
