/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE (8 tracks, the drum firmware's key map and 1/16, no GLO layer) */
/* PERFORM: the effects of the FX hold layer, on the master. A key pressed while FX is held belongs to the
 * layer (seq.c keyboard_block): it plays no note, sends no MIDI, records nothing, and holds its effect until
 * it is let go (ui_input.c fx_layer opens the layer, ui_draw.c shows the map). The keys (user, 2026-10-07; FMPC-1
 * Plan 2 Task 4, 2026-12-08: Skiff's effects, OCT UP / DN gone):
 *   the black keys from F#3: REPEAT 1/8 1/16 1/32, REVERSE, TAPE STOP, VINYL, GATE, DUB, FLANGER, PHASER, FREEZE (F#5);
 *   the white keys F3 .. F4 (the track keys): REPEAT STEP of tracks 1..8 while held (user, 2026-11-01: they muted
 *   before); G4 LPF, A4 HPF (the sweeps), B4 THROW REVERB, C5 THROW DELAY; the white keys D5 E5 F5 G5 (the last
 *   four): REPEAT STEP's rate 1/4 1/8 1/16 1/32, a tap selects (perf_rate, not saved: 1/16 at power-on). (The ids
 *   grew: MIDI LEARN's maps were reset by Plan 1, midi_learn.c pins the new ones.)
 * REPEAT STEP (seq.c rep_*): sequencer retriggers, no audio buffer. While a track key is held its track plays the step
 * under its playhead at the press again and again (its note, 127 with its accent else 96; no PROB, no RATCH; a step
 * off, a TIE or a track following Grids: the track's last note at 96), its own steps (and Grids' hits) paused, its
 * position running on: let go, the pattern goes on in time. Playing: on the grid of the rate on the Grids clock's
 * 1/16s (seq.c grids_tick: 1/4 every 4th 1/16 from PLAY, 1/8 every 2nd, 1/16 each, 1/32 each and its half: SWING,
 * the tempo and an external clock as the steps), the first on the next grid point; stopped: free-running at the
 * tempo, the first at once. A rate change applies from the next grid point. Several tracks at once.
 * REPEAT and REVERSE start with the Grids clock's next 1/16 (seq.c seq_16th: the block its hits sound from; at once
 * while stopped); the others at once; all end when let go, with a 2.9 ms ramp. Effects of different kinds stack;
 * of the buffer ones (REPEAT, REVERSE, TAPE STOP, FREEZE, VINYL, FLANGER, PHASER) the last pressed plays, and letting
 * it go returns to the one held before.
 * (Skiff phase 9, ported) GATE: the mix chopped on the 1/16s (perf_gate). DUB: the dry mix into the delay, its
 * feedback up (perf_dub). FLANGER, VINYL: the mix through a short delay that moves, in the buffer (perf_mdl).
 * PHASER: Skiff's four first-order allpasses (its chorus bus's PHASER) on the master, swept by a sine over two bars.
 * THROW REVERB / DELAY: the dry mix into the reverb's / delay's send while held (as KNOB 3 THROW at 100, one bus).
 * The buffer: the SLICER's recordings (sl_buf, 8 x 4096 int16 = 64 KB) borrowed as one stereo loop of 16384
 * frames at 22.05 kHz (743 ms). While borrowed, STUT tracks play live; their recordings are dropped afterwards. A
 * REPEAT 1/8 or REVERSE longer than the loop at the tempo (40 BPM) does nothing (the map shows it dimmed).
 * KNOB 1..4 with FX: the macros FILTER (the LPF / HPF), CRUSH, THROW (the dry mix into the delay and reverb
 * sends), DEPTH (the buffer effects' level; GATE: how far it shuts). They go back to 0 (off) when the PERFORM screen
 * goes (user 2026-12-09: ui_input.c fx_layer); perf_kill (the menu, a dialog) stops the buffer effects.
 * Chain: [REPEAT / REVERSE / TAPE / FREEZE / VINYL / FLANGER / PHASER] -> LPF -> HPF -> CRUSH -> GATE, after the
 * master level and before master_out (the limiter); THROW, DUB and the throws act before the buses (fx.c mix_block).
 * Idle (no key, no knob, no ramp left) every stage is skipped: the output is bit-identical. */
enum { PF_R8, PF_R16, PF_R32, PF_REV, PF_LPF, PF_HPF, PF_TAPE, PF_FRZ, PF_VIN, PF_GATE, PF_DUB, PF_FLG, PF_PHS, PF_TRV,
       PF_TDL, PF_T1, PF_N = PF_T1 + NTRK };
#define PF_BIT(e) (1u << (e))
#define PF_REPEAT 0x7u                                         /* the three REPEAT rates */
#define PF_Q (PF_REPEAT | PF_BIT(PF_REV))                      /* start on the 1/16 */
#define PF_BUF (PF_REPEAT | PF_BIT(PF_REV) | PF_BIT(PF_TAPE) | PF_BIT(PF_FRZ) | PF_BIT(PF_VIN) | PF_BIT(PF_FLG) | \
                PF_BIT(PF_PHS))
