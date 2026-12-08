/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* The SAMPLE model's and the LAYER's sample knobs (dm_sample.c): their labels, SLOT (a set's samples 1..N, in key order,
 * each played at its own root; a stored note from before SLOT converted where it loads: projects, presets, the user
 * bank; LOCK / MOTION events keep their note and play it as before), START / END (0..127 over the sample, exact ADPCM
 * decoder states: worked out in the main loop for a user slot (there are no built-in sets); the defaults
 * bit-identical). The firmware's real project.c / presets.c / motion.c / ui on a host flash (tests/flash_host.h). */
#define FELUCCA_FLASH 1
#include <stdint.h>
static uint8_t hflash[0x100000];
#define SMP_USER_XIP(k) ((const uint8_t *)hflash + smp_user_base(k))
#define VAR_XIP(off) ((const void *)(hflash + (off)))
#include "ui_host.h"
#include "fixture_slots.h"

static int fails;
static void check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    fails += !ok;
}
#define SECS(s) ((uint32_t)((s) * FS) / CTL * CTL)
static int32_t wa[SECS(2)], wb[SECS(2)];
static int32_t peak(const int32_t *x, uint32_t n)
{
    int32_t p = 0;
    uint32_t i;
    for (i = 0; i < n; i++)
        if (abs(x[i]) > p)
            p = abs(x[i]);
    return p;
}
static uint32_t last_sound(const int32_t *x, uint32_t n)
{
    while (n && !x[n - 1u])
        n--;
    return n;
}

static void power_cycle(void)
{
    memset(&mo, 0, sizeof mo);
    memset(proj_slot, 0, sizeof proj_slot);
    memset(lk_slot, 0, sizeof lk_slot);
    memset(var_buf, 0, sizeof var_buf);
    memset(var_who, 0, sizeof var_who);
    var_play = var_dirty = var_lost = lk_lost = 0;
    persist_note = 0;
    host_init();
    memset(&ui, 0, sizeof ui);
    transport_req = 0;
    persist_boot();
}
static void fresh(void)
{
    memset(hflash, 0xFF, sizeof hflash);
    power_cycle();
}

/* one hit of track 0 as it is now, rendered */
static void hit(int32_t *w, uint32_t n)
{
    drum_play(&trk[0], 127, 0);
    render_track(&trk[0], w, n);
}
/* a SAMPLE track 0 with knobs k (E0..E7 as stored, no conversion), LAYER off */
static void smpl_raw(const int16_t *k)
{
    uint32_t i;
    host_init();
    host_smpl_def(&trk[0]);
    for (i = 0; i < 8u; i++)
        trk[0].p[P_E0 + i] = k[i];
    trk[0].p[P_LLEVEL] = 0;
}

/* ---- a user slot in flash (eng_sample.c's layout): zones of a ramp-ish signal, ADPCM by the firmware's decoder rule */
typedef struct { uint32_t n, lo, hi, root; } uz_t;
static void user_slot(uint32_t k, const uz_t *z, uint32_t nz)
{
    uint8_t *s = hflash + smp_user_base(k);
    uint32_t i, j, off = 0;
    memset(s, 0xFF, smp_user_size(k));
    memset(s, 0, 512);
    memcpy(s, "FSMP", 4);
    s[4] = 1;
    s[6] = (uint8_t)nz;
    memcpy(s + 8, "TEST", 4);
    for (i = 0; i < nz; i++) {
        uint8_t *e = s + 32u + 28u * i;
        uint32_t w[5] = {off, z[i].n, 0, z[i].n - 1u, 65536u};
        int16_t r16 = (int16_t)(z[i].root * 16u);
        memcpy(e, w, 20);
        memcpy(e + 20, &r16, 2);
        e[25] = (uint8_t)z[i].lo;
        e[26] = (uint8_t)z[i].hi;
        for (j = 0; j < (z[i].n + 1u) / 2u; j++)          /* codes that wander: every nibble used */
            s[512u + off + j] = (uint8_t)((j * 37u + i * 11u + (j >> 5)) ^ (j * j >> 3));
        off += (z[i].n + 1u) / 2u;
    }
    memcpy(s + 16, &off, 4);
    smp_user_scan(k);
    smp_slots_sync();
}

/* ---- the reference decoder (eng_sample.c sample_next, written out): the state after `pos` nibbles of zone z */
static void ref_state(const smp_zone_t *z, uint32_t pos, int32_t *pred, int32_t *idx)
{
    uint32_t i;
    int32_t p = 0, x = 0;
    for (i = 0; i < pos; i++) {
        uint32_t b = smp_zone_data(z)[i >> 1], c = (i & 1u) ? b >> 4 : b & 15u;
        int32_t st = IMA_STEP[x], vd = st >> 3;
        if (c & 4u)
            vd += st;
        if (c & 2u)
            vd += st >> 1;
        if (c & 1u)
            vd += st >> 2;
        p = clamp(p + ((c & 8u) ? -vd : vd), -32768, 32767);
        x = clamp(x + IMA_IDX[c & 7u], 0, 88);
    }
    *pred = p;
    *idx = x;
}

/* ---------------------------------------------------------------- user slots only */
/* every track on SAMPLE, all 16 steps on with RATCH 4, LFO 1 on START: the mix over `n` frames; its peak */
static int32_t peak_all_tracks_playing(uint32_t n)
{
    static int32_t ml[SECS(2)], mr[SECS(2)];
    uint32_t t, i;
    host_init();
    for (t = 0; t < NTRK; t++) {
        track_t *q = &trk[t];
        host_smpl_def(q);
        q->p[P_E4] = (int16_t)(t % SMP_NALL);
        q->p[P_E5] = t & 1u ? (int16_t)(60 + t) : SMP_SLOT_V(t % 16u);
        q->p[P_LLEVEL] = 0;
        q->p[P_LFO1 + LF_DEST] = 7;                 /* START */
        q->p[P_LFO1 + LF_DEPTH] = 64;
        for (i = 0; i < 16u; i++) {
            q->step[i].on = 1;
            q->step[i].rat = 3;
        }
    }
    transport_req = 1;
    render_mix(ml, mr, n);
    return peak(ml, n) > peak(mr, n) ? peak(ml, n) : peak(mr, n);
}
static void t_empty(void)
{
    uint32_t k, ok = 1;
    check("SET lists only user slots", SMP_NALL == 4 && !strcmp(SMP_ALL_NAMES[0], "SAMPLE1") && !strcmp(SMP_ALL_NAMES[3], "SAMPLE4"));
    check("empty slot: smp_find finds nothing", smp_find(0, 60) == 0xFFFFu);
    for (k = 0; k < SMP_NALL; k++)
        ok &= slot_nchops(k) == 0u && smp_find(k, 36) == 0xFFFFu;
    check("empty slots: no samples, no zone for any key", ok);
    check("empty slots: silent (8 tracks, 16 steps, RATCH 4, LFO on START)", peak_all_tracks_playing(SECS(2)) == 0);
}
static void t_fixture(void)
{
    check("fixture DRUMS: 16 zones", usr_nz[2] == 16);
    check("fixture CHORDS / BASS: 8 zones each", usr_nz[0] == 8 && usr_nz[1] == 8);
    check("CHOP: C4 plays chop 1 of DRUMS", smp_find(2, 60) == (0x8000u | 2u << 5 | 0u));
    check("CHOP: D#5 plays chop 16 of DRUMS", smp_find(2, 75) == (0x8000u | 2u << 5 | 15u));
    check("fixture slots play: the same tracks, loaded slots, sound", peak_all_tracks_playing(SECS(2)) > 0);
}

