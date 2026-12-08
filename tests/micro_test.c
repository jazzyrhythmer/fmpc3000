/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE */
/* Microtiming and record quantize (spec docs/superpowers/specs/2026-10-31-microtiming-quantize-copytools-design.md
 * sections 1 and 2): a step's micro (-50 .. +50) moves its hit by micro / 100 of a step (a late hit inside its own
 * step; an early one in the step before, the sequencer looking one step ahead), its ratchets, PROB and locks with it;
 * live recording places a hit by QUANT (1/16, 1/8, 1/32, OFF: the hit's own offset as the micro). */
#include "drum_host.h"

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

static void play(void) { transport_req = 1; }
#define CEILB(x) (((x) + CTL - 1u) / CTL)            /* a hit due at sample x plays in the first block at or after it */

/* the steps' starts from PLAY as the sequencer counts them (an independent model): division div (ids 0..5) at 120 BPM,
 * each step's period carrying its remainder, plus its swing delay (MPC 3000): a swing at resolution u (a beat's 16ths
 * 4, 8ths 2) of v (% = 50 + v / 5) delays the odd step of each pair by v / 250 of a step where the step is as long as
 * u's or longer, else only a step on u's off-beat, by v / 250 of u's. The global swing on the 16ths; the track's
 * (tsw) on SWRES's (swres 0: the 16ths, the two summed, capped at 125) */
static uint32_t S0[400];
static int32_t sw_model(int32_t v, uint32_t u, uint32_t den, uint32_t c)
{
    uint32_t beat = FS * 60u / 120u;
    if (den <= u)
        return (c & 1u) ? v * (int32_t)(beat / den) / 250 : 0;
    c %= den;
    return c * u % den == 0u && ((c * u / den) & 1u) ? v * (int32_t)(beat / u) / 250 : 0;
}
static void starts_mpc(uint32_t div, int32_t tsw, int32_t gsw, int swres)
{
    static const uint32_t DEN[6] = {1, 2, 4, 8, 3, 6};
    uint32_t beat = FS * 60u / 120u, den = DEN[div], rem = 0, c, at = 0;
    int32_t sum = tsw + gsw > 125 ? 125 : tsw + gsw;
    for (c = 0; c < 400u; c++) {
        S0[c] = at + (uint32_t)(!swres || den <= 2u ? sw_model(sum, 4u, den, c)
                                                     : sw_model(tsw > 125 ? 125 : tsw, 2u, den, c) +
                                                           sw_model(gsw > 125 ? 125 : gsw, 4u, den, c));
        at += (beat + rem) / den;
        rem = (beat + rem) % den;
    }
}
static void starts(uint32_t div, int32_t sw) { starts_mpc(div, sw, 0, 0); }   /* swing sw (the track's + the global) */
static uint32_t L0(uint32_t c) { return S0[c + 1u] - S0[c]; }
/* where the hit of the step played as count c with micro m is due: late, m / 100 of its own step in; early, (100 + m)
 * / 100 into the step before (-50: halfway between their starts); step 0 at PLAY: at once */
static uint32_t due(uint32_t c, int32_t m)
{
    if (m >= 0)
        return S0[c] + L0(c) * (uint32_t)m / 100u;
    if (!c)
        return 0;
    return S0[c - 1u] + L0(c - 1u) * (uint32_t)(100 + m) / 100u;
}

/* the blocks at which track ti was hit while the mix runs for frames samples */
static uint32_t hits_at(uint32_t ti, uint32_t frames, uint32_t *at, uint32_t max)
{
    uint32_t f, n = 0, a = hit_age(&trk[ti]);
    for (f = 0; f < frames; f += CTL) {
        render_mix(0, 0, CTL);
        if (hit_age(&trk[ti]) != a) {
            a = hit_age(&trk[ti]);
            if (n < max)
                at[n] = f / CTL;
            n++;
        }
    }
    return n;
}

static void fresh(void)
{
    host_init();
    song.g[G_BPM] = 120;
}

/* + and - micro at 1/16, 1/8 and 16T, with and without swing, LEN 16 and 5: step 1 late, step 3 early, step 0 early
 * (at PLAY: at once; round the loop: in the last step) */
