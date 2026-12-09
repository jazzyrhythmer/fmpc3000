/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE */
/* Drum sequencer and input. 8 tracks x 64 steps (hit / accent / PROB / RATCH), per-track length, division and swing.
 * The 8 white keys F3..F4 hit tracks 1..8; MIDI notes play by GLO ROUT (midi_block): NOTE, those on the drum channel
 * hit every track whose NOTE matches; SEL, the selected track, pitched; TRACK, channel 1..8 track 1..8, pitched (upstream
 * Felucca's ROUT SEL / CH1-4, for 8 tracks); an armed track records hits into the nearest step while playing. Runs in the audio ISR
 * before each block (events_block). Grids (grids.c) runs on its own 1/32 clock and plays the tracks whose SRC
 * is one of its channels. KEYS (seq_mode 3): the keys play the selected track chromatically (keys_on). */
static volatile uint8_t transport_req;   /* 1 start, 2 stop (from the UI) */
static volatile uint8_t fill_on;         /* REC held off SEQ (ui_input.c rec_fill): FILL steps play, !FILL ones not */
static volatile uint8_t panic_req;       /* bit per track: cut its voices */
#if FELUCCA_BLE
static void bt_midi_out_isr(uint32_t pkt); /* bt_midi.c: what goes to USB MIDI out, to the BLE device too */
#define CLK_LINK 4u                       /* G_CLOCK LINK: FM-Link's follower (bt_fml.c) */
static void bt_fml_block(uint32_t n, uint32_t *seq_n);   /* bt_fml.c: FM-Link, CLK INT (leads) / LINK (follows) */
static void bt_fml_adv(void);                           /* .. a MIDI clock's leader: the clock's pulses */
#define CLK_FOLLOWS() (song.g[G_CLOCK] && song.g[G_CLOCK] != (int16_t)CLK_LINK)   /* a MIDI clock (LINK: its own
                                                                                    * clock, held on the leader's) */
#else
#define CLK_FOLLOWS() (song.g[G_CLOCK])
#endif
static uint32_t kb_prev;
/* QUANT (GLOBAL 3/7, spec 2026-10-31 §2): where live recording puts a hit (rec_hit); a device setting (the settings
 * record's palette bits 16..17, project.c), main writes, the ISR reads */
enum { QUANT_16, QUANT_8, QUANT_32, QUANT_OFF, QUANT_N };
static volatile uint8_t rec_quant;
/* live recording (the keys, MIDI notes, the SMC: rec_hit) while the web editor restores (editor_backup.c ed_restoring,
 * ED_RESTORE_LOCK: felucca.c, the editor's host tests): nothing recorded, the hits only play, as the device's other
 * edits are refused meanwhile (ui.c ui_locked) */
#ifdef ED_RESTORE_LOCK
static int ed_restoring(void);
#define REC_LOCKED() ed_restoring()
#else
#define REC_LOCKED() 0
#endif
#define MIC_DUE 1u                               /* track_t.mic (MICRO, seq_tick): the playing step's late hit to come */
#define MIC_EARLY 2u                             /* .. step mic_idx's early hit played (the step before it playing) */
static volatile uint32_t mute_mask;   /* main: GLO's bit while the MUTE screen may take keys (ui_input.c glo_input), SAVE's
                                       * while the cue map may (cue_input), 0 = none; armed before the button is pressed
                                       * (a key struck with it is the screen's) */
#define MUTE_LATCH 0x80000000u           /* mute_mask: a screen takes every key with no button held (CHOP EDIT) */
static volatile uint32_t kb_mute;     /* ISR: the keys held that are the MUTE screen's (pressed with GLO) */
static volatile uint32_t kb_mute_hit; /* ISR -> main: those presses, until the UI takes them */
static volatile uint32_t kb_mute_up;  /* ISR -> main: their releases (SOLO MOMENTARY: ui_input.c mute_ups) */
static volatile uint8_t ml_keys;      /* main: MIDI LEARN is on (ui_learn.c): a PERFORM layer key picks its effect */
static volatile uint32_t ml_kb_hit;   /* ISR -> main: those presses (no effect played), until the UI takes them */
/* key index (0 = F3, the lowest key) of the white keys F3 G3 A3 B3 C4 D4 E4 F4 -> tracks 1..8 */
static const uint8_t KEY_TRK_KEY[NTRK] = {0, 2, 4, 6, 7, 9, 11, 12};
#define KEY_LEARN 14u                    /* G4, the first white key above F4: MIDI LEARN on the MUTE screen (ui_learn.c) */
/* the STEP grid: steps 1..16 of a bank on the 16 white keys F3 G3 A3 B3 C4 D4 E4 F4 G4 A4 B4 C5 D5 E5 F5 G5
 * (key index from F3); the black keys do nothing there */
static const uint8_t STEP_KEY[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};

static uint32_t trk_index(const track_t *t) { return (uint32_t)(t - trk); }
static uint32_t drum_ch(void) { return (uint32_t)clamp(song.g[G_DRCH], 1, 16) - 1u; }

/* a division (N_DIV id) as num / den beats: ids 0..5 are 1 / DEN (fx.c), the slow ids 6..9 are 2, 4, 8, 16 beats.
 * A step's period carries the remainder of the one before (rem < den), so den steps last exactly num beats: no
 * division drifts against another, or against an external clock (each 1/16 at 120 BPM: 5512, 5513, 5512, 5513) */
static uint32_t div_num_den(uint32_t div, uint32_t *den)
{
    if (div >= 6u && div < 10u) {
        *den = 1u;
        return 1u << (div - 5u);
    }
    *den = DIV_DEN[div % 6u];
    return 1u;
}
static uint32_t div_period(uint32_t div, uint32_t rem)
{
    uint32_t den, num = div_num_den(div, &den);
    return (beat_samples() * num + rem) / den;
}
static uint32_t div_rem_next(uint32_t div, uint32_t rem)
{
    uint32_t den, num = div_num_den(div, &den);
    return (beat_samples() * num + rem) % den;
}
/* the length of the step played as number cnt since PLAY: SWING (the track's, the global) starts the off-beat steps
 * late (drum_core.c swing_delay: MPC 3000, on the 96 PPQN grid), so the step before is longer and the swung one
 * shorter (0 when it meets the next: both play). Counted from PLAY, not from the step index, so a pattern of any length
 * (1, 3, ...) keeps the swing on the bar. */