#define PF_SEND (PF_BIT(PF_DUB) | PF_BIT(PF_TRV) | PF_BIT(PF_TDL))   /* into the sends (perf_pre) */
#define PF_TRK (((1u << NTRK) - 1u) << PF_T1)            /* REPEAT STEP's tracks (seq.c rep_keys) */
enum { PR_4, PR_8, PR_16, PR_32, PR_N };                 /* REPEAT STEP's rates (D5 E5 F5 G5) */
#define PB_FRAMES (NTRK * SL_LEN / 2u)        /* stereo frames in sl_buf: 16384, 743 ms at 22.05 kHz */
#define PB_MAX (2u * PB_FRAMES)               /* the longest loop, 44.1 kHz samples */
#define PB_TAPE 32000u                        /* TAPE STOP takes 1 beat, at most this (it lags a quarter of it) */
#define PB_FREC 4096u                         /* FREEZE: frames it records (186 ms) */
#define PB_GRAIN 2048u                        /* .. its two overlapping grains, samples (46 ms) */
#define HB_MASK 4095u                         /* FLANGER, VINYL: the delay's frames (pb_dtap) */
#define MD_FB 18000                           /* FLANGE: its feedback, Q15 (0.55) */
#define DUB_FB 30800                          /* DUB: the delay's feedback while held, Q15 (0.94; FEEDBACK's most: 0.84) */
#define PH_FB 16384                           /* PHASER: its feedback, Q15 (0.5) */
#define PF_TOP (63 << 8)                      /* filter cutoff index, Q8 (PF_SVF): the LPF's open end */
#define PF_LOW (14 << 8)                      /* .. the LPF sweep's end, the HPF sweep's (and K1's) top */
enum { BM_NONE, BM_LOOP, BM_TAPE, BM_FRZ, BM_FLG, BM_VIN, BM_PHS };

static volatile uint32_t perf_mask;   /* main: the FX button's bit while its layer may own keys, 0 = none */
#define PERF_PAGE 0x80000000u                 /* perf_mask: the PERFORM page is open (MENU PERFORM PAGE): keys are
                                               * the layer's with no button held (no button has this bit) */
static volatile uint8_t perf_kill;    /* main: every key effect off (the menu, a dialog, UBOOT; not the knobs) */
static volatile int8_t perf_k[4];     /* main: the knob macros, 0 = untouched: FILTER -100..100 (- LPF, + HPF),
                                       * CRUSH 0..100, THROW 0..100, DEPTH cut 0..100 (the buffer effects' level) */
static volatile uint32_t kb_layer;    /* ISR: the keys held that are the layer's, a bit per key */
static volatile uint32_t perf_held;   /* ISR: the effects held (PF_*): perf_kh | perf_mh */
static volatile uint32_t perf_kh;     /* ISR: .. by the layer's keys */
static volatile uint32_t perf_mh;     /* ISR: .. by learned MIDI buttons (midi_learn.c ml_holds) */
static volatile uint32_t perf_act;    /* ISR: .. running (a 1/16 one from its start on) */
static uint32_t perf_ord[PF_N], perf_seq;   /* press order: the last pressed buffer effect plays */
static volatile uint8_t perf_rate = PR_16;   /* ISR: REPEAT STEP's rate (a rate key; the UI reads it) */

/* the ZDF state-variable filter at cutoff index i (30 Hz * 2^(i / 7), 0..63: up to 15.4 kHz), k = 1:
 * a1 a2 a3 in Q14 (tools: g = tan(pi fc / fs), a1 = 1 / (1 + g (g + k)), a2 = g a1, a3 = g a2) */
static const int16_t PF_SVF[64][3] = {
    {16349, 35, 0}, {16345, 39, 0}, {16341, 43, 0}, {16337, 47, 0}, {16332, 52, 0}, {16327, 57, 0}, {16321, 63, 0},
    {16314, 70, 0}, {16307, 77, 0}, {16299, 85, 0}, {16290, 94, 1}, {16280, 103, 1}, {16269, 114, 1},
    {16257, 126, 1}, {16244, 139, 1}, {16229, 153, 1}, {16213, 169, 2}, {16196, 186, 2}, {16176, 205, 3},
    {16154, 227, 3}, {16130, 250, 4}, {16104, 275, 5}, {16075, 303, 6}, {16043, 334, 7}, {16007, 368, 8},
    {15968, 406, 10}, {15925, 447, 13}, {15877, 492, 15}, {15824, 541, 19}, {15766, 596, 22}, {15702, 655, 27},
    {15631, 720, 33}, {15553, 791, 40}, {15467, 869, 49}, {15372, 953, 59}, {15267, 1046, 72}, {15151, 1146, 87},
    {15024, 1255, 105}, {14883, 1374, 127}, {14729, 1502, 153}, {14559, 1640, 185}, {14372, 1790, 223},
    {14166, 1950, 268}, {13940, 2121, 323}, {13692, 2304, 388}, {13420, 2499, 465}, {13122, 2704, 557},
    {12797, 2921, 667}, {12441, 3147, 796}, {12053, 3382, 949}, {11631, 3624, 1129}, {11173, 3870, 1341},
    {10677, 4119, 1589}, {10140, 4365, 1879}, {9562, 4605, 2218}, {8940, 4832, 2612}, {8274, 5040, 3070},
    {7563, 5219, 3602}, {6807, 5359, 4219}, {6006, 5444, 4934}, {5163, 5456, 5766}, {4282, 5369, 6733},
    {3372, 5149, 7863}, {2449, 4745, 9190},
};