static void micro_timing(void)
{
    static const uint8_t DIV[3] = {2, 1, 5};
    static const uint8_t LEN[2] = {16, 5};
    uint32_t d, w, l, mi, ok = 1, runs = 0;
    for (d = 0; d < 3u; d++)
        for (w = 0; w < 2u; w++)
            for (l = 0; l < 2u; l++)
                for (mi = 0; mi < 3u; mi++) {
                    static const int8_t M[3] = {25, 50, 7};
                    uint32_t at[64], want[64], n, nw = 0, c, len = LEN[l], k;
                    int32_t m = M[mi];
                    fresh();
                    song.g[G_SWING] = (int16_t)(w ? 40 : 0);
                    trk[0].p[P_SDIV] = DIV[d];
                    trk[0].p[P_SLEN] = (int16_t)len;
                    starts(DIV[d], w ? 40 : 0);
                    trk[0].step[0].on = trk[0].step[1].on = trk[0].step[3].on = 1;
                    trk[0].step[0].micro = -30;
                    trk[0].step[1].micro = (int8_t)m;
                    trk[0].step[3].micro = (int8_t)-m;
                    play();
                    for (c = 0; c <= 3u * len; c++) {      /* (the next loop's step 0 comes early: in the run) */
                        uint32_t s = c % len;
                        if ((s == 0u || s == 1u || s == 3u) && due(c, trk[0].step[s].micro) < S0[3u * len] - CTL)
                            want[nw++] = CEILB(due(c, trk[0].step[s].micro));
                    }
                    n = hits_at(0, S0[3u * len] - CTL, at, 64);
                    ok &= n == nw;
                    for (k = 0; k < n && k < nw; k++)
                        if (at[k] != want[k]) {
                            if (runs++ < 6u)
                                printf("     DIV %u swing %u LEN %u micro %d: hit %u at block %u, want %u\n", DIV[d],
                                       w ? 40u : 0u, len, m, k, at[k], want[k]);
                            ok = 0;
                        }
                    if (n != nw && runs++ < 6u)
                        printf("     DIV %u swing %u LEN %u micro %d: %u hits, want %u\n", DIV[d], w ? 40u : 0u, len, m,
                               n, nw);
                }
    check("micro: + late in its own step, - early in the step before (step 0 round the loop too), every DIV / swing / LEN",
          ok);
}

/* all micro 0: the hits exactly where they were (the steps' starts) */
static void micro_zero_unchanged(void)
{
    uint32_t at[64], n, k, ok = 1;
    fresh();
    starts(2, 25);
    song.g[G_SWING] = 25;
    for (k = 0; k < 16u; k++)
        trk[0].step[k].on = 1;
    play();
    n = hits_at(0, S0[32] - CTL, at, 64);
    for (k = 0; k < n && k < 32u; k++)
        ok &= at[k] == CEILB(S0[k]);
    check("micro 0: every hit on its step's start, as before", ok && n == 32u);
}

/* RATCH with micro: the roll spreads from the hit over the rest of its step (late: to its end; early: through the
 * step before's rest and its own) */
static void micro_ratchets(void)
{
    uint32_t at[32], n, k, ok = 1, h, span, want[8];
    fresh();
    starts(2, 0);
    trk[0].step[2].on = 1;
    trk[0].step[2].rat = 1;                          /* 2 hits */
    trk[0].step[2].micro = 50;
    play();
    n = hits_at(0, S0[4] - CTL, at, 32);
    h = S0[2] + L0(2) * 50u / 100u;
    span = S0[3] - h;
    want[0] = CEILB(h);
    want[1] = CEILB(h + span / 2u);
    ok &= n == 2u && at[0] == want[0] && at[1] == want[1];
    check("micro + RATCH 2, +50: the second hit halfway through the step's rest", ok);
    fresh();
    starts(2, 0);
    trk[0].step[2].on = 1;
    trk[0].step[2].rat = 3;                          /* 4 hits */
    trk[0].step[2].micro = -50;
    play();
    n = hits_at(0, S0[4] - CTL, at, 32);
    h = S0[1] + L0(1) * 50u / 100u;
    span = S0[3] - h;                                /* the step before's rest + its own */
    ok = n == 4u;
    for (k = 0; k < 4u && k < n; k++)
        ok &= at[k] == CEILB(h + k * span / 4u);
    check("micro + RATCH 4, -50: four hits evenly from the early hit to the step's end", ok);
}

/* PROB with micro: one decision per hit, at the hit; A/B counts the loop the step is in (an early step 0 is the next
 * loop's); 0 % never plays */