static uint32_t step_samples(const track_t *t, uint32_t period, uint32_t cnt)
{
    uint32_t den, num = div_num_den((uint32_t)t->p[P_SDIV], &den);
    int32_t l;
    cnt += t->seq_par + 24u;                        /* (+ 24: count -1, the step before PLAY's, mod 3 too) */
    l = (int32_t)period + swing_delay(t, num, den, cnt + 1u) - swing_delay(t, num, den, cnt);
    return l > 0 ? (uint32_t)l : 0u;                /* (a swung step meets the next at most: never below 0) */
}

/* Grids' clock: one Grids step per 1/32, counted on the 1/16 grid exactly as a 1/16 step track (no track swing)
 * counts its steps: the global swing makes every other 1/16 long; the even 1/32 plays at the 1/16, the odd one at
 * its half. So a tempo change keeps Grids on the step tracks' 1/16s, and no Grids step is ever skipped (the chaos
 * sequence stays the original's). */
#define MUTE_LEAD 256u   /* samples ahead of the bar: the COMP source mute fade (5 ms) and a declick end there */
static struct { uint32_t pos, cnt; uint8_t half, rem, at; } gclk;   /* samples into the 1/16, 1/16s since PLAY, odd 1/32
                                                                      * done; at: a 1/16 started this block (perform.c) */
/* REPEAT STEP (perform.c, the PERFORM layer's track keys): on, the tracks repeating (their steps paused); free, those
 * free-running (stopped), at fpos samples since their last hit; nt / vel, the sound each repeats */
static struct { uint8_t on, free; int8_t nt[NTRK]; uint8_t vel[NTRK]; uint32_t fpos[NTRK]; } rp;
static uint32_t grids_l16(uint32_t cnt)
{
    uint32_t p16 = div_period(2u, gclk.rem);
    int32_t a = sw_samples(1u, 4u, cnt, sw_res(song.g[G_SWING], 4u, 1u, 4u, cnt)),
            b = sw_samples(1u, 4u, cnt + 1u, sw_res(song.g[G_SWING], 4u, 1u, 4u, cnt + 1u)), l = (int32_t)p16 + b - a;
    return l > 0 ? (uint32_t)l : 0u;                /* (the global SWING as a 1/16 track's: drum_core.c) */
}

static void grids_fire(void)                        /* one Grids step: the tracks on a channel that fired play */
{
    uint32_t bits = grids_step(), i;
    for (i = 0; bits & 7u && i < NTRK; i++) {       /* accent 127, else 96; not a track REPEAT STEP holds */
        uint32_t ch = (uint32_t)trk[i].p[P_SRC];
        if (ch >= 1u && ch <= 3u && ((bits >> (ch - 1u)) & 1u) && !((rp.on >> i) & 1u))
            drum_hit(&trk[i], ((bits >> (ch + 2u)) & 1u) ? 127u : 96u);
    }
}

static void rep_grid(uint32_t cnt, uint32_t half);   /* REPEAT STEP on the grid (below) */

static void grids_tick(uint32_t n)
{
    if (!song.playing)
        return;
    gclk.pos += n;
    for (;;) {
        uint32_t l16 = grids_l16(gclk.cnt);
        int start = gclk.pos == 0x7FFFFFFFu + n;    /* PLAY: the first 1/16 starts in this block */
        if (!start && !gclk.half && gclk.pos >= l16 / 2u) {
            gclk.half = 1;                          /* the odd 1/32 */
            grids_fire();
            if (rp.on)
                rep_grid(gclk.cnt, 1);
            continue;
        }
        if (gclk.pos < l16 && !start)
            break;
        if (!start)
            gclk.rem = (uint8_t)div_rem_next(2u, gclk.rem);
        gclk.pos = start ? (CLK_FOLLOWS() ? gclk.pos - 0x7FFFFFFFu : 0) : gclk.pos - l16;   /* (as seq_tick) */
        gclk.cnt++;
        gclk.half = 0;
        gclk.at = 1;
        if (!(gclk.cnt & 3u)) {                     /* METRO (fx.c metro_block): a quarter, the bar's first accented */
            metro.due = gclk.pos + 1u;
            metro.adv = n;
            metro.bar = !(gclk.cnt & 15u);
        }
        grids_fire();                               /* the even 1/32, on the 1/16 */
        if (rp.on)
            rep_grid(gclk.cnt, 0);
    }
}

/* perform.c: 1 when a 1/16 of the Grids clock started in this block (read once a block, then cleared) */
static uint32_t seq_16th(void)
{
    uint32_t a = gclk.at;
    gclk.at = 0;
    return a;
}

/* PROB of step s coming up on track t (LEN len): 100 % plays; a percentage plays when the track's next random
 * number is below it; A/B when loop mod B = A - 1 and 1-SHOT on loop 0, loop = steps since PLAY / LEN; FILL while a
 * fill is held, !FILL while none is */
static int step_plays(track_t *t, const step_t *s, uint32_t len)
{
    uint32_t c = s->cond, loop = t->seq_cnt / (len ? len : 1u), a, b;
    if (!c)
        return 1;
    if (c < COND_1SHOT) {
        t->rng = t->rng * 1664525u + 1013904223u;
        return ((t->rng >> 16) * 100u >> 16) < (c - 1u) * 5u;
    }
    if (c == COND_1SHOT)
        return loop == 0u;
    if (c == COND_FILL || c == COND_NFILL)            /* (spec 2026-10-26) */
        return (c == COND_FILL) == (fill_on != 0u);
    cond_ab(c, &a, &b);
    return loop % b == a - 1u;
}

static const step_t *seq_steps(const track_t *t);   /* song.c: a song's row, else the track's own */

/* dm_sample.c: a SAMPLE hit's gate, one step of the track at the tempo now (a block more: a TIE step at the step's end
 * finds it open) */
static uint32_t smpl_gate_len(const track_t *t) { return div_period((uint32_t)t->p[P_SDIV], 0) + CTL; }

/* REPEAT STEP: track k's hit (as drum_hit, at its note and velocity) */
static void rep_hit(uint32_t k) { drum_play(&trk[k], rp.vel[k], rp.nt[k]); }

/* REPEAT STEP, the press: the sound of the step under the playhead (its note, 127 with an accent else 96; PROB and
 * RATCH not looked at); a step off, a TIE, a track following Grids: the last note it played at 96. Its roll stops
 * (its steps are paused) */
static __attribute__((noinline)) void rep_take(track_t *t, uint32_t k)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    const step_t *s = &seq_steps(t)[t->seq_idx % len];
    int on = !t->p[P_SRC] && s->on && !s->tie;
    rp.nt[k] = (int8_t)(on ? clamp(s->nt, NT_MIN, NT_MAX) : t->nt);
    rp.vel[k] = (uint8_t)(on ? step_vel(s) : 96u);
    t->rat_n = 0;
}