/* ---------------------------------------------------------------- labels */
static void t_labels(void)
{
    static const char *const L[5] = {"SMPL", "CHOP", "LEVEL", "TUNE", "DECAY"};
    static const char *const S[8] = {"TUNE", "DECAY", "TONE", "DRIVE", "SMPL", "CHOP", "START", "END"};
    uint32_t i, ok = 1, w = 1;
    for (i = 0; i < 5u; i++)
        ok &= !strcmp(TP[P_LSET + i].label, L[i]);
    check("LAYER: SMPL CHOP LEVEL TUNE DECAY", ok);
    for (ok = 1, i = 0; i < 8u; i++) {
        ok &= !strcmp(DMODELS[DM_SMPL].edit[i].label, S[i]);
        w &= str_len(DMODELS[DM_SMPL].edit[i].label) <= 5u;
    }
    for (i = 0; i < 5u; i++)
        w &= str_len(TP[P_LSET + i].label) <= 5u;
    check("SAMPLE: TUNE DECAY TONE DRIVE / SMPL CHOP START END", ok);
    check("labels fit the 5-character columns", w);
    {
        char b[16];
        ui.ml.act = 0;
        ui.ml.trk = 2;
        ui.ml.id = P_LKEY;
        ml_name(b);
        ok = !strcmp(b, "T3 L.CHOP");
        ui.ml.id = P_LLEVEL;
        ml_name(b);
        ok &= !strcmp(b, "T3 L.LEVEL");
        host_smpl_old(&trk[2]);
        ui.ml.id = P_E5;
        ml_name(b);
        ok &= !strcmp(b, "T3 CHOP");
        ui.ml.id = P_E6;
        ml_name(b);
        ok &= !strcmp(b, "T3 START");
        check("MIDI LEARN names: T3 L.CHOP, T3 L.LEVEL (the LAYER's), T3 CHOP, T3 START", ok);
    }
    check("START and END are learnable SOUND knobs (no longer '-')",
          ml_knob_real(&DMODELS[DM_SMPL].edit[6]) && ml_knob_real(&DMODELS[DM_SMPL].edit[7]) && motion_param(P_E6) &&
              motion_param(P_E7));
}