static void micro_prob(void)
{
    uint32_t at[64], n, ok, k;
    fresh();
    starts(2, 0);
    trk[0].p[P_SLEN] = 4;
    trk[0].step[0].on = 1;
    trk[0].step[0].cond = 22;                        /* 1:2: loops 0, 2, 4 .. */
    trk[0].step[0].micro = -25;
    play();
    n = hits_at(0, S0[22], at, 64);                 /* loops 0 .. 5 (loop 6's early step 0: past the run) */
    ok = n == 3u && at[0] == 0u;
    for (k = 1; k < n && k < 3u; k++)
        ok &= at[k] == CEILB(due(8u * k, -25));
    check("micro + PROB 1:2 on an early step 0: plays on loops 0, 2, 4 (the early hit counts its own loop)", ok);
    fresh();
    trk[0].step[1].on = 1;
    trk[0].step[1].cond = 1;                         /* 0 % */
    trk[0].step[1].micro = 40;
    trk[0].step[3].on = 1;
    trk[0].step[3].cond = 1;
    trk[0].step[3].micro = -40;
    play();
    n = hits_at(0, 40u * 5512u, at, 64);
    check("micro + PROB 0 %: neither a late nor an early step ever plays", n == 0u);
}

static void to_sample(uint32_t s)                     /* the mix run until sample s from PLAY (the blocks before it) */
{
    static uint32_t now;
    if (!s)
        now = 0;
    while (now + CTL <= s) {
        render_mix(0, 0, CTL);
        now += CTL;
    }
}

/* locks with micro: applied from the hit, snapped back at the step's own end */
static void micro_locks(void)
{
    int ok;
    uint32_t h;
    fresh();
    starts(2, 0);
    trk[0].p[P_E1] = 64;
    trk[0].step[2].on = 1;
    trk[0].step[2].micro = 50;
    lock_set(0, 2, P_E1, 100);
    play();
    to_sample(0);
    h = S0[2] + L0(2) / 2u;
    to_sample(S0[2] + CTL);                          /* step 2 begun, its hit not yet */
    ok = trk[0].p[P_E1] == 64;
    to_sample(h + 2u * CTL);
    ok &= trk[0].p[P_E1] == 100;
    to_sample(S0[3] + 2u * CTL);
    ok &= trk[0].p[P_E1] == 64;
    check("micro +50 + a lock: the lock from the late hit, back at the step's end", ok);
    fresh();
    trk[0].p[P_E1] = 64;
    trk[0].step[1].on = trk[0].step[2].on = 1;
    trk[0].step[2].micro = -50;
    lock_set(0, 1, P_E1, 20);
    lock_set(0, 2, P_E1, 100);
    play();
    to_sample(0);
    h = S0[1] + L0(1) / 2u;
    to_sample(S0[1] + 2u * CTL);
    ok = trk[0].p[P_E1] == 20;                       /* step 1's own lock */
    to_sample(h + 2u * CTL);
    ok &= trk[0].p[P_E1] == 100;                     /* step 2's, from its early hit */
    to_sample(S0[2] + 2u * CTL);
    ok &= trk[0].p[P_E1] == 100;                     /* (held through its own step) */
    to_sample(S0[3] + 2u * CTL);
    ok &= trk[0].p[P_E1] == 64;
    check("micro -50 + a lock: the lock from the early hit (the step before's let go), held to its own step's end", ok);
}

/* micro on an off step: nothing */
static void micro_off_step_quiet(void)
{
    uint32_t at[8], n;
    fresh();
    trk[0].step[2].micro = 40;                       /* off: nothing */
    trk[0].step[5].micro = -40;
    play();
    n = hits_at(0, 20u * 5512u, at, 8);
    check("micro on an off step: plays nothing", n == 0u);
}

/* ---- record quantize (rec_hit by QUANT) */
static uint32_t rec_now;
static void rec_setup(uint32_t q)
{
    fresh();
    starts(2, 0);
    rec_quant = (uint8_t)q;
    song.rec = 1;
    play();
    render_mix(0, 0, CTL);
    rec_now = CTL;
}
static void rec_to(uint32_t s)                       /* run to sample s (block granular) */
{
    while (rec_now + CTL <= s) {
        render_mix(0, 0, CTL);
        rec_now += CTL;
    }
}
/* a live hit on track 1 (key) at frac / 100 into step c: the step it lands in, its micro, on; the position the sequencer
 * saw (in its step) */