/* REPEAT STEP, each block after the keys and MIDI, before the steps (events_block): the tracks whose key (or learned
 * button) is held, PERFORM on (perf_kill: none). Stopped: free-running at the tempo, the first hit at once (a track
 * held over STOP: a period after it); playing, the grid's (rep_grid). n: the block */
static __attribute__((noinline)) void rep_keys(uint32_t n)
{
    uint32_t want = perf_kill ? 0u : (perf_held >> PF_T1) & 0xFFu, nw = want & ~(uint32_t)rp.on, k, per;
    rp.on = (uint8_t)want;
    for (k = 0; k < NTRK; k++)
        if ((nw >> k) & 1u)
            rep_take(&trk[k], k);
    if (song.playing) {
        rp.free = 0;
        return;
    }
    per = beat_samples() >> perf_rate;              /* 1/4 1/8 1/16 1/32 of the beat */
    for (k = 0; k < NTRK; k++) {
        if (!((want >> k) & 1u))
            continue;
        if ((nw >> k) & 1u) {
            rep_hit(k);
            rp.fpos[k] = 0;
        } else if (!((rp.free >> k) & 1u)) {
            rp.fpos[k] = 0;
        }
        rp.fpos[k] += n;                            /* (as seq_tick: the block's end) */
        if (rp.fpos[k] >= per) {
            rp.fpos[k] = rp.fpos[k] - per < per ? rp.fpos[k] - per : 0u;   /* (a shorter rate: from now) */
            rep_hit(k);
        }
    }
    rp.free = (uint8_t)want;
}

/* REPEAT STEP while playing (grids_tick): the Grids clock's 1/16 number cnt started (half 0) or its half (1); 1/4 on
 * every 4th 1/16 from PLAY, 1/8 every 2nd, 1/16 each, 1/32 each and each half */
static __attribute__((noinline)) void rep_grid(uint32_t cnt, uint32_t half)
{
    uint32_t r = perf_rate, k;
    if (half ? r != PR_32 : (cnt & (r >= PR_16 ? 0u : (4u >> r) - 1u)) != 0u)
        return;
    for (k = 0; k < NTRK; k++)
        if ((rp.on >> k) & 1u)
            rep_hit(k);
}

/* the step that came up: decided once (step_plays), then RATCH hits spread over its length len_s, the first
 * now (rat_due plays the others). A track following Grids plays nothing from its steps; a drum's TIE step nothing. */
static void step_fire(track_t *t, uint32_t len_s)
{
    const step_t *s = &seq_steps(t)[t->seq_idx];
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    t->rat_off = 0;                                 /* (a nudged hit's roll: its callers set where it began) */
    if ((rp.on >> trk_index(t)) & 1u) {             /* REPEAT STEP holds the track: its steps paused */
        t->rat_n = 0;
        return;
    }
    t->rat_n = 0;
    if (s->tie && !t->p[P_SRC])
        smpl_tie(t, len_s);                         /* (a SAMPLE note with SUS: held through it) */
    if (t->p[P_SRC] || !s->on || s->tie || !step_plays(t, s, len))
        return;
    t->rat_vel = (uint8_t)step_vel(s);
    drum_play(t, t->rat_vel, s->nt);
    t->rat_nt = t->nt;
    t->rat_n = (uint8_t)(s->rat < 3u ? s->rat + 1u : 4u);
    t->rat_k = 1;
    t->rat_len = len_s;
}

/* the roll's hits whose time has come; one not played before the step ends (the tempo changed) is dropped. MICRO: the
 * roll began rat_off into the playing step (an early hit's: before it, < 0) */
static void rat_due(track_t *t, uint32_t cur_len)
{
    while (t->rat_k < t->rat_n) {
        int32_t at = t->rat_off + (int32_t)(t->rat_k * t->rat_len / t->rat_n);
        if (at > (int32_t)t->seq_pos || at >= (int32_t)cur_len)
            break;
        drum_play(t, t->rat_vel, t->rat_nt);
        t->rat_k++;
    }
}

/* MICRO (spec 2026-10-31 §1): a step's micro of track t, -50..+50: its own + the track's SHIFT (Plan 2 R7) */
static int32_t step_micro(const track_t *t, const step_t *s)
{
    return clamp(s->micro + t->p[P_SHIFT], -MICRO_MAX, MICRO_MAX);
}

/* live recording: into a step of the track's own grid, as swung, by QUANT (spec 2026-10-31 §2): 1/16 the nearest step
 * (the playing one, or the next one past its middle), micro 0; 1/8 the nearest even step (an odd one's neighbours),
 * micro 0; 1/32 the nearest step, micro 0 or +-50 (the nearest half step); OFF the nearest step, the hit's own offset
 * as its micro (/ 100 of the playing step); less the track's SHIFT, clamped. The next step: it sounds now, so it must not hit again (rskip); the playing
 * one: its late hit still to come is this one (MIC_DUE off). Returns the step */
