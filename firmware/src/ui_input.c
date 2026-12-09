/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE */
/* Drum UI input: LEDs, knobs and buttons, the STEP grid on the keys, panel setup. */
/* ----------------------------------------------------------- LEDs --- */
/* The LED picture is built off-line and copied one byte per column: clearing
 * and relighting would let the 10 kHz scan catch the dark gap and flicker.
 * BACKLIGHT ON (spec 2026-10-11-fixes §12): one word per column instead, the full layer and the 25 % / 5 % ones,
 * which the scan's hook composes (led_dim.c). */
#include "led_dim.c"
static uint8_t led_pos[41];                        /* (col << 3) | row bit, 0xFF = none */

static void led_pos_init(void)
{
    uint32_t id, p, r;
    for (id = 0; id < 41u; id++) {
        led_pos[id] = 0xFF;
        for (p = 0; p < FM1_NCOL; p++)
            for (r = 1; r < 5u; r++)
                if (FM1_KEYMAP[r][p] == (int8_t)id)
                    led_pos[id] = (uint8_t)((p << 3) | r);
    }
}

static void led_put(uint8_t *nl, uint32_t id, int on)
{
    uint8_t q = led_pos[id];
    if (q != 0xFF && on)
        nl[q >> 3] |= (uint8_t)(1u << (q & 7u));
}

static uint32_t cur_fam(void) { return ui.home ? FAM_HOME : cur_page()->fam; }

/* fixes 2026-10-21 item 1: OCT+ where the keys are steps: 1 pressed (let go alone: the next bank), 2 a step key
 * accented with it (let go: nothing); 0 not held there (ui_input acc_oct_poll) */
static uint8_t acc_oct;
/* the black keys cue variations (2026-10-27): the first 8 black keys from F#3 (key index from F3: F#3 G#3 A#3 C#4 D#4
 * F#4 G#4 A#4) queue variations 1..8 of the playing slot (project.c cue_var) on HOME (both modes) and the SEQ pages
 * (STEP, PATTERN, MOTION, SONG), STEPS on or off; not under KEYS, the menu, a dialog, NAME, the MUTE
 * screen or PERFORM, nor on the other pages (the black keys keep their jobs there). Their LEDs there: the playing
 * variation lit, a queued one blinking, the rest dark (no dim level: the dim layers are MENU BACKLIGHT's). SAVE held
 * (the cue map, every page it opens on): the same keys, of the queued slot if one is (cue_keys) */
static const uint8_t CUE_BK[8] = {1, 3, 5, 8, 10, 13, 15, 17};
/* the MUTE screen (GLO held): those black keys SOLO tracks 1..8 (glo_input mute_keys); F#5 the SOLO mode */
#define KEY_SOLO_MODE 25u                              /* F#5, the top black key: SOLO TOGGLE / MOMENTARY */
#define CUE_BK_MASK 0x2A52Au                        /* (their bits) */
static int cue_bk_page(void)
{
    return !ui.menu && !ui.confirm && !ui.mute && !ui.layer && !ui.fx_t0 && !name_on() && !keys_mode() &&
           (ui.home || cur_page()->fam == FAM_SEQ || cur_page()->fam == FAM_MIX);
}
/* things the boot found that the first frames say, once each (project.c persist_boot): USR4 / USR2 shortened to 68 / 48
 * KiB, a lock bank lost (spec 2026-10-24 parameter locks), the variations' (spec 2026-10-26) */
#define PN_USR2 1u                                  /* USR2 shortened to 48 KiB (the lock banks after it) */
#define PN_LOCKS 2u
#define PN_USR2F 4u                                 /* the USR2 clamp failed: no lock-bank writes this boot */
#define PN_USR4 8u                                  /* USR4 shortened to 68 KiB (spec 2026-10-26 cue / variations) */
#define PN_USR4F 16u                                /* the USR4 clamp failed: no variation writes this boot */
static uint8_t persist_note;
static uint8_t lk_lost;                             /* project.c: slots whose lock bank was lost (LOCKS LOST, once) */
#define PN_VARS 32u                                 /* a slot's variations lost (spec 2026-10-26 cue / variations) */
static uint8_t var_lost;                            /* project.c: slots whose variations were lost (VARIATIONS LOST) */
static void persist_note_show(void)                 /* every frame: with no message up, the lowest note's, once */
{
    if (!persist_note || ui.msg_t)
        return;
    if (persist_note & PN_USR4) {                   /* (USR4 before USR2: the order the boot shortened them) */
        persist_note &= (uint8_t)~PN_USR4;
        ui_message("SAMPLE4 SHORTENED TO 68K");
    } else if (persist_note & PN_USR4F) {
        persist_note &= (uint8_t)~PN_USR4F;
        ui_message("SAMPLE4 CLAMP FAILED");
    } else if (persist_note & PN_USR2) {
        persist_note &= (uint8_t)~PN_USR2;
        ui_message("SAMPLE2 SHORTENED TO 48K");
    } else if (persist_note & PN_LOCKS) {           /* (said once: not again at those slots' LOAD) */
        persist_note &= (uint8_t)~PN_LOCKS;
        if (lk_lost)
            ui_message("LOCKS LOST");
        lk_lost = 0;
    } else if (persist_note & PN_VARS) {            /* (said once: not again at those slots' LOAD) */
        persist_note &= (uint8_t)~PN_VARS;
        if (var_lost)
            ui_message("VARIATIONS LOST");
        var_lost = 0;
    } else {
        persist_note &= (uint8_t)~PN_USR2F;
        ui_message("SAMPLE2 CLAMP FAILED");
    }
}
/* fixes 2026-10-21 item 2: the keys show the selected track (its white key lit, as the keys select it there) on the
 * HOME screen and every page of the EDIT (SOUND, LAYER), FX and LFO families; not under KEYS (the keyboard's), the
 * menu, NAME, the MUTE screen or PERFORM (ui_leds tests those first) */
static int track_keys(void)
{
    uint32_t f = cur_fam();
    return !ui.menu && !keys_mode() && (ui.home || f == FAM_SND || f == FAM_LAY || f == FAM_FX || f == FAM_LFO);
}

#include "ui_name.c"                               /* NAME: naming a project */
#include "ui_learn.c"                              /* MIDI LEARN: GLO + G4, a knob, a CC */
#include "ui_tools.c"                              /* the step tools: SEQ held, the TOOLS screen */

/* fixes 2026-10-21 item 5 (upstream Felucca's breath, #119): the OCT LEDs, OCT_LIT_* lit, OCT_BR_* breathing (dark ..
 * ~60 % and back, led_dim.c: it would do something if pressed); a way back (NO, CANCEL, BACK) lit; elsewhere dark.
 * NAME: OCT- cancels, OCT+ writes; a dialog: OCT- NO, OCT+ YES; the menu and the Bluetooth page: OCT- BACK, OCT+ OK (ABOUT: OCT- back alone); MIDI LEARN:
 * OCT- CLEAR, OCT+ DONE; KEYS: lit off octave 0, as before (where it is); the steps: each breathes while there is a
 * bank that way, OCT+ lit while held (its accent: item 1); SOUND: OCT+ (LAYER); LAYER: OCT- (back to SOUND); the LFO
 * pages: OCT+ (a RATE MODE) */
#define OCT_LIT_DN 1u
#define OCT_LIT_UP 2u
#define OCT_BR_UP 4u
#define OCT_BR_DN 8u
static uint32_t oct_leds(void)
{
    if (ui.mute || ui.layer)
        return 0;
    if (ui.tools)                                       /* TOOLS: the banks there are, either way */
        return (ui.bank + 1u < bank_count() ? OCT_BR_UP : 0u) | (ui.bank ? OCT_BR_DN : 0u);
    if (name_on())
        return OCT_LIT_DN | OCT_BR_UP;
    if (ui.confirm)
        return OCT_LIT_DN | OCT_BR_UP;
    if (ui.menu)
        return ui.menu == 2u ? OCT_LIT_DN : OCT_LIT_DN | OCT_BR_UP;
    if (ui.ml.on)
        return OCT_LIT_DN | OCT_BR_UP;
    if (keys_mode())
        return (song.octave < 0 ? OCT_LIT_DN : 0u) | (song.octave > 0 ? OCT_LIT_UP : 0u);
    if (seq_keys())
        return (ui.bank > 0u ? OCT_BR_DN : 0u) |
               (acc_oct ? OCT_LIT_UP : ui.bank + 1u < bank_count() ? OCT_BR_UP : 0u);
    {
        uint32_t r = 0;
        if (!ui.home && cur_fam() == FAM_SND)
            r = OCT_BR_UP;
        else if (!ui.home && cur_fam() == FAM_LAY)
            r = OCT_LIT_DN;
        else if (!ui.home && cur_fam() == FAM_LFO)    /* LFO: OCT+ the RATE MODE of the LFO turned last (item 3); */
            r = OCT_BR_UP;                            /* OCT- does nothing there */
        if (env_steps() && acc_oct)                   /* STEPS: OCT+ held (its accent) lit, as on the SEQ pages */
            r = (r & ~OCT_BR_UP) | OCT_LIT_UP;
        return r;
    }
}

/* fixes 2026-10-21 item 9 (upstream Felucca's LEDS levels; MENU BACKLIGHT, panel.c BL_*): the picture nl (lit), nb
 * (breathing), beats (the STEP keys' beats, bit k = key k) out to the LEDs. OFF and nothing breathing: fm1_led as ever,
 * the scan's hook idle; else the hook's layers (led_dim.c), one store per column: DIM LO / HI the unlit keys and the
 * idle buttons in the glow, the unlit beats in the mid layer; INV / INV LO / INV HI the idle ones lit / in the mid
 * layer and the lit ones dark; a breathing LED only breathes (neither lit nor in the glow). The levels: the layers'
 * frames of 20, the glow's pulse (led_dim.c) */
static const uint32_t BL_MID_PH[BL_COUNT] = {0u, LED_PH_25, 0x22489u, 0u, 0x401u, LED_PH_25};   /* 25 30 - 10 25 % */
static const uint32_t BL_GLOW_W[BL_COUNT] = {0u, LED_GLOW_LO, LED_GLOW_HI, 0u, 0u, 0u};       /* the glow's pulse */
static void leds_out(uint8_t *nl, const uint8_t *nb, uint32_t beats)
{
    uint32_t lay[FM1_NCOL] = {0}, k, c, br = 0, m = backlight < BL_COUNT ? backlight : BL_OFF;
    for (c = 0; c < FM1_NCOL; c++) {
        nl[c] &= (uint8_t)~nb[c];
        br |= nb[c];
    }
    if (m == BL_OFF && !br) {
        led_dim_on = 0;                               /* (before fm1_led: the hook stops composing) */
        led_br_on = 0;
        for (c = 0; c < FM1_NCOL; c++)
            fm1_led[c] = nl[c];
        return;
    }
    for (k = 0; k < 41u; k++) {                       /* the buttons (0..13) and the keys (14..40) */
        uint8_t q = led_pos[k];
        uint32_t bit, lit;
        if (q == 0xFF)
            continue;
        bit = 1u << (q & 7u);
        lit = nl[q >> 3] & bit;
        if (nb[q >> 3] & bit)
            lay[q >> 3] |= bit << 24;                 /* breathing */
        else if (m == BL_DIM_LO || m == BL_DIM_HI)
            lay[q >> 3] |= lit ? bit : k >= 14u && ((beats >> (k - 14u)) & 1u) ? bit << 8 : bit << 16;
        else if (m == BL_INV)
            lay[q >> 3] |= lit ? 0u : bit;
        else if (m >= BL_INV_LO)
            lay[q >> 3] |= lit ? 0u : bit << 8;
        else
            lay[q >> 3] |= lit;
    }
    led_mid_ph = BL_MID_PH[m];
    led_glow_w = BL_GLOW_W[m];
    led_br_on = br != 0u;
    for (c = 0; c < FM1_NCOL; c++)
        led_lay[c] = lay[c];                          /* one store per column: the scan sees all of it or none */
    led_dim_on = 1;                                   /* (after the layers: the hook composes from them) */
}