static uint32_t rec_pos;
static int32_t rec_at(uint32_t q, uint32_t c, uint32_t frac, int8_t *micro)
{
    uint32_t i;
    rec_setup(q);
    rec_to(S0[c] + L0(c) * frac / 100u + CTL);
    rec_pos = trk[0].seq_pos;
    input_hit(&trk[0], 100u);
    for (i = 0; i < NSTEP; i++)
        if (trk[0].step[i].on) {
            *micro = trk[0].step[i].micro;
            return (int32_t)i;
        }
    return -1;
}
static void quant_modes(void)
{
    int8_t m = 99;
    int ok;
    int32_t s;
    s = rec_at(QUANT_16, 2, 30, &m);
    ok = s == 2 && m == 0;
    s = rec_at(QUANT_16, 2, 70, &m);
    ok &= s == 3 && m == 0;
    check("QUANT 1/16: the nearest step, micro 0 (as before)", ok);
    s = rec_at(QUANT_8, 2, 30, &m);
    ok = s == 2 && m == 0;
    s = rec_at(QUANT_8, 2, 80, &m);
    ok &= s == 2 && m == 0;
    s = rec_at(QUANT_8, 3, 20, &m);
    ok &= s == 4 && m == 0;
    s = rec_at(QUANT_8, 1, 5, &m);
    ok &= s == 2 && m == 0;
    check("QUANT 1/8: the nearest even step (a two-step grid), micro 0", ok);
    s = rec_at(QUANT_32, 2, 10, &m);
    ok = s == 2 && m == 0;
    s = rec_at(QUANT_32, 2, 30, &m);
    ok &= s == 2 && m == 50;
    s = rec_at(QUANT_32, 2, 62, &m);
    ok &= s == 3 && m == -50;
    s = rec_at(QUANT_32, 2, 90, &m);
    ok &= s == 3 && m == 0;
    check("QUANT 1/32: the nearest half step (micro 0 or +-50)", ok);
    s = rec_at(QUANT_OFF, 2, 30, &m);
    ok = s == 2 && m == (int8_t)((rec_pos * 100u + L0(2) / 2u) / L0(2));
    ok &= m >= 28 && m <= 34;
    s = rec_at(QUANT_OFF, 2, 70, &m);
    ok &= s == 3 && m == -(int8_t)(((L0(2) - rec_pos) * 100u + L0(2) / 2u) / L0(2));
    ok &= m <= -26 && m >= -31;
    check("QUANT OFF: the nearest step, the hit's own offset as its micro", ok);
}

/* a live hit recorded early into the next step (OFF: a - micro) sounds once: the look-ahead does not play it again;
 * the next loop plays it early */
static void quant_off_no_double(void)
{
    uint32_t a, at[8], n;
    int8_t m;
    int32_t s = rec_at(QUANT_OFF, 2, 70, &m);
    a = hit_age(&trk[0]);
    rec_to(S0[3] + 4u * CTL);
    n = hit_age(&trk[0]) != a;
    check("QUANT OFF: the recorded early hit sounds once (live), not again from the look-ahead", s == 3 && m < 0 && !n);
    song.rec = 0;
    n = hits_at(0, S0[16 + 4] - rec_now, at, 8);
    check("QUANT OFF: .. and next time round, early by its micro",
          n == 1u && at[0] + rec_now / CTL == CEILB(due(16u + 3u, m)));
}
/* a live hit recorded into the playing step (OFF) whose late hit is still to come: it replaces it (no double) */
static void quant_off_replaces_due(void)
{
    uint32_t a, live;
    int8_t m;
    rec_setup(QUANT_OFF);
    trk[0].step[2].on = 1;
    trk[0].step[2].micro = 45;
    rec_to(S0[2] + L0(2) / 5u + CTL);
    a = dvage;
    input_hit(&trk[0], 100u);
    m = trk[0].step[2].micro;
    live = dvage - a;
    rec_to(S0[3] + 2u * CTL);
    check("QUANT OFF: a hit recorded into the playing step before its late hit: that hit is the step's (sounds once)",
          live == 1u && dvage - a == 1u && m > 0 && m < 45);
}

/* ---- SHIFT (Plan 2 R7): a track's nudge as a whole, added to each step's micro when it fires, the sum clamped */
/* the hits of tracks 0 and 1 (each step in ON[] on both), T2 SHIFT sh, its steps' micro m; want: T1 on the grid, T2 at
 * due(c, clamp(m + sh)) */