/* ---------------------------------------------------------------- SLOT */
static void t_slot_list(void)
{
    uint32_t i, n = slot_nchops(2), ok = 1, lo_prev = 0, d = 1;
    check("DRUMS: 16 samples (16 zones)", n == 16u);
    for (i = 0; i < n; i++) {
        int32_t o16;
        uint32_t zi = smp_slot_zone(2, SMP_SLOT_V(i), &o16), j;
        const smp_zone_t *z = smp_zone(zi);
        uint32_t lo = z->lo;
        ok &= zi != 0xFFFFu && o16 == 0 && lo >= lo_prev;
        lo_prev = lo;
        for (j = 0; j < i; j++) {
            int32_t q;
            d &= smp_zone(smp_slot_zone(2, SMP_SLOT_V(j), &q))->off != z->off;
        }
    }
    check("SLOT 1..16: each a sample of its own, in key order, played at its root", ok && d);
    check("SLOT 1 is the first chop (key 60's sample)", smp_zone(smp_slot_zone(2, SMP_SLOT_V(0), &(int32_t){0}))->off ==
                                                           smp_zone(smp_find(2, 60))->off);
    {
        int32_t o;
        ok = smp_slot_zone(2, -100, &o) == smp_slot_zone(2, SMP_SLOT_V(0), &o);
        check("SLOT below 1 (a stray value) plays the first sample", ok);
    }
}
static void t_slot_text(void)
{
    char v[16];
    const char *u;
    ui_host_init();
    host_smpl_old(TSEL);
    TSEL->p[P_E4] = 2;
    param_format(&DMODELS[DM_SMPL].edit[5], SMP_SLOT_V(2), v, &u);
    check("SLOT text: 3/16", !strcmp(v, "3/16"));
    param_format(&DMODELS[DM_SMPL].edit[5], 62, v, &u);
    check("SLOT text of a note from before SLOT: its sample (62: 3/16)", !strcmp(v, "3/16"));
    TSEL->p[P_E4] = 0;
    memset((void *)SMP_USER_XIP(0), 0xFF, 0x1000);   /* SAMPLE1 emptied */
    smp_user_scan(0);
    smp_slots_sync();
    param_format(&DMODELS[DM_SMPL].edit[5], SMP_SLOT_V(0), v, &u);
    check("SLOT text of an empty user slot: --", !strcmp(v, "--"));
    TSEL->p[P_LSET] = 2;
    param_format(&TP[P_LKEY], SMP_SLOT_V(15), v, &u);
    check("the LAYER's SLOT reads the LAYER's SET: 16/16", !strcmp(v, "16/16"));
}
static void t_slot_knob(void)
{
    uint32_t i, ok = 1;
    char v[16];
    const char *u;
    ui_host_init();
    host_smpl_def(TSEL);
    TSEL->p[P_LSET] = 2;
    TSEL->p[P_LKEY] = SMP_SLOT_V(0);
    ui.home = 0;
    ui.page = (uint8_t)page_first(FAM_LAY);
    ui.force = 1;
    ui_frame();
    for (i = 1; i < 16u; i++) {
        turn(EN_K2, 1);
        ui_frame();
        ok &= TSEL->p[P_LKEY] == SMP_SLOT_V(i);
    }
    turn(EN_K2, 1);
    ui_frame();
    check("LAYER SLOT: a detent a sample, 1 .. 16, stops at 16", ok && TSEL->p[P_LKEY] == SMP_SLOT_V(15));
    TSEL->p[P_LKEY] = 64;                           /* a note from before SLOT (chop 5's key) */
    turn(EN_K2, 1);
    ui_frame();
    param_format(&TP[P_LKEY], TSEL->p[P_LKEY], v, &u);
    check("a detent on a note from before SLOT: from its sample on", TSEL->p[P_LKEY] < 0 &&
                                                                          TSEL->p[P_LKEY] == smp_slot_of(2, 64) + 1 - 16);
    TSEL->p[P_LKEY] = SMP_SLOT_V(12);
    turn(EN_K1, -1);                                /* SET: DRUMS (16) -> BASS (8) */
    ui_frame();
    check("SET changed: SLOT clamped to the new set's samples (8/8)",
          TSEL->p[P_LSET] == 1 && TSEL->p[P_LKEY] == SMP_SLOT_V(7));
    host_smpl_old(TSEL);
    TSEL->p[P_E4] = 0;
    TSEL->p[P_E5] = SMP_SLOT_V(12);
    memset((void *)SMP_USER_XIP(2), 0xFF, 0x1000);  /* SAMPLE3 emptied */
    smp_user_scan(2);
    smp_slots_sync();
    ml_set(TSEL, P_E4, 127);                        /* a learned CC: SET -> SAMPLE3 (empty) */
    check("SET by MIDI LEARN: SLOT kept inside the new set (an empty set: 1)", TSEL->p[P_E4] == SMP_NALL - 1 &&
                                                                                  TSEL->p[P_E5] == SMP_SLOT_V(0));
}
static void t_slot_play(void)
{
    uint32_t i, ok = 1;
    for (i = 0; i < slot_nchops(2); i++) {       /* a sample whose root key plays it: SLOT = that note, exactly */
        int32_t o;
        const smp_zone_t *z = smp_zone(smp_slot_zone(2, SMP_SLOT_V(i), &o));
        uint32_t key = (uint32_t)z->root16 / 16u, zk = smp_find(2, key);
        int16_t a[8] = {0, 127, 127, 0, 2, (int16_t)key, 0, 0}, b[8] = {0, 127, 127, 0, 2, SMP_SLOT_V(i), 0, 127};
        if (zk == 0xFFFFu || smp_zone(zk)->off != z->off || smp_zone(zk)->root16 != (int16_t)(key * 16u))
            continue;
        smpl_raw(a);
        hit(wa, SECS(0.5));
        smpl_raw(b);
        hit(wb, SECS(0.5));
        ok &= !memcmp(wa, wb, sizeof(int32_t) * SECS(0.5)) && peak(wa, SECS(0.5)) > 0;
    }
    check("SLOT n = the old KEY at that sample's root, bit for bit", ok);
    {
        int16_t a[8] = {0, 127, 127, 0, 2, SMP_SLOT_V(0), 0, 127}, b[8] = {0, 127, 127, 0, 2, SMP_SLOT_V(1), 0, 127};
        smpl_raw(a);
        hit(wa, SECS(0.3));
        smpl_raw(b);
        hit(wb, SECS(0.3));
        check("two chops of a slot: each sounds, and they differ",
              peak(wa, SECS(0.3)) > 0 && peak(wb, SECS(0.3)) > 0 && memcmp(wa, wb, sizeof(int32_t) * SECS(0.3)));
    }
    {
        int16_t a[8] = {5, 127, 127, 0, 2, 60, 0, 127}, b[8] = {5, 127, 127, 0, 2, SMP_SLOT_V(0), 0, 127};
        smpl_raw(a);
        hit(wa, SECS(0.5));
        smpl_raw(b);
        hit(wb, SECS(0.5));
        check("TUNE pitches a SLOT as it pitched a KEY (+5)", !memcmp(wa, wb, sizeof(int32_t) * SECS(0.5)));
    }
    {
        static int32_t la[SECS(0.5)];
        host_init();
        host_smpl_def(&trk[0]);
        trk[0].p[P_LLEVEL] = 100;
        trk[0].p[P_LSET] = 2;
        trk[0].p[P_LKEY] = 62;
        trk[0].p[P_LTUNE] = 3;
        hit(la, SECS(0.5));
        host_init();
        host_smpl_def(&trk[0]);
        trk[0].p[P_LLEVEL] = 100;
        trk[0].p[P_LSET] = 2;
        trk[0].p[P_LKEY] = (int16_t)SMP_SLOT_V(smp_slot_of(2, 62));
        trk[0].p[P_LTUNE] = 3;
        hit(wb, SECS(0.5));
        check("LAYER: SLOT of chop 3 = the old LKEY 62, bit for bit", !memcmp(la, wb, sizeof la));
    }
    user_slot(1, (const uz_t[]){{3000, 0, 59, 48}, {2000, 60, 127, 72}}, 2);
    {
        int32_t o;
        check("a user slot with 2 samples: SLOT 1/2, 2/2 in key order",
              slot_nchops(1u) == 2u && smp_zone(smp_slot_zone(1u, SMP_SLOT_V(0), &o))->n == 3000u &&
                  smp_zone(smp_slot_zone(1u, SMP_SLOT_V(1), &o))->n == 2000u);
        check("SLOT past the set's N (a value set for a bigger set) plays its last sample",
              smp_slot_zone(1u, SMP_SLOT_V(9), &o) == smp_slot_zone(1u, SMP_SLOT_V(1), &o));
    }
}