static void ui_leds(void)
{
    uint8_t nl[FM1_NCOL] = {0}, nb[FM1_NCOL] = {0};
    uint32_t k, fam = cur_fam(), beats = 0;           /* beats: the keys of steps 1 5 9 13 (step keys) */
    uint32_t bk = !ui.cue_map && cue_bk_page() ? CUE_BK_MASK : 0u;   /* the black keys show the variations */
    static uint8_t ready;
    if (safe_start) {                                 /* safe start: LEDs off */
        uint32_t c0;
        led_dim_on = 0;
        for (c0 = 0; c0 < FM1_NCOL; c0++)
            fm1_led[c0] = 0;
        return;
    }
    if (!ready) {
        led_pos_init();
        ready = 1;
    }
    led_put(nl, panel.btn[FAM_BTN[fam]],                /* LAYER: EDIT blinks, 250 ms on / off */
            fam != FAM_LAY || ((fm1_ticks() / (250u * 1000u * FM1_TICKS_PER_US)) & 1u));
    led_put(nl, panel.btn[B_PLAY], song.playing && ((song.tick / 64u) & 1u) == 0u);   /* blinks: intended */
    led_put(nl, panel.btn[B_REC], song.rec != 0u || ui.srec);
    led_put(nl, panel.btn[B_SCL], ui.keys);           /* KEYS (spec §5) */
    led_put(nl, panel.btn[B_ENV], ui.env);            /* STEPS (spec 2026-10-24) */
    if (ui.cue_map) {                                 /* SAVE held: the cue map (project.c cue_led): white keys
                                                       * 1..4 the slots, the black keys (CUE_BK) the variations */
        uint32_t ms = fm1_ticks() / (1000u * FM1_TICKS_PER_US);
        cue_map_refresh();
        int blink = (int)((ms / 250u) & 1u), wink = (ms % 1000u) >= 125u;
        for (k = 0; k < 12u; k++) {
            int c = cue_led(k + 1u);
            uint32_t key = k < 4u ? STEP_KEY[k] : CUE_BK[k - 4u];
            led_put(nl, 14u + key, c == CM_ON || (c == CM_WINK && wink) || (c == CM_BLINK && blink));
            led_put(nb, 14u + key, c == CM_BREATHE);
        }
        led_put(nl, panel.btn[B_SAVE], 1);
    } else if (ui.tools) {                            /* TOOLS screen (SEQ held): ui_tools.c */
        tools_leds(nl);
    } else if (ui.mute) {                             /* MUTE screen: the tracks' keys lit while audible, blinking
                                                       * while a mute waits for the bar; top C# (NOW) / D# (NEXT BAR) */
        int blink = (int)((fm1_ticks() / (250u * 1000u * FM1_TICKS_PER_US)) & 1u);
        for (k = 0; k < NTRK; k++)
            led_put(nl, 14u + KEY_TRK_KEY[k], !trk[k].p[P_MUTE] ^ (((song.mute_q >> k) & 1u) && blink));
        led_put(nl, 14u + 20u, !settings.mutebar);
        led_put(nl, 14u + 22u, settings.mutebar);
        led_put(nl, 14u + KEY_LEARN, ui.ml.on);       /* G4: MIDI LEARN */
        for (k = 0; k < NTRK; k++)                    /* black keys: SOLO 1..8 lit while soloed; F#5: MOMENTARY */
            led_put(nl, 14u + CUE_BK[k], (song.solo >> k) & 1u);
        led_put(nl, 14u + KEY_SOLO_MODE, solo_mom);
        led_put(nl, panel.btn[B_GLO], 1);
    } else if (name_on()) {                           /* NAME: the keys that type */
        uint32_t m = name_leds(fm1_ticks());
        for (k = 0; k < 27u; k++)
            led_put(nl, 14u + k, (int)((m >> k) & 1u));
    } else if (ui.layer) {                            /* PERFORM: effects and REPEAT STEP's track keys blink, held
                                                       * lit, unavailable dark; the rate keys: the selected one lit */
        int blink = (int)((fm1_ticks() / (250u * 1000u * FM1_TICKS_PER_US)) & 1u);
        uint32_t held = perf_kill ? 0u : perf_held, ok = perf_avail();
        for (k = 0; k < 27u; k++) {
            uint32_t e = perf_key(k), r = perf_rate_key(k);
            led_put(nl, 14u + k, e < PF_N ? (int)(((ok >> e) & 1u) && (((held >> e) & 1u) || blink))
                                          : (int)(r == perf_rate));
        }
    } else if (step_keys()) {                         /* the bank's steps; the playhead inverted */
        const track_t *t = TSEL;
        for (k = 0; k < 16u; k++) {
            uint32_t si = ui.bank * 16u + k;
            step_t vs = view_step(t, si);
            int on = si < view_len(t) && vs.on && (!acc_oct || step_loud(&vs));   /* OCT+ held:
                                                       * the accents */
            if (song.playing && si == view_idx(t))
                on = !on;
            led_put(nl, 14u + STEP_KEY[k], on);
            if ((k & 3u) == 0u)
                beats |= 1u << STEP_KEY[k];
        }
    } else if (comp_mode()) {                         /* COMP: the ducked tracks' keys */
        for (k = 0; k < NTRK; k++)
            led_put(nl, 14u + KEY_TRK_KEY[k], trk[k].p[P_DUCK] && k != comp_src());
    } else if (track_keys()) {                        /* HOME, EDIT, FX, LFO: REC ALL: the selected track's key (item
                                                       * 2); the pads: a CHOP track's current chop (user 2026-12-09) */
        if (ui.rec_all)
            led_put(nl, 14u + KEY_TRK_KEY[song.sel % NTRK], 1);
        else if (chop_track(TSEL))
            led_put(nl, 14u + STEP_KEY[(uint32_t)TSEL->key_nt & 15u], 1);
        for (k = 0; k < 27u; k++)
            led_put(nl, 14u + k, (int)(((fm1_in.notes & ~bk) >> k) & 1u));
    } else if (keys_mode()) {                         /* KEYS: the keys held lit (OCT- / OCT+: oct_leds) */
        for (k = 0; k < 27u; k++)
            led_put(nl, 14u + k, (int)((fm1_in.notes >> k) & 1u));
    } else {
        for (k = 0; k < 27u; k++)
            led_put(nl, 14u + k, (int)(((fm1_in.notes & ~bk) >> k) & 1u));
    }
    if (bk) {                                         /* the black keys: the playing variation lit, a queued one
                                                       * blinking (cue_bk_page) */
        int blink = (int)((fm1_ticks() / (250u * 1000u * FM1_TICKS_PER_US)) & 1u);
        for (k = 0; k < 8u; k++)
            led_put(nl, 14u + CUE_BK[k], cue.q_var == k + 1u ? blink : k == var_cur && proj_loaded() >= 0);
    }
    k = oct_leds();                                   /* OCT- / OCT+: lit, or breathing (item 5) */
    led_put(nl, panel.btn[B_OCTDN], (int)(k & OCT_LIT_DN));
    led_put(nl, panel.btn[B_OCTUP], (k & OCT_LIT_UP) != 0u);
    led_put(nb, panel.btn[B_OCTUP], (k & OCT_BR_UP) != 0u);
    led_put(nb, panel.btn[B_OCTDN], (k & OCT_BR_DN) != 0u);
    leds_out(nl, nb, beats);
}

/* ---------------------------------------------------------- input --- */
/* knob acceleration (MENU > KNOB ACCEL ON; after upstream Felucca 1.1.5's, 276f72a, #23 / #52 / #126): a turn going on
 * in one direction over a wide value (range > 32) speeds up with the time per click, the longer of this read's and the
 * previous read's: x ACC_RATE / ms, in sixteenths of a step carried through the turn (80 ms x1.25, 50 ms (20 clicks/s)
 * x2, 25 ms x4, 12.5 ms x8), at most x4, x8 over a range above 64 (upstream's caps). A click slower than ACC_GAP ms
 * (12.5 clicks/s and slower), the first two reads of a turn, a single quick click (a bounce) and a reversal are one
 * step a click, and the sign is always the clicks'. Faster than upstream's (x50 / ms from 40 ms: x1 to 25 clicks/s,
 * x2 .. x3 at 40 .. 60) at a medium turn; the same caps. A list of names (F_ENUM: MODEL, TYPE ..) never speeds up
 * (knob_turn; upstream's too). OFF: always one step a click. ui.enc_t[role]: bits 0..23 the ms of its last read, bit 24
 * its direction (+1), 25..31 its ms per click (127 slow); ui.enc_c[role] the carry. tests/accel_test.c: the clicks
 * to sweep 0..127 against upstream's */
#define ACC_GAP 80u
#define ACC_RATE 100u
static int32_t accel(uint32_t role, int32_t s, int32_t range)
{
    uint32_t now = (fm1_ticks() / (1000u * FM1_TICKS_PER_US)) & 0xFFFFFFu, st = ui.enc_t[role], up = s > 0, pi = st >> 25;
    uint32_t a, i, m = 16u, cap;
    if (!settings.accel || range <= 32 || !s)
        return s;
    a = (uint32_t)(s < 0 ? -s : s);
    i = ((now - st) & 0xFFFFFFu) / a;                   /* ms per click of this read */
    if (!st || ((st >> 24) & 1u) != up || i >= ACC_GAP) {
        i = 127u;                                       /* a new turn, or reversed */
        ui.enc_c[role] = 0;
    } else if (pi < ACC_GAP) {
        cap = range > 64 ? 8u * 16u : 4u * 16u;
        m = ACC_RATE * 16u / (i > pi ? i : pi ? pi : 1u);
        m = m < 16u ? 16u : m > cap ? cap : m;
    }
    ui.enc_t[role] = now | up << 24 | (i ? i : 1u) << 25;
    a = a * m + ui.enc_c[role];                         /* sixteenths: at least one step a click */
    ui.enc_c[role] = (uint8_t)(a & 15u);
    return up ? (int32_t)(a >> 4) : -(int32_t)(a >> 4);
}

/* a knob (role) turned s on the value v of d: the new value; a list of names one entry a click (upstream 1.1.5) */
static int32_t knob_turn(uint32_t role, const param_desc_t *d, int32_t v, int32_t s)
{
    return param_turn(d, v, accel(role, s, d->fmt == F_ENUM  ? 0
                                           : d->fmt == F_SWG ? (d->max - d->min) / 5   /* (its %s) */
                                                             : d->max - d->min));
}

/* a step key held (user 2026-12-09: CHOP VELO NUDGE PROB; RATCH on SELECT, step_held_turn) + KNOB 1: its CHOP (a
 * CHOP track) or NOTE (step_held_turn: every held step, previewed), KNOB 2: its VELO (16 levels, core.h VEL_OF), KNOB
 * 3: its MICRO (NUDGE, -50 .. +50, spec 2026-10-31 §1), KNOB 4: its PROB, from the first detent (the press changed
 * nothing). An edit is no tap: the keys down let go toggle nothing. An off step's first edit turns it on
 * (step_hold_on, as the hold itself). A held key outside LEN takes the turn and does nothing, as does any while the
 * web editor restores (RESTORING: ui_locked) */
static int step_held_turn(int32_t d, int rat);
static int step_edit(uint32_t knob, int32_t steps)
{
    uint32_t k = ui.held, i;
    step_t *s;
    if (knob > 3u || k >= 16u || !ui.step_t0[k])
        return 0;
    for (i = 0; i < 16u; i++)                         /* edited: no key down is a tap any more */
        if (ui.step_t0[i])
            ui.step_t0[i] |= 2u;
    if (ui.step_si[k] >= (uint32_t)TSEL->p[P_SLEN] || view_src(TSEL) || ui_locked())   /* outside LEN, a Grids
                                                     * track, a restore */
        return 1;
    if (knob == 0u)
        return step_held_turn(steps > 0 ? 1 : -1, 0);  /* CHOP / NOTE: every held step (as SELECT did) */
    s = &TSEL->step[ui.step_si[k]];
    step_hold_on(k);
    if (knob == 1u)
        step_vc_set(s, VEL_RANK[clamp((int32_t)vel_rank_of(step_vc(s)) + (steps > 0 ? 1 : -1), 0, 15)]);
    else if (knob == 2u)
        s->micro = (int8_t)clamp(s->micro + accel(EN_K3, steps, 2 * MICRO_MAX), -MICRO_MAX, MICRO_MAX);
    else
        s->cond = (uint8_t)cond_store((uint32_t)clamp((int32_t)cond_pos(s->cond) + accel(EN_K4, steps, COND_MAX), 0,
                                                      (int32_t)COND_MAX));
    return 1;
}

/* TRACKS mixer: KNOB 1 TRACK, 2 LEVEL (a muted track: the first turn unmutes), 3 LEN, 4 PAN */
static void tracks_edit(uint32_t slot, int32_t steps)
{
    track_t *t = TSEL;
    uint32_t id;
    if (slot == 0u) {
        track_select((uint32_t)clamp((int32_t)song.sel + (steps > 0 ? 1 : -1), 0, NTRK - 1));
        return;
    }
    if (slot == 1u && t->p[P_MUTE]) {
        t->p[P_MUTE] = 0;
        ml_knob(song.sel, P_LEVEL);                 /* (MIDI LEARN: picked) */
        return;
    }
    if (slot == 2u && song_lock())                  /* LEN: a song's row */
        return;
    id = slot == 1u ? P_LEVEL : slot == 2u ? P_SLEN : P_PAN;
    t->p[id] = (int16_t)clamp(t->p[id] + accel(EN_K1 + slot, steps, TP[id].max - TP[id].min), TP[id].min, TP[id].max);
    motion_capture(t, id);                          /* motion.c: LEVEL / PAN recorded (LEN never) */
    ml_knob(song.sel, id);                          /* (MIDI LEARN: picked) */
}

static void mute_bar_set(uint32_t on)                  /* the mutes: at once / on the next bar (device setting) */
{
    settings.mutebar = on & 1u;
    song.act[2] = (int16_t)settings.mutebar;
    settings_save();
    ui_message(settings.mutebar ? "MUTE: NEXT BAR" : "MUTE: NOW");
}

static void track_rec_toggle(uint32_t k)               /* arm / disarm track k (REC, every screen; the SMC-Mixer). It
                                                        * never starts play (owner, 2026-10-22): PLAY does; an armed
                                                        * track records once playing */
{
    song.rec ^= (uint8_t)(1u << k);
}

/* REC (owner, 2026-10-22): on TRACKS a tap arms / disarms the selected track ("T3 REC ARMED" / "T3 REC OFF"); on every
 * other page (user 2026-12-09) a tap with the REC LED lit (REC ALL, or any track armed) disarms every track ("REC OFF"),
 * with it dark turns REC ALL on: every track armed, so each white key that plays its track records it (seq.c
 * input_hit: HOME, the SOUND / FX pages, TRACKS ...; KEYS, step record and motion stay the selected track's). On TRACKS
 * during REC ALL: it ends, the arm state from before it plus the selected track. REC never starts play. Never stored */