static struct {
    uint32_t P, split;                 /* the 1/16 (the LPF / HPF sweep's bar); this block: where the 1/16 effects start */
    uint32_t act, act0;                /* running after / before split */
    uint8_t busy;
    /* the buffer */
    uint8_t mode, src, next, rev;      /* BM_*, the effect it plays (PF_N none), one waiting for the fade, REVERSE */
    uint8_t state, odd, xrev;          /* LOOP: 0 recording, 1 playing; the sample of a pair; the old loop's */
    uint32_t len, wr, rp;              /* loop length (samples), frames written, read (samples into the loop) */
    uint32_t xrp, xlen, xn;            /* the loop it switched from, faded over xn samples */
    uint32_t tv, dv, tpos;             /* TAPE: speed Q16, its step, read position Q16 frames */
    uint32_t gp[2], gs[2];             /* FREEZE: grain positions (samples), starts (frames) */
    uint32_t hph, hinc;                /* FLANGER, VINYL, PHASER: the sweep's place (Q32), its step a sample */
    int32_t w, tw, hl, hr;             /* the buffer's share and its target, Q15; the first of a pair */
    /* the filters, CRUSH, THROW */
    int32_t lc, hc, la, ha;            /* cutoffs (Q8 index) and shares (Q15) of LPF and HPF */
    int32_t lz[4], hz[4];              /* their states: L ic1 ic2, R ic1 ic2 */
    int16_t lk[3], hk[3];              /* their coefficients this block */
    uint32_t lt, ht;                   /* samples the LPF / HPF key has been held */
    int32_t cw, cc, chl, chr;          /* CRUSH share, amount, held sample */
    uint32_t cn;
    int32_t td;                        /* THROW: the share of the dry mix sent, Q15 */
    uint32_t gph, gp0;                 /* GATE: samples since the 1/16 began (the Grids clock's), this block's first */
    int32_t gc;                        /* .. how far it shuts now, Q15 (0 = open) */
    int32_t dd, dfb, trv, tdl;         /* DUB: the share sent, the delay's feedback (0: the song's); THROW REVERB, DELAY */
    int32_t vl[2], ck, cf;             /* VINYL: the low-pass, the crackle's pop and its low-pass */
    uint32_t seed;                     /* .. its random */
    int32_t ps[2][4], py[2], pa;       /* PHASER: the allpasses' states, the fed back, the coefficient (Q15) */
} pf = {.src = PF_N, .next = PF_N, .lc = PF_TOP};

/* the loop length of a REPEAT / REVERSE (1/8) at the tempo, 44.1 kHz samples; 0 = not one */
static const uint8_t PF_DEN[PF_REV + 1] = {2, 4, 8, 2};
static uint32_t perf_len(uint32_t e) { return e <= PF_REV ? beat_samples() / PF_DEN[e] : 0u; }
/* the effects that can run at the tempo: a REPEAT / REVERSE longer than the loop cannot */
static uint32_t perf_avail(void)
{
    uint32_t e, m = ~0u, b = beat_samples();
    for (e = PF_R8; e <= PF_REV; e++)
        if (b > PB_MAX * PF_DEN[e])
            m &= ~PF_BIT(e);
    return m;
}

/* seq.c keyboard_block: a layer key down / up (e: PF_*, PF_N = no effect). An effect a MIDI button holds as well
 * (MIDI LEARN) stays held while either does */
static void perf_press(uint32_t e, int down)
{
    if (e >= PF_N)
        return;
    if (down) {
        perf_kh |= PF_BIT(e);
        perf_ord[e] = ++perf_seq;
    } else {
        perf_kh &= ~PF_BIT(e);
    }
    perf_held = perf_kh | perf_mh;
}

/* the layer's keys (user, 2026-10-07; Plan 2 Task 4): the black keys from F#3 the effects in this order, the white
 * keys F3 .. F4 (seq.c KEY_TRK_KEY) REPEAT STEP of tracks 1..8 (2026-11-01), G4 .. C5 PF_WHITE, D5 .. G5 the rates.
 * Key 0 = F3 */
static const uint8_t PF_BLACK[11] = {PF_R8, PF_R16, PF_R32, PF_REV, PF_TAPE, PF_VIN, PF_GATE, PF_DUB, PF_FLG, PF_PHS,
                                     PF_FRZ};
static const uint8_t PF_WHITE[4] = {PF_LPF, PF_HPF, PF_TRV, PF_TDL};
static int key_black(uint32_t k) { return (int)((0x54Au >> ((k + 5u) % 12u)) & 1u); }
static uint32_t key_place(uint32_t k)                 /* k's place among the keys of its colour, from F3 */
{
    uint32_t i, n = 0;
    for (i = 0; i < k; i++)
        n += (uint32_t)(key_black(i) == key_black(k));
    return n;
}
static uint32_t perf_key(uint32_t k)                  /* the effect of key k in the layer, PF_N none */
{
    uint32_t p = key_place(k);
    return key_black(k) ? (p < 11u ? PF_BLACK[p] : PF_N) : p < NTRK ? PF_T1 + p : p < NTRK + 4u ? PF_WHITE[p - NTRK] : PF_N;
}
/* REPEAT STEP's rate of key k in the layer: the last four white keys D5 E5 F5 G5 (seq.c STEP_KEY 12..15) 1/4 1/8 1/16
 * 1/32 (PR_*), PR_N none */
static uint32_t perf_rate_key(uint32_t k)
{
    uint32_t p = key_place(k);
    return !key_black(k) && p >= 12u && p < 16u ? p - 12u : PR_N;
}
/* seq.c keyboard_block: a layer key down: a rate key selects its rate (held: nothing), any other holds its effect */
static void perf_key_down(uint32_t k)
{
    uint32_t r = perf_rate_key(k);
    if (r < PR_N)
        perf_rate = (uint8_t)r;
    else
        perf_press(perf_key(k), 1);
}

/* the SLICER's recordings dropped (when the buffer is taken and given back) */
static void perf_drop_slicer(void)
{
    uint32_t k;
    for (k = 0; k < NTRK; k++)
        sl[k].rec = sl[k].loop = sl[k].rec_on = 0;
}

/* the buffer effect to play: the last pressed of those running */
static uint32_t perf_pick(uint32_t a)
{
    uint32_t e, best = PF_N;
    a &= PF_BUF;
    for (e = 0; e < PF_T1; e++)
        if (((a >> e) & 1u) && (best == PF_N || perf_ord[e] - perf_ord[best] < 0x80000000u))
            best = e;
    return best;
}