/* ---------------------------------------------------------------- conversion */
static void t_conv(void)
{
    int32_t tu;
    check("conv: a root note -> its sample, TUNE kept",
          (tu = 2, smp_slot_conv(2, 62, &tu)) == SMP_SLOT_V(smp_slot_of(2, 62)) && tu == 2);
    user_slot(1, (const uz_t[]){{3000, 30, 59, 48}, {2000, 60, 127, 72}}, 2);
    tu = 1;
    check("conv: 50 (a zone of root 48) -> its sample, TUNE +2",
          smp_slot_conv(1, 50, &tu) == SMP_SLOT_V(smp_slot_of(1, 50)) && tu == 3);
    tu = 23;
    check("conv: 50 with TUNE 23: no room for +2: the note kept (plays as before)", smp_slot_conv(1, 50, &tu) == 50 && tu == 23);
    tu = 0;
    check("conv: 20 (no sample there) -> the nearest (the lowest zone, 30..59), TUNE kept",
          smp_slot_conv(1, 20, &tu) == SMP_SLOT_V(0) && tu == 0);
    tu = 0;
    check("conv: a SLOT value stays", smp_slot_conv(2, SMP_SLOT_V(7), &tu) == SMP_SLOT_V(7) && tu == 0);
    memset((void *)SMP_USER_XIP(2), 0xFF, 0x1000);
    smp_user_scan(2);
    smp_slots_sync();
    tu = 0;
    check("conv: an empty user slot: the note kept", smp_slot_conv(2, 40, &tu) == 40 && tu == 0);
    user_slot(0, &(uz_t){4000, 0, 127, 60}, 1);
    tu = 0;
    check("conv: a one-sample user slot, KEY 36 (root 60) -> 1/1, TUNE -24",
          smp_slot_conv(0, 36, &tu) == SMP_SLOT_V(0) && tu == -24);
    tu = -3;
    check("conv: .. with TUNE -3: -27 does not fit: the note kept", smp_slot_conv(0, 36, &tu) == 36 && tu == -3);
}

/* a project from before SLOT (KEY notes, START / END 0): saved, loaded after a power cycle, converted, the same sound */
static void t_project(void)
{
    static int32_t a[2][SECS(0.5)];
    static const int16_t K[2][8] = {{1, 127, 127, 0, 0, 50, 0, 0}, {23, 127, 127, 0, 0, 50, 0, 0}};
    uint32_t k;
    fresh();
    user_slot(0, (const uz_t[]){{3000, 30, 59, 48}, {2000, 60, 127, 72}}, 2);   /* a zone of root 48 under key 50 */
    for (k = 0; k < 2u; k++) {                      /* the sound before: the notes as KEY (the stored form), track k */
        uint32_t i;
        track_t keep;
        host_init();
        host_smpl_def(&trk[k]);
        for (i = 0; i < 8u; i++)
            trk[k].p[P_E0 + i] = K[k][i];
        keep = trk[k];
        host_init();
        trk[0] = keep;
        trk[0].p[P_LLEVEL] = 0;
        hit(a[k], SECS(0.5));
    }
    fresh();
    user_slot(0, (const uz_t[]){{3000, 30, 59, 48}, {2000, 60, 127, 72}}, 2);
    for (k = 0; k < 2u; k++) {
        uint32_t i;
        host_smpl_def(&trk[k]);
        for (i = 0; i < 8u; i++)
            trk[k].p[P_E0 + i] = K[k][i];
    }
    trk[2].p[P_LSET] = 0;
    trk[2].p[P_LKEY] = 38;
    trk[2].p[P_LTUNE] = 0;
    trk[3].p[P_LSET] = 0;
    trk[3].p[P_LKEY] = 20;
    project_save(0);
    check("the old project saved as it was (KEY 50, END 0 in flash)", proj_slot[0].t[0].p[P_E5] == 50 &&
                                                                          proj_slot[0].t[0].p[P_E7] == 0);
    power_cycle();
    project_load(0);
    check("loaded: KEY 50 -> its sample, TUNE 1 -> 3, END 0 -> 127",
          trk[0].p[P_E5] == SMP_SLOT_V(smp_slot_of(0, 50)) && trk[0].p[P_E0] == 3 && trk[0].p[P_E7] == 127 &&
              trk[0].p[P_E6] == 0);
    check("loaded: KEY 50 with TUNE 23 kept as the note (no room for +2)", trk[1].p[P_E5] == 50 && trk[1].p[P_E0] == 23);
    check("loaded: LAYER SLOT 38 -> its sample, 20 -> the nearest (the first)",
          trk[2].p[P_LKEY] == SMP_SLOT_V(smp_slot_of(0, 38)) && trk[3].p[P_LKEY] == SMP_SLOT_V(0));
    check("loaded: not marked as edited", !slot_dirty(0));
    {                                               /* a cue into the slot stages the same knobs (project.c) */
        static int16_t o[NTRK][P_COUNT];
        cue_stage_knobs(&proj_slot[0], o);
        check("a cue's staged knobs: converted as a LOAD's", !memcmp(o[0], trk[0].p, sizeof o[0]) &&
                                                               !memcmp(o[1], trk[1].p, sizeof o[1]) &&
                                                               o[2][P_LKEY] == trk[2].p[P_LKEY]);
    }
    {
        static track_t loaded[2];
        loaded[0] = trk[0];
        loaded[1] = trk[1];
    for (k = 0; k < 2u; k++) {
        static int32_t b[SECS(0.5)];
        track_t keep = loaded[k];
        uint32_t i;
        host_init();
        trk[0] = keep;
        trk[0].p[P_LLEVEL] = 0;
        for (i = 0; i < NDV; i++)
            trk[0].v[i].active = trk[0].lv[i].active = 0;
        drum_play(&trk[0], 127, 0);
        render_track(&trk[0], b, SECS(0.5));
        check(k ? "loaded track 2 plays as before, bit for bit" : "loaded track 1 plays as before, bit for bit",
              !memcmp(a[k], b, sizeof b));
    }
    }
}

/* a LOCK / MOTION event holding an old KEY: played as it was (the note, not clamped into SLOT's range) */
static void t_locks(void)
{
    host_init();
    host_smpl_old(&trk[0]);
    trk[0].p[P_E5] = SMP_SLOT_V(0);
    memset(&mo.b, 0, sizeof mo.b);
    trk[0].step[3].on = 1;
    lk_put(&mo.b, lk_key(0, 3, P_E5), 50, 1);
    lk_put(&mo.b, lk_key(0, 3, P_E6), 64, 1);
    motion_step(&trk[0], 3, MS_ALL);
    check("a LOCK of the old KEY (50) plays the note (pitched as before), a START lock its value",
          trk[0].p[P_E5] == 50 && trk[0].p[P_E6] == 64);
    motion_step(&trk[0], 4, MS_ALL);
    check(".. and lets go after its step", trk[0].p[P_E5] == SMP_SLOT_V(0) && trk[0].p[P_E6] == 0);
    memset(&mo.b, 0, sizeof mo.b);
    lk_put(&mo.b, lk_key(0, 3, P_E5), SMP_SLOT_V(4), 1);
    motion_step(&trk[0], 3, MS_ALL);
    check("a LOCK of SLOT 5 plays SLOT 5", trk[0].p[P_E5] == SMP_SLOT_V(4));
    memset(&mo.b, 0, sizeof mo.b);
}