#define REC_ALL_MASK ((uint8_t)((1u << NTRK) - 1u))
static void rec_all_drop(void) { ui.rec_all = 0; }    /* REC ALL off, the arm state as it is (SMC REC n) */
static void rec_say(uint32_t k, const char *what)      /* "T3 REC ARMED" */
{
    char m[4] = "T1 ";
    m[1] = (char)('1' + k);
    ui_say(m, what);
}
static void rec_tap(void)                              /* a REC tap (the button, a learned REC, the SMC's REC); song_lock
                                                        * and step record already passed */
{
    uint32_t k = song.sel, bit = 1u << k;
    if (mix_mode()) {                                  /* TRACKS: the selected track */
        if (ui.rec_all) {
            ui.rec_all = 0;
            song.rec = (uint8_t)(ui.rec_keep | bit);
        } else {
            track_rec_toggle(k);
        }
        rec_say(k, (song.rec & bit) ? "REC ARMED" : "REC OFF");
        return;
    }
    if (ui.rec_all || song.rec) {                      /* the LED lit: off, every track (user 2026-12-09: a tap off
                                                        * TRACKS always puts the LED out) */
        ui.rec_all = 0;
        song.rec = 0;
        ui_message("REC OFF");
        return;
    }
    ui.rec_keep = song.rec;
    ui.rec_all = 1;
    song.rec = REC_ALL_MASK;                           /* (no play started) */
    ui_message("REC ALL");
}

/* MOTION page: KNOB 1 PLAY (right ON, left OFF), KNOB 4 CLEAR (a turn right asks: "CLEAR MOTION T<n>?") */
static void motion_page_edit(uint32_t slot, int32_t steps)
{
    if (slot == 0u) {
        motion_set_play(song.sel, steps > 0);
    } else if (slot == 3u && steps > 0 && motion_count(song.sel)) {
        ui.confirm = 2;
        ui.confirm_trk = song.sel;
        ui.force = 1;
    }
}

/* SONG page: KNOB 1 ROW (up to the + row), 2 SLOT, 3 REPEAT, 4 LOOP; on the + row a turn of 2 / 3 adds a row */
static void song_edit(uint32_t slot, int32_t steps)
{
    chain_config_t *c = &chain.cfg;
    uint32_t r;
    if (ui.song_row > c->count)                       /* (a LOAD brought a shorter song) */
        ui.song_row = c->count;
    r = ui.song_row;
    if (slot == 0u) {
        ui.song_row = (uint8_t)clamp((int32_t)r + steps, 0, c->count < CHAIN_ROWS ? c->count : CHAIN_ROWS - 1u);
        return;
    }
    if (song_lock())
        return;
    if (slot == 3u) {
        c->loop = steps > 0;
        return;
    }
    if (r >= c->count) {                              /* the + row: a row at the end */
        r = c->count;
        c->row[r].slot = r ? c->row[r - 1u].slot : 0u;
        c->row[r].repeat = 1;
        c->count = (uint8_t)(r + 1u);
        return;
    }
    if (slot == 1u)
        c->row[r].slot = (uint8_t)clamp((int32_t)c->row[r].slot + steps, 0, 3);
    else
        c->row[r].repeat = (uint8_t)clamp((int32_t)c->row[r].repeat + steps, 1, 16);
}
static void song_play(void)                         /* PLAY on SONG */
{
    uint32_t rc = chain_prepare();
    if (rc >= 3u) {
        char b[16] = "PATTERN A EMPTY";
        b[8] = (char)('A' + rc - 3u);
        ui_message(b);
    } else if (rc == 1u) {
        ui_message("ADD A SONG ROW");
    } else if (rc == 2u) {
        ui_message("STOP FIRST");
    }
    ui.force = 1;
}
static void song_rec_hold(void)                     /* REC held on SONG: delete the row / clear the song */
{
    if (song_lock())
        return;
    if (ui.song_row < chain.cfg.count)
        ui.confirm = 3;
    else if (chain.cfg.count)
        ui.confirm = 4;
    else
        return;
    ui.confirm_trk = ui.song_row;
    ui.force = 1;
}

static void edit_param(uint32_t slot, int32_t steps)
{
    int16_t *vp;
    const page_t *pg = cur_page();
    const param_desc_t *d;
    uint32_t id = page_id(pg, slot);
    int32_t v;
    if (pg->scope == SC_GRID) {
        if (slot == 0u)
            bank_set((int32_t)ui.bank + (steps > 0 ? 1 : -1));
        return;
    }
    if (pg->graph == GR_MOTION) {                     /* the MOTION page's own knobs */
        if (!song_lock())
            motion_page_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_SONG) {
        song_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_LDEST && slot == 0u) {        /* LFO DEST: KNOB 1 the slot */
        song.lslot = (uint8_t)clamp((int32_t)(song.lslot & 3u) + steps, 0, (int32_t)LS_N - 1);
        return;
    }
    if (pg->graph == GR_LFO)
        ui.lfo_l = (uint8_t)(slot >> 1);              /* OCT+: this LFO's RATE MODE */
    if (pg->scope == SC_MIX) {
        tracks_edit(slot, steps);
        return;
    }
    if (pg->graph == GR_STEPS && song_lock())         /* PATTERN: a song's row */
        return;
    if (pg->graph == GR_SLOTS && id == G_NAME) {      /* PROJECT, NAME: rename the selected slot */
        if (steps > 0)
            name_rename();
        return;
    }
    d = page_desc(pg, slot, &vp);
    if (!d || !vp || d->max == d->min)
        return;
    if (pg->scope == SC_GLOBAL && id == G_BPM && song.g[G_CLOCK]) {
        ui_say("CLK ", N_CLOCK[song.g[G_CLOCK]]);
        return;
    }
    v = knob_turn(EN_K1 + slot, d, *vp, steps);
    if ((d->fmt == F_SLOT || d->fmt == F_LSLOT) && pg->scope == SC_TRACK) {   /* SLOT: its set's samples 1..N (a KEY
                                                                                * note from before SLOT: from its own) */
        int32_t i = smp_slot_of((uint32_t)TSEL->p[d->fmt == F_SLOT ? P_E4 : P_LSET], *vp),
                n = (int32_t)slot_nchops((uint32_t)TSEL->p[d->fmt == F_SLOT ? P_E4 : P_LSET]);
        v = SMP_SLOT_V(clamp((i < 0 ? 0 : i) + steps, 0, n > 0 ? n - 1 : 0));   /* (no acceleration: <= 16) */
    }
    if (pg->scope == SC_TRACK && id == P_RMODEL && v != *vp) {   /* a capped model full: the next one (or why not) */
        int32_t dir = v > *vp ? 1 : -1;
        const char *why = reson_refused(TSEL, *vp, v);
        while (why && v + dir >= d->min && v + dir <= d->max) {
            v += dir;
            why = reson_refused(TSEL, *vp, v);
        }
        if (why) {
            ui_message(why);
            return;
        }
    }

    *vp = (int16_t)v;
    if (pg->scope == SC_TRACK && vp >= TSEL->p && vp < TSEL->p + P_COUNT) {
        fm1_irq_off();
        smp_set_moved(TSEL, (uint32_t)(vp - TSEL->p));   /* smp_conv.c: a SET keeps its SLOT inside its samples */
        fm1_irq_on();
        motion_capture(TSEL, (uint32_t)(vp - TSEL->p));   /* motion.c: recorded when armed and playing */
        ml_knob(song.sel, (uint32_t)(vp - TSEL->p));      /* (MIDI LEARN: picked) */
    }
    if (pg->scope == SC_GLOBAL && id == G_MUTEBAR) {
        mute_bar_set((uint32_t)v);
        return;
    }
    if (pg->scope == SC_GLOBAL && id == G_METRO) {    /* METRO: the device setting (fx.c's click), saved */
        fx_metro = (uint8_t)v;
        settings_save();
        return;
    }
    if (pg->scope == SC_GLOBAL && id == G_THRU) {     /* THRU: the device setting (midi_out.c), saved */
        midi_thru = (uint8_t)v;
        settings_save();
        return;
    }
    if (pg->scope == SC_GLOBAL && id == G_QUANT) {    /* QUANT: the device setting (seq.c rec_hit), saved */
        rec_quant = (uint8_t)v;
        settings_save();
        return;
    }
    if (!v || pg->scope != SC_GLOBAL)
        return;
    if ((id == G_CLRSEQ || id == G_CLRALL || id == G_INITALL) && song_lock()) {
        *vp = 0;
        return;
    }
    if ((id == G_LOAD || id == G_SAVE || id == G_CLRSEQ || id == G_INITSND || id == G_CLRALL || id == G_INITALL ||
         id == G_PASTE) && ui.arm != id) {
        *vp = 0;                                      /* one detent arms, a second one within ~1.5 s acts */
        ui.arm = (uint8_t)id;
        ui.arm_t = 90;
        ui_say("AGAIN: ", d->label);
        return;
    }
    ui.arm = 0;
    switch (id) {                                     /* GO buttons: act, then back to 0 */
    case G_LOAD:
        *vp = 0;
        project_load((uint32_t)song.g[G_SLOT] - 1u);
        break;
    case G_SAVE:                                      /* (with the current name; NAME renames: ui_name.c) */
        *vp = 0;
        project_save((uint32_t)song.g[G_SLOT] - 1u);
        break;
    case G_COPY:                                      /* the COPY page (spec 2026-10-26): SLOT's slot remembered */
        *vp = 0;
        project_copy((uint32_t)song.g[G_SLOT] - 1u);
        break;
    case G_PASTE:                                     /* .. pasted onto SLOT's (again on it: undone) */
        *vp = 0;
        project_paste((uint32_t)song.g[G_SLOT] - 1u);
        break;
    case G_CLRSEQ:
        *vp = 0;
        track_clear(TSEL);
        ui_message("PATTERN CLEARED");
        break;
    case G_CLRALL:
        *vp = 0;
        seq_clear_all();
        ui_message("ALL PATTERNS CLEARED");
        break;
    case G_INITALL:
        *vp = 0;
        init_all();
        ui_message("ALL INIT");
        break;
    case G_INITSND:
        *vp = 0;
        fm1_irq_off();
        drum_kit_sound(TSEL, song.sel);                 /* the power-on kit's sound (drum_core.c) */
        for (id = P_FTYPE; id <= P_FDEC; id++)
            TSEL->p[id] = TP[id].def;                   /* the FILTER too (spec 2026-10-08 §3) */
        motion_rebase(song.sel);
        fm1_irq_on();
        ui_message("SOUND INIT");
        ui.force = 1;
        break;
    default:
        break;
    }
}

/* HOME / REC: tap on release, hold 0.7 s fires once. t0 = press time | 1,
 * bit 1 = fired (or swallowed: then the release is no tap either) */
enum { BT_NONE, BT_TAP, BT_HOLD };
static uint32_t btn_hold(uint32_t *t0, uint32_t label, uint32_t now, int hold_ok)
{
    uint32_t tap;
    if ((fm1_in.buttons >> panel.btn[label]) & 1u) {
        if (!*t0)
            *t0 = (now | 1u) & ~2u;
        else if (hold_ok && !(*t0 & 2u) && now - (*t0 & ~3u) > 700u * 1000u * FM1_TICKS_PER_US) {
            *t0 |= 2u;
            return BT_HOLD;
        }
        return BT_NONE;
    }
    tap = *t0 && !(*t0 & 2u);
    *t0 = 0;
    return tap ? BT_TAP : BT_NONE;
}

/* PERFORM (perform.c): FX tapped = its pages, on the release (nothing else touched); FX held = the layer: keys
 * pressed with it are its own (seq.c keyboard_block), KNOB 1..4 its macros FILTER CRUSH THROW DEPTH (never saved;
 * user 2026-12-09: back to their off values, 0, when the screen goes: FX let go, or with PAGE its screen closed, the
 * menu, a dialog; a learned CC's turn with no screen stays until it is turned back). It opens at once
 * with a key or a knob, else after FX_HOLD_MS (then the release does nothing). No layer in the menu, a dialog or the
 * MUTE screen: a press there stays dead until let go, and every key effect is off until its keys are let go */
#define FX_HOLD_MS 400u
#define FX_DOWN 1u
#define FX_OPEN 2u
#define FX_DEAD 4u
static int fx_allowed(void) { return !ui.menu && !ui.confirm && !name_on() && !ui.mute && !ui.tools && !ui.slots; }
/* fixes 2026-10-21 item 7: PERFORM has KNOB 1..4 (fx_layer reads them; set each pass): the page's loop leaves them
 * alone, so detents that come in after fx_layer's read wait for its next one instead of reaching the page under it.
 * 1 PERFORM's; 2 the pass it stops being (FX let go): the detents read then are still the macros', the page's loop
 * still leaves them (a knob turning while FX is let go moves nothing under it); 0 the page's */
static uint8_t fx_knobs;
/* PERFORM PAGE: the screen closed (the screen under it changed, HOME, the menu, a dialog): the macros off (fx_layer,
 * as the screen goes); keys still held stay the layer's until let go */