static uint32_t rec_hit(track_t *t, uint32_t vel)
{
    uint32_t len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u, idx = t->seq_idx % len, pos = t->seq_pos;
    uint32_t period = div_period((uint32_t)t->p[P_SDIV], t->seq_rem), cur = step_samples(t, period, t->seq_cnt);
    uint32_t q = rec_quant, ahead;
    int32_t off, m = 0;
    uint32_t back = 0;
    if (pos >= 0x7FFFFFFFu) {                       /* PLAY's block: step 0, on it */
        ahead = 1;
        off = 0;
    } else {
        if (q != QUANT_OFF && t->p[P_SHIFT]) {      /* the track's shifted grid: the hit's place in it is the time - SHIFT
                                                     * (a step's start + SHIFT %: before this step's: the step before) */
            int32_t sp = (int32_t)pos - t->p[P_SHIFT] * (int32_t)cur / 100;
            if (sp < 0) {
                back = 1;
                cur = step_samples(t, period, t->seq_cnt - 1u);
                idx = idx ? idx - 1u : len - 1u;
                sp += (int32_t)cur;
                if (sp < 0)
                    sp = 0;
            }
            pos = (uint32_t)sp;                     /* (past this step's end: the step after, ahead below) */
        }
        ahead = pos > cur / 2u;
        if (q == QUANT_8 && (idx & 1u)) {           /* an odd step: the even one before, or after (nearer) */
            ahead = 2u * pos + step_samples(t, period, t->seq_cnt - 1u) > cur;
            if (!ahead) {
                idx = idx ? idx - 1u : len - 1u;    /* (past: nothing to skip) */
                pos = 0;
            }
        } else if (q == QUANT_8 && (((idx + 1u) % len) & 1u)) {
            ahead = 0;                              /* an even step, an odd one next: this one */
        }
        off = ahead ? (int32_t)pos - (int32_t)cur : (int32_t)pos;
    }
    if (q == QUANT_OFF)
        m = clamp((off * 100 + (off < 0 ? -(int32_t)cur / 2 : (int32_t)cur / 2)) / (int32_t)cur, -MICRO_MAX, MICRO_MAX);
    else if (q == QUANT_32 && 4 * (off < 0 ? -off : off) > (int32_t)cur)
        m = off < 0 ? -MICRO_MAX : MICRO_MAX;
    if (q == QUANT_OFF)                             /* the track's SHIFT taken off (step_micro adds it back): it plays
                                                     * where played (Plan 2 R7). Quantized: on the track's shifted
                                                     * grid, NUDGE 0 (it plays at grid + SHIFT, on the groove) */
        m = clamp(m - t->p[P_SHIFT], -MICRO_MAX, MICRO_MAX);
    if (ahead && back) {                            /* stepped back, then forward again: the playing step itself, its late
                                                     * hit (SHIFT) not yet due: this hit is that step's, not another */
        idx = (idx + 1u) % len;
        t->mic &= (uint8_t)~MIC_DUE;
    } else if (ahead) {
        idx = (idx + 1u) % len;
        t->rskip = 1;                               /* it sounds now: that step must not hit again */
        t->rskip_idx = (uint8_t)idx;
    } else if (idx == t->seq_idx % len) {
        t->mic &= (uint8_t)~MIC_DUE;
    }
    t->step[idx].micro = (int8_t)m;
    t->step[idx].on = 1;
    t->step[idx].tie = 0;                           /* (a TIE is read first: the hit would never play) */
    t->step[idx].cond = 0;                          /* a recorded step always plays, once */
    t->step[idx].rat = 0;
    t->step[idx].nt = 0;                            /* a hit sounds at C4 (drum_hit): no NOTE left on the step (KEYS
                                                     * record writes its own after, keys_rec) */
    step_vc_set(&t->step[idx], vel_code_near(vel));   /* VELO: the hit's (the keys' 100: 96, as before) */
    return idx;
}

static void input_hit(track_t *t, uint32_t vel)
{
    if (((song.rec >> trk_index(t)) & 1u) && song.playing && !t->p[P_SRC] && !REC_LOCKED())
        rec_hit(t, vel);
    drum_hit(t, vel);
}

/* KEYS (spec §5; ui.c keys_mode, song.seq_mode 3): the 27 keys a chromatic keyboard of the selected track, F3 = NOTE 53
 * at octave 0 (song.octave -2..+2). kz: the key sounding + 1 (0 none) and its track */
static struct { uint8_t key, trk; } kz;

static int32_t keys_nt(uint32_t key) { return (int32_t)key - 7 + 12 * song.octave; }   /* NOTE - 60 */
/* the note key plays on t (NOTE - 60) into *nt: keys_nt's; a SAMPLE track on PLAY CHOP (dm_sample.c smpl_chop): the 16
 * white keys (STEP_KEY) chops 1..16 = notes C4 + 0..15 on any octave, a black key nothing (0) */
static int keys_note(const track_t *t, uint32_t key, int32_t *nt)
{
    uint32_t i;
    if ((uint32_t)t->p[P_MODEL] % NMODELS != DM_SMPL || t->p[P_SPLAY] != 1) {
        *nt = clamp(keys_nt(key), NT_MIN, NT_MAX);
        return 1;
    }
    for (i = 0; i < 16u && STEP_KEY[i] != key; i++)
        ;
    *nt = (int32_t)i;
    return i < 16u;
}
static volatile uint8_t keys_chop;                  /* KEYS: the chop a key played last + 1 (the UI says it: ui.c) */
static volatile uint8_t keys_chop_n;                /* .. a count of them (a new press, the same chop again) */

/* the sounding key let go (or a key on another track took over): the SAMPL note it holds is released */
static __attribute__((noinline)) void keys_off(void)
{
    smpl_release(SH_KEYS);
    kz.key = 0;
}

/* KEYS live record (spec §6): the key's note into the nearest step (rec_hit): ON + NOTE */
static __attribute__((noinline)) void keys_rec(track_t *t, int32_t nt)
{
    step_t *s = &t->step[rec_hit(t, 100u)];
    s->nt = (int8_t)clamp(nt, NT_MIN, NT_MAX);
    s->tie = 0;
}

/* key pressed: the selected track plays its note at 100 (as the drum keys), no MIDI out: a hit transposed by the note
 * (drum_play, as a step's), held while the key is (a SAMPL note with SUS). how (user 2026-12-09):
 *   KO_STEP  step record (seq_mode 5): keys_note's, a CHOP track's key its chop (what is written is what is heard);
 *   KO_KEYS  KEYS (seq_mode 3): chromatic on every track; a CHOP track plays its whole sample at the key's pitch (PLAY
 *            KEY for the hit: its chops' order is no pitch), and records nothing (a CHOP step's note is a chop);
 *   KO_PAD   the pads (seq_mode 4, every other page): white key i (STEP_KEY) note i: a CHOP track's chop i + 1, another
 *            track i semitones over C4; the black keys stay the page's (variations) */