/* PHASER's coefficient at the sweep's place (Skiff fx.c cho_mode, DEPTH at its most): a = -0.95 .. -0.06, Q15 */
static int32_t phs_a(void) { return -31130 + mulq15((osc_sine(pf.hph) + 32768) >> 1, 29035); }

static void perf_buf_start(uint32_t e)
{
    if (e != PF_PHS && !sl_lent) {                  /* (PHASER needs no buffer: the SLICER keeps it, and a lend of
                                                     * the effect it follows ends: perf_buf_done) */
        sl_lent = 1;
        perf_drop_slicer();
    } else if (e == PF_PHS && sl_lent) {
        sl_lent = 0;
        perf_drop_slicer();
    }
    pf.src = (uint8_t)e;
    pf.next = PF_N;
    pf.wr = pf.rp = 0;
    pf.odd = 0;
    pf.xn = 0;
    if (e == PF_TAPE) {
        uint32_t t = beat_samples();
        pf.mode = BM_TAPE;
        if (t > PB_TAPE)
            t = PB_TAPE;
        pf.tv = 65536;
        pf.dv = 65536u / t + 1u;
        pf.tpos = 0;
    } else if (e == PF_FLG || e == PF_VIN) {      /* (wr: the frame written next, len: frames written) */
        pf.mode = e == PF_FLG ? BM_FLG : BM_VIN;
        pf.len = 0;
        pf.hph = 0;
        pf.hinc = e == PF_FLG ? 0xFFFFFFFFu / (8u * beat_samples()) : 54052u;   /* a bar each way; 0.555 Hz */
        pf.vl[0] = pf.vl[1] = pf.ck = pf.cf = 0;
    } else if (e == PF_PHS) {
        pf.mode = BM_PHS;
        pf.hph = 0;
        pf.hinc = 0xFFFFFFFFu / (8u * beat_samples());   /* the sweep: two bars */
        memset(pf.ps, 0, sizeof pf.ps);
        pf.py[0] = pf.py[1] = 0;
        pf.pa = phs_a();
    } else if (e == PF_FRZ) {
        pf.mode = BM_FRZ;
        pf.gp[0] = 0;
        pf.gp[1] = PB_GRAIN / 2u;
        pf.gs[0] = pf.gs[1] = 0;
    } else {
        pf.mode = BM_LOOP;
        pf.state = 0;
        pf.len = perf_len(e);
        pf.rev = e == PF_REV;
    }
}

/* the buffer effect to play becomes e (at a 1/16 for REPEAT / REVERSE): a shorter REPEAT of what is
 * recorded switches with a cross-fade, anything else fades the old one out first */
static void perf_buf_select(uint32_t e)
{
    if (e == pf.src && pf.next == PF_N)
        return;
    if (e != PF_N && pf.mode == BM_LOOP && pf.state && e <= PF_REV && pf.src != PF_N &&
        perf_len(e) <= 2u * pf.wr) {
        pf.xrp = pf.rp;
        pf.xlen = pf.len;
        pf.xrev = pf.rev;
        pf.xn = SL_RAMP;
        pf.src = (uint8_t)e;
        pf.next = PF_N;
        pf.len = perf_len(e);
        pf.rev = e == PF_REV;
        pf.rp = 0;
        return;
    }
    if (pf.mode == BM_NONE || !pf.w) {
        if (e == PF_N) {
            pf.src = PF_N;
            pf.next = PF_N;
        } else {
            perf_buf_start(e);
        }
        return;
    }
    pf.src = PF_N;                                  /* fade out, then the next one (perf_seg) */
    pf.next = (uint8_t)e;
}

static uint32_t seq_16th(void);                       /* seq.c: 1 when a 1/16 of the Grids clock started this block */

/* each block, after the keys (seq.c) and before the parts: what runs, the 1/16, the filters. REPEAT STEP's keys are
 * the sequencer's (seq.c rep_keys): not here. Returns 1 when a stage has something to do */