static int shift_run(int32_t sh, int8_t m, const char *what)
{
    static const uint8_t ON[3] = {0, 5, 10};
    uint32_t a0[64], a1[64], n0, n1, w0 = 0, w1 = 0, c, k, ok = 1, end;
    int32_t e = m + sh < -MICRO_MAX ? -MICRO_MAX : m + sh > MICRO_MAX ? MICRO_MAX : m + sh;
    fresh();
    starts(2, 0);
    for (k = 0; k < 3u; k++) {
        trk[0].step[ON[k]].on = trk[1].step[ON[k]].on = 1;
        trk[1].step[ON[k]].micro = m;
    }
    trk[1].p[P_SHIFT] = (int16_t)sh;
    play();
    end = S0[48] - CTL;
    {
        uint32_t f, h0 = hit_age(&trk[0]), h1 = hit_age(&trk[1]);
        n0 = n1 = 0;
        for (f = 0; f < end; f += CTL) {
            render_mix(0, 0, CTL);
            if (hit_age(&trk[0]) != h0) {
                h0 = hit_age(&trk[0]);
                if (n0 < 64u)
                    a0[n0] = f / CTL;
                n0++;
            }
            if (hit_age(&trk[1]) != h1) {
                h1 = hit_age(&trk[1]);
                if (n1 < 64u)
                    a1[n1] = f / CTL;
                n1++;
            }
        }
    }
    for (c = 0; c <= 48u; c++) {
        uint32_t s = c % 16u;
        if (s != 0u && s != 5u && s != 10u)
            continue;
        if (S0[c] < end)
            ok &= w0 < n0 && a0[w0++] == CEILB(S0[c]);
        if (due(c, e) < end)
            ok &= w1 < n1 && a1[w1++] == CEILB(due(c, e));
    }
    ok &= n0 == w0 && n1 == w1;
    return check(what, ok);
}
static void shift_timing(void)
{
    shift_run(25, 0, "SHIFT +25 on T2: its hits 25 % of a step late, T1 unchanged");
    shift_run(-25, 0, "SHIFT -25 on T2: its hits 25 % early (in the step before), T1 unchanged");
    shift_run(40, 30, "SHIFT +40 + a step's NUDGE +30: clamped to +50");
    shift_run(-40, -30, "SHIFT -40 + a step's NUDGE -30: clamped to -50");
    shift_run(-50, 0, "SHIFT -50: step 1's hit at the loop wrap from the bar before (at PLAY at once), as NUDGE -50");
    shift_run(20, -20, "SHIFT +20 + NUDGE -20: on the grid");
    check("SHIFT: -50 .. +50 (NUDGE's range), 0 by default, labelled SHIFT", TP[P_SHIFT].def == 0 &&
          TP[P_SHIFT].min == -MICRO_MAX && TP[P_SHIFT].max == MICRO_MAX && !strcmp(TP[P_SHIFT].label, "SHIFT"));
}

/* live recording keeps where played (Plan 2 R7): QUANT OFF: the recorded NUDGE = the played offset - the track's SHIFT,
 * clamped; quantized (1/8 1/16 1/32): on the track's shifted grid, NUDGE 0, it plays at grid + SHIFT (final review I1) */
/* the hit lands lead blocks past step 2's shifted position (the first block: just before it, so QUANT steps back to
 * step 1 and forward again): step 2, NUDGE 0; no second hit in the rest of the step (the pending late hit is this
 * one's); the next loop exactly one hit, at grid + SHIFT (no rskip left on the step) */
static void shift_rec_one(int32_t sh, uint32_t q, uint32_t lead)
{
    uint32_t at[8], n0, n1, fr;
    int8_t m;
    char w[112];
    rec_setup(q);
    trk[0].p[P_SHIFT] = (int16_t)sh;
    rec_to(due(2, sh) + lead * CTL);
    input_hit(&trk[0], 100u);
    m = trk[0].step[2].micro;
    fr = S0[4] - rec_now;
    n0 = hits_at(0, fr, at, 8);                      /* (the rest of step 2 and step 3) */
    fr = (fr + CTL - 1u) / CTL * CTL;
    n1 = hits_at(0, S0[16 + 4] - rec_now - fr, at, 8);
    snprintf(w, sizeof w, "SHIFT %+d, QUANT %s, hit at the shifted point +%u blocks: step 2, NUDGE 0, one hit, plays next loop at grid + SHIFT",
             (int)sh, q == QUANT_8 ? "1/8" : "1/16", (unsigned)lead);
    check(w, trk[0].step[2].on && m == 0 && step_micro(&trk[0], &trk[0].step[2]) == sh && n0 == 0u && n1 == 1u &&
             at[0] + (rec_now + fr) / CTL == CEILB(due(16 + 2, sh)));
}
/* QUANT measures from the track's shifted grid: a hit right on step 5's shifted position records on step 5, NUDGE 0,
 * at SHIFT +-50 too (it never snaps to the neighbour); a hit on step 5's UNshifted start with SHIFT +50 is a tie
 * between steps 4 (shifted at +50 %: 0.5 step before) and 5: it records on step 4 (the earlier; pos > cur / 2 is
 * false at exactly half) */