enum { KO_STEP, KO_KEYS, KO_PAD };
static __attribute__((noinline)) void keys_on(uint32_t key, uint32_t how)
{
    track_t *t = TSEL;
    int32_t nt;
    uint32_t a, chop = t->p[P_SPLAY] == 1 && (uint32_t)t->p[P_MODEL] % NMODELS == DM_SMPL, i;
    if (how == KO_PAD) {
        for (i = 0; i < 16u && STEP_KEY[i] != key; i++)
            ;
        if (i >= 16u)
            return;                                    /* (a black key: the page's) */
        nt = (int32_t)i;
    } else if (how == KO_KEYS) {
        nt = clamp(keys_nt(key), NT_MIN, NT_MAX);
    } else if (!keys_note(t, key, &nt)) {
        return;                                        /* (a black key on a CHOP track: nothing) */
    }
    if (chop && how == KO_STEP) {
        keys_chop = (uint8_t)(nt + 1);                 /* (the UI says CHOP 5/12) */
        keys_chop_n++;
    }
    if (kz.key && kz.trk != song.sel)
        keys_off();                                    /* mono over the keys: another track's held note ends */
    if (((song.rec >> song.sel) & 1u) && song.playing && !t->p[P_SRC] && !REC_LOCKED() && !(chop && how == KO_KEYS))
        keys_rec(t, nt);                               /* live record (spec §6) */
    a = dvage;
    if (chop && how == KO_KEYS) {
        int8_t tn = t->nt;
        t->p[P_SPLAY] = 0;                             /* (as CHOP EDIT's audition: PLAY back at once, the voice keeps
                                                        * what it was given) */
        drum_play(t, 100u, nt);
        t->p[P_SPLAY] = 1;
        t->nt = tn;                                    /* (the track's note: its chop, as it was) */
    } else {
        drum_play(t, 100u, nt);
        t->key_nt = (int8_t)nt;
    }
    smpl_hold(t, SH_KEYS, a);                          /* a SAMPLE note with SUS: held while the key is */
    kz.key = (uint8_t)(key + 1u);
    kz.trk = song.sel;
}

/* main -> ISR: a preview of the selected track (ui_input.c slot_preview: PRESETS, the SLOTS list), note prev_nt from C4
 * (PLAY CHOP: the chop); it becomes the track's current note (key_nt) */
static volatile uint8_t prev_req;
static volatile int8_t prev_nt;

static void keyboard_block(void)
{
    uint32_t cur = fm1_in.notes, ch = cur ^ kb_prev, i, key;
    kb_prev = cur;
    if (prev_req == 2u) {                         /* CHOP EDIT's audition: chop prev_nt as PLAY CHOP plays it, the
                                                     * track's PLAY and current note kept */
        int16_t pl = TSEL->p[P_SPLAY];
        int8_t nt = TSEL->nt;
        prev_req = 0;
        TSEL->p[P_SPLAY] = 1;
        drum_play(TSEL, 100u, prev_nt);
        TSEL->p[P_SPLAY] = pl;
        TSEL->nt = nt;                              /* (the track's note as it was: its hits, its KEYF) */
        if (pl == 1)
            TSEL->key_nt = prev_nt;
    } else if (prev_req) {
        prev_req = 0;
        drum_play(TSEL, 100u, prev_nt);
        TSEL->key_nt = prev_nt;
    }
    for (key = 0; key < 27u; key++) {                     /* PERFORM (perform.c): a key pressed with FX held is the layer's
                                                     * until let go: its effect, no note, no MIDI, nothing recorded */
        uint32_t bit = 1u << key;
        if (!(ch & bit))
            continue;
        if (cur & bit) {
            if ((fm1_in.buttons & perf_mask) || (perf_mask & PERF_PAGE)) {
                kb_layer |= bit;
                if (ml_keys)
                    ml_kb_hit |= bit;                   /* MIDI LEARN: the key picks its effect (ui_learn.c), plays
                                                         * none (its release: perf_press of an effect not held) */
                else
                    perf_key_down(key);                 /* (a rate key: REPEAT STEP's rate) */
                ch &= ~bit;
            } else if ((fm1_in.buttons & mute_mask) || (mute_mask & MUTE_LATCH)) {   /* GLO held: the MUTE screen's until let go (ui_input.c
                                                         * glo_input takes kb_mute_hit): no note, no MIDI */
                kb_mute |= bit;
                kb_mute_hit |= bit;
                ch &= ~bit;
            }
        } else if (kb_layer & bit) {
            kb_layer &= ~bit;
            perf_press(perf_key(key), 0);
            ch &= ~bit;
        } else if (kb_mute & bit) {
            kb_mute &= ~bit;
            kb_mute_up |= bit;
            ch &= ~bit;
        }
    }
    if (kz.key && ((ch >> (kz.key - 1u)) & 1u) && !((cur >> (kz.key - 1u)) & 1u))
        keys_off();                                 /* KEYS: the sounding key let go, whoever has the keys now */
    if (song.seq_mode == 3u || song.seq_mode >= 4u) {   /* KEYS, the pads, step record: the presses play the selected
                                                     * track (keys_on) */
        uint32_t how = song.seq_mode == 3u ? KO_KEYS : song.seq_mode == 4u ? KO_PAD : KO_STEP;
        for (key = 0; key < 27u; key++)
            if (((ch & cur) >> key) & 1u)
                keys_on(key, how);
        ch &= ~cur;                                 /* (releases still send their note-off, as on the grid) */
    } else if (song.seq_mode == 1u) {
        ch &= ~cur;                                 /* the STEP grid / TRACKS / COMP ducks (ui_input.c) own presses; releases
                                                     * still send their note-off (no hung notes). TRACKS while armed
                                                     * (seq_mode 2): the keys play and record */
    }
    for (i = 0; ch && i < NTRK; i++) {
        uint32_t k = KEY_TRK_KEY[i], note = (uint32_t)trk[i].p[P_NOTE] & 127u, mc = drum_ch();
        if (!((ch >> k) & 1u))
            continue;
        if (song.g[G_ROUTE] == RT_TRACK) {          /* ROUT TRACK: the track's channel, C4 (as it plays back) */
            mc = i;
            note = 60u;
        }
        if ((cur >> k) & 1u) {
            uint32_t a = dvage;
            input_hit(&trk[i], 100u);
            smpl_hold(&trk[i], SH_PAD | i, a);          /* a SAMPLE note with SUS: held while the pad is */
            midi_out_event(0x09u | (0x90u | mc) << 8 | note << 16 | 100u << 24);
#if FELUCCA_BLE
            bt_midi_out_isr(0x09u | (0x90u | mc) << 8 | note << 16 | 100u << 24);   /* (bt_midi.c: the BLE device, MIDI
                                                     * mode) */
#endif
        } else {
            smpl_release(SH_PAD | i);
            midi_out_event(0x08u | (0x80u | mc) << 8 | note << 16);
#if FELUCCA_BLE
            bt_midi_out_isr(0x08u | (0x80u | mc) << 8 | note << 16);
#endif
        }
    }
}

/* the MIDI ring emptied and open again (usb_app.c's overflow flag cleared) */
static void midi_drop(void)
{
    mi_r = mi_w;
    midi_in_overflow = 0;
}

static void midi_clock_pulse(uint32_t ms);                   /* midi_clock.c */
static void midi_clock_transport(uint32_t status, uint32_t ms);
static void learn_cc(uint32_t cc, uint32_t v);                /* midi_learn.c: MIDI LEARN */
static int learn_note(uint32_t n, uint32_t on);
static void learn_block(void);