static __attribute__((noinline)) int perf_begin(uint32_t n)
{
    uint32_t fx = perf_held & ~PF_TRK, held = perf_kill || !fx ? 0u : fx & perf_avail();   /* (idle: no divide) */
    uint32_t q, k, on16 = seq_16th();                 /* (read every block: it is this block's) */
    int32_t m;
    if (!held && !pf.busy && !(perf_k[0] | perf_k[1] | perf_k[2])) {   /* idle: GATE's clock only */
        pf.gph = on16 ? n : pf.gph + n;
        perf_act = 0;
        return 0;
    }
    pf.P = beat_samples() >> 2;
    pf.gp0 = on16 ? 0u : pf.gph % pf.P;             /* GATE's place: the 1/16 began with this block, or runs on */
    pf.gph = pf.gp0 + n;
    pf.act &= held;                                 /* let go: at once */
    pf.act |= held & ~PF_Q;
    pf.act0 = pf.act;
    q = held & PF_Q & ~pf.act;
    pf.split = n;
    if (q && (!song.playing || on16)) {             /* the 1/16 ones: with the 1/16's block (its hits sound from
                                                     * the block's start), at once while stopped */
        pf.split = 0;
        pf.act |= q;
    }
    perf_act = pf.act;
    pf.dfb += clamp(((pf.act >> PF_DUB) & 1u ? DUB_FB : 0) - pf.dfb, -24, 120);   /* DUB's feedback: up in 0.2 s, down
                                                                                   * in 0.9 s (the echoes ring out) */
    /* the filters: LPF from open down over a bar while its key is held, KNOB 1 left; HPF up, KNOB 1 right */
    m = perf_k[0];
    {
        uint32_t bar = 16u * pf.P, t;
        int32_t lt = PF_TOP, ht = 0;
        pf.lt = (pf.act & PF_BIT(PF_LPF)) ? pf.lt + n : 0u;
        pf.ht = (pf.act & PF_BIT(PF_HPF)) ? pf.ht + n : 0u;
        if (pf.lt) {
            t = pf.lt < bar ? pf.lt : bar;
            lt = PF_TOP - (int32_t)((uint32_t)(PF_TOP - PF_LOW) / 64u * (t * 64u / bar));
        }
        if (m < 0 && PF_TOP + m * (PF_TOP - PF_LOW) / 100 < lt)
            lt = PF_TOP + m * (PF_TOP - PF_LOW) / 100;
        if (pf.ht) {
            t = pf.ht < bar ? pf.ht : bar;
            ht = (int32_t)((uint32_t)(PF_TOP - PF_LOW) / 64u * (t * 64u / bar));
        }
        if (m > 0 && m * (PF_TOP - PF_LOW) / 100 > ht)
            ht = m * (PF_TOP - PF_LOW) / 100;
        pf.lc += clamp(lt - pf.lc, -192, 192);      /* ~45 ms over the range */
        pf.hc += clamp(ht - pf.hc, -192, 192);
        for (k = 0; k < 3u; k++) {                  /* the coefficients, between two table rows */
            int32_t i = pf.lc >> 8, f = pf.lc & 255, j = pf.hc >> 8, g = pf.hc & 255;
            pf.lk[k] = (int16_t)(PF_SVF[i][k] + (((PF_SVF[i < 63 ? i + 1 : 63][k] - PF_SVF[i][k]) * f) >> 8));
            pf.hk[k] = (int16_t)(PF_SVF[j][k] + (((PF_SVF[j < 63 ? j + 1 : 63][k] - PF_SVF[j][k]) * g) >> 8));
        }
    }
    pf.busy = 1;
    return 1;
}

/* (Skiff phase 9) DUB (A#4): the dry mix into the delay's send, whole, while held (2.9 ms in and out); meanwhile the
 * delay's feedback up to DUB_FB, its return up to MIX's default (perf_begin; fx.c fx_buses): the echoes pile up, and
 * ring out after it is let go. THROW REVERB (B4) / THROW DELAY (C5): the dry mix into the reverb's / delay's send,
 * whole, while held (2.9 ms in and out) */
static __attribute__((noinline)) void perf_dub(const int32_t *ml, const int32_t *mr, int32_t *sd, int32_t *sr,
                                               uint32_t n)
{
    uint32_t i;
    int32_t t = (pf.act >> PF_DUB) & 1u ? 32768 : 0, tr = (pf.act >> PF_TRV) & 1u ? 32768 : 0;
    int32_t td = (pf.act >> PF_TDL) & 1u ? 32768 : 0;
    for (i = 0; i < n; i++) {
        int32_t x = (ml[i] + mr[i]) >> 1;
        pf.dd += clamp(t - pf.dd, -SL_SLOPE, SL_SLOPE);
        pf.trv += clamp(tr - pf.trv, -SL_SLOPE, SL_SLOPE);
        pf.tdl += clamp(td - pf.tdl, -SL_SLOPE, SL_SLOPE);
        sd[i] += mulq16(x, (uint32_t)pf.dd << 1) + mulq16(x, (uint32_t)pf.tdl << 1);
        sr[i] += mulq16(x, (uint32_t)pf.trv << 1);
    }
}
/* the delay's feedback and return (fx.c), Q15: the song's, or DUB's while they are more (its return at MIX's default:
 * DUB is heard with the delay's MIX at 0 too) */
static void perf_dub_dly(int32_t *fb, int32_t *mix)
{
    if (*fb < pf.dfb)
        *fb = pf.dfb;
    if (*mix < pf.dfb * 3 / 4)
        *mix = pf.dfb * 3 / 4;
}

/* before the buses: THROW (KNOB 3) adds the dry mix to the delay and reverb sends; DUB and the throws (perf_dub) */
static __attribute__((noinline)) void perf_pre(const int32_t *ml, const int32_t *mr, int32_t *sd, int32_t *sr,
                                               uint32_t n)
{
    uint32_t i;
    int32_t m = perf_k[2] * 327;
    for (i = 0; i < n; i++) {
        pf.td += clamp(m - pf.td, -SL_SLOPE, SL_SLOPE);
        if (pf.td) {
            int32_t x = mulq16((ml[i] + mr[i]) >> 1, (uint32_t)pf.td << 1);
            sd[i] += x;
            sr[i] += x;
        }
    }
    if (pf.dd | pf.trv | pf.tdl || (pf.act & PF_SEND))
        perf_dub(ml, mr, sd, sr, n);
}

/* x towards y by w (Q15, 32768 = y) */
static inline int32_t pf_mix(int32_t x, int32_t y, int32_t w)
{
    return w == 32768 ? y : x + mulq16(y - x, (uint32_t)w << 1);
}