/* ---------------------------------------------------------------- START / END */
static void t_start_end(void)
{
    static int16_t K[8] = {0, 127, 127, 0, 0, 0, 0, 127};
    uint32_t n0, n1, ok;
    int32_t p, x;
    const smp_zone_t *z;
    K[5] = SMP_SLOT_V(0);
    smpl_raw(K);
    hit(wa, SECS(1));
    n0 = last_sound(wa, SECS(1));
    {
        static int16_t D[8] = {0, 127, 127, 0, 0, 60, 0, 0};   /* the defaults as stored before: KEY 60 (chop 1), END 0 */
        smpl_raw(D);
        hit(wb, SECS(1));
        check("START 0 / END 127 = START / END as stored before (0 / 0), bit for bit", !memcmp(wa, wb, sizeof(int32_t) * SECS(1)));
    }
    K[6] = 64;
    smpl_raw(K);
    drum_play(&trk[0], 127, 0);
    z = smp_zone((uint32_t)trk[0].v[0].sv.s[4]);
    ref_state(z, (z->n * 64u) >> 7, &p, &x);
    ok = trk[0].v[0].sv.ph[0] == ((z->n * 64u) >> 7) + 1u;
    {
        int32_t q = p, y = x;                           /* the next sample decoded from the state at START */
        uint32_t pos = (z->n * 64u) >> 7, b = smp_zone_data(z)[pos >> 1], c = (pos & 1u) ? b >> 4 : b & 15u;
        int32_t st = IMA_STEP[y], vd = st >> 3;
        vd += (c & 4u) ? st : 0;
        vd += (c & 2u) ? st >> 1 : 0;
        vd += (c & 1u) ? st >> 2 : 0;
        q = clamp(q + ((c & 8u) ? -vd : vd), -32768, 32767);
        ok &= trk[0].v[0].sv.s[3] == q;
    }
    render_track(&trk[0], wb, SECS(1));
    n1 = last_sound(wb, SECS(1));
    check("START 64: from the middle, the decoder's state there exactly", ok);
    check("START 64: about half as long", n1 > n0 * 4u / 10u && n1 < n0 * 6u / 10u);
    K[6] = 0;
    K[7] = 31;
    smpl_raw(K);
    hit(wb, SECS(1));
    n1 = last_sound(wb, SECS(1));
    check("END 31: the first quarter, the same start", n1 > n0 * 2u / 10u && n1 < n0 * 3u / 10u &&
                                                         !memcmp(wa, wb, sizeof(int32_t) * (n1 / 2u)));
    K[6] = 100;
    K[7] = 20;
    smpl_raw(K);
    hit(wb, SECS(1));
    n1 = last_sound(wb, SECS(1));
    check("END below START plays as END = START (1/128 of the sample)", n1 > 0 && n1 < n0 / 40u);
    K[6] = 127;
    K[7] = 127;
    smpl_raw(K);
    hit(wb, SECS(1));
    check("START 127: the last 1/128, sound", last_sound(wb, SECS(1)) > 0);
}
static void t_user_start(void)
{
    static int16_t K[8] = {0, 127, 127, 0, 0, 0, 96, 127};
    const smp_zone_t *z;
    int32_t p, x;
    uint32_t pos;
    user_slot(0, &(uz_t){9000, 0, 127, 60}, 1);
    K[5] = SMP_SLOT_V(0);
    smpl_raw(K);
    drum_play(&trk[0], 127, 0);
    z = smp_zone((uint32_t)trk[0].v[0].sv.s[4]);
    pos = (z->n * 96u) >> 7;
    {                                               /* the reference: decoded from the slot's own data */
        uint32_t i;
        int32_t q = 0, y = 0;
        for (i = 0; i < pos; i++) {
            uint32_t b = smp_zone_data(z)[i >> 1], c = (i & 1u) ? b >> 4 : b & 15u;
            int32_t st = IMA_STEP[y], vd = st >> 3;
            vd += (c & 4u) ? st : 0;
            vd += (c & 2u) ? st >> 1 : 0;
            vd += (c & 1u) ? st >> 2 : 0;
            q = clamp(q + ((c & 8u) ? -vd : vd), -32768, 32767);
            y = clamp(y + IMA_IDX[c & 7u], 0, 88);
        }
        p = q;
        x = y;
    }
    check("a user slot: START 96 from the main loop's states, exactly",
          trk[0].v[0].sv.ph[0] == pos + 1u && smp_seek_at((uint32_t)trk[0].v[0].sv.s[4], 96, &(int32_t){0}, &(int32_t){0}) &&
              (smp_seek_at((uint32_t)trk[0].v[0].sv.s[4], 96, &p, &x), 1));
    {
        int32_t sp, sx;
        smp_seek_at((uint32_t)trk[0].v[0].sv.s[4], 96, &sp, &sx);
        check("a user slot's START state = the decoder's", sp == p && sx == x);
    }
    smp_user_gen++;                                 /* an upload changed it: the states stale until the main loop */
    check("stale states (a slot just changed) are not used", !smp_seek_at((uint32_t)trk[0].v[0].sv.s[4], 96, &p, &x));
    smp_slots_sync();
    check(".. the main loop works them out again", smp_seek_at((uint32_t)trk[0].v[0].sv.s[4], 96, &p, &x));
    user_slot(1, (const uz_t[]){{3000, 0, 59, 48}, {2000, 60, 127, 72}}, 2);
    K[4] = 1;
    K[5] = SMP_SLOT_V(1);
    smpl_raw(K);
    drum_play(&trk[0], 127, 0);
    check("a user slot's second sample: START from its beginning (states for the first sample only), END kept",
          trk[0].v[0].sv.ph[0] == 1u && trk[0].v[0].sv.ph[2] == 2000u);
}

/* ---------------------------------------------------------------- Plan 2 Task 6: the device's cuts (R8) */
/* the slot's timeline decoded the reference way: each zone from 0 / 0 at its own start, at its place (off * 2 ..);
 * the positions no zone holds (a pad nibble) marked */