/* ROUT SEL / TRACK: a hit of t at velocity vel, note nt from C4 (as the KEYS play a drum); an armed track keeps the
 * note on the step it records; the note is the track's current one (key_nt: PLAY CHOP's chop, a tapped step's) */
static __attribute__((noinline)) void midi_play(track_t *t, uint32_t vel, int32_t nt)
{
    nt = clamp(nt, NT_MIN, NT_MAX);
    if (((song.rec >> trk_index(t)) & 1u) && song.playing && !t->p[P_SRC] && !REC_LOCKED())
        t->step[rec_hit(t, vel) % NSTEP].nt = (int8_t)nt;
    drum_play(t, vel, nt);
    t->key_nt = (int8_t)nt;
}

static void midi_block(void)
{
    learn_block();                                  /* (MIDI LEARN: PERFORM off ends the effects MIDI holds) */
    if (midi_in_overflow) {                         /* (upstream 1.0, usb_app.c) the ring overflowed: the stream is
                                                     * broken, drop the backlog */
        midi_drop();
        return;
    }
    while (mi_r != mi_w) {
        uint32_t at = mi_r % MQ, pkt = midi_in_q[at], st = (pkt >> 8) & 0xF0u, ch = (pkt >> 8) & 0x0Fu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu, i, status = (pkt >> 8) & 0xFFu;
        mi_r++;
        if (status >= 0xF8u) {                      /* realtime: the chosen clock source's (CLK USB / TRS) */
            uint32_t src = midi_in_source[at] ? midi_in_source[at] : 1u;
            if (song.g[G_CLOCK] && (uint32_t)song.g[G_CLOCK] == src) {
                if (status == 0xF8u)
                    midi_clock_pulse(midi_in_ms[at]);
                else
                    midi_clock_transport(status, midi_in_ms[at]);
            }
            continue;
        }
        if (st == 0xB0u) {                          /* a CC, any channel: MIDI LEARN's (midi_learn.c) */
            learn_cc(d1, d2);
            continue;
        }
        if ((st == 0x90u || st == 0x80u) && learn_note(d1, st == 0x90u && d2))
            continue;                               /* a learned note (any channel): its action, no drum */
        if (st != 0x90u || !d2) {                   /* note-offs: one-shots ignore them; a SAMPLE note with SUS */
            if (st == 0x80u || st == 0x90u)         /* the note held ends */
                smpl_release(SH_MIDI | ch << 8 | d1);
            continue;
        }
        if (song.g[G_ROUTE] == RT_TRACK) {          /* channel 1..8: track 1..8, pitched */
            if (ch < NTRK) {
                uint32_t a = dvage;
                midi_play(&trk[ch], d2, (int32_t)d1 - 60);
                smpl_hold(&trk[ch], SH_MIDI | ch << 8 | d1, a);
            }
            continue;
        }
        if (ch != drum_ch())
            continue;
        if (song.g[G_ROUTE] == RT_SEL) {            /* the selected track, pitched */
            uint32_t a = dvage;
            midi_play(TSEL, d2, (int32_t)d1 - 60);
            smpl_hold(TSEL, SH_MIDI | ch << 8 | d1, a);
            continue;
        }
        for (i = 0; i < NTRK; i++)
            if ((uint32_t)trk[i].p[P_NOTE] == d1) {
                uint32_t a = dvage;
                input_hit(&trk[i], d2);
                smpl_hold(&trk[i], SH_MIDI | ch << 8 | d1, a);
            }
    }
}

#include "lockbank.c"               /* the lock bank: motion events and parameter locks, sorted (spec 2026-10-24) */
#include "varpack.c"                /* the variations 2..8 of a slot, packed (spec 2026-10-26 cue / variations) */
#include "motion.c"                 /* knob moves per step (upstream 1.0's motion recording) */
static void seq_stop(void);
#include "song.c"                   /* SONG: rows of the four slots (upstream 1.0's song chain) */
#include "cue.c"                    /* the live cue of slots and variations (spec 2026-10-26) */
#include "midi_learn.c"             /* MIDI LEARN: a learned CC sets its parameter, a CC / note its action (upstream
                                     * 1.5's, adapted) */
#include "midi_out.c"               /* GLO SYNC (MIDI clock out) and THRU */

static void seq_start(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++) {                    /* every track from its step 0, together */
        track_t *t = &trk[i];
        t->mic = 0;
        t->seq_idx = (uint16_t)(t->p[P_SLEN] - 1);
        t->seq_pos = 0x7FFFFFFF;                    /* step 0 fires on the first block */
        t->seq_cnt = 0xFFFFFFFFu;                   /* step 0 is count 0 */
        t->seq_rem = 0;
        t->seq_par = 0;
        t->rskip = 0;
        t->rat_n = 0;
        t->rng = 0x9E3779B9u * (i + 1u);           /* PROB: the same variations after every PLAY */
    }
    gclk.pos = 0x7FFFFFFF;                          /* Grids step 0 on the first block too */
    gclk.cnt = 0xFFFFFFFFu;
    gclk.rem = 0;
    grids_start();
    lfo_start();
    song.tick = 0;
    song.playing = 1;
    slicer_start();
    motion_begin();
    cue_start();                                    /* cue.c: the grid's time from PLAY */
    chain_start();                                  /* song.c: an armed song from row 1 */
    mout_start();                                   /* midi_out.c: SYNC's Start */
}

static void seq_stop(void)
{
    uint32_t i, j;
    song.playing = 0;
    for (i = 0; i < NTRK; i++)                      /* SAMPLE's LOOPI voices end (nothing drones on after STOP) */
        for (j = 0; j < NDV; j++)
            if (trk[i].v[j].active && trk[i].model == DM_SMPL && (trk[i].v[j].k[2] & SE_INF))
                dv_cut(&trk[i], &trk[i].v[j]);
    motion_end();                                   /* motion.c: the patch back */
    chain_stop();                                   /* song.c: the timing and REC back */
    cue_stop();                                     /* cue.c: a queued cue dropped */
    mout_stop();                                    /* midi_out.c: SYNC's Stop */
}

/* MICRO (spec 2026-10-31 §1): a song's row or a queued cue restarts every track within rem samples (no early hit
 * across it: the new step 0 plays at the restart) */