/* the loop: frame f of it, both channels (Q15) */
static inline void pb_put(uint32_t f, int32_t l, int32_t r)
{
    int16_t *p = &sl_buf[0][0] + 2u * (f & (PB_FRAMES - 1u));
    p[0] = (int16_t)clamp(l, -32768, 32767);
    p[1] = (int16_t)clamp(r, -32768, 32767);
}
/* sample s of the frames recorded from 0 (n of them): between two frames on an odd one */
static inline void pb_at(uint32_t s, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t f = s >> 1 < n ? s >> 1 : n - 1u;    /* (an odd loop's last sample: the frame before) */
    const int16_t *p = &sl_buf[0][0] + 2u * (f & (PB_FRAMES - 1u));
    const int16_t *q;                               /* a frame is the mean of samples 2f, 2f + 1: sample s */
    if (s & 1u)                                     /* lies a quarter frame from it, towards f + 1 or f - 1 */
        q = f + 1u < n ? p + 2 : p;
    else
        q = f ? p - 2 : p;
    *l = (3 * p[0] + q[0]) >> 1;
    *r = (3 * p[1] + q[1]) >> 1;
}
/* REPEAT / REVERSE at sample rp of a loop of len, windowed at both ends */
static inline void pb_loop(uint32_t rp, uint32_t len, int rev, uint32_t n, int32_t *l, int32_t *r)
{
    uint32_t e = len - 1u - rp;
    pb_at(rev ? e : rp, n, l, r);
    if (rp < e)
        e = rp;
    if (e < (uint32_t)SL_RAMP) {
        *l = (*l * (int32_t)e) >> SL_RAMP_LOG2;
        *r = (*r * (int32_t)e) >> SL_RAMP_LOG2;
    }
}

/* record the pair into frame f (the mean, >> 1: headroom) */
static inline uint32_t pb_rec(uint32_t f, int32_t l, int32_t r)
{
    if (!pf.odd) {
        pf.hl = l;
        pf.hr = r;
        pf.odd = 1;
        return f;
    }
    pf.odd = 0;
    pb_put(f, (pf.hl + l) >> 2, (pf.hr + r) >> 2);
    return f + 1u;
}

/* FREEZE: grain g's sample, by its triangle window, added to yl / yr; a new start at each pass */
static inline void perf_grain(uint32_t g, int32_t *yl, int32_t *yr)
{
    uint32_t p = pf.gp[g], tri = p < PB_GRAIN / 2u ? p : PB_GRAIN - p;
    int32_t a, b;
    if (!p)
        pf.gs[g] = ((rng() >> 16) * (pf.wr - PB_GRAIN / 2u + 1u)) >> 16;
    pb_at(2u * pf.gs[g] + p, pf.wr, &a, &b);
    *yl += a * (int32_t)tri;
    *yr += b * (int32_t)tri;
    pf.gp[g] = p + 1u < PB_GRAIN ? p + 1u : 0u;
}

/* the buffer's delay at d (Q16 samples: FLANGER, VINYL), both channels (as stored: half the level); silence before
 * the delay has that much in it */
static inline void pb_dtap(uint32_t d, int32_t *l, int32_t *r)
{
    uint32_t di = d >> 16;
    int32_t f = (int32_t)((d >> 1) & 0x7FFFu);
    const int16_t *p, *q;
    if (di + 1u > pf.len) {
        *l = *r = 0;
        return;
    }
    p = &sl_buf[0][0] + 2u * ((pf.wr - di) & HB_MASK);
    q = &sl_buf[0][0] + 2u * ((pf.wr - di - 1u) & HB_MASK);
    *l = p[0] + (((q[0] - p[0]) * f) >> 15);
    *r = p[1] + (((q[1] - p[1]) * f) >> 15);
}

/* PHASER on one channel (Skiff fx.c cho_mode's, at an eighth: its states within +-65535 and |a| <= 31130 keep each
 * product under 2^31): (a + z^-1) / (1 + a z^-1) four times, fed back; the allpassed sound, an eighth */
static inline int32_t phs_ch(int32_t x, int32_t *s, int32_t *y)
{
    uint32_t k;
    x = (x >> 3) + mulq15(*y, PH_FB);
    for (k = 0; k < 4u; k++) {                      /* w = x - a w1, y = a w + w1 */
        int32_t w = clamp(x - mulq15(s[k], pf.pa), -65535, 65535);
        x = mulq15(w, pf.pa) + s[k];
        s[k] = w;
    }
    *y = clamp(x, -16384, 16384);
    return *y;
}

/* (Skiff phase 9) FLANGE / VINYL on one sample: the mix into the buffer at 44.1 kHz and back from a delay that
 * moves. FLANGE: 0.3 .. 6 ms, a triangle from the press, a bar each way, fed back (MD_FB), out with the mix (a comb
 * that sweeps: the jet). VINYL (user 2026-12-09: less noise, more a record): 0.3 .. 1.45 ms on a sine at 0.555 Hz (a
 * record's turn at 33: a wow of +-0.2 %), through a low-pass at ~6 kHz, the sides narrowed (70 %: a stylus' crosstalk),
 * with soft crackle (~11 ticks a second, most faint, now and then a louder pop; rounded by a low-pass, gone in a few
 * samples). PHASER: the mix and its
 * allpassed self, a half each (the notches). noinline: perf_block's loop keeps its code layout */