static void perf_page_close(void)
{
    ui.pg_open = 0;
    perf_mask &= ~PERF_PAGE;
}
static void fx_layer(uint32_t now, int home_tap)
{
    uint32_t bit = 1u << panel.btn[B_FX], *t0 = &ui.fx_t0, k, show, down = (fm1_in.buttons & bit) != 0u;
    int32_t s;
    if (!fx_allowed()) {
        perf_kill = 1;                                  /* the buffer effects off (the macros: as the screen goes) */
    } else if (!kb_layer) {
        perf_kill = 0;
    }
    if (ui.pg_open && (!fx_allowed() || home_tap || ui.page != ui.pg_page || ui.home != ui.pg_home))
        perf_page_close();
    if (down) {
        if (!*t0)
            *t0 = (now & ~7u) | FX_DOWN;
        if (!fx_allowed())
            *t0 = (*t0 | FX_DEAD) & ~FX_OPEN;           /* dead until let go: no map, no layer, no PAGE */
        if (!(*t0 & FX_DEAD) && (kb_layer || now - (*t0 & ~7u) >= FX_HOLD_MS * 1000u * FM1_TICKS_PER_US))
            *t0 |= FX_OPEN;
    } else if (*t0) {
        if (!(*t0 & (FX_OPEN | FX_DEAD)))
            open_family(FAM_FX);                        /* a tap: the FX pages, as the button always did */
        *t0 = 0;
    }
    fx_knobs = (down && !(*t0 & FX_DEAD)) || ui.pg_open || (kb_layer && fx_allowed()) ? 1u : fx_knobs == 1u ? 2u : 0u;
    if (fx_knobs)                                       /* the knobs follow the screen: */
        for (k = 0; k < 4u; k++)                        /* the macros (FILTER CRUSH THROW DEPTH) while it is PERFORM's */
            if ((s = panel_enc(EN_K1 + k)) != 0) {
                int32_t v = clamp(perf_k[k] + accel(EN_K1 + k, s, 200), k ? 0 : -100, 100);
                if (!k && perf_k[0] && (v < 0) != (perf_k[0] < 0))
                    v = 0;                              /* FILTER: a turn across 0 stops at 0, its off point */
                perf_k[k] = (int8_t)v;
                ml_pick_act(ML_A_MAC + k);              /* (MIDI LEARN: the macro picked, as a knob's parameter) */
                if (down && !(*t0 & FX_DEAD))
                    *t0 |= FX_OPEN;                     /* (a dead hold stays dead: a held layer key's turn
                                                         * opens no map that outlives the key) */
            }
    if (settings.perfpage && (*t0 & FX_OPEN) && !ui.pg_open && fx_allowed()) {   /* PAGE: the screen stays */
        ui.pg_open = 1;
        ui.pg_page = ui.page;
        ui.pg_home = ui.home;
    }
    perf_mask = (fx_allowed() && !(*t0 & FX_DEAD) ? bit : 0u) | (ui.pg_open ? PERF_PAGE : 0u);   /* armed before FX
                                                         * is pressed: a key struck with it is the layer's even before
                                                         * this pass has seen FX (keyboard_block tests the button) */
    show = fx_allowed() && ((*t0 & FX_OPEN) || kb_layer || ui.pg_open);   /* (the screen gone: the macros stay) */
    if (show != ui.layer) {
        ui.layer = (uint8_t)show;
        ui.force = 1;
        if (!show)                                      /* the screen gone: FILTER CRUSH THROW DEPTH off (user
                                                         * 2026-12-09; perform.c ramps them out, no click) */
            perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
    }
}

/* GLO (spec §5): a tap (let go within GLO_HOLD_MS, no key pressed meanwhile) = the GLOBAL pages, on the release; held
 * GLO_HOLD_MS, or a key pressed with it = the MUTE screen while GLO is held: the white keys F3..F4 toggle the tracks'
 * mutes (track_mute_toggle: NOW / NEXT BAR), top C# / D# the mode, G4 MIDI LEARN on / off (ui_learn.c). Every key
 * pressed with GLO is the screen's until let go (seq.c keyboard_block, mute_mask: no note, no MIDI, nothing
 * recorded). Pressed in the menu, NAME or a confirm: dead until let go; with the PERFORM layer up or FX held: a plain
 * button (the release opens GLOBAL) */
#define GLO_HOLD_MS 400u
#define GLO_DOWN 1u
#define GLO_OPEN 2u
#define GLO_DEAD 4u
#define GLO_PLAIN 8u
static int glo_dead(void) { return ui.menu || ui.confirm || name_on() || ui.tools || ui.slots; }
static void mute_keys(uint32_t hits)                   /* the keys the ISR gave the MUTE screen */
{
    uint32_t k;
    for (k = 0; k < NTRK; k++) {
        if ((hits >> KEY_TRK_KEY[k]) & 1u)
            track_mute_toggle(k);
        if ((hits >> CUE_BK[k]) & 1u)                  /* black keys F#3 .. A#4: SOLO 1..8 */
            track_solo_set(k, solo_mom ? 1u : 2u);
    }
    if ((hits >> KEY_SOLO_MODE) & 1u) {                /* F#5: the SOLO mode flips */
        solo_mom ^= 1u;
        settings_save();
        ui_message(solo_mom ? "SOLO: MOMENTARY" : "SOLO: TOGGLE");
    }
    if ((hits >> 20) & 1u)                             /* top C#: NOW */
        mute_bar_set(0);
    if ((hits >> 22) & 1u)                             /* top D#: NEXT BAR */
        mute_bar_set(1);
    if ((hits >> KEY_LEARN) & 1u)                      /* G4: MIDI LEARN on / off (ui_learn.c) */
        ml_toggle();
}
static uint32_t ced_keys;                              /* the keys CHOP EDIT / the SLOTS list took, until let go (no
                                                         * solo key's) */
static void mute_ups(void)                             /* SOLO MOMENTARY: a solo key let go (GLO held or not) unsolos */
{
    uint32_t ups, k, own;
    if (!kb_mute_up)
        return;
    fm1_irq_off();
    ups = kb_mute_up;
    kb_mute_up = 0;
    fm1_irq_on();
    own = ups & ced_keys;                               /* (CHOP EDIT's keys let go: no solo's) */
    ced_keys &= ~own;
    ups &= ~own;
    if (solo_mom)
        for (k = 0; k < NTRK; k++)
            if ((ups >> CUE_BK[k]) & 1u)
                track_solo_set(k, 0u);
}
/* ---- the slot (Plan 2 R2 R3 R4): PRESETS steps the selected track's SET (P_E4) through SAMPLE1..4 (no wrap, an empty slot
 * too) and says it (a popup: draw_msg's slot row); EDIT held TL_HOLD_MS (the SEQ hold's timing), or EDIT + a key: the
 * SLOTS list in the graph band while held (ui_draw.c graph_slots): white keys 1..4 the slot, a black key previews chop
 * 1..11 (F#3 up); the keys pressed with EDIT are the list's until let go (seq.c keyboard_block, mute_mask), as SEQ's.
 * An EDIT tap opens SOUND on its release; in MIDI LEARN, step record, the PERFORM layer or the cue map EDIT is the
 * plain button it was (SOUND on the press). A slot picked previews the track's current chop (seq.c prev_req) */
static void slot_preview(int32_t nt)
{
    prev_nt = (int8_t)clamp(nt, NT_MIN, NT_MAX);
    prev_req = 1;
}
static int32_t slot_cur_nt(const track_t *t) { return t->p[P_SPLAY] == 1 ? (int32_t)((uint32_t)(int32_t)t->key_nt & 15u) : t->key_nt; }
/* Plan 2 Task 3 (spec 5.3; user 2026-12-09: KNOB 1 now, SELECT the RATCH): steps held on the grid: rat 0: each held
 * step's chop (PLAY CHOP: 0 .. the slot's chops - 1) or note (else semitones, NT_MIN .. NT_MAX) by d, the held key's
 * step previewed, its chop the track's current one (key_nt); rat 1: each held step's RATCH (1..4 hits) by d. An off
 * one turned on first (step_hold_on: the current chop). An edit: their release toggles nothing. 0: no step held
 * (SELECT turns the pages); a restore, a Grids track, a song: held, nothing edited */
static int step_held_turn(int32_t d, int rat)
{
    track_t *t = TSEL;
    uint32_t k, len = (uint32_t)t->p[P_SLEN], n = 0, held = 0;
    int32_t nt = 0, v;
    for (k = 0; k < 16u; k++) {
        held |= ui.step_t0[k];
        n += ui.step_t0[k] && ui.step_si[k] < len;
    }
    if (!held)
        return 0;
    for (k = 0; k < 16u; k++)                          /* edited: no key down is a tap any more */
        if (ui.step_t0[k])
            ui.step_t0[k] |= 2u;
    if (!n || view_src(t) || ui_locked() || chain_busy())   /* (a key held outside LEN, a Grids track: takes the
                                                         * turn, edits nothing, as step_edit) */
        return 1;
    for (n = 0, k = 0; k < 16u; k++) {                /* (n: the key pressed last edited) */
        step_t *s = &t->step[ui.step_si[k] % NSTEP];
        if (!ui.step_t0[k] || ui.step_si[k] >= len)
            continue;
        step_hold_on(k);
        if (rat) {
            s->rat = (uint8_t)clamp((int32_t)s->rat + (d > 0 ? 1 : -1), 0, 3);
            continue;
        }
        v = chop_track(t) ? chop_clamp(t, (int32_t)((uint32_t)(int32_t)s->nt & 15u) + d)
                          : clamp((int32_t)s->nt + d, NT_MIN, NT_MAX);
        s->nt = (int8_t)v;
        if (k == ui.held || !n)                        /* (the key pressed last, else the last one) */
            nt = v, n = k == ui.held;
    }
    if (rat)
        return 1;                                      /* (RATCH: nothing previewed, the current chop kept) */
    t->key_nt = (int8_t)nt;
    slot_preview(nt);
    return 1;
}
static void slot_say(uint32_t k)                       /* "2 BASS  8 CHOPS", "4 EMPTY" (draw_msg adds its row) */
{
    char m[24], nm[9];
    uint32_t n = slot_nchops(k), l;
    m[0] = (char)('1' + k);
    m[1] = ' ';
    m[2] = 0;
    if (!n) {
        str_cpy(m + 2, "EMPTY", sizeof m - 2u);
    } else {
        str_cpy(m + 2, slot_name(k, nm), sizeof m - 2u);
        l = str_len(m);
        m[l] = ' ';
        m[l + 1u] = ' ';
        fmt_int(m + l + 2u, (int32_t)n);
        l = str_len(m);
        str_cpy(m + l, n == 1u ? " CHOP" : " CHOPS", sizeof m - l);
    }
    ui_message(m);
    ui.msg_slot = (uint8_t)(k + 1u);
}
static void slot_set(uint32_t k)                       /* the selected track on slot k (as SET's knob), said, previewed */
{
    track_t *t = TSEL;
    k &= 3u;
    if (t->p[P_E4] != (int16_t)k) {
        t->p[P_E4] = (int16_t)k;
        fm1_irq_off();
        smp_set_moved(t, P_E4);                     /* (smp_conv.c: SLOT kept inside the set's samples) */
        fm1_irq_on();
        motion_capture(t, P_E4);
        if (slot_nchops(k))
            slot_preview(slot_cur_nt(t));
    }
    slot_say(k);
}
static void slot_step(int32_t d) { slot_set((uint32_t)clamp(TSEL->p[P_E4] + d, 0, SMP_USER_SLOTS - 1)); }

/* CHOP EDIT's WRITE (Plan 2 R8): slot k's cuts as they are in RAM (none: 0xFF) into its header's spare bytes, through
 * editor_sample.c eds_cuts_write (eds_hdr_write: the header sector's read-modify-write; a build without the editor
 * writes none). 0 written (the slot scanned again: the cuts read back), -2 playing (STOP FIRST), -1 not written */
static int (*slot_cuts_hdr)(uint32_t k, uint32_t off, const uint8_t *p, uint32_t n);
static int slot_cuts_write(uint32_t k)
{
    const smp_cuts_t *c = &usr_cuts[k & 3u];
    uint8_t b[32];
    uint32_t i, f, tl = slot_tl_len(k & 3u);
    if (transport_busy() || chain_busy())
        return -2;
    if (k >= SMP_USER_SLOTS || !usr_nz[k] || !tl || !slot_cuts_hdr)
        return -1;
    memset(b, 0xFF, sizeof b);
    if (c->n) {
        b[0] = c->n;
        b[1] = 0;                                   /* (flags: none yet) */
        for (i = 0; i + 1u < c->n; i++) {
            f = (uint32_t)((((uint64_t)c->cut[i] << 16) + tl / 2u) / tl);   /* (rounded; smp_cuts_load rounds back) */
            f = f < 1u ? 1u : f > 65535u ? 65535u : f;
            b[2u + 2u * i] = (uint8_t)f;
            b[3u + 2u * i] = (uint8_t)(f >> 8);
        }
    }
    return slot_cuts_hdr(k, SMP_CUTS_OFF, b, sizeof b) ? -1 : 0;
}