static __attribute__((noinline)) int seq_cut_ahead(uint32_t rem)
{
    const track_t *r;
    uint32_t len, cur;
    if (chain.running) {
        if (chain.left > 1u)
            return 0;                               /* (a repeat: the tracks just loop) */
        r = &trk[chain.ref];
    } else if (cue.q_slot || cue.q_var) {
        if (cue.now)
            return 1;                               /* (at the soonest next step) */
        r = &trk[cue_longest()];
    } else {
        return 0;
    }
    len = (uint32_t)clamp(r->p[P_SLEN], 1, NSTEP);
    if (r->seq_pos >= 0x7FFFFFFFu || r->seq_idx + 1u != len)
        return 0;
    cur = step_samples(r, div_period((uint32_t)r->p[P_SDIV], r->seq_rem), r->seq_cnt);
    return cur <= r->seq_pos + rem;
}

/* MICRO: the playing step's late hit (MIC_DUE), micro / 100 of its length cur in (or the step ending: now): its locks,
 * then the hit (PROB decided then), its roll over the rest of the step */
static __attribute__((noinline)) void mic_due(track_t *t, uint32_t cur)
{
    int32_t m = step_micro(t, &seq_steps(t)[t->seq_idx]);
    uint32_t at = m > 0 ? cur * (uint32_t)m / 100u : 0u;
    if (t->seq_pos < at)
        return;
    t->mic &= (uint8_t)~MIC_DUE;
    motion_step(t, t->seq_idx, MS_LOCK);
    step_fire(t, cur - at);
    t->rat_off = (int32_t)at;
}

/* MICRO: the next step nudged early: its hit (100 + micro) / 100 into the playing step (cur long; -50 halfway), played
 * as that step (its count: PROB's loop), the playing step's locks let go for its own, its roll
 * to its own end. Not a step live recording just put there (rskip: it sounded), nor across a restart */
static __attribute__((noinline)) void mic_early(track_t *t, uint32_t cur)
{
    uint32_t div = (uint32_t)t->p[P_SDIV], len = t->p[P_SLEN] > 0 ? (uint32_t)t->p[P_SLEN] : 1u;
    uint32_t cnt = t->seq_cnt + 1u, nx = cnt % len, idx = t->seq_idx, at, nl;
    int32_t m = step_micro(t, &seq_steps(t)[nx]);
    if (m >= 0)
        return;
    at = cur * (uint32_t)(100 + m) / 100u;
    if (t->seq_pos < at || (t->rskip && t->rskip_idx == nx) || seq_cut_ahead(cur - t->seq_pos))
        return;
    nl = step_samples(t, div_period(div, div_rem_next(div, t->seq_rem)), cnt);
    t->mic |= MIC_EARLY;
    t->mic_idx = (uint8_t)nx;
    t->seq_idx = (uint16_t)nx;
    t->seq_cnt = cnt;
    motion_step(t, nx, MS_REL | MS_LOCK);
    step_fire(t, cur - at + nl);
    t->seq_idx = (uint16_t)idx;
    t->seq_cnt = cnt - 1u;
    t->rat_off = (int32_t)at;
}

/* MICRO: t entered the step whose early hit played (prev: the step before's length): its motion (its locks hold since
 * the hit), its roll goes on in this step's samples; a live hit put into it since (rskip) is spent */
static __attribute__((noinline)) void mic_enter(track_t *t, uint32_t prev)
{
    t->mic = 0;
    motion_step(t, t->seq_idx, MS_MOT);
    t->rat_off -= (int32_t)prev;
    if (t->rskip && t->rskip_idx == t->seq_idx)
        t->rskip = 0;
}

static void seq_tick(track_t *t, uint32_t n)
{
    uint32_t div = (uint32_t)t->p[P_SDIV], len = (uint32_t)t->p[P_SLEN];
    if (!song.playing)
        return;
    t->seq_pos += n;
    for (;;) {
        uint32_t cur_len = step_samples(t, div_period(div, t->seq_rem), t->seq_cnt);
        int late;
        if (t->mic & MIC_DUE)
            mic_due(t, cur_len);                    /* MICRO: the step's late hit */
        rat_due(t, cur_len);
        if (t->seq_pos < cur_len && t->seq_pos != 0x7FFFFFFFu + n) {
            if (t->seq_pos >= cur_len / 2u && !(t->mic & MIC_EARLY))
                mic_early(t, cur_len);              /* MICRO: the next step's early hit (-50: halfway) */
            break;
        }
        if (t->seq_pos >= 0x7FFFFFFFu) {            /* PLAY: step 0 (its remainder 0); following a clock, the advance
                                                     * into it counts (it began on the pulse), else the steps sit that
                                                     * far behind the clock's grid for good */
            t->seq_pos = CLK_FOLLOWS() || chain.cut ? t->seq_pos - 0x7FFFFFFFu : 0;   /* (a song's row change: the
                                                     * block's rest after it, as the clock's) */
        } else {
            t->seq_pos -= cur_len;
            t->seq_rem = (uint8_t)div_rem_next(div, t->seq_rem);
        }
        t->seq_cnt++;                               /* the step: steps since PLAY mod LEN, so a LEN change keeps
                                                     * the track on the shared clock (and LEN back = in sync) */
        t->seq_idx = (uint16_t)(t->seq_cnt % (len ? len : 1u));
        if ((t->mic & MIC_EARLY) && t->mic_idx == t->seq_idx) {
            mic_enter(t, cur_len);                  /* MICRO: its hit played early */
            continue;
        }
        t->mic = 0;
        late = step_micro(t, &seq_steps(t)[t->seq_idx]) > 0 && !(t->rskip && t->rskip_idx == t->seq_idx);
        motion_step(t, t->seq_idx, late ? MS_REL | MS_MOT : MS_ALL);   /* motion.c: its knobs at this step (before
                                                     * the hit; a late hit's locks at the hit) */
        if (t->rskip && t->rskip_idx == t->seq_idx) {
            t->rskip = 0;
            t->rat_n = 0;
        } else if (late) {
            t->mic = MIC_DUE;                       /* MICRO: later in the step (mic_due) */
            t->rat_n = 0;
        } else {
            step_fire(t, step_samples(t, div_period(div, t->seq_rem), t->seq_cnt));
        }
    }
}

#include "midi_clock.c"