static __attribute__((noinline)) void perf_mdl(int32_t l, int32_t r, int32_t *yl, int32_t *yr)
{
    int32_t al, ar, xl, xr, flg = pf.mode == BM_FLG;
    uint32_t t = pf.hph < 0x80000000u ? pf.hph : ~pf.hph;   /* (FLANGE's triangle, 0 .. 2^31) */
    if (pf.mode == BM_PHS) {
        *yl = (l >> 1) + (phs_ch(l, pf.ps[0], &pf.py[0]) << 2);
        *yr = (r >> 1) + (phs_ch(r, pf.ps[1], &pf.py[1]) << 2);
        return;
    }
    l >>= 1;                                        /* (stored at half: headroom) */
    r >>= 1;
    pb_dtap(flg ? (13u << 16) + (t >> 15) * 252u : (14u << 16) + (uint32_t)(osc_sine(pf.hph) + 32768) * 50u, &al, &ar);
    xl = flg ? l + mulq15(al, MD_FB) : l;
    xr = flg ? r + mulq15(ar, MD_FB) : r;
    if (pf.len < (uint32_t)SL_RAMP) {               /* the recording fades in (2.9 ms): no step where it begins, for
                                                     * a tap to read across */
        xl = (xl * (int32_t)pf.len) >> SL_RAMP_LOG2;
        xr = (xr * (int32_t)pf.len) >> SL_RAMP_LOG2;
    }
    pb_put(pf.wr & HB_MASK, xl, xr);
    pf.wr++;
    if (pf.len <= HB_MASK)
        pf.len++;
    pf.hph += pf.hinc;
    if (flg) {
        *yl = l + al;                               /* (the mix and the delay, a half each: stored at half) */
        *yr = r + ar;
        return;
    }
    pf.vl[0] += mulq15(al - pf.vl[0], 18850);       /* VINYL: the low-pass (~6 kHz), */
    pf.vl[1] += mulq15(ar - pf.vl[1], 18850);
    al = mulq15(pf.vl[0] - pf.vl[1], 4915);         /* .. the sides at 70 % (each takes 15 % of the other) */
    pf.seed = pf.seed * 1664525u + 1013904223u;     /* the crackle: a tick now and then (1 in 4096 samples), */
    if (!(pf.seed >> 20)) {
        int32_t u = (int32_t)((pf.seed >> 8) & 1023u), a = (((u * u) >> 10) * u) >> 10;   /* .. its size cubed:
                                                     * most faint, a few loud (at most ~-27 dB) */
        pf.ck = (pf.seed >> 18) & 1u ? a * 3 / 4 : -(a * 3 / 4);
    }
    pf.cf += mulq15(pf.ck - pf.cf, 14000);          /* .. rounded (no sharp click), */
    *yl = (pf.vl[0] - al + pf.cf) << 1;
    *yr = (pf.vl[1] + al + pf.cf) << 1;
    pf.ck /= 2;                                     /* .. dying in a few samples (to 0, either sign) */
}

/* (Skiff phase 9) GATE (G#4): the mix chopped on the Grids clock's 1/16s, open their first half, shut the second
 * (2.9 ms edges); DEPTH (KNOB 4) how far it shuts (0: silence). After CRUSH */
static __attribute__((noinline)) void perf_gate(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, p = pf.gp0, h = pf.P >> 1, on = (pf.act >> PF_GATE) & 1u;
    int32_t shut = 32768 - perf_k[3] * 327;
    for (i = 0; i < n; i++) {
        pf.gc += clamp((on && p >= h ? shut : 0) - pf.gc, -SL_SLOPE, SL_SLOPE);
        bl[i] = mulq16(bl[i], (uint32_t)(32768 - pf.gc) << 1);
        br[i] = mulq16(br[i], (uint32_t)(32768 - pf.gc) << 1);
        if (++p >= pf.P)
            p = 0;
    }
}

/* the buffer effect faded out: the next one, or the buffer back. Once per effect, out of the per-sample loop
 * (noinline: its calls stay out of perf_block's loop code) */
static __attribute__((noinline)) void perf_buf_done(void)
{
    if (pf.next != PF_N) {
        perf_buf_start(pf.next);
    } else {
        pf.mode = BM_NONE;
        if (sl_lent) {
            sl_lent = 0;
            perf_drop_slicer();
        }
    }
}

/* the buffer effect on one sample: the share pf.w of what it plays, the rest live */
static inline void perf_buf(int32_t *pl, int32_t *pr)
{
    int32_t l = *pl, r = *pr, yl = 0, yr = 0, on = 0;
    if (pf.mode == BM_LOOP) {
        if (!pf.state) {
            pf.wr = pb_rec(pf.wr, l, r);
            if (++pf.rp >= pf.len) {                /* (rp: samples recorded) */
                pf.state = 1;
                pf.rp = 0;
            }
        } else {
            pb_loop(pf.rp, pf.len, pf.rev, pf.wr, &yl, &yr);
            if (pf.xn) {                            /* the loop it switched from, fading out */
                int32_t ol, orr, g = (int32_t)pf.xn;
                pb_loop(pf.xrp, pf.xlen, pf.xrev, pf.wr, &ol, &orr);
                yl += (ol * g) >> SL_RAMP_LOG2;
                yr += (orr * g) >> SL_RAMP_LOG2;
                pf.xn--;
                if (++pf.xrp >= pf.xlen)
                    pf.xrp = 0;
            }
            if (++pf.rp >= pf.len)
                pf.rp = 0;
            on = 1;
        }
    } else if (pf.mode == BM_TAPE) {
        pf.wr = pb_rec(pf.wr, l, r);
        if (pf.wr >= 2u) {                          /* read behind the writing, slower and slower */
            uint32_t f = pf.tpos >> 16;
            int32_t fr = (int32_t)((pf.tpos >> 1) & 0x7FFFu), a, b, env;
            const int16_t *p = &sl_buf[0][0] + 2u * (f & (PB_FRAMES - 1u));
            const int16_t *s = &sl_buf[0][0] + 2u * ((f + 1u) & (PB_FRAMES - 1u));
            a = p[0];
            b = s[0];
            yl = (a + (((b - a) * fr) >> 15)) << 1;
            a = p[1];
            b = s[1];
            yr = (a + (((b - a) * fr) >> 15)) << 1;
            env = pf.tv >= 8192u ? 32768 : (int32_t)(pf.tv << 2);   /* the last eighth fades to silence */
            yl = mulq16(yl, (uint32_t)env << 1);
            yr = mulq16(yr, (uint32_t)env << 1);
            pf.tpos += pf.tv >> 1;
            pf.tv = pf.tv > pf.dv ? pf.tv - pf.dv : 0u;
            on = 1;
        }
    } else if (pf.mode == BM_FRZ) {
        if (pf.wr < PB_FREC)
            pf.wr = pb_rec(pf.wr, l, r);
        if (pf.wr >= PB_GRAIN / 2u) {               /* two grains of what it caught, triangle windows */
            perf_grain(0, &yl, &yr);
            perf_grain(1, &yl, &yr);
            yl >>= 10;                              /* (the windows sum to PB_GRAIN / 2) */
            yr >>= 10;
            on = 1;
        }
    } else {                                        /* FLANGE, VINYL, PHASER (perf_mdl: one call here, perf_block's
                                                     * loop keeps its layout) */
        perf_mdl(l, r, &yl, &yr);
        on = 1;
    }
    pf.tw = on && pf.src != PF_N ? 32768 - perf_k[3] * 327 : 0;
    pf.w += clamp(pf.tw - pf.w, -SL_SLOPE, SL_SLOPE);
    if (pf.w) {
        *pl = pf_mix(l, yl, pf.w);
        *pr = pf_mix(r, yr, pf.w);
    } else if (pf.src == PF_N) {                    /* faded out: the next one, or the buffer back */
        perf_buf_done();
    }
}