static void shift_rec_snap(void)
{
    static const int32_t SH[2] = {50, -50};
    uint32_t i, ok = 1;
    for (i = 0; i < 2u; i++) {
        rec_setup(QUANT_16);
        trk[0].p[P_SHIFT] = (int16_t)SH[i];
        rec_to(due(5, SH[i]) + CTL);
        input_hit(&trk[0], 100u);
        ok &= trk[0].step[5].on && trk[0].step[5].micro == 0 && !trk[0].step[4].on && !trk[0].step[6].on;
    }
    check("SHIFT +-50, QUANT 1/16: a hit on step 5's shifted position records on step 5, NUDGE 0", ok);
    rec_setup(QUANT_16);
    trk[0].p[P_SHIFT] = 50;
    rec_to(S0[5] + CTL);
    input_hit(&trk[0], 100u);
    check("SHIFT +50, QUANT 1/16: a hit on step 5's unshifted start: step 4 (the tie goes to the earlier), NUDGE 0",
          trk[0].step[4].on && !trk[0].step[5].on && trk[0].step[4].micro == 0);
}
static void shift_rec(void)
{
    shift_rec_snap();
    int8_t m0 = 0, m1 = 0;
    int32_t s0, s1;
    shift_rec_one(25, QUANT_16, 1u);
    shift_rec_one(25, QUANT_16, 3u);
    shift_rec_one(-25, QUANT_16, 1u);
    shift_rec_one(-25, QUANT_16, 3u);
    shift_rec_one(25, QUANT_8, 1u);
    shift_rec_one(25, QUANT_8, 3u);
    s0 = rec_at(QUANT_OFF, 2, 30, &m0);              /* (SHIFT 0: the played offset) */
    rec_setup(QUANT_OFF);
    trk[0].p[P_SHIFT] = 40;
    rec_to(S0[2] + L0(2) * 30u / 100u + CTL);
    input_hit(&trk[0], 100u);
    s1 = trk[0].step[2].on ? 2 : -1;
    m1 = trk[0].step[2].micro;
    check("SHIFT +40, QUANT OFF: NUDGE = the played offset - 40", s0 == 2 && s1 == 2 && m1 == m0 - 40);
    rec_setup(QUANT_32);
    trk[0].p[P_SHIFT] = -25;
    rec_to(due(2, -25) + L0(2) * 30u / 100u + CTL); /* 1/32: +50 played (30 % past the shifted grid's step 2) */
    input_hit(&trk[0], 100u);
    check("SHIFT -25, QUANT 1/32 +50 played: NUDGE clamped to +50", trk[0].step[2].micro == 50);
}

/* ---- MPC 3000 swing (SWG 50 .. 75 %, kept as v = (% - 50) x 5) and SWRES (the track's swing resolution, 1/16 or
 * 1/8): the off-beat note of each pair at SWG % of the pair, every other note straight */
/* every step on, LEN 16, DIV div, SWG tsw, global gsw, SWRES swres: the hits on starts_mpc's grid for 2 bars (a
 * block's hits counted by the voices they took: two in one block are two) */