static int slots_dead(void) { return ui.menu || ui.confirm || name_on() || ui.mute || ui.tools; }
static int slots_plain(void) { return ui.ml.on || ui.srec || ui.layer || ui.fx_t0 || ui.cue_map; }
static int slots_owns_keys(void)                       /* EDIT held (GLO not): the keys pressed now are the list's */
{
    return ((fm1_in.buttons >> panel.btn[B_EDIT]) & 1u) && !((fm1_in.buttons >> panel.btn[B_GLO]) & 1u) &&
           !(ui.edit_t0 & (TL_DEAD | TL_PLAIN)) && !slots_dead() && !slots_plain();
}
static void ced_open(uint32_t now);
static void slots_keys(uint32_t hits, uint32_t now)    /* white key n: slot n (1..4), the track's own again: CHOP
                                                         * EDIT; the j-th black key: chop j */
{
    uint32_t key, n, j = 0;
    for (n = 0; n < SMP_USER_SLOTS; n++)
        if ((hits >> STEP_KEY[n]) & 1u) {
            if ((uint32_t)TSEL->p[P_E4] == n) {
                ced_open(now);                          /* (an empty one: EMPTY, as before) */
                if (ui.ced)
                    return;
            } else {
                slot_set(n);
            }
        }
    for (key = 0; key < 27u; key++) {
        for (n = 0; n < 16u && STEP_KEY[n] != key; n++)
            ;
        if (n < 16u)
            continue;
        if ((hits >> key) & 1u)
            slot_preview((int32_t)j);
        j++;
    }
}
/* ---- CHOP EDIT (Plan 2 R8): in the SLOTS list (EDIT held), the white key of the slot the track is on (again): that
 * slot's chops on the whole graph band (ui_draw.c graph_ced) at once, the panel the screen's until EDIT is tapped (out: the edits stay in RAM) or held CE_HOLD_MS (REVERT: the cuts as written). Every key is the screen's
 * (seq.c MUTE_LATCH): a black key picks chop 1..11, SELECT any, each auditioned on the selected track (seq.c prev_req
 * 2: PLAY CHOP's chop, its knobs as they are). K1 START moves the chop's start (the cut before it), K2 END its end
 * (the cut after it), a click 1/1024 of the timeline; K3 EQUAL N 1..16 (below 1: OFF, the uploaded samples' chops
 * again); K4 the audition LOOP (again each time it ends). SAVE writes the cuts into the slot's header (stopped only:
 * STOP FIRST), PLAY plays / stops; the rest does nothing here */
static void play_press(void);
#define CE_HOLD_MS 600u
static int ced_hears(uint32_t k)                       /* the selected track can audition slot k */
{
    return (uint32_t)TSEL->p[P_MODEL] % NMODELS == DM_SMPL && (uint32_t)TSEL->p[P_E4] == k;
}
static uint8_t ce_heard;                               /* the audition sounded (LOOP: again once it ended) */
static uint32_t ce_try;                                /* .. asked at (LOOP: one that did not sound, again 250 ms on) */
static void ced_audition(void)
{
    if (ui.ced && ced_hears(ui.ced - 1u)) {
        prev_nt = (int8_t)ui.ce_sel;
        prev_req = 2;
        ce_heard = 0;
        ce_try = fm1_ticks();
    }
}
static void ced_open(uint32_t now)
{
    uint32_t k = (uint32_t)TSEL->p[P_E4], n = k < SMP_USER_SLOTS ? slot_nchops(k) : 0u;
    int32_t hl;
    if (!n || !slot_tl_len(k)) {
        slot_say(k & 3u);                               /* (EMPTY) */
        return;
    }
    hl = slot_hl(TSEL);
    ui.ced = (uint8_t)(k + 1u);
    ui.ce_pg = 0;                                       /* (the SLOTS list's; ced_page sets it after) */
    ui.ce_sel = (uint8_t)(hl < 0 ? 0 : (uint32_t)hl >= n ? n - 1u : (uint32_t)hl);
    ui.ce_loop = 0;
    ui.ce_t0 = (now & ~15u) | 3u;                       /* (the press that opened it: its release is no tap) */
    ui.ce_home = ui.home;
    ui.home = 0;                                        /* (the whole graph band; HOME again after) */
    ui.slots = 2;
    ui.msg_t = 0;                                       /* (the slot's popup: off the graph) */
    ui.force = 1;
    mute_mask |= MUTE_LATCH;
    grid_drop_holds();
}
/* a screen that owned the panel ended (CHOP EDIT, the start screen's animation): the buttons pressed in it, let go
 * out here, are no tap and no hold (flow audit 2) */