/* one channel of a state-variable filter (k = 1): x in Q15 >> 2 */
static inline int32_t pf_svf(int32_t x, int32_t *z, const int16_t *c, int hp)
{
    int32_t v3 = x - z[1], v1 = (c[0] * z[0] + c[1] * v3) >> 14, v2 = z[1] + ((c[1] * z[0] + c[2] * v3) >> 14);
    z[0] = 2 * v1 - z[0];
    z[1] = 2 * v2 - z[1];
    return hp ? x - v1 - v2 : v2;
}

static __attribute__((noinline)) void perf_switch(uint32_t a) { perf_buf_select(perf_pick(a)); }

/* after the master level: the buffer effect, LPF, HPF, CRUSH on l / r (stereo, Q15) */
static __attribute__((noinline)) void perf_block(int32_t *bl, int32_t *br, uint32_t n)
{
    uint32_t i, a = pf.act0, sh, hold;
    int32_t c = perf_k[1], lt, ht, ct;
    if (c)
        pf.cc = c;
    ct = c ? 32768 : 0;
    sh = 4u + (uint32_t)pf.cc * 7u / 100u;
    hold = sh - 3u;
    if (pf.split)
        perf_switch(a);
    if (pf.mode == BM_PHS) {                        /* PHASER: the sweep a block at a time (Skiff's) */
        pf.hph += pf.hinc * n;
        pf.pa = phs_a();
    }
    for (i = 0; i < n; i++) {
        int32_t l = bl[i], r = br[i];
        if (i == pf.split) {
            a = pf.act;
            perf_switch(a);
        }
        if (pf.mode != BM_NONE)
            perf_buf(&l, &r);
        lt = (a & PF_BIT(PF_LPF)) || perf_k[0] < 0 || pf.lc < PF_TOP ? 32768 : 0;
        pf.la += clamp(lt - pf.la, -SL_SLOPE, SL_SLOPE);
        if (pf.la) {
            int32_t fl = pf_svf(clamp(l >> 2, -32767, 32767), &pf.lz[0], pf.lk, 0) << 2;
            int32_t fr = pf_svf(clamp(r >> 2, -32767, 32767), &pf.lz[2], pf.lk, 0) << 2;
            l = pf_mix(l, fl, pf.la);
            r = pf_mix(r, fr, pf.la);
        } else {
            pf.lz[0] = pf.lz[1] = pf.lz[2] = pf.lz[3] = 0;
        }
        ht = (a & PF_BIT(PF_HPF)) || perf_k[0] > 0 || pf.hc > 0 ? 32768 : 0;
        pf.ha += clamp(ht - pf.ha, -SL_SLOPE, SL_SLOPE);
        if (pf.ha) {
            int32_t fl = pf_svf(clamp(l >> 2, -32767, 32767), &pf.hz[0], pf.hk, 1) << 2;
            int32_t fr = pf_svf(clamp(r >> 2, -32767, 32767), &pf.hz[2], pf.hk, 1) << 2;
            l = pf_mix(l, fl, pf.ha);
            r = pf_mix(r, fr, pf.ha);
        } else {
            pf.hz[0] = pf.hz[1] = pf.hz[2] = pf.hz[3] = 0;
        }
        {   /* CRUSH: fewer bits, a held sample (KNOB 2) */
            pf.cw += clamp(ct - pf.cw, -SL_SLOPE, SL_SLOPE);
            if (pf.cw) {
                if (++pf.cn >= hold) {
                    pf.cn = 0;
                    pf.chl = ((l >> sh) << sh) + (1 << (sh - 1u));
                    pf.chr = ((r >> sh) << sh) + (1 << (sh - 1u));
                }
                l = pf_mix(l, pf.chl, pf.cw);
                r = pf_mix(r, pf.chr, pf.cw);
            }
        }
        bl[i] = l;
        br[i] = r;
    }
    if (((pf.act >> PF_GATE) & 1u) || pf.gc)
        perf_gate(bl, br, n);
    pf.busy = pf.act || pf.mode != BM_NONE || pf.w || pf.la || pf.ha || pf.cw || pf.td || perf_k[0] ||
              perf_k[1] || perf_k[2] || pf.gc || pf.dd || pf.dfb || pf.trv || pf.tdl;
}