static int32_t tlref[0x24000];
static uint8_t tlgap[0x24000];
static uint32_t ref_timeline(uint32_t k)
{
    uint32_t j, i, tl = slot_tl_len(k);
    memset(tlgap, 1, sizeof tlgap);
    for (j = 0; j < usr_nz[k]; j++) {
        const smp_zone_t *z = &usr_zone[k][j];
        int32_t p = 0, x = 0;
        for (i = 0; i < z->n; i++) {
            uint32_t pos = z->off * 2u + i, b = smp_slot_base(k)[pos >> 1], c = (pos & 1u) ? b >> 4 : b & 15u;
            int32_t st = IMA_STEP[x], vd = st >> 3;
            vd += (c & 4u) ? st : 0;
            vd += (c & 2u) ? st >> 1 : 0;
            vd += (c & 1u) ? st >> 2 : 0;
            p = clamp(p + ((c & 8u) ? -vd : vd), -32768, 32767);
            x = clamp(x + IMA_IDX[c & 7u], 0, 88);
            tlref[pos] = p;
            tlgap[pos] = 0;
        }
    }
    return tl;
}
static uint32_t ref_seq(uint32_t a, uint32_t e, int32_t *out)   /* the reference's samples in [a, e) */
{
    uint32_t n = 0;
    for (; a < e; a++)
        if (!tlgap[a])
            out[n++] = tlref[a];
    return n;
}
static dvoice_t *tv(void)                           /* track 0's voice sounding */
{
    uint32_t i;
    for (i = 0; i < NDV; i++)
        if (trk[0].v[i].active)
            return &trk[0].v[i];
    return 0;
}
/* the source samples track 0's voice plays from its hit to its end (the decoder's, before interpolation) */
static uint32_t voice_seq(int32_t *out, uint32_t max)
{
    dvoice_t *v = tv();
    uint32_t n = 0;
    if (!v)
        return 0;
    out[n++] = v->sv.s[3];
    while (n < max && smp_step1(v))
        out[n++] = v->sv.s[3];
    return n;
}
/* track 0 on SAMPLE k, PLAY CHOP, START st / END en, no LAYER: chop c hit */
static void chop_hit(uint32_t k, uint32_t c, int16_t st, int16_t en)
{
    host_init();
    host_smpl_def(&trk[0]);
    trk[0].p[P_E4] = (int16_t)k;
    trk[0].p[P_SPLAY] = 1;
    trk[0].p[P_LLEVEL] = 0;
    trk[0].p[P_E6] = st;
    trk[0].p[P_E7] = en;
    drum_play(&trk[0], 127, (int32_t)c);
}
static int32_t sqa[0x24000], sqr[0x24000];
static void t_cuts_zones(void)                      /* the fixture's 16-chop set (16 zones of 1960, contiguous) */
{
    uint32_t i, n, m, s, e, ok = 1;
    uint8_t *sp = hflash + smp_user_base(2) + 480u;
    check("no device cuts: the chops are the zones (slot_nchops)", slot_nchops(2) == 16u && slot_nchops(0) == 8u &&
                                                                     slot_nchops(3) == 0u && !usr_cuts[2].n);
    memset(sp, 0xFF, 32);
    smp_user_scan(2);
    smp_slots_sync();
    check("a 0xFF header spare: no device cuts", !usr_cuts[2].n && slot_nchops(2) == 16u);
    for (i = 0; i < 16u; i++) {
        slot_cuts_revert(2);
        chop_hit(2, i, 0, 127);
        render_track(&trk[0], wa, SECS(0.25));
        ok &= slot_cuts_equal(2, 16) == 0 && usr_cuts[2].n == 16u;
        chop_hit(2, i, 0, 127);
        render_track(&trk[0], wb, SECS(0.25));
        ok &= !memcmp(wa, wb, sizeof(int32_t) * SECS(0.25)) && peak(wa, SECS(0.25)) > 0;
    }
    check("EQUAL 16 on a 16-chop set (the cuts at its zones' boundaries): chop i renders bit-identical to zone i", ok);
    ref_timeline(2);
    ok = slot_cuts_equal(2, 8) == 0 && slot_nchops(2) == 8u;
    for (i = 0; i < 8u; i++) {
        chop_hit(2, i, 0, 127);
        n = voice_seq(sqa, 0x24000);
        ok &= chop_span(2, i, &s, &e) && s == i * 2u * FX_DRUM_LEN && e == s + 2u * FX_DRUM_LEN;
        m = ref_seq(s, e, sqr);
        ok &= n == m && !memcmp(sqa, sqr, sizeof(int32_t) * n);
    }
    check("EQUAL 8 on it: each chop plays on across its zone join, = the two streams decoded (the decoder reset there)", ok);
    {
        int32_t dj = 0, dmax = 0;
        chop_hit(2, 3, 0, 127);
        n = voice_seq(sqa, 0x24000);
        for (i = 1; i < n; i++) {
            int32_t d = abs(sqa[i] - sqa[i - 1u]);
            if (i == FX_DRUM_LEN)
                dj = d;
            else
                dmax = d > dmax ? d : dmax;
        }
        m = ref_seq(6u * FX_DRUM_LEN, 8u * FX_DRUM_LEN, sqr);
        check("the join: no step beyond the source's own (its streams' start)", n == m && dj == abs(sqr[FX_DRUM_LEN] - sqr[FX_DRUM_LEN - 1u]));
        chop_hit(2, 3, 0, 127);
        render_track(&trk[0], wa, SECS(0.5));
        check(".. and the render sounds past the join (two zones' length)", last_sound(wa, SECS(0.5)) > 2u * 2u * FX_DRUM_LEN - 200u);
        (void)dmax;
    }
    chop_hit(2, 2, 96, 127);                         /* START inside a chop across a join: its second zone */
    smp_slots_sync();
    chop_hit(2, 2, 96, 127);
    n = voice_seq(sqa, 0x24000);
    chop_span(2, 2, &s, &e);
    m = ref_seq(s + (((e - s) * 96u) >> 7), e, sqr);
    check("START 96 in a chop across a join: from the main loop's state, in the second zone, exactly", n == m &&
          !memcmp(sqa, sqr, sizeof(int32_t) * n));
    chop_hit(2, 11, 0, 127);                         /* a step on chop 12 after N -> 8: silent, as without cuts */
    n = voice_seq(sqa, 0x24000);
    check("N 8: a hit on chop 12 plays nothing (no voice; final review I2)", n == 0u && !smpl_playable(&trk[0]));
    chop_hit(2, 8, 0, 127);
    check("N 8: chop 9, the first past N, plays nothing", voice_seq(sqa, 0x24000) == 0u);
    chop_hit(2, 7, 0, 127);                          /* the last chop N still plays */
    n = voice_seq(sqa, 0x24000);
    chop_span(2, 7, &s, &e);
    m = ref_seq(s, e, sqr);
    check("N 8: chop 8 (the last) plays", n == m && n && !memcmp(sqa, sqr, sizeof(int32_t) * n));
    check(".. the step edit's clamp follows slot_nchops", chop_clamp(&trk[0], 11) == 7 && chop_clamp(&trk[0], 3) == 3);
    {
        int32_t o;
        trk[0].p[P_SPLAY] = 0;                       /* KEY: the CHOP knob picks a device chop */
        trk[0].p[P_E5] = (int16_t)SMP_SLOT_V(5);
        check("KEY: the CHOP knob's chop 6 = device chop 6 (its zone the chop's first)",
              smpl_zone(&trk[0], &o) == (0x8000u | 2u << 5 | 10u) && smp_slot_of(2, SMP_SLOT_V(15)) == 7);
    }
    ok = slot_cuts_equal(2, 8) == 0;                 /* a cut moved (across joins too): its own state worked out only */
    for (i = 1; i < 8u; i++) {
        int16_t p0[16];
        uint8_t x0[16];
        ok &= slot_cut_move(2, i, (i & 1u) ? 2500 : -2300) >= 0 && usr_cuts[2].ok;
        memcpy(p0, usr_cuts[2].p, sizeof p0);
        memcpy(x0, usr_cuts[2].x, sizeof x0);
        cuts_states(2, 0, 15u);
        ok &= !memcmp(p0, usr_cuts[2].p, sizeof p0) && !memcmp(x0, usr_cuts[2].x, sizeof x0);
    }
    check("a cut moved: its state alone worked out (from the chop before it) = all of them worked out again", ok);
    {                                                /* a hit while the states are not worked out: no voice taken, the
                                                      * one sounding not cut (CUT ON) */
        uint32_t a0 = 0, a1 = 0, q;
        chop_hit(2, 1, 0, 127);
        trk[0].p[P_SCUT] = 1;
        for (q = 0; q < NDV; q++)
            a0 |= (uint32_t)trk[0].v[q].active << q;
        usr_cuts[2].ok = 0;
        drum_play(&trk[0], 127, 2);
        for (q = 0; q < NDV; q++)
            a1 |= (uint32_t)trk[0].v[q].active << q;
        cuts_states(2, 0, 15u);
        trk[0].p[P_SCUT] = 0;
        check("a device chop hit before its states are worked out: no voice taken, the one sounding not cut",
              a0 && a1 == a0);
    }
    slot_cuts_revert(2);
    check("REVERT: the zones again", !usr_cuts[2].n && slot_nchops(2) == 16u);
}
static void t_cuts_loop(void)                       /* one 4 s zone (a loop uploaded whole) */
{
    uint32_t tl, i, n, m, s, e, s3, e3, s4, e4 = 0, s5, e5, c5, ok = 1;
    user_slot(0, &(uz_t){88200, 0, 127, 60}, 1);
    tl = ref_timeline(0);
    check("EQUAL 8 on a one-zone loop: 8 chops", tl == 88200u && slot_cuts_equal(0, 8) == 0 && slot_nchops(0) == 8u);
    for (i = 0; i < 8u; i++)
        ok &= chop_span(0, i, &s, &e) && e - s + 1u >= tl / 8u && e - s <= tl / 8u + 1u && (!i || s == e4) && ((e4 = e), 1);
    check(".. each n / 8 (+-1), end to start", ok && e4 == tl);
    chop_hit(0, 3, 0, 127);
    n = voice_seq(sqa, 0x24000);
    chop_span(0, 3, &s3, &e3);
    m = ref_seq(s3, e3, sqr);
    check(".. chop 3 = the reference decoded from 3n/8 (the state there worked out on the device)",
          s3 == 3u * tl / 8u && n == m && !memcmp(sqa, sqr, sizeof(int32_t) * n));
    chop_span(0, 5, &c5, &e);
    ok = slot_cut_move(0, 5, 500) >= 0;
    chop_span(0, 4, &s4, &e4);
    chop_span(0, 5, &s5, &e5);
    ok &= e4 == c5 + 500u && s5 == e4;
    chop_hit(0, 4, 0, 127);
    n = voice_seq(sqa, 0x24000);
    chop_hit(0, 5, 0, 127);
    n += voice_seq(sqa + n, 0x24000 - n);
    m = ref_seq(s4, e5, sqr);
    check("moving cut 5 by +500: chop 4 ends where chop 5 starts, and the two together = the span uninterrupted",
          ok && n == m && !memcmp(sqa, sqr, sizeof(int32_t) * n));
    slot_cut_move(0, 5, 100000);
    chop_span(0, 5, &s5, &e5);
    ok = s5 == e5 - 64u;
    slot_cut_move(0, 5, -100000);
    chop_span(0, 4, &s4, &e4);
    ok &= e4 == s4 + 64u;
    slot_cut_move(0, 1, -100000);
    chop_span(0, 1, &s, &e);
    ok &= s == 64u;
    slot_cut_move(0, 7, 100000);
    chop_span(0, 7, &s, &e);
    ok &= s == tl - 64u && e == tl;
    ok &= slot_cut_move(0, 0, 10) < 0 && slot_cut_move(0, 8, 10) < 0;
    check("a cut stops 64 samples from its neighbours (and the ends); cut 0 / cut N are not cuts", ok);
    ok = slot_cuts_equal(0, 1) == 0 && slot_nchops(0) == 1u && chop_span(0, 0, &s, &e) && s == 0 && e == tl &&
         !chop_span(0, 1, &s, &e);
    check("N 1: one chop, the whole loop", ok);
    check("N 17 / N 0 refused (N kept)", slot_cuts_equal(0, 17) < 0 && slot_cuts_equal(0, 0) < 0 && slot_nchops(0) == 1u);
    slot_cuts_equal(0, 8);
    chop_hit(0, 3, 64, 127);                         /* START: the chop's states worked out in the main loop, lazily */
    check("START 64 in a device chop, the first hit: from the chop's start (its states not worked out yet)",
          tv() && tv()->sv.ph[0] == s3 + 1u);
    smp_slots_sync();
    chop_hit(0, 3, 64, 127);
    n = voice_seq(sqa, 0x24000);
    m = ref_seq(s3 + (((e3 - s3) * 64u) >> 7), e3, sqr);
    check(".. then from START 64 exactly (the main loop's states)", n == m && !memcmp(sqa, sqr, sizeof(int32_t) * n));
    chop_hit(0, 3, 0, 31);
    n = voice_seq(sqa, 0x24000);
    m = ref_seq(s3, s3 + (((e3 - s3) * 32u) >> 7), sqr);
    check("END 31 in a device chop: its first quarter", n == m && !memcmp(sqa, sqr, sizeof(int32_t) * n));
    chop_hit(0, 3, 0, 127);
    trk[0].p[P_SLOOP] = 1;                           /* LOOP FWD inside a one-zone chop */
    drum_play(&trk[0], 127, 3);
    render_track(&trk[0], wa, SECS(1));
    check("LOOP FWD in a device chop: still sounding after twice its length", tv() != 0 && last_sound(wa, SECS(1)) == SECS(1));
}
static void t_cuts_header(void)                     /* the header's spare bytes: N, flags, 15 x u16 (timeline / 65536) */
{
    uint8_t *sp = hflash + smp_user_base(1) + 480u;
    uint32_t tl, s, e;
    static const uint8_t C4[8] = {4, 0, 0x00, 0x40, 0x00, 0x80, 0x00, 0xC0};
    user_slot(1, &(uz_t){40000, 0, 127, 60}, 1);
    tl = slot_tl_len(1);
    memset(sp, 0xFF, 32);
    memcpy(sp, C4, sizeof C4);
    smp_user_scan(1);
    smp_slots_sync();
    check("the header's cuts read at the scan: N 4 at 1/4 2/4 3/4", slot_nchops(1) == 4u && chop_span(1, 1, &s, &e) &&
                                                                   s == tl / 4u && e == tl / 2u);
    sp[5] = 0x30;                                    /* 0x3000 < 0x4000: not increasing */
    smp_user_scan(1);
    check("cuts out of order: none", !usr_cuts[1].n && slot_nchops(1) == 1u);
    sp[5] = 0x80;
    sp[0] = 17;
    smp_user_scan(1);
    check("N 17 in the header: none", !usr_cuts[1].n);
    sp[0] = 0;
    smp_user_scan(1);
    check("N 0 in the header: none", !usr_cuts[1].n);
}