/* TRACKS' waiting mutes (song.mute_q), before the bar's first steps: flipped in the block whose sequencer advance adv
 * crosses the bar line (the 1/16 grids_tick counts as the bar's first), at once when stopped; returns the tracks to
 * cut. The COMP source plays on muted (ghost key): it changes lead samples ahead of the bar (its 5 ms fade ends before
 * the bar's first hit). Own clock: adv = the block (known before the block's input), lead MUTE_LEAD. Following a clock
 * the advance is midi_clock_advance's, known only after the block's Clock packets are read: it stalls 1/8 pulse short
 * of each pulse and jumps over the bar line when the bar's pulse arrives, so the block's length predicts nothing (the
 * bar was never seen: the mutes waited forever); lead = a pulse: the source mutes on the bar's last pulse before it */
static __attribute__((noinline)) uint32_t mute_bar(uint32_t adv, uint32_t lead)
{
    uint32_t i, pr = 0, src = comp_src(), gs = comp_ghost_src(), sb = gs < NTRK ? 1u << gs : 0u, l16;
    int bar;
    if (!song.mute_q)
        return 0;
    l16 = grids_l16(gclk.cnt);
    bar = song.playing && ((gclk.cnt + 1u) & 15u) == 0u;
    if (bar && (song.mute_q & sb) && gclk.pos + adv + lead >= l16) {
        if (!trk[src].p[P_MUTE]) {
            trk[src].p[P_MUTE] = 1;                 /* mute: its 5 ms fade (fx.c) ends before the bar's first hit */
            song.mute_q &= (uint8_t)~sb;
        } else {
            pr |= sb;                               /* unmute: its silent voices end (declick) before the bar */
        }
    }
    if (!song.playing || (bar && gclk.pos + adv >= l16)) {
        for (i = 0; i < NTRK; i++)
            if ((song.mute_q >> i) & 1u) {
                trk[i].p[P_MUTE] = (int16_t)!trk[i].p[P_MUTE];
                if (trk[i].p[P_MUTE])
                    pr |= 1u << i;
                else if (i == src && song.playing && (!song.solo || ((song.solo >> i) & 1u)))
                    trk[i].gfade = 0;               /* heard at once: the bar's first hit with its attack (unless
                                                     * another track's SOLO silences it: trk_silent, inline here) */
            }
        song.mute_q = 0;
    }
    return pr;
}

/* cue.c (spec 2026-10-26), every block before the steps: the mix gain of a slot switch's fade; playing (run), no
 * song: a queued switch's boundary in this block -> the switch (its fade's lead: CUE_LEAD, following a clock a pulse at
 * least). noinline: the audio ISR's loops stay as they were (target_budget.py) */
static __attribute__((noinline)) void cue_block(uint32_t n, uint32_t adv, uint32_t run)
{
    cue_fade_tick(n);
    if (run && !chain.running)
        cue_tick(n, adv, song.g[G_CLOCK] && midi_clock.pulse_samples > CUE_LEAD ? midi_clock.pulse_samples : CUE_LEAD);
}

/* everything that happens between two rendered blocks */
static void events_block(uint32_t n)
{
    uint32_t i, pr, seq_n = n, run, clock_mode = (uint32_t)song.g[G_CLOCK];
    if (midi_clock.mode != clock_mode) {             /* CLK changed (knob or project): stop, a clean clock state */
        seq_stop();
        memset(&midi_clock, 0, sizeof midi_clock);
        midi_clock.mode = (uint8_t)clock_mode;
        midi_beat_samples = 0;
    }
#if FELUCCA_BLE
    if (clock_mode == CLK_LINK)
        clock_mode = 0;                               /* FM-Link's follower: its own clock, held on the leader's */
    bt_fml_block(n, &seq_n);                          /* (bt_fml.c: PLAY / STOP as the link wants, the advance) */
#endif
    if (transport_req == 1u) {
        if (clock_mode)
            midi_clock_transport(0xFAu, fm1_ms);     /* PLAY while following: a Start, the steps wait for pulses */
        else
            seq_start();
        transport_req = 0;
    } else if (transport_req == 2u) {
        seq_stop();
        transport_req = 0;
    }
    pr = panic_req;
    panic_req = 0;
    if (!clock_mode)                                /* TRACKS' waiting mutes: the own clock's advance is the block */
        pr |= mute_bar(n, MUTE_LEAD);
    for (i = 0; i < NTRK; i++)
        if ((pr >> i) & 1u)
            drum_cut(&trk[i]);
    keyboard_block();
    midi_block();
    if (clock_mode) {                                /* following: the steps move with the clock (after its packets */
        seq_n = song.playing ? 0u : n;               /* of this block are read, as upstream: a tempo change rescales */
        if (song.playing) {                          /* first, then this block's advance is in the new units) */
            uint32_t last = midi_clock.have_pulse ? midi_clock.last_ms : midi_clock.start_ms;
#if USB8_OK
            if (fm1_ms - last > 500u && (clock_mode != 1u || (int32_t)(fm1_ms - usb_hold_until) >= 0)) {
#else
            if (fm1_ms - last > 500u) {
#endif
                seq_stop();                          /* the clock lost (a cable out): stop, nothing left running (CLK
                                                      * USB: not while MENU > USB AUDIO reconnects, ui_menu.c) */
                midi_clock.tempo_valid = 0;
            } else {
                seq_n = midi_clock_advance(fm1_ms);
            }
        }
        pr = mute_bar(seq_n, midi_clock.pulse_samples > MUTE_LEAD ? midi_clock.pulse_samples : MUTE_LEAD);
        for (i = 0; pr && i < NTRK; i++)            /* (after the block's keys and MIDI: a live hit in the bar's block
                                                     * counts as one just before the bar) */
            if ((pr >> i) & 1u)
                drum_cut(&trk[i]);
#if FELUCCA_BLE
        bt_fml_adv();                                /* (bt_fml.c: FM-Link's leader moves with the clock) */
#endif
    }
    if (rp.on | ((perf_held >> PF_T1) & 0xFFu))
        rep_keys(n);                                 /* REPEAT STEP: the held tracks (their steps paused below) */
    run = !clock_mode || midi_clock.have_pulse || !song.playing;   /* following: step 0 / the resumed step on the first
                                                     * pulse; stopped, seq_tick returns at once */
    cue_block(n, seq_n, run);                        /* cue.c: this block's fade; a queued switch's boundary */
    if (run) {
        if (chain.running)
            chain_tick(seq_n);                       /* song.c: a row ends in this block -> the next one */
        for (i = 0; i < NTRK; i++)
            seq_tick(&trk[i], seq_n);
        grids_tick(seq_n);
        chain.cut = 0;
    }
    mout_block(n, run);                             /* midi_out.c: SYNC's Clocks on the own clock (after grids_tick) */
    if (song.playing)
        song.tick++;
}