static int swing_hits(uint32_t div, int32_t tsw, int32_t gsw, int swres, const char *what)
{
    uint32_t want[200], nw = 0, nh = 0, k, ok = 1, end = 2u * 88200u, f, a, b;
    fresh();
    trk[0].p[P_SDIV] = (int16_t)div;
    trk[0].p[P_SSWING] = (int16_t)tsw;
    trk[0].p[P_SWRES] = (int16_t)swres;
    song.g[G_SWING] = (int16_t)gsw;
    for (k = 0; k < 16u; k++)
        trk[0].step[k].on = 1;
    starts_mpc(div, tsw, gsw, swres);
    for (k = 0; S0[k] < end - CTL; k++)
        want[nw++] = CEILB(S0[k]);
    play();
    a = hit_age(&trk[0]);
    for (f = 0; f < end - CTL; f += CTL) {
        render_mix(0, 0, CTL);
        for (b = hit_age(&trk[0]); a < b; a++)      /* (one voice a hit: only track 0 plays) */
            ok &= nh < nw && want[nh++] == f / CTL;
    }
    ok &= nh == nw;
    return check(what, ok);
}
/* the sequencer's own step lengths (step_samples, each period carrying its remainder) from PLAY */
static void seq_lens(uint32_t div, uint32_t par, uint32_t *len, uint32_t n)
{
    uint32_t rem = 0, c;
    trk[0].seq_par = (uint8_t)par;
    for (c = 0; c < n; c++) {
        len[c] = step_samples(&trk[0], div_period(div, rem), c);
        rem = div_rem_next(div, rem);
    }
}
static int near(uint32_t a, double want) { return (double)a >= want - 1.0 && (double)a <= want + 1.0; }
static void swing_mpc(void)
{
    uint32_t len[64], c, at, ok, ok2;
    const double B = 22050.0;
    /* SWG 66 % (v 80), SWRES 1/8, DIV 1/16: in each beat 0, 1/4, 0.66 x the 8th pair (a beat), 3/4 */
    fresh();
    trk[0].p[P_SSWING] = 80;
    trk[0].p[P_SWRES] = 1;
    seq_lens(2, 0, len, 64);
    for (c = 0, at = 0, ok = 1, ok2 = 1; c < 64u; c++) {
        static const double F[4] = {0.0, 0.25, 0.66, 0.75};
        ok &= near(at, (double)(c / 4u) * B + F[c % 4u] * B);
        if (c % 16u == 0u)
            ok2 &= at == c / 16u * 88200u;
        at += len[c];
    }
    check("SWG 66 % SWRES 1/8, DIV 1/16: the 3rd 16th of each beat at 66 % of the 8th pair, the others straight", ok);
    check(".. every bar exactly as long as before (88200 at 120 BPM)", ok2 && at == 4u * 88200u);
    /* SWG 66 % SWRES 1/16: the odd 16ths at 66 % of the 16th pair (half a beat) */
    trk[0].p[P_SWRES] = 0;
    seq_lens(2, 0, len, 64);
    for (c = 0, at = 0, ok = 1; c < 64u; c++) {
        ok &= near(at, (double)(c / 2u) * B / 2.0 + ((c & 1u) ? 0.66 * B / 2.0 : 0.0)) ||
              near(at + 1u, (double)(c / 2u) * B / 2.0 + ((c & 1u) ? 0.66 * B / 2.0 : 0.0));   /* (as before: the
              * step's plain length 5512 of 5512.5 and the remainder's step each round down: 2 samples early) */
        at += len[c];
    }
    check("SWG 66 % SWRES 1/16: the odd 16ths at 66 % of the 16th pair, the even ones straight", ok && at == 4u * 88200u);
    /* SWG 50 % (0): straight */
    trk[0].p[P_SSWING] = 0;
    for (ok = 1, c = 0; c < 2u; c++) {
        uint32_t k;
        trk[0].p[P_SWRES] = (int16_t)c;
        seq_lens(2, 0, len, 16);
        for (k = 0, at = 0; k < 16u; k++)
            ok &= near(at, (double)k * B / 4.0), at += len[k];
    }
    check("SWG 50 % (the default, an old project's 0): straight, SWRES 1/16 or 1/8", ok && TP[P_SSWING].def == 0);
    swing_hits(2, 80, 0, 1, "SWG 66 % SWRES 1/8: the hits on that grid (2 bars)");
    swing_hits(2, 80, 0, 0, "SWG 66 % SWRES 1/16: the hits on that grid (2 bars)");
    swing_hits(2, 125, 0, 1, "SWG 75 % SWRES 1/8: the off-beat 8th meets the 4th 16th: both play (2 bars)");
    swing_hits(2, 0, 50, 1, "global SWG 60 % on a SWRES 1/8 track: the odd 16ths at 60 %, the 3rd 16th straight");
    swing_hits(2, 80, 50, 1, "SWRES 1/8 66 % + global 60 %: each on its own off-beats");
    swing_hits(2, 80, 50, 0, "SWRES 1/16 66 % + global 60 %: their sum on the odd 16ths, capped at 75 %");
    swing_hits(2, 100, 100, 0, "SWG 70 % + global 70 %: capped at 75 %");
    swing_hits(3, 60, 20, 0, "DIV 1/32: only the 32nds on the 16ths' off-beats move");
    swing_hits(3, 60, 20, 1, "DIV 1/32 SWRES 1/8: the 8th off-beat (the track's), the 16th ones (the global's)");
    swing_hits(5, 60, 20, 0, "DIV 16T: no 16T on a 16th off-beat: straight");
    swing_hits(5, 60, 20, 1, "DIV 16T SWRES 1/8: the 16T on the 8th off-beat moves");
    swing_hits(1, 60, 20, 0, "DIV 1/8 (coarser than 1/16): the step pairs, as before");
    swing_hits(4, 60, 20, 1, "DIV 8T SWRES 1/8: the global's step pairs");
    {   /* a step of an 8th or longer: the step pairs, SWRES 1/8 as 1/16 */
        static const uint8_t DIV[4] = {1, 0, 6, 8};
        uint32_t a[32], b[32], d, p;
        ok = 1;
        for (d = 0; d < 4u; d++)
            for (p = 0; p < 2u; p++) {
                fresh();
                trk[0].p[P_SDIV] = DIV[d];
                trk[0].p[P_SSWING] = 60;
                song.g[G_SWING] = 25;
                seq_lens(DIV[d], p, a, 32);
                trk[0].p[P_SWRES] = 1;
                seq_lens(DIV[d], p, b, 32);
                ok &= !memcmp(a, b, sizeof a) && a[0] != a[1];
            }
        check("SWRES 1/8 on DIV 1/8 1/4 1/2 2BAR: the step pairs, as 1/16", ok);
    }
    {   /* SWRES 1/16 at DIV 1/16 and coarser: step_samples as before (the track's + the global swing, the even counts
         * long by v / 250 of a step) */
        static const uint8_t DIV[4] = {0, 1, 2, 4};
        uint32_t a[32], d, p, rem;
        ok = 1;
        for (d = 0; d < 4u; d++)
            for (p = 0; p < 2u; p++) {
                fresh();
                trk[0].p[P_SDIV] = DIV[d];
                trk[0].p[P_SSWING] = 45;
                song.g[G_SWING] = 30;
                seq_lens(DIV[d], p, a, 32);
                for (c = 0, rem = 0; c < 32u; c++) {
                    int32_t sw = 75 * (int32_t)div_samples(DIV[d]) / 250;
                    ok &= a[c] == div_period(DIV[d], rem) + (uint32_t)(((c ^ p) & 1u) ? -sw : sw);
                    rem = div_rem_next(DIV[d], rem);
                }
            }
        check("SWRES 1/16 (the default) at 1/16 and coarser: the step pairs as before", ok && TP[P_SWRES].def == 0);
    }
    {
        char v[8];
        const char *u;
        uint32_t k;
        ok = 1;
        for (k = 0; k <= 25u; k++) {
            char w[8];
            param_format(&TP[P_SSWING], (int32_t)k * 5, v, &u);
            snprintf(w, sizeof w, "%u", 50u + k);
            ok &= !strcmp(v, w) && !strcmp(u, "%");
        }
        param_format(&GP[G_SWING], 100, v, &u);
        check("SWG: 0 .. 125 shown 50 .. 75 % (1 % = 5; an old project's 100: 70 %), the global's too",
              ok && TP[P_SSWING].max == 125 && GP[G_SWING].max == 125 && !strcmp(v, "70") &&
                  param_turn(&TP[P_SSWING], 0, 1) == 5 && param_turn(&TP[P_SSWING], 37, 1) == 40 &&
                  param_turn(&TP[P_SSWING], 120, 3) == 125 && param_turn(&GP[G_SWING], 5, -4) == 0);
    }
    check("SWRES: 1/16 1/8, 1/16 by default, labelled SWRES", TP[P_SWRES].min == 0 && TP[P_SWRES].max == 1 &&
          !strcmp(TP[P_SWRES].names[0], "1/16") && !strcmp(TP[P_SWRES].names[1], "1/8") &&
          !strcmp(TP[P_SWRES].label, "SWRES"));
}
/* NUDGE and SHIFT on a SWRES 1/8 track: relative to the swung step (due() on starts_mpc's grid) */
static void swres_micro(void)
{
    static const uint8_t ON[5] = {0, 1, 2, 3, 5};
    static const int8_t M[5] = {0, 25, -25, 0, 40};
    uint32_t at[128], want[128], n, nw = 0, c, k, ok = 1, end;
    fresh();
    trk[0].p[P_SSWING] = 80;
    trk[0].p[P_SWRES] = 1;
    trk[0].p[P_SHIFT] = 10;
    song.g[G_SWING] = 10;
    for (k = 0; k < 5u; k++) {
        trk[0].step[ON[k]].on = 1;
        trk[0].step[ON[k]].micro = M[k];
    }
    starts_mpc(2, 80, 10, 1);
    end = S0[48] - CTL;
    for (c = 0; c < 48u; c++)
        for (k = 0; k < 5u; k++)
            if (c % 16u == ON[k]) {
                int32_t e = M[k] + 10 > MICRO_MAX ? MICRO_MAX : M[k] + 10;
                if (due(c, e) < end)
                    want[nw++] = CEILB(due(c, e));
            }
    play();
    n = hits_at(0, end, at, 128);
    ok = n == nw;
    for (k = 0; k < n && k < nw; k++)
        ok &= at[k] == want[k];
    check("SWRES 1/8: NUDGE and SHIFT move a hit relative to its swung step", ok);
}

int main(void)
{
    fx_slots_default();                              /* the user slots the power-on kit plays (tests/fixture_slots.h) */
    micro_zero_unchanged();
    micro_timing();
    micro_ratchets();
    micro_prob();
    micro_locks();
    micro_off_step_quiet();
    quant_modes();
    quant_off_no_double();
    quant_off_replaces_due();
    shift_timing();
    shift_rec();
    swing_mpc();
    swres_micro();
    printf(fails ? "micro_test: %d FAILED\n" : "micro_test: all passed\n", fails);
    return fails ? 1 : 0;
}