/* review fix round 1 (I1): WRITE then the scan gives the cuts back: a cut at a zone's start exactly (the chop never
 * crosses that join), any other within a sample (exactly up to a timeline of 65,536). Zones as the web editor packs
 * them: random lengths, odd ones too, each starting on a byte (a pad nibble after an odd one) */
static int rt_hdr(uint32_t k, uint32_t off, const uint8_t *p, uint32_t n)   /* (editor_sample.c's write, faked) */
{
    memcpy(hflash + smp_user_base(k) + off, p, n);
    return 0;
}
static uint32_t rt_rnd(uint32_t *x) { return *x = *x * 1103515245u + 12345u, *x >> 8; }
static void t_cuts_roundtrip(void)
{
    static const uint32_t TL[5] = {3000, 40000, 65536, 90001, 137000};
    uint32_t seed = 4242u, r, t, i, j, nz, w[16], ws, tl, cut[15], zs[16], ok_z = 1, ok_a = 1, ok_x = 1, nzc = 0, na = 0;
    uz_t z[16];
    slot_cuts_hdr = rt_hdr;
    for (r = 0; r < 300u; r++) {
        t = TL[r % 5u];
        nz = 2u + rt_rnd(&seed) % 15u;
        for (ws = 0, i = 0; i < nz; i++)
            ws += w[i] = 1u + rt_rnd(&seed) % 1000u;
        for (i = 0; i < nz; i++) {
            z[i].n = (uint32_t)((uint64_t)t * w[i] / ws);
            z[i].n = (z[i].n < 140u ? 140u : z[i].n) | (rt_rnd(&seed) & 1u);
            z[i].lo = z[i].hi = z[i].root = 60u + i;
        }
        user_slot(3, z, nz);
        tl = slot_tl_len(3);
        for (i = 0; i < nz; i++)
            zs[i] = usr_zone[3][i].off * 2u;
        cuts_set(3, zs + 1, nz);                     /* the zones' starts as cuts */
        ok_z &= slot_cuts_write(3) == 0;
        smp_user_scan(3);
        for (i = 0; i + 1u < nz; i++, nzc++)
            ok_z &= usr_cuts[3].n == nz && usr_cuts[3].cut[i] == zs[i + 1u];
        j = 2u + rt_rnd(&seed) % 15u;                /* any cuts, 64 apart at least */
        for (i = 0; i + 1u < j; i++)
            cut[i] = (uint32_t)((uint64_t)tl * (i + 1u) / j) + rt_rnd(&seed) % (tl / j / 2u) - tl / j / 4u;
        cuts_set(3, cut, j);
        ok_a &= slot_cuts_write(3) == 0;
        smp_user_scan(3);
        for (i = 0; i + 1u < j; i++, na++) {
            uint32_t c = usr_cuts[3].cut[i], d = c > cut[i] ? c - cut[i] : cut[i] - c, near = 0, q;
            for (q = 1; q < nz; q++)
                near |= (zs[q] > cut[i] ? zs[q] - cut[i] : cut[i] - zs[q]) <= 2u;
            ok_a &= usr_cuts[3].n == j && (d <= 1u || (near && d <= 2u));
            ok_x &= tl > 65536u || d == 0u;
        }
    }
    slot_cuts_hdr = 0;
    check("WRITE + scan: every zone-start cut back exactly (300 sets of random zones, timelines 3000 .. 137000)",
          ok_z && nzc > 1000u);
    check(".. any cut within 1 sample (2 when 2 samples from a join: it snaps onto the join, above 65,536)", ok_a && na > 1000u);
    check(".. exactly, up to a timeline of 65,536", ok_x);
}

int main(void)
{
    fresh();
    t_empty();
    fx_slots_default();
    t_fixture();
    t_labels();
    t_slot_list();
    t_slot_text();
    fresh();
    fx_slots_default();
    t_slot_knob();
    fresh();
    fx_slots_default();
    t_slot_play();
    fresh();
    fx_slots_default();
    t_conv();
    t_project();
    t_locks();
    fresh();
    fx_slots_default();
    t_start_end();
    fresh();
    t_user_start();
    fresh();
    fx_slots_default();
    t_cuts_zones();
    fresh();
    t_cuts_loop();
    fresh();
    t_cuts_header();
    t_cuts_roundtrip();
    printf("slot_test: %s (%d failed)\n", fails ? "FAILED" : "ok", fails);
    return fails ? 1 : 0;
}