static void held_dead(void)
{
    if ((fm1_in.buttons >> panel.btn[B_GLO]) & 1u)
        ui.glo_t0 = GLO_DOWN | GLO_DEAD;
    if ((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u)
        ui.cue_t0 = 1u | 4u;                            /* (CUE_DOWN | CUE_DEAD: defined below) */
    if ((fm1_in.buttons >> panel.btn[B_SEQ]) & 1u)
        ui.seq_t0 = TL_DOWN | TL_DEAD;
    if ((fm1_in.buttons >> panel.btn[B_FX]) & 1u)
        ui.fx_t0 = FX_DOWN | FX_DEAD;
    if ((fm1_in.buttons >> panel.btn[B_EDIT]) & 1u)
        ui.edit_t0 = TL_DOWN | TL_DEAD;
    if (ui.home_t0)
        ui.home_t0 |= 2u;
    if (ui.rec_t0)
        ui.rec_t0 |= 2u;
}
/* CHOP EDIT as the EDIT pages' last (user 2026-12-09): turned to past SOUND's last page (SELECT, or EDIT again) or
 * back past its first, when the track's slot has chops (ced_open; else 0, the pages go round as before). Its
 * SELECT past the last chop goes on to SOUND's first page, before the first back to SOUND's last; an EDIT tap: the
 * first, as a next page */
static int ced_page(void)
{
    uint32_t k = (uint32_t)TSEL->p[P_E4];
    if ((uint32_t)TSEL->p[P_MODEL] % NMODELS != DM_SMPL || k >= SMP_USER_SLOTS || !slot_nchops(k) || !slot_tl_len(k))
        return 0;
    ced_open(fm1_ticks());
    if (!ui.ced)
        return 0;
    ui.ce_pg = 1;
    ui.ce_home = 0;
    return 1;
}
static void ced_close(void)
{
    if (ui.ce_pg) {                                     /* back among the EDIT pages: SOUND's first (SELECT back past
                                                         * the first chop: its last, ced_input) */
        ui.ce_pg = 0;
        ui.page = (uint8_t)page_first(FAM_SND);
        ui.fam_last[FAM_SND] = ui.page;
        page_entered();
    }
    ui.ced = 0;
    ui.slots = 0;
    ui.ce_loop = 0;
    ui.ce_t0 = 0;
    ui.edit_t0 = 0;
    ui.home = ui.ce_home;
    ui.force = 1;
    mute_mask &= ~MUTE_LATCH;
    held_dead();
}
static int ced_input(uint32_t now, uint32_t pressed)   /* 1: CHOP EDIT took the panel */
{
    uint32_t k = ui.ced - 1u, bit = 1u << panel.btn[B_EDIT], hits = 0, n, key, i, j, tl;
    int32_t s, v;
    if (!ui.ced)
        return 0;
    if (k >= SMP_USER_SLOTS || !slot_nchops(k) || slots_dead() || slots_plain()) {   /* (the slot emptied: an upload) */
        ced_close();
        return 0;
    }
    if (kb_mute_hit) {
        fm1_irq_off();
        hits = kb_mute_hit;
        kb_mute_hit = 0;
        fm1_irq_on();
        ced_keys |= hits;
    }
    if (fm1_in.buttons & bit) {                         /* EDIT: a tap out, a hold REVERT */
        if (!ui.ce_t0)
            ui.ce_t0 = (now & ~15u) | 1u;
        else if (!(ui.ce_t0 & 2u) && now - (ui.ce_t0 & ~15u) >= CE_HOLD_MS * 1000u * FM1_TICKS_PER_US) {
            ui.ce_t0 |= 2u;
            slot_cuts_revert(k);
            ui_message("REVERTED");
        }
    } else if (ui.ce_t0) {
        j = !(ui.ce_t0 & 2u);
        ui.ce_t0 = 0;
        if (j) {
            ced_close();
            enc_drop();
            return 1;
        }
    }
    n = slot_nchops(k);
    if (ui.ce_sel >= n)
        ui.ce_sel = (uint8_t)(n - 1u);
    for (key = 0, j = 0; key < 27u; key++) {            /* the j-th black key: chop j */
        for (i = 0; i < 16u && STEP_KEY[i] != key; i++)
            ;
        if (i < 16u)
            continue;
        if (((hits >> key) & 1u) && j < n) {
            ui.ce_sel = (uint8_t)j;
            ced_audition();
        }
        j++;
    }
    if ((s = panel_enc(EN_SELECT)) != 0 && ui.ce_pg && ((s < 0 && !ui.ce_sel) || (s > 0 && ui.ce_sel + 1u >= n))) {
        if (s < 0) {                                    /* past the first chop: SOUND's last page */
            for (i = 0, j = NPAGES; i < NPAGES; i++)
                if (PAGES[i].fam == FAM_SND && !page_hidden(i))
                    j = i;
            ui.ce_pg = 0;
            ced_close();
            if (j < NPAGES) {
                ui.page = (uint8_t)j;
                ui.fam_last[FAM_SND] = ui.page;
                page_entered();
            }
        } else {
            ced_close();                                /* past the last: SOUND's first page */
        }
        enc_drop();
        return 1;
    }
    if (s) {
        v = clamp((int32_t)ui.ce_sel + s, 0, (int32_t)n - 1);
        if (v != (int32_t)ui.ce_sel) {
            ui.ce_sel = (uint8_t)v;
            ced_audition();
        }
    }
    tl = slot_tl_len(k);
    for (i = 0; i < 2u; i++)                            /* K1 START: the cut before the chop; K2 END: the one after */
        if ((s = panel_enc(EN_K1 + i)) != 0 && ui.ce_sel + i >= 1u && ui.ce_sel + i < n &&
            slot_cut_move(k, ui.ce_sel + i, accel(EN_K1 + i, s, 1024) * (int32_t)(tl >= 2048u ? tl / 1024u : 2u)) < 0)
            ui_message("NOT IN ORDER: USE EQUAL");     /* (samples not stored in key order: they cannot become
                                                         * cuts, dm_sample.c slot_cuts_zones) */
    if ((s = panel_enc(EN_K1 + 2u)) != 0) {             /* K3 EQUAL N (from the chops it has; below 1: OFF) */
        v = usr_cuts[k].n ? clamp((int32_t)usr_cuts[k].n + s, 0, 16) : clamp((int32_t)n + s, 1, 16);
        if (v == 0)
            slot_cuts_clear(k);
        else if (v != (int32_t)usr_cuts[k].n && slot_cuts_equal(k, (uint32_t)v))
            ui_message("TOO SHORT");
    }
    if ((s = panel_enc(EN_K1 + 3u)) != 0 && (s > 0) != ui.ce_loop) {   /* K4 LOOP */
        ui.ce_loop = s > 0;
        if (ui.ce_loop)
            ced_audition();
    }
    if (slot_playhead(TSEL) >= 0)
        ce_heard = 1;
    else if (ui.ce_loop && !prev_req && (ce_heard || now - ce_try >= 250u * 1000u * FM1_TICKS_PER_US))
        ced_audition();                                 /* (the audition ended: again; one that could not sound, a
                                                         * muted track, states not worked out: 4 times a second) */
    if ((pressed >> panel.btn[B_SAVE]) & 1u) {         /* SAVE: WRITE */
        int r = slot_cuts_write(k);
        ui_message(r == -2 ? "STOP FIRST" : r ? "WRITE FAILED" : "CHOPS WRITTEN");
    }
    if (((pressed >> panel.btn[B_PLAY]) & 1u) | (ml_drain(&s) & 1u))   /* (a learned PLAY as PLAY, once with it;
                                                         * REC, NEXT / PREV TRACK dropped, not kept for after) */
        play_press();
    if (ui.home_t0)
        ui.home_t0 |= 2u;
    if (ui.rec_t0)
        ui.rec_t0 |= 2u;
    if (ui.env_t0)
        ui.env_t0 |= 2u;
    if (acc_oct)
        acc_oct = 2;                                    /* (OCT+ held from the list: no bank on its release) */
    perf_mask = 0;                                      /* (FX held: the keys still the screen's; fx_layer re-arms) */
    enc_drop();
    return 1;
}
static void slots_input(uint32_t now, uint32_t notes)
{
    uint32_t bit = 1u << panel.btn[B_EDIT], *t0 = &ui.edit_t0, hits = 0;
    if (kb_mute_hit && slots_owns_keys()) {
        fm1_irq_off();
        hits = kb_mute_hit;
        kb_mute_hit = 0;
        fm1_irq_on();
        ced_keys |= hits;
    }
    if (fm1_in.buttons & bit) {
        if (!*t0) {
            *t0 = (now & ~15u) | TL_DOWN;
            if (slots_dead())
                *t0 |= TL_DEAD;
            else if (slots_plain())
                *t0 |= TL_PLAIN;                    /* (ui_input's button loop opens SOUND on the press) */
        }
        if (!(*t0 & (TL_OPEN | TL_DEAD | TL_PLAIN)) &&
            (notes || hits || now - (*t0 & ~15u) >= TL_HOLD_MS * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= TL_OPEN;                         /* the SLOTS list */
            ui.slots = 1;
            grid_drop_holds();                      /* a grid key held edits nothing under it */
        }
        if (hits && (*t0 & TL_OPEN))
            slots_keys(hits, now);
    } else if (*t0) {
        if (!(*t0 & (TL_OPEN | TL_DEAD | TL_PLAIN)) && !slots_dead())
            open_family(cur_fam() == FAM_LAY ? FAM_LAY : FAM_SND);   /* a tap: SOUND (in the layer: its pages) */
        *t0 = 0;
        if (ui.slots)
            ui.force = 1;                           /* the page back whole (HOME's scope, TRACKS' rows ..) */
        ui.slots = 0;
    }
    mute_mask = (mute_mask & ~bit) | (!(*t0 & (TL_DEAD | TL_PLAIN)) && !slots_dead() && !slots_plain() ? bit : 0u);
}

static int cue_owns_keys(void);
static void glo_input(uint32_t now, uint32_t notes)
{
    uint32_t bit = 1u << panel.btn[B_GLO], *t0 = &ui.glo_t0, hits = 0;
    if (kb_mute_hit && !cue_owns_keys() && !tools_owns_keys() && !slots_owns_keys()) {   /* (SAVE held: the cue map's, cue_input; SEQ
                                                         * held: the TOOLS screen's, tools_input) */
        fm1_irq_off();
        hits = kb_mute_hit;
        kb_mute_hit = 0;
        fm1_irq_on();
    }
    if (fm1_in.buttons & bit) {
        if (!*t0)
            *t0 = (now & ~15u) | GLO_DOWN;
        if (!(*t0 & GLO_OPEN) && glo_dead())
            *t0 |= GLO_DEAD;
        else if (!(*t0 & GLO_OPEN) && (ui.layer || ui.fx_t0))
            *t0 |= GLO_PLAIN;
        if (!(*t0 & (GLO_OPEN | GLO_DEAD | GLO_PLAIN)) &&
            (notes || hits || now - (*t0 & ~15u) >= GLO_HOLD_MS * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= GLO_OPEN;                            /* the MUTE screen */
            ui.mute = 1;
            ui.force = 1;
            grid_drop_holds();                          /* a grid key held edits nothing under it */
        }
    } else if (*t0) {
        if (!(*t0 & (GLO_OPEN | GLO_DEAD)) && !glo_dead())
            open_family(FAM_GLO);                       /* a tap: the GLOBAL pages */
        *t0 = 0;
        if (ui.mute) {
            ui.mute = 0;                                /* let go: the screen before */
            ui.force = 1;
        }
    }
    if (hits && !glo_dead())
        mute_keys(hits);
    mute_ups();
    mute_mask = (mute_mask & ~bit) |                   /* (SAVE's bit: cue_input's) */
                ((*t0 & GLO_OPEN) || (!(*t0 & (GLO_DEAD | GLO_PLAIN)) && !glo_dead() && !ui.layer && !ui.fx_t0) ? bit
                                                                                                                : 0u);
}

/* SAVE (spec 2026-10-26, the live cue): a tap opens the projects page on its release (as FX / GLO); held 0.4 s, or
 * pressed with a key, the cue map: white keys 1..4 queue slots A..D, the black keys F#3 .. A#4 (CUE_BK) variations 1..8
 * (project.c cue_slot / cue_var; 2026-10-27: no longer white keys 5..12), the top line CUE A1 / CUE>B3; its release
 * then does nothing else. Every key pressed with SAVE is the map's until let go (seq.c keyboard_block, mute_mask: no note, no MIDI, nothing recorded). Pressed in the menu, a
 * confirm, NAME or the MUTE screen: dead until let go; with the PERFORM layer up or FX held: a plain
 * button (the release opens the projects page) */
/* FILL (spec 2026-10-26): REC held FILL_HOLD_MS on any page but SEQ's (STEP, PATTERN, MOTION, SONG: there REC held is
 * their confirm) plays a fill while held (seq.c fill_on: FILL steps play, !FILL ones not), the top line FILL; its
 * release then is no tap (rec_t0's bit 1: btn_hold). A shorter press is the tap, on the release, as before. Not in the
 * menu, a confirm, NAME, the MUTE screen or MIDI LEARN. A learned REC and the SMC's REC are taps */
#define FILL_HOLD_MS 400u
static void rec_fill(uint32_t now)
{
    int held = (fm1_in.buttons >> panel.btn[B_REC]) & 1u;
    if (!held) {
        fill_on = 0;
        return;
    }
    if (!fill_on && ui.rec_t0 && !(ui.rec_t0 & 2u) && cur_fam() != FAM_SEQ && !ui.menu && !ui.confirm &&
        !name_on() && !ui.mute && !ui.tools && !ui.ml.on &&
        now - (ui.rec_t0 & ~3u) >= FILL_HOLD_MS * 1000u * FM1_TICKS_PER_US) {
        fill_on = 1;
        ui.rec_t0 |= 2u;                                /* (no tap on the release) */
    }
}

#define CUE_HOLD_MS 400u
#define CUE_DOWN 1u
#define CUE_OPEN 2u
#define CUE_DEAD 4u
#define CUE_PLAIN 8u
static int cue_dead(void) { return ui.menu || ui.confirm || name_on() || ui.mute || ui.tools || ui.slots; }
static int cue_owns_keys(void)                         /* SAVE held (GLO not): the keys pressed now are the map's */
{
    return ((fm1_in.buttons >> panel.btn[B_SAVE]) & 1u) && !((fm1_in.buttons >> panel.btn[B_GLO]) & 1u) &&
           !(ui.cue_t0 & (CUE_DEAD | CUE_PLAIN)) && !cue_dead() && !ui.layer && !ui.fx_t0;
}
static void cue_keys(uint32_t hits)                    /* white key n: STEP_KEY[n - 1]; black key v: CUE_BK[v - 1] */
{
    uint32_t n;
    if (ui_locked())
        return;
    for (n = 0; n < 4u; n++)
        if ((hits >> STEP_KEY[n]) & 1u)
            (void)cue_slot(n);
    for (n = 0; n < 8u; n++)
        if ((hits >> CUE_BK[n]) & 1u)
            (void)cue_var(n);
}
static void cue_input(uint32_t now, uint32_t notes)
{
    uint32_t bit = 1u << panel.btn[B_SAVE], *t0 = &ui.cue_t0, hits = 0;
    if (kb_mute_hit && cue_owns_keys()) {
        fm1_irq_off();
        hits = kb_mute_hit;
        kb_mute_hit = 0;
        fm1_irq_on();
    }
    if (fm1_in.buttons & bit) {
        if (!*t0)
            *t0 = (now & ~15u) | CUE_DOWN;
        if (!(*t0 & CUE_OPEN) && cue_dead())
            *t0 |= CUE_DEAD;
        else if (!(*t0 & CUE_OPEN) && (ui.layer || ui.fx_t0))
            *t0 |= CUE_PLAIN;
        if (!(*t0 & (CUE_OPEN | CUE_DEAD | CUE_PLAIN)) &&
            (notes || hits || now - (*t0 & ~15u) >= CUE_HOLD_MS * 1000u * FM1_TICKS_PER_US)) {
            *t0 |= CUE_OPEN;                            /* the cue map */
            ui.cue_map = 1;
            ui.force = 1;
            grid_drop_holds();                          /* a grid key held edits nothing under it */
        }
    } else if (*t0) {
        if (!(*t0 & (CUE_OPEN | CUE_DEAD)) && !cue_dead())
            open_family(FAM_SAVE);                      /* a tap: the projects page (then TOOLS, COPY) */
        *t0 = 0;
        if (ui.cue_map) {
            ui.cue_map = 0;                             /* let go: the screen before */
            ui.force = 1;
        }
    }
    if (hits && (*t0 & CUE_OPEN))
        cue_keys(hits);
    mute_mask = (mute_mask & ~bit) |
                (!(*t0 & (CUE_DEAD | CUE_PLAIN)) && !cue_dead() && !ui.layer && !ui.fx_t0 ? bit : 0u);
}

/* PLAY: start / stop (SONG: the song; PLAY / STOP during one stops it); step record ends */
static void play_press(void)
{
    ui.srec = 0;
    if (song.playing || chain_busy())
        transport_req = 2;
    else if (ui_locked())
        return;                                     /* (a web editor restore: no start) */
    else if (!ui.home && cur_page()->graph == GR_SONG)
        song_play();
    else
        transport_req = 1;
}

/* --------------------------------------------------- step record (spec §6) --- */
/* KEYS on the STEP page, stopped: a REC tap starts it at the bank's first step (top bar STEP REC nn). A key writes its
 * note to the cursor step (ON, NOTE; TIME = NOTE; ACC as FLAG left it) and the cursor moves on when it is let go; a
 * key pressed while the cursor's key is still held: its note on the next step. KNOB 1 the cursor, 2 NOTE, 3 TIME
 * (NOTE / TIE / REST), 4 FLAG (- / ACC); an EDIT tap: a rest, the cursor on. A REC
 * tap, PLAY, leaving the page, KEYS off, another track, the transport starting, the menu, NAME or PERFORM's layer
 * (FX held) end it. The ISR sounds the keys. */
static int srec_ok(void)
{
    return keys_mode() && !ui.home && !ui.layer && !ui.slots && cur_page()->scope == SC_GRID && !song.playing &&
           !chain_busy() && !view_src(TSEL);
}
static void srec_start(void)
{
    uint32_t len = view_len(TSEL);
    ui.srec = 1;
    ui.sr_cur = (uint8_t)(ui.bank * 16u < len ? ui.bank * 16u : len - 1u);
    ui.sr_key = 0;
    grid_drop_holds();
}
static void srec_next(void)                            /* the cursor on (LEN wraps), its bank shown */
{
    ui.sr_cur = (uint8_t)((ui.sr_cur + 1u) % view_len(TSEL));
    ui.bank = (uint8_t)(ui.sr_cur / 16u);
    ui.sr_key = 0;
}
static void srec_note(uint32_t key)                    /* a key pressed: its note on the cursor step */
{
    track_t *t = TSEL;
    step_t *s;
    int32_t nt;
    if (!keys_note(t, key, &nt))
        return;                                        /* (a black key on a CHOP track: nothing) */
    if (ui.sr_key)                                     /* the cursor's key still held: the next step */
        srec_next();
    s = &t->step[ui.sr_cur];
    s->on = 1;
    s->tie = 0;
    s->micro = 0;                                      /* (step record has no timing: on the step) */
    s->nt = (int8_t)nt;                                /* (a CHOP track: the key's chop, + 0..15) */
    t->key_nt = s->nt;
    ui.sr_key = (uint8_t)(key + 1u);
}
static void srec_keys(uint32_t notes)                  /* the frame's key edges: one key, the highest (the ISR's
                                                        * keyboard_block sounds that one of a frame's chord) */
{
    uint32_t k;
    if (ui.sr_key && !((fm1_in.notes >> (ui.sr_key - 1u)) & 1u))
        srec_next();                                   /* the cursor's key let go */
    for (k = 27u; k-- > 0u;)
        if ((notes >> k) & 1u) {
            srec_note(k);
            break;
        }
}
static void srec_rest(void)                            /* EDIT: the cursor step a plain rest (no PROB RATCH ACC MICRO
                                                        * left for a later note), the cursor on */
{
    step_t *s = &TSEL->step[ui.sr_cur];
    s->on = 0;
    s->micro = 0;
    s->tie = 0;
    s->cond = 0;
    s->rat = 0;
    step_vc_set(s, 0);
    srec_next();
}
static void srec_knob(uint32_t k, int32_t s)
{
    track_t *t = TSEL;
    step_t *st;
    int32_t d = s > 0 ? 1 : -1, v, len = (int32_t)view_len(t);
    if (k == 0u) {
        ui.sr_cur = (uint8_t)clamp((int32_t)ui.sr_cur + accel(EN_K1, s, len), 0, len - 1);
        ui.bank = (uint8_t)(ui.sr_cur / 16u);
        ui.sr_key = 0;                                 /* a key still held moves nothing on its release */
        return;
    }
    st = &t->step[ui.sr_cur];
    if (k == 1u) {
        st->nt = (int8_t)clamp(st->nt + accel(EN_K2, s, NT_MAX - NT_MIN), NT_MIN, NT_MAX);
    } else if (k == 2u) {
        v = clamp((int32_t)srec_time(st) + d, 0, 2);
        st->on = v == 0;
        st->tie = v == 1;
    } else {                                           /* VELO (was ACC: 96 / 127) */
        step_vc_set(st, VEL_RANK[clamp((int32_t)vel_rank_of(step_vc(st)) + d, 0, 15)]);
    }
}

/* fixes 2026-10-21 item 1: OCT+ let go where it was pressed on the steps: alone (no step key accented with it), and the
 * keys still the steps, the next bank; anything else (an accent, another page, the menu, a dialog, the MUTE screen or
 * PERFORM up while it was held: acc_oct 2, ui_input) nothing */
/* OCT+'s page job (SOUND: LAYER 1/2; an LFO page: the RATE MODE of the LFO turned last); OCT-'s (LAYER: back to its
 * SOUND page) */
static void oct_up_job(void)
{
    if (!ui.home && cur_fam() == FAM_SND) {
        ui.fam_last[FAM_LAY] = 0;                       /* LAYER 1/2 */
        open_family(FAM_LAY);
    } else if (!ui.home && cur_fam() == FAM_LFO) {      /* the LFO turned last (DEST: the slot's source): SYNC -> Hz
                                                         * -> TIME */
        uint32_t l = cur_page()->graph == GR_LDEST ? (TSEL->p[LS_ID[song.lslot & 3u][LS_SRC]] ? 1u : 0u)
                                                   : ui.lfo_l & 1u;
        int16_t *mp = &TSEL->p[(l ? P_LFO2 : P_LFO1) + LF_MODE];
        *mp = (int16_t)((clamp(*mp, 0, 2) + 1) % 3);
        ui.force = 1;
    }
}
static void oct_dn_job(void)
{
    if (!ui.home && cur_fam() == FAM_LAY)
        open_family(FAM_SND);                           /* the SOUND page it came from */
}
static void acc_oct_poll(void)
{
    if (!acc_oct || ((fm1_in.buttons >> panel.btn[B_OCTUP]) & 1u))
        return;
    if (acc_oct == 1u && step_keys() && !ui.confirm && !name_on() && !ui.mute && !ui.layer && !fx_knobs) {
        if (seq_keys())
            bank_set((int32_t)ui.bank + 1);
        else
            oct_up_job();                               /* STEPS elsewhere: OCT+ let go alone is the page's */
    }
    acc_oct = 0;
}
/* locks (spec 2026-10-24): a held step + a knob: its lock, from the knob's value there (the lock's, else the knob's own),
 * as a held step's edit (no tap on the release, an off step on); the knob, the base and motion untouched. A knob MOTION
 * cannot record does nothing while a step is held (the held step is its own context) */
static void lock_knob(uint32_t c, int32_t s)
{
    uint32_t id = lock_id(c), st = lock_step(), i;
    int16_t cur;
    if (id >= P_COUNT || st >= NSTEP)
        return;
    for (i = 0; i < 16u; i++)                         /* edited: no key down is a tap any more */
        if (ui.step_t0[i])
            ui.step_t0[i] |= 2u;
    step_hold_on(ui.held);
    if (!lock_get(song.sel, st, id, &cur))
        cur = motion_rest(song.sel, id);
    lock_set(song.sel, st, id, knob_turn(EN_K1 + c, track_desc(TSEL, id), cur, s));
    ui.hot_col = (uint8_t)c;
    ui.hot_t = 40;
}
/* OCT- pressed with a step held (ui.ocd_t0): let go before LOCK_CLR_MS, that step's locks on this page's knobs go;
 * held LOCK_CLR_MS, all its locks at once (its release then nothing) */
static void lock_clear_say(const char *what)
{
    char m[24];
    str_cpy(m, "STEP ", sizeof m);
    fmt_int(m + 5, (int32_t)ui.ocd_si + 1);
    str_cpy(m + str_len(m), what, sizeof m - str_len(m));
    ui_message(m);
}
static void ocd_poll(uint32_t now)
{
    if (!ui.ocd_t0)
        return;
    if ((fm1_in.buttons >> panel.btn[B_OCTDN]) & 1u) {
        if (!(ui.ocd_t0 & 2u) && now - (ui.ocd_t0 & ~3u) >= LOCK_CLR_MS * 1000u * FM1_TICKS_PER_US) {
            lock_clear_step(song.sel, ui.ocd_si, 0);
            lock_clear_say(" ALL CLEARED");
            ui.ocd_t0 |= 2u;
        }
        return;
    }
    if (!(ui.ocd_t0 & 2u)) {
        uint32_t ids[MO_W] = {0}, c, id;
        for (c = 0; c < 4u; c++)
            if ((id = lock_id(c)) < P_COUNT)
                ids[id >> 5] |= 1u << (id & 31u);
        lock_clear_step(song.sel, ui.ocd_si, ids);
        lock_clear_say(" LOCKS CLEARED");
    }
    ui.ocd_t0 = 0;
}
/* ENV (spec 2026-10-24): a tap toggles STEPS / TRACKS on its release, unless OCT+- changed the bank while it was held
 * or it was pressed under the menu, NAME, the MUTE screen, PERFORM or a dialog */
static void env_poll(uint32_t now, uint32_t pressed)
{
    int busy = ui.menu || name_on() || ui.mute || ui.tools || ui.layer || fx_knobs || ui.confirm;
    if ((pressed >> panel.btn[B_ENV]) & 1u)
        ui.env_t0 = ((now | 1u) & ~2u) | (busy ? 2u : 0u);   /* (the clock's own bit 1 cleared: it is the flag) */
    if (ui.env_t0 && !((fm1_in.buttons >> panel.btn[B_ENV]) & 1u)) {
        if (!(ui.env_t0 & 2u) && !busy)
            env_toggle();
        ui.env_t0 = 0;
    }
}

/* KEYS on a SAMPLE track on PLAY CHOP: the chop the last key played (seq.c keys_on), "CHOP 5/12" (of the set's) */
static void keys_chop_say(void)
{
    static uint8_t said;
    uint32_t n = keys_chop_n, c = keys_chop, k = (uint32_t)TSEL->p[P_E4] % SMP_NALL, all = slot_nchops(k);
    char b[16];
    if (n == said)
        return;
    said = (uint8_t)n;
    str_cpy(b, "CHOP ", sizeof b);
    fmt_int(b + 5, (int32_t)c);
    n = str_len(b);
    b[n] = '/';
    fmt_int(b + n + 1u, (int32_t)all);
    ui_message(b);
}
/* the selected track's current chop moved (KEYS, a MIDI note, a step-hold SELECT, a slot preview; the same chop again
 * on KEYS): the footer says CHOP:05 a while (draw_foot, ui.chop_t). Another track selected: not a chop played */
static void chop_seen(void)
{
    static uint8_t sel = 0xFFu, n;
    static int8_t nt;
    if (song.sel == sel && (TSEL->key_nt != nt || keys_chop_n != n) && chop_track(TSEL) && !chop_quiet)
        ui.chop_t = 60;
    chop_quiet = 0;
    sel = song.sel;
    nt = TSEL->key_nt;
    n = keys_chop_n;
}
static void ui_input(void)
{
    uint32_t pressed, notes, now, id, b, k, fam;
    smp_slots_sync();                                   /* dm_sample.c: a user slot changed (an upload): its lists,
                                                         * START states (the main loop's) */
    slot_peaks_poll();                                  /* .. its overview (one slot a pass) */
    keys_chop_say();                                    /* KEYS on a CHOP track: CHOP 5/12 */
    chop_seen();                                        /* .. the footer's CHOP:05 */
    pressed = fm1_input_edges(0);
    notes = fm1_input_note_edges();
    now = fm1_ticks();
    fam = cur_fam();
    uint32_t home = btn_hold(&ui.home_t0, B_HOME, now, 1);
    uint32_t rec = btn_hold(&ui.rec_t0, B_REC, now, !ui.menu && fam == FAM_SEQ), acts;
    int32_t s, dt;
    if (safe_start)                                     /* safe start: no pages, no edits */
        return;
    if (boot_anim_input(pressed, notes)) {              /* the start screen's animation: a key skips it (ui_menu.c),
                                                         * and does nothing else: held, no tap or hold after; a turn
                                                         * dropped */
        held_dead();
        enc_drop();
        return;
    }
#if USB8_OK
    usb_mode_service();                                 /* MENU > USB AUDIO: the reconnect, once the menu closed */
#endif
    if (ced_input(now, pressed)) {                      /* CHOP EDIT owns the panel (Plan 2 R8); what runs whatever
                                                         * the panel does still runs */
#if FELUCCA_BLE
        bt_autostart();
#endif
        cue_poll();
        mute_ups();
        return;
    }
    acc_oct_poll();                                     /* OCT+ let go on the steps: the next bank (item 1) */
    env_poll(now, pressed);                             /* ENV: STEPS / TRACKS */
#if FELUCCA_BLE
    bt_autostart();                                     /* AUTOSTART: BLUETOOTH ON once, 5 s after power-on (the
                                                         * main loop's UI only: gate 3 CALLERS) */
#endif
    glo_input(now, notes);                              /* GLO: tap / hold, the MUTE screen */
    cue_poll();                                         /* project.c: a cue's switch finished (spec 2026-10-26) */
    cue_input(now, notes);                              /* SAVE: tap / hold, the cue map */
    if (cue_owns_keys())
        notes = 0;                                      /* (the map's keys: no step, no select, no record) */
    tools_input(now, notes);                            /* SEQ: tap / hold, the TOOLS screen (ui_tools.c) */
    if (tools_owns_keys())
        notes = 0;                                      /* (the screen's keys: no step, no select, no record) */
    slots_input(now, notes);                            /* EDIT: tap / hold, the SLOTS list */
    if (slots_owns_keys())
        notes = 0;                                      /* (the list's keys: no step, no select, no record) */
    rec_fill(now);                                      /* REC held off SEQ: FILL */
    fx_layer(now, home == BT_TAP);                      /* PERFORM: FX tap / hold, the PAGE screen */
    if (acc_oct && (ui.mute || ui.tools || ui.layer || fx_knobs))
        acc_oct = 2;                                    /* OCT+ held under MUTE / PERFORM: no bank on its release, there
                                                         * or after (they own the panel: item 7) */
    ml_guard();                                         /* MIDI LEARN: off in the menu, NAME, another confirm */
    ml_poll();                                          /* .. a CC / note came for the picked one */
    if (ui.ml.on && !ui.confirm) {                      /* .. PLAY / REC pick their action, and do nothing else */
        if ((pressed >> panel.btn[B_PLAY]) & 1u) {
            pressed &= ~(1u << panel.btn[B_PLAY]);
            ml_pick_act(ML_A_PLAY);
        }
        if ((pressed >> panel.btn[B_REC]) & 1u) {
            ui.rec_t0 |= 2u;                            /* (no tap, no hold) */
            ml_pick_act(ML_A_REC);
        }
    }
    acts = ml_drain(&dt);                               /* .. learned buttons pressed: PLAY and REC as their taps,
                                                         * NEXT / PREV TRACK as ALGORITHM (each where the button acts) */
    if (acts & 1u)
        pressed |= 1u << panel.btn[B_PLAY];
    if ((acts & 2u) && rec == BT_NONE)
        rec = BT_TAP;
    if (ui.mute) {                                      /* the MUTE screen owns the panel (its keys: glo_input), PLAY
                                                         * aside; a HOME / REC press under it is no tap or hold */
        if ((pressed >> panel.btn[B_PLAY]) & 1u)
            play_press();
        if (ui.home_t0)
            ui.home_t0 |= 2u;
        if (ui.rec_t0)
            ui.rec_t0 |= 2u;
        enc_drop();
        return;
    }
    if (ui.tools) {                                     /* the TOOLS screen owns the panel (its keys: tools_input):
                                                         * PLAY, OCT- / OCT+ the bank, the selection's knobs */
        tools_panel(pressed);
        return;
    }
    if ((fm1_in.buttons & perf_mask) || (perf_mask & PERF_PAGE))   /* PERFORM: keys are the layer's */
        notes = 0;
    notes &= ~kb_layer;
    if (name_on()) {                                  /* NAME owns the panel: OCT+ / OCT- / HOME / PLAY, the keys, K1 K2 */
        ui.srec = 0;                                    /* (step record ends) */
        name_input(pressed, notes, now, home);
        return;
    }
    if (home == BT_HOLD) {                              /* HOME held: open the menu, or leave it */
        if (ui.menu) {
            menu_close();
        } else {
            ui.menu = 1;
            ui.srec = 0;                                /* step record ends */
            ui.menu_sel = 0;
            ui.confirm = 0;
            ui.force = 1;
            song.seq_mode = ui.rec_all ? 0u : 4u;          /* (the keys play on: the pads, REC ALL its tracks) */
        }
    }
    if (ui.menu) {
        if (ui.rec_t0)
            ui.rec_t0 |= 2u;
        if (!ui.home_t0)
            menu_input(pressed);
        return;
    }
    if (rec == BT_HOLD) {                               /* REC held on SEQ: "clear track n?"; SONG: its row */
        if (!ui.home && cur_page()->graph == GR_SONG) {
            song_rec_hold();
        } else if (!song_lock()) {
            ui.confirm = 1;
            ui.confirm_trk = song.sel;
            ui.force = 1;
        }
    } else if (rec == BT_TAP && !ui.confirm) {          /* spec §4: REC arms on every screen */
        if (ui.srec) {
            ui.srec = 0;                                /* step record ends */
        } else if (srec_ok()) {
            srec_start();                               /* KEYS, STEP, stopped: step record */
        } else if (!song_lock()) {
            rec_tap();                                  /* TRACKS: the selected track armed / disarmed; else REC ALL */
        }
    }
    if (ui.confirm) {                                   /* OCT- cancels (NO), OCT+ clears (YES); nothing else reacts */
        if ((pressed >> panel.btn[B_OCTUP]) & 1u) {
            char m[12] = "1 CLEARED";
            m[0] = (char)('1' + ui.confirm_trk);
            if (ui.confirm == 3u) {                     /* SONG: the row out, the later ones up */
                uint32_t r = ui.confirm_trk, j;
                for (j = r; j + 1u < chain.cfg.count; j++)
                    chain.cfg.row[j] = chain.cfg.row[j + 1u];
                if (r < chain.cfg.count)
                    chain.cfg.count--;
                ui_message("ROW DELETED");
            } else if (ui.confirm == 4u) {              /* SONG: no rows */
                memset(&chain.cfg, 0, sizeof chain.cfg);
                ui.song_row = 0;
                ui_message("SONG CLEARED");
            } else if (ui.confirm == CONFIRM_OVERWRITE) {   /* SAVE onto a slot with unsaved edits: saved over them */
                ui.confirm = 0;
                project_save_go(ui.confirm_trk & 3u);
            } else if (ui.confirm == CONFIRM_DISCARD) { /* LOAD: the slot's unsaved edits dropped, its saved one */
                ui.confirm = 0;
                if (!ui_locked()) {
                    project_discard(ui.confirm_trk & 3u);
                    proj_load_from(ui.confirm_trk & 3u);
                }
            } else if (ui.confirm == 5u) {              /* the last project failed to load: forget it (saved) */
                lastp.set = 0;
                settings_save();
            } else if (ui.confirm == ML_CONFIRM) {      /* MIDI LEARN: CLEAR ALL LEARNED? (LEARN stays on) */
                ml_clear_all();
                ui_message("LEARN CLEARED");
            } else if (ui.confirm == 2u) {              /* the MOTION page's CLEAR */
                motion_clear(ui.confirm_trk % NTRK);
                ui_message("MOTION CLEARED");
            } else {
                track_clear(&trk[ui.confirm_trk % NTRK]);
                ui_say("TRACK ", m);
            }
            ui.confirm = 0;
            ui.force = 1;
        } else if ((pressed >> panel.btn[B_OCTDN]) & 1u) {
            ui.confirm = 0;
            ui.force = 1;
        }
        enc_drop();
        return;
    }
    if (home == BT_TAP)
        home_tap();                                     /* HOME: TRACKS <-> HOME; elsewhere HOME as last shown */
    settings_poll();
    persist_note_show();                                /* SAMPLE2 SHORTENED TO 48K, LOCKS LOST (persist_boot) */
    song.act[2] = (int16_t)settings.mutebar;
    song.act[3] = (int16_t)fx_metro;
    song.act[4] = (int16_t)midi_thru;
    song.act[5] = (int16_t)rec_quant;
    bank_fix();                                         /* LEN may have changed (knob, load) */
    if (!ui.home && page_hidden(ui.page)) {             /* the engine changed: its last EDIT page */
        while (ui.page > page_first(FAM_SND) && page_hidden(ui.page))
            ui.page--;
        ui.fam_last[FAM_SND] = ui.page;
        page_entered();
    }
    for (id = 0; id < 14u; id++) {
        if (!((pressed >> id) & 1u))
            continue;
        b = panel_btn_of(id);
        if (ui.srec && b == B_EDIT) {                   /* step record: a rest, the cursor on */
            srec_rest();
            continue;
        }
        switch (b) {
        case B_PLAY:
            play_press();
            break;
        case B_REC:
        case B_HOME:                                    /* tap / hold: above */
            break;
        case B_SCL:                                     /* KEYS on / off */
            keys_toggle();
            break;
        case B_OCTDN:
        case B_OCTUP:                                   /* the STEP grid's bank; EDIT: into / out of the layer */
            if (ui.ml.on) {                             /* MIDI LEARN: OCT- clear, OCT+ done (the page's wait) */
                ml_oct(b == B_OCTUP);
            } else if (keys_mode()) {
                keys_octave(b == B_OCTUP ? 1 : -1);
            } else if (ui.env_t0) {                     /* ENV held: the bank (STEPS' banks; no toggle on its release) */
                bank_set((int32_t)ui.bank + (b == B_OCTUP ? 1 : -1));
                ui.env_t0 |= 2u;
            } else if (b == B_OCTDN && lock_step() < NSTEP) {   /* a step held: OCT- clears its locks (ocd_poll), no
                                                                 * page job */
                uint32_t i;
                ui.ocd_t0 = (now | 1u) & ~2u;           /* (the clock's own bit 1 cleared: the flag) */
                ui.ocd_si = (uint8_t)lock_step();
                for (i = 0; i < 16u; i++)               /* (the keys down: no tap) */
                    if (ui.step_t0[i])
                        ui.step_t0[i] |= 2u;
            } else if (seq_keys()) {                    /* OCT+: held + a step key its accent, let go alone the
                                                         * next bank (acc_oct_poll); OCT-: the bank before */
                if (b == B_OCTUP)
                    acc_oct = 1;
                else
                    bank_set((int32_t)ui.bank - 1);
            } else if (env_steps()) {                   /* STEPS elsewhere: OCT+ held + a step key its accent, let go
                                                         * alone the page's job; OCT- the page's at once */
                if (b == B_OCTUP)
                    acc_oct = 1;
                else
                    oct_dn_job();
            } else if (b == B_OCTUP) {
                oct_up_job();
            } else {
                oct_dn_job();
            }
            break;
        default: {
            uint32_t f;
            for (f = FAM_HOME + 1u; f < FAM_COUNT; f++)
                if (FAM_BTN[f] == b && f != FAM_LAY && b != B_FX && b != B_GLO && b != B_SAVE && b != B_SEQ &&
                    (b != B_EDIT || (ui.edit_t0 & TL_PLAIN)))   /* (FX, GLO, SAVE, SEQ, EDIT: on the release;
                                                        * EDIT plain: here) */
                    open_family(f == FAM_SND && cur_fam() == FAM_LAY ? FAM_LAY : f);   /* in the layer: its pages */
            break;
        }
        }
    }
    ocd_poll(now);                                      /* locks: OCT- with a step held */
    song.seq_mode = seq_mode_now();                   /* seq.c: whose the keys are (KEYS may have changed) */
    if (ui.srec && !srec_ok())
        ui.srec = 0;                                    /* KEYS off, another page, the transport started */
    if (ui.srec) {
        srec_keys(notes);
    } else if (step_keys()) {
        for (k = 0; k < 16u; k++) {                     /* steps on the white keys (seq.c STEP_KEY): a short press */
            uint32_t *t0 = &ui.step_t0[k];               /* toggles the step on its release, a hold edits it (owner
                                                         * 2026-10-23); with OCT+ held, its accent at the press */
            uint32_t held_long = *t0 && now - (*t0 & ~7u) >= STEP_HOLD_MS * 1000u * FM1_TICKS_PER_US;
            if ((notes >> STEP_KEY[k]) & 1u) {
                if (acc_oct) {
                    step_accent(k);
                    acc_oct = 2;
                    *t0 = now | 1u | 2u | 4u;           /* (as it is now: a knob turned while held edits it) */
                } else {
                    step_grab(k);
                    *t0 = (now | 1u) & ~6u;
                }
                ui.held = (uint8_t)k;
            } else if (*t0 && !((fm1_in.notes >> STEP_KEY[k]) & 1u)) {
                if (!(*t0 & 2u) && !held_long)
                    step_tap(k);                        /* a short press: the step on / off */
                *t0 = 0;
            } else if (held_long && !(*t0 & 2u)) {
                *t0 |= 2u;                              /* a hold: no tap; the STEP n PROB RATCH line; */
                step_hold_on(k);                        /* an off step on now */
            }
        }
    } else if (comp_mode()) {
        for (k = 0; k < NTRK; k++)                      /* COMP: a white key ducks / unducks its track */
            if ((notes >> KEY_TRK_KEY[k]) & 1u)
                track_duck_toggle(k);
    } else if (ui.rec_all && !keys_mode() && (ui.home || (!ui.menu && cur_page()->scope == SC_TRACK && cur_fam() != FAM_SEQ))) {
        for (k = 0; k < NTRK; k++)                      /* REC ALL on HOME, a per-track page: a white key selects its
                                                         * track (the pads: ALGORITHM picks it) */
            if ((notes >> KEY_TRK_KEY[k]) & 1u)         /* (it plays it too: seq.c reads the keys itself) */
                track_select(k);
    }
    if (cue_bk_page())                                  /* the black keys: variations 1..8 (2026-10-27) */
        for (k = 0; k < 8u; k++)
            if (((notes >> CUE_BK[k]) & 1u) && !ui_locked())
                (void)cue_var(k);
    if ((s = panel_enc(EN_PRESET)) != 0 && !fx_knobs && !ui.layer)
        slot_step(s > 0 ? 1 : -1);                      /* PRESETS: the selected track's slot (Plan 2 R4) */
    if ((s = panel_enc(EN_ALGO)) != 0 && (fx_knobs || ui.layer)) {
        /* PERFORM up: no track change under it (item 7; the turn dropped) */
    } else if (s) {
        if (ui.ml.on)
            ml_pick_act(s > 0 ? ML_A_NEXT : ML_A_PREV);   /* MIDI LEARN: NEXT / PREV TRACK picked, no track change */
        else
            track_select((uint32_t)clamp((int32_t)song.sel + (s > 0 ? 1 : -1), 0, NTRK - 1));
    }
    if (dt)                                             /* NEXT / PREV TRACK learned (MIDI LEARN) */
        track_select((uint32_t)clamp((int32_t)song.sel + dt, 0, NTRK - 1));
    if ((s = panel_enc(EN_SELECT)) != 0 && (fx_knobs || ui.layer)) {
        /* PERFORM up: SELECT turns no page under it (item 7; the turn dropped) */
    } else if (s) {                                     /* SELECT: the section's pages; HOME's TRACKS mode: BPM */
        if (step_keys() && step_held_turn(s, 1)) {
            /* steps held: their RATCH (user 2026-12-09; their chops: KNOB 1) */
        } else if (!mix_mode())
            page_turn(s > 0 ? 1 : -1);
        else if (song.g[G_CLOCK])                       /* following a clock: its tempo, not the knob */
            ui_say("CLK ", N_CLOCK[song.g[G_CLOCK]]);
        else {
            song.g[G_BPM] = (int16_t)clamp(song.g[G_BPM] + accel(EN_SELECT, s, 200), GP[G_BPM].min, GP[G_BPM].max);
            ui.bpm_t = 40;
        }
    }
    for (k = 0; k < 4u && !fx_knobs; k++) {            /* (PERFORM's: fx_layer's alone, item 7) */
        const page_t *pg = cur_page();
        int16_t *hv;
        if ((s = panel_enc(EN_K1 + k)) == 0)
            continue;
        if (ui.srec) {                                  /* step record: STEP NOTE TIME FLAG */
            srec_knob(k, s);
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
            continue;
        }
        if (step_edit_page() && step_edit(k, s))
            continue;
        if (lock_step() < NSTEP) {                      /* STEPS, a step held: a lock (or nothing) */
            lock_knob(k, s);
            continue;
        }
        if (ui.home || pg->scope == SC_GRID || pg->scope == SC_MIX || pg->graph == GR_SONG || pg->graph == GR_LDEST ||
            page_desc(pg, k, &hv)) {
            ui.hot_col = (uint8_t)k;
            ui.hot_t = 40;
        }
        if (ui.home) {
            int16_t *vp;
            const param_desc_t *d = home_param(k, &vp);
            if (d->max > d->min) {
                *vp = (int16_t)knob_turn(EN_K1 + k, d, *vp, s);
                if (vp >= TSEL->p && vp < TSEL->p + P_COUNT) {
                    motion_capture(TSEL, (uint32_t)(vp - TSEL->p));
                    ml_knob(song.sel, (uint32_t)(vp - TSEL->p));   /* (MIDI LEARN: picked) */
                }
            }
        } else {
            edit_param(k, s);
        }
    }
    if (mo.full) {                                      /* motion.c: a turn found no free place */
        mo.full = 0;
        ui_message("MOTION FULL");
    }
    if (mo.lfull) {                                     /* motion.c: a lock found the bank full */
        mo.lfull = 0;
        ui_message("LOCKS FULL");
    }
}

/* ---------------------------------------------------- panel setup --- */
/* 30 s without input: give up and keep the old table (a stuck key cannot hang the boot) */
#define SETUP_IDLE_MS 30000u
static void panel_setup(void)
{
    uint32_t i, used = 0, t0 = fm1_ms;
    const panel_t old = panel;
    lcd_fill(0, 0, 240, 240, C_BG);
    draw_text_box(0, 10, 240, &FONT_S, "HARDWARE CALIBRATION", C_INK, 1);
    draw_text_box(0, 30, 240, &FONT_S, "TEACH EACH BUTTON AND KNOB", C_INK, 1);
    while (fm1_in.buttons) {                             /* wait for OCT-/OCT+ release */
        fm1_wdt_feed();
        if (fm1_ms - t0 > SETUP_IDLE_MS)
            goto timeout;
    }
    fm1_input_edges(0);
    for (i = 0; i < NB; i++) {
        uint32_t p = 0, id;
        draw_text_box(0, 80, 240, &FONT_S, "PRESS", C_INK, 1);
        draw_text_box(0, 100, 240, &FONT_L, B_NAME[i], C_INK, 1);
        t0 = fm1_ms;
        while (!(p & ~used)) {
            fm1_wdt_feed();
            p |= fm1_input_edges(0);
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
        }
        for (id = 0; id < 14u; id++)
            if (((p & ~used) >> id) & 1u)
                break;
        panel.btn[i] = (uint8_t)id;
        used |= 1u << id;
    }
    used = 0;
    for (i = 0; i < NE; i++) {
        uint32_t e;
        int32_t st = 0;
        draw_text_box(0, 80, 240, &FONT_S, "TURN RIGHT", C_INK, 1);
        draw_text_box(0, 100, 240, &FONT_L, E_NAME[i], C_INK, 1);
        for (e = 0; e < 7u; e++)
            enc_take(e);
        t0 = fm1_ms;
        for (;;) {
            fm1_wdt_feed();
            if (fm1_ms - t0 > SETUP_IDLE_MS)
                goto timeout;
            for (e = 0; e < 7u; e++)
                if (!((used >> e) & 1u) && (st = enc_take(e)) != 0)
                    break;
            if (e < 7u)
                break;
        }
        panel.enc[i] = (uint8_t)e;
        panel.dir[i] = (int8_t)(st > 0 ? 1 : -1);
        used |= 1u << e;
        fm1_delay_ms(300);
        enc_take(e);
    }
    panel.magic = PANEL_MAGIC;
    lcd_fill(0, 0, 240, 240, C_BG);
    ui.force = 1;
    return;
timeout:
    panel = old;
    lcd_fill(0, 0, 240, 240, C_BG);
    ui.force = 1;
    ui_message("SETUP CANCELLED");
}

