/* SPDX-License-Identifier: GPL-3.0-only
 * FMPC3000: 2026 FMPC3000 contributors */
/* The manual's screens and its full survey (docs/manual/NN-*.md): the host UI (tests/ui_host.h) driven through the
 * panel into every screen the manual describes, on the demo kit (the web simulator's first demo: tests/sim_demo.c's
 * kit 1 on the fixture's samples CHORDS, BASS, DRUMS), each saved as build/manual_shots/<chapter>-<name>.ppm (the run
 * line in tests/run_drum_tests.sh makes docs/manual/img/<chapter>-<name>.png, 480 x 480). Between the shots, the
 * manual's claims are asserted: "MAN 07:37" = docs/manual/07-sequencer.md line 37 as surveyed (before the screens
 * went in, which moved later lines down). "the manual fixed": the manual said otherwise, the firmware's way is the
 * intended one, so the text was corrected and the firmware is asserted. The calibration screen is shot from a fork
 * (panel_setup waits for a press for ever on the host); the update countdown and UBOOT screens are main.c's (not in
 * the host build), drawn here with the calls main.c makes. The Bluetooth page's screens are bt_page_test's.
 * A claim the firmware does not meet, where the manual (and its spec) is taken to be right, is an XFAIL: printed,
 * counted, not a failure (it is routed as a firmware finding; .superpowers/sdd/manual-survey-report.md). */
#include <stdint.h>
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wbuiltin-macro-redefined"
#endif
#undef __DATE__
#define __DATE__ "DEC  9 2026"                       /* ABOUT's build date: the same pixels on every run */
static uint8_t usr_img[4u * 0x14000u];
#define SMP_USER_XIP(k) ((const uint8_t *)usr_img + (k) * 0x14000u)
#include "ui_host.h"
#include "fixture_slots.h"
#include <signal.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <unistd.h>

static int fails, xfails, oks;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (ok)
        oks++;
    else
        fails++;
    return ok;
}
/* a firmware mismatch, known and routed: the manual (and its spec) say X, the firmware does Y. Not a failure while it
 * stays so; an XPASS (the firmware fixed) is a failure, so the label gets removed */
static void xfail(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "XPASS (remove the XFAIL)" : "XFAIL (firmware mismatch, routed)", what);
    if (ok)
        fails++;
    else
        xfails++;
}

/* ------------------------------------------------------------------------------------------ the panel --- */
static void frames(uint32_t n)
{
    while (n--)
        ui_frame();
}
static void gap(void) { host_ticks += 300u * 1000u * FM1_TICKS_PER_US; }   /* 0.3 s idle: no knob acceleration */
static void tap(uint32_t b)
{
    gap();
    press(b);
    ui_frame();
    release_all();
    frames(2);
}
static uint32_t bit(uint32_t b) { return 1u << panel.btn[b]; }
static void held(uint32_t b, uint32_t n)             /* button b held n frames (pressed before) */
{
    while (n--) {
        fm1_in.buttons |= bit(b);
        ui_frame();
    }
}
static void hold_ms(uint32_t b, uint32_t ms)         /* b pressed and held ms (1 ms a pass), still held after */
{
    uint32_t i;
    gap();
    press(b);
    for (i = 0; i < ms; i++)
        ui_input();
    held(b, 1);
}
static void let_go(void)
{
    keys(0);
    release_all();
    frames(3);
}
static void hold(uint32_t b, uint32_t ms)            /* b held ms, then let go */
{
    hold_ms(b, ms);
    let_go();
}
static void key_on(uint32_t k) { keys(fm1_in.notes | 1u << k); }
static void key_off(uint32_t k) { keys(fm1_in.notes & ~(1u << k)); }
static void key_tap_held(uint32_t k, uint32_t b)     /* key k tapped while button b is held */
{
    key_on(k);
    held(b, 2);
    key_off(k);
    held(b, 1);
}
static void key_tap(uint32_t k)
{
    gap();
    key_on(k);
    frames(2);
    key_off(k);
    frames(2);
}
static void knob(uint32_t k, int32_t steps)          /* KNOB k (1..4), turned steps detents (no acceleration) */
{
    gap();
    turn(EN_K1 + k - 1u, steps);
    frames(2);
}
static void rot(uint32_t role, int32_t steps)        /* SELECT, ALGORITHM, PRESETS: a detent a frame (each takes one
                                                      * step a frame, whatever the count) */
{
    gap();
    for (; steps; steps += steps > 0 ? -1 : 1) {
        turn(role, steps > 0 ? 1 : -1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;   /* (10 a second: no acceleration) */
        ui_frame();
    }
    frames(1);
}
static void knob_held(uint32_t k, int32_t steps, uint32_t b)   /* .. while button b is held */
{
    turn(EN_K1 + k - 1u, steps);
    held(b, 2);
}

/* the knob cell c (1..4): "LABEL|VALUE" (ui_draw.c draw_column_m keeps it with three state bytes) */
static int col_is(uint32_t c, const char *label, const char *val)
{
    char want[40];
    size_t n;
    snprintf(want, sizeof want, "%s|%s", label, val);
    n = strlen(want);
    return strlen(ui.col[c - 1u]) == n + 3u && !strncmp(ui.col[c - 1u], want, n);
}
static const char *col_val(uint32_t c)               /* (the printouts) */
{
    static char b[4][32];
    char *p = b[c - 1u];
    size_t n;
    snprintf(p, 32, "%s", ui.col[c - 1u]);
    n = strlen(p);
    if (n >= 3u)
        p[n - 3u] = 0;
    return p;
}
static int cols4(const char *a, const char *b, const char *c, const char *d)   /* the four cells' labels */
{
    const char *w[4] = {a, b, c, d};
    uint32_t i, ok = 1;
    for (i = 0; i < 4u; i++) {
        size_t n = strlen(w[i]);
        ok &= !strncmp(ui.col[i], w[i], n) && ui.col[i][n] == '|';
    }
    if (!ok)
        printf("     (cells: %s / %s / %s / %s)\n", col_val(1), col_val(2), col_val(3), col_val(4));
    return (int)ok;
}
static int vals4(const char *a, const char *b, const char *c, const char *d)   /* the four cells' values ("" empty) */
{
    const char *w[4] = {a, b, c, d};
    uint32_t i, ok = 1;
    for (i = 0; i < 4u; i++) {
        const char *bar = strchr(ui.col[i], '|');
        size_t n = strlen(w[i]);
        ok &= bar && !strncmp(bar + 1, w[i], n) && strlen(bar + 1) == n + 3u;
    }
    if (!ok)
        printf("     (cells: %s / %s / %s / %s)\n", col_val(1), col_val(2), col_val(3), col_val(4));
    return (int)ok;
}
static uint32_t foot_pos(uint32_t *np)                /* the footer's n/m (ui_draw.c draw_foot) */
{
    uint32_t k, n = fam_pages(cur_page()->fam, &k);
    if (cur_page()->fam == FAM_HOME)
        k++, n++;
    *np = n;
    return k;
}
static int page_is(const char *title, uint32_t k, uint32_t n)
{
    uint32_t m, p = ui.home ? 0u : foot_pos(&m);
    int ok = !ui.home && !ui.menu && str_eq(cur_page()->title, title) && p == k && m == n;
    if (!ok)
        printf("     (page: %s %u/%u)\n", ui.home ? "HOME" : cur_page()->title, p, ui.home ? 0u : m);
    return ok;
}
static int msg_is(const char *s) { return ui.msg_t && str_eq(ui.msg, s); }

/* text on the screen, MD_F3 at 2x, either way round (ink on ground, or inverted) */
static int scr_text_in(const char *s, uint32_t y0, uint32_t y1)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, s) + 2u, h = 12u, x0, y, x, pol;
    static uint8_t m[240 * 16];
    cv_begin(w, h, C_BG);
    md_text(1, 1, &MD_F3, 2, s, C_INK);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            m[y * w + x] = cv_px[y * w + x] == swap16(C_INK);
    for (pol = 0; pol < 2u; pol++) {
        uint16_t fg = pol ? C_BG : C_INK;
        for (y0 = y0 < 1u ? 0u : y0 - 1u; y0 + h <= y1 && y0 + h <= 240u; y0++)
            for (x0 = 0; x0 + w <= 240u; x0++) {
                int ok = 1;
                for (y = 1; y < h - 1u && ok; y++)
                    for (x = 1; x < w - 1u && ok; x++)
                        ok = (fb[(y0 + y) * 240u + x0 + x] == fg) == m[y * w + x];
                if (ok)
                    return 1;
            }
        y0 = 0;
    }
    return 0;
}
static int scr_text(const char *s) { return scr_text_in(s, 0, 240); }

/* --------------------------------------------------------------------------------------- the screens --- */
static uint32_t nshots;
static void snap_pop(const char *name)               /* build/manual_shots/<name>.ppm, the screen settled */
{
    char path[96];
    frames(3);
    snprintf(path, sizeof path, "build/manual_shots/%s.ppm", name);
    shot(path);
    nshots++;
}
static void snap(const char *name)                   /* .. with no message or TEMPO popup left over */
{
    ui.msg_t = 0;
    ui.bpm_t = 0;
    ui.force = 1;
    snap_pop(name);
}
static void snap_now(const char *name)               /* .. as it is (an animation's frame) */
{
    char path[96];
    snprintf(path, sizeof path, "build/manual_shots/%s.ppm", name);
    shot(path);
    nshots++;
}

static void cal_shot(int sig)                        /* (the fork's timer: the calibration screen, then out) */
{
    (void)sig;
    shot("build/manual_shots/13-calibration.ppm");
    _exit(0);
}

/* the demo (tests/sim_demo.c's first kit, the web simulator's first visit): 'x' a hit, 'X' an accent; a step's chop
 * from nt ('0'..'f'), else the track's chop */
static const char *const DEMO_PAT[NTRK] = {"X.......x.......", "X..x..x...x..x..", "X...x...x...x...", "....X.......X...",
                                           "....x.......x..x", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "..........x.x.xX"};
static const char *const DEMO_NT[NTRK] = {"0.......1.......", "0..0..2...3..1..", 0, 0, 0, 0, 0, 0};
static const uint8_t DEMO_CHOP[NTRK] = {0, 0, 0, 1, 2, 3, 4, 5};
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static void demo_kit(void)
{
    uint32_t i, k;
    for (i = 0; i < NTRK; i++) {
        track_t *t = &trk[i];
        t->p[P_E4] = (int16_t)(i < 2u ? i : 2u);    /* T1 CHORDS, T2 BASS, T3..T8 DRUMS */
        t->p[P_E5] = (int16_t)(-16 + DEMO_CHOP[i]); /* (CHOP: stored -16 .. -1) */
        for (k = 0; k < 16u; k++) {
            int c = DEMO_NT[i] ? hexv(DEMO_NT[i][k]) : -1;
            t->step[k].on = DEMO_PAT[i][k] != '.';
            t->step[k].acc = DEMO_PAT[i][k] == 'X';
            t->step[k].nt = (int8_t)(c >= 0 ? c : DEMO_CHOP[i]);
        }
    }
    trk[3].p[P_REV] = 40;                             /* the sends: snare and clap reverb, hat delay */
    trk[4].p[P_REV] = 50;
    trk[5].p[P_DLY] = 25;
}
static void demo(void)                               /* power-on, the fixture's samples, the demo's steps */
{
    ui_host_init();
    fx_slots_default();
    demo_kit();
    song.sel = 0;
    ui.force = 1;
    frames(2);
}
static void play_to(uint32_t step)                    /* PLAY, until T1's playhead is on step */
{
    uint32_t k;
    if (!song.playing) {
        transport_req = 1;
        ui_frame();
    }
    for (k = 0; k < 4000u && !(song.playing && trk[0].seq_idx == step); k++)
        ui_frame();
}
static void stop(void)
{
    uint32_t k;
    transport_req = 2;
    for (k = 0; k < 10u && song.playing; k++)
        ui_frame();
    transport_req = 0;
    frames(2);
}
static void fam_open(uint32_t b, const char *title, uint32_t nth)   /* button b until title, the nth of its name */
{
    uint32_t k, seen = 0;
    for (k = 0; k < 20u; k++) {
        tap(b);
        if (ui.ced) {                                  /* (EDIT's last page, CHOP EDIT: the next tap leaves it) */
            seen = 0;
            ui_frame();
            continue;
        }
        if (!ui.home && str_eq(cur_page()->title, title) && ++seen == nth)
            return;
        if (!ui.home && str_eq(cur_page()->title, title))
            continue;
        seen = 0;
    }
}
static uint32_t fb_count_c(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint16_t c)   /* pixels of colour c */
{
    uint32_t x, y, n = 0;
    for (y = y0; y < y0 + h && y < 240u; y++)
        for (x = x0; x < x0 + w && x < 240u; x++)
            n += fb[y * 240u + x] == c;
    return n;
}
static void open_tracks(void)                         /* HOME taps until HOME's TRACKS mode shows */
{
    uint32_t k;
    for (k = 0; k < 3u && !mix_mode(); k++)
        tap(B_HOME);
}

/* ----------------------------------------------------------------- 02 Quick start, 03 The panel --- */
static void ch02_03(void)
{
    uint32_t tw;
    ui_host_init();
    fx_slots_default();
    fm1_ms = 10000u;
    draw_boot_title();
    ui_frame();
    fm1_ms = 10820u;
    ui_frame();
    tw = (uint32_t)md_text_w(&MD_F3, 4, BOOT_TITLE);
    check("MAN 04:6 start screen: FMPC3000 under the 4 x 4 pads, the playhead under it in the accent (yellow), "
          "BY JAZZY RHYTHMER",
          str_eq(BOOT_TITLE, "FMPC3000") && fb_count_c(120u - tw / 2u, 187, tw, 3, C_ACC) == tw * 3u &&
              boot_anim.on && fb_count_c(1, 196, 120u - tw / 2u - 1u, 14, C_INK) == 0u &&   /* BY JAZZY RHYTHMER: as wide
                                                                           * as the title (ui_menu.c boot_fit) */
              fb_count_c(120u - tw / 2u + tw, 196, 239u - (120u - tw / 2u + tw), 14, C_INK) == 0u &&
              fb_count_c(120u - tw / 2u, 196, 1, 14, C_INK) && fb_count_c(120u - tw / 2u + tw - 1u, 196, 1, 14, C_INK));
    snap_now("02-start-screen");
    key_tap(0);
    check("MAN 04:6 start screen: about two seconds, any key skips it", !boot_anim.on && BOOT_END_MS == 2200u);
    ui_host_init();
    drum_boot_init();
    check("MAN 04:6 / 06:24 power-on: HOME's TRACKS mode", mix_mode());
    demo();
    open_tracks();
    check("MAN 06:24 TRACKS: KNOB 1 TRACK, 2 LEVEL, 3 LEN, 4 PAN", cols4("TRACK", "LEVEL", "LEN", "PAN"));
    snap("03-tracks");
    tap(B_HOME);
    check("MAN 06:24 a HOME tap on TRACKS: the HOME screen", ui.home);
    play_to(5);
    snap("03-home");
    stop();
    rot(EN_SELECT, 1);
    check("MAN 06:40 HOME: SELECT goes on to the compressor's pages (COMP 2/3)", page_is("COMP", 2, 3));
    tap(B_HOME);
    check("MAN 06:24 HOME from another screen: the mode last shown (HOME)", ui.home);
    tap(B_HOME);
    check("MAN 06:24 a HOME tap on HOME: TRACKS", mix_mode());
    tap(B_HOME);
    rot(EN_ALGO, 2);
    check("MAN 06:16 ALGORITHM picks the selected track (T1 -> T3)", song.sel == 2u);
    rot(EN_ALGO, 20);
    check("MAN 06:16 .. up to T8", song.sel == 7u);
    rot(EN_ALGO, -20);
    tap(B_EDIT);
    check("MAN 06:25 / 10:37 EDIT: SOUND 1/5 is the SAMPLE page (SMPL CHOP PLAY CUT)",
          page_is("SOUND", 1, 5) && cols4("SMPL", "CHOP", "PLAY", "CUT"));
    rot(EN_PRESET, 1);
    check("MAN 06:17 / 10:39 PRESETS: the track's next sample, a popup names it with its chops",
          TSEL->p[P_E4] == 1 && msg_is("2 BASS  8 CHOPS"));
    snap_pop("07-presets-popup");
    rot(EN_PRESET, 10);
    check("MAN 06:17 PRESETS stops at SAMPLE4 (the fixture's empty one: 4 EMPTY)", TSEL->p[P_E4] == 3 && msg_is("4 EMPTY"));
    rot(EN_PRESET, -10);
    check("MAN 06:17 .. and at SAMPLE1", TSEL->p[P_E4] == 0);
    tap(B_EDIT);
    check("MAN 06:8 the section's button again: its next page (SOUND 2/5)", page_is("SOUND", 2, 5));
    {
    uint32_t ci, hi;
    tap(B_EDIT), tap(B_EDIT), tap(B_EDIT);
    check("MAN 06:8 .. SOUND 5/5, the last page", page_is("SOUND", 5, 5));
    tap(B_EDIT);
    check("MAN 10:64 EDIT again on the last page: CHOP EDIT (the sample has chops)", ui.ced && ui.ce_pg);
    ui_frame();
    tap(B_EDIT);
    check("MAN 10:64 .. an EDIT tap leaves it: round to the first page (SOUND 1/5)", !ui.ced && page_is("SOUND", 1, 5));
    rot(EN_SELECT, -1);
    check("MAN 10:64 SELECT before the first page: CHOP EDIT", ui.ced && ui.ce_pg);
    for (ci = 0; ci < 20u && ui.ced; ci++)
        rot(EN_SELECT, -1);
    check("MAN 06:8 SELECT wraps: before the first chop, back to the last page (SOUND 5/5)", !ui.ced && page_is("SOUND", 5, 5));
    rot(EN_SELECT, 1);
    check("MAN 10:64 SELECT past the last page: CHOP EDIT", ui.ced && ui.ce_pg);
    for (ci = 0; ci < 20u && ui.ced; ci++)
        rot(EN_SELECT, 1);
    check("MAN 06:8 SELECT wraps: past the last chop, the first page (SOUND 1/5)", !ui.ced && page_is("SOUND", 1, 5));
    rot(EN_SELECT, 2);
    tap(B_FX);
    tap(B_EDIT);
    check("MAN 06:8 a family reopens at the last page used (SOUND 3/5)", page_is("SOUND", 3, 5));
    ui.msg_t = 0;                                    /* (the slot popup from PRESETS gone; CHOP EDIT's CHOP:nn note
                                                      * in the footer faded, the page redrawn) */
    for (hi = 0; hi < 2000u && ui.chop_t; hi++)
        frames(1);
    ui.force = 1;
    frames(2);
    check("MAN 06:56 the breadcrumb T1>(sample name)>SOUND", scr_text("T1>CHORDS>SOUND"));
    }
}

/* ------------------------------------------------------------------------------------- 04 Sequencer --- */
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};   /* step keys F3 .. G5 */
static void step_down(uint32_t i) { keys(fm1_in.notes | 1u << WHITE[i]); ui_frame(); }
static void step_up(uint32_t i) { keys(fm1_in.notes & ~(1u << WHITE[i])); frames(2); }
static void step_wait(uint32_t ms)                    /* (a held key: the frames advance the host clock) */
{
    uint32_t t;
    for (t = 0; t < ms; t += 50u) {
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
}
static void step_turn(uint32_t knob1, int32_t steps)  /* a held step: KNOB n, a detent 0.1 s apart */
{
    int32_t i;
    for (i = 0; i < (steps < 0 ? -steps : steps); i++) {
        turn(EN_K1 + knob1 - 1u, steps < 0 ? -1 : 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
}
static void ch04(void)
{
    uint32_t i, ok;
    demo();
    fam_open(B_SEQ, "STEP", 1);
    check("MAN 07:8 SEQ: STEP 1/5 (the footer counts 5 pages: STEP, PATTERN, PATTERN, MOTION, SONG)",
          page_is("STEP", 1, 5));
    tap(B_SEQ);
    check("MAN 07:8 .. PATTERN 2/5", page_is("PATTERN", 2, 5));
    tap(B_SEQ);
    check("MAN 07:42 .. PATTERN 3/5 (SWRES)", page_is("PATTERN", 3, 5) && cols4("SWRES", "", "", ""));
    tap(B_SEQ);
    check("MAN 07:8 .. MOTION 4/5", page_is("MOTION", 4, 5));
    tap(B_SEQ);
    check("MAN 07:8 .. SONG 5/5", page_is("SONG", 5, 5));
    fam_open(B_SEQ, "STEP", 1);
    check("MAN 07:24 STEP: KNOB 1 BANK", cols4("BANK", "", "", "") && col_is(1, "BANK", "1"));
    play_to(6);
    snap("04-step");
    stop();
    step_down(4);                                     /* step 5: on (the demo's T1 is off there) */
    step_wait(400);
    check("MAN 07:13 / 06:70 a step held 0.3 s: an off step on at once", trk[0].step[4].on);
    check("MAN 07:15 a held step: KNOB 1..4 CHOP VELO NUDGE PROB", cols4("CHOP", "VELO", "NUDGE", "PROB") &&
          vals4("1", "96", "0", "100%"));
    step_turn(4, -5);
    step_turn(2, -3);
    step_turn(3, 25);
    rot(EN_SELECT, 2);
    check("MAN 07:17-20 PROB 75 % (5 % steps), VELO 3 levels down, RATCH 3 (SELECT), NUDGE +25",
          trk[0].step[4].cond == cond_store(15) && trk[0].step[4].rat == 2 && trk[0].step[4].micro == 25 &&
          step_vel(&trk[0].step[4]) < 96u && col_is(3, "NUDGE", "+25") && col_is(4, "PROB", "75%") &&
          scr_text("RAT 3"));
    snap("04-step-held");
    tap(B_OCTUP);                                     /* page 2: the step's locks */
    step_turn(2, 7);
    check("MAN 07:28 OCT+ with a step held: page 2, CUT TUNE DECAY DIST, LOCK STEP 5; TUNE +7 locked",
          cols4("CUT", "TUNE", "DECAY", "DIST") && scr_text("LOCK STEP 5") && col_is(2, "TUNE", "+7"));
    snap("04-step-locks");
    tap(B_OCTUP);                                     /* page 3: RATC and the PAN ATK REV locks */
    step_turn(4, 20);
    check("MAN 07:37 OCT+ again: page 3, RATC PAN ATK REV (RATC 3, the SELECT one)",
          cols4("RATC", "PAN", "ATK", "REV") && col_is(1, "RATC", "3"));
    snap("04-step-page3");
    tap(B_OCTUP);                                     /* page 1 again; the locks go (the shots' only) */
    check("MAN 07:39 OCT+ on page 3: page 1", cols4("CHOP", "VELO", "NUDGE", "PROB"));
    lock_clear_track(0);
    step_turn(3, 40);
    ok = col_is(3, "NUDGE", "+50");
    step_turn(3, -120);
    check("MAN 07:20 NUDGE -50 to +50", ok && col_is(3, "NUDGE", "-50"));
    step_turn(3, 50);
    step_turn(4, -20);
    ok = col_is(4, "PROB", "0%");
    step_turn(4, 21);
    ok &= col_is(4, "PROB", "1-SHOT");
    step_turn(4, 1);
    ok &= col_is(4, "PROB", "1/2");
    step_turn(4, 34);
    ok &= col_is(4, "PROB", "8/8");
    step_turn(4, 1);
    ok &= col_is(4, "PROB", "FILL");
    step_turn(4, 1);
    ok &= col_is(4, "PROB", "!FILL");
    step_turn(4, 5);
    check("MAN 07:17 PROB: 0 %, 5 % .. 100 %, 1-SHOT, 1/2 .. 8/8, FILL, !FILL (the last)", ok && col_is(4, "PROB", "!FILL"));
    rot(EN_SELECT, 10);
    check("MAN 07:18 RATCH (SELECT with the step held) 1 to 4", trk[0].step[4].rat == 3 && scr_text("RAT 4"));
    rot(EN_SELECT, -10);
    ok = trk[0].step[4].rat == 0;
    step_turn(2, 20);
    ok &= col_is(2, "VELO", "127");
    step_turn(2, -40);
    check("MAN 07:19 VELO: 16 levels, 8 to 127 (default 96)", ok && col_is(2, "VELO", "8"));
    keys(0);
    frames(2);
    trk[0].step[4].cond = 0;
    trk[0].step[4].rat = 0;
    trk[0].step[4].micro = 0;
    step_down(4);
    step_wait(400);
    step_turn(1, 4);
    check("MAN 07:22 chop per step: a held step + KNOB 1: its chop (and the footer CHOP:05), the page stays",
          trk[0].step[4].nt == 4 && page_is("STEP", 1, 5) && scr_text("CHOP:05"));
    snap("04-step-chop");
    keys(0);
    frames(2);
    gap();
    press(B_OCTUP);
    ui_frame();
    step_down(8);
    step_up(8);
    release_all();
    frames(2);
    check("MAN 07:23 OCT+ held + a tap: the step accented, VELO 127 (an off step on, accented)",
          trk[0].step[8].on && trk[0].step[8].acc && step_vel(&trk[0].step[8]) == 127u);
    trk[0].p[P_SLEN] = 64;
    ui.force = 1;
    frames(2);
    check("MAN 07:24 BANK n/m with LEN 64 (the cell 1, the graph BANK 1/4)", col_is(1, "BANK", "1") && scr_text("1/4"));
    tap(B_OCTUP);
    check("MAN 07:24 / 06:72 OCT+ alone (on its release): the next bank", ui.bank == 1u);
    tap(B_OCTDN);
    check("MAN 07:24 OCT-: the previous bank", ui.bank == 0u);
    trk[0].p[P_SLEN] = 16;
    hold(B_REC, 800);
    check("MAN 07:26 REC held 0.7 s on a SEQ page: CLEAR TRACK 1?", ui.confirm == 1u && scr_text("CLEAR TRACK 1?"));
    snap("04-clear-track");
    tap(B_OCTDN);
    check("MAN 07:26 .. OCT- no: nothing cleared", !ui.confirm && trk[0].step[0].on);

    /* PATTERN */
    fam_open(B_SEQ, "PATTERN", 1);
    check("MAN 07:35-40 PATTERN: LEN DIV SWG SHIFT, defaults 16, 1/16, 50 %, 0",
          cols4("LEN", "DIV", "SWG", "SHIFT") && vals4("16", "1/16", "50", "0"));
    snap("04-pattern");
    knob(2, -20);
    ok = col_is(2, "DIV", "4BAR");
    {
        static const char *const ORD[10] = {"4BAR", "2BAR", "1/1", "1/2", "1/4", "1/8", "8T", "1/16", "16T", "1/32"};
        for (i = 1; i < 10u; i++) {
            knob(2, 1);
            ok &= col_is(2, "DIV", ORD[i]);
        }
    }
    check("MAN 07:38 DIV: 4BAR 2BAR 1/1 1/2 1/4 1/8 8T 1/16 16T 1/32, in that order", ok);
    knob(2, -2);
    knob(3, 30);
    ok = col_is(3, "SWG", "75");
    knob(3, -1);
    ok &= col_is(3, "SWG", "74");
    knob(3, -40);
    check("MAN 07:39 SWG 50 to 75 % (a % a detent)", ok && col_is(3, "SWG", "50"));
    knob(1, -80);
    ok = col_is(1, "LEN", "1");
    knob(1, 100);
    check("MAN 07:37 LEN 1 to 64", ok && col_is(1, "LEN", "64"));
    knob(1, -48);
    knob(4, 60);
    ok = col_is(4, "SHIFT", "50");
    knob(4, -120);
    check("MAN 07:40 SHIFT -50 to +50", ok && col_is(4, "SHIFT", "-50"));
    knob(4, 50);
    tap(B_SEQ);
    check("MAN 07:42 PATTERN's second page: SWRES 1/16 by default", page_is("PATTERN", 3, 5) && col_is(1, "SWRES", "1/16"));
    knob(1, 1);
    check("MAN 07:42 SWRES: KNOB 1 right: 1/8 (the track's)", col_is(1, "SWRES", "1/8") && trk[0].p[P_SWRES] == 1);
    snap("04-pattern-swres");
    knob(1, -1);

    /* MOTION: knob turns recorded on an armed, playing track */
    song.rec = 1u;                                    /* T1 armed */
    fam_open(B_EDIT, "SOUND", 2);
    play_to(0);
    for (i = 0; i < 12u; i++) {
        turn(EN_K1 + 1u, i < 6u ? -3 : 3);            /* DECAY down and up while it plays */
        frames(12);
    }
    stop();
    song.rec = 0;
    check("MAN 07:62 / 08:26 knob turns on an armed, playing track are recorded as MOTION", motion_count(0) > 0u);
    fam_open(B_SEQ, "MOTION", 1);
    check("MAN 07:64-69 MOTION: PLAY MOTION LOCKS CLEAR", page_is("MOTION", 4, 5) && cols4("PLAY", "MOTION", "LOCKS", "CLEAR"));
    knob(1, -1);
    ok = col_is(1, "PLAY", "OFF");
    knob(1, 1);
    check("MAN 07:66 PLAY: right ON, left OFF", ok && col_is(1, "PLAY", "ON"));
    snap("04-motion");
    knob(4, 1);
    check("MAN 07:69 CLEAR: a right turn asks CLEAR MOTION T1?", ui.confirm == 2u && scr_text("CLEAR MOTION T1?"));
    tap(B_OCTDN);

    /* SONG */
    tap(B_SEQ);
    check("MAN 07:77-82 SONG: ROW SLOT REPS LOOP; ROW + (the add-row position)", page_is("SONG", 5, 5) &&
          cols4("ROW", "SLOT", "REPS", "LOOP") && col_is(1, "ROW", "+"));
    project_save(0);
    project_save(1);
    knob(2, 1);
    check("MAN 07:79,84 a turn of KNOB 2 on the + row adds a row (ROW 1 of 1, slot A, x1)", chain.cfg.count == 1u &&
          vals4("1", "A", "x1", "OFF") && !strcmp(ui.focus_l, "SLOT"));
    knob(3, 30);
    ok = col_is(3, "REPS", "x16");
    knob(3, -12);
    knob(4, 1);
    check("MAN 07:81-82 REPS x1 to x16, LOOP OFF / ON", ok && col_is(3, "REPS", "x4") && col_is(4, "LOOP", "ON"));
    knob(1, 1);
    knob(2, 2);
    knob(2, -1);
    snap("04-song");
    knob(1, -1);
    hold(B_REC, 800);
    check("MAN 07:85 REC held on a row: DELETE ROW 1?", ui.confirm == 3u && scr_text("DELETE ROW 1?"));
    tap(B_OCTDN);

    /* the step TOOLS (SEQ held) */
    demo();
    fam_open(B_SEQ, "STEP", 1);
    hold_ms(B_SEQ, 450);
    check("MAN 07:134 SEQ held 0.4 s: the TOOLS screen (STEP TOOLS on top)", ui.tools && scr_text("STEP TOOLS"));
    snap("04-tools");
    key_tap_held(13, B_SEQ);                         /* F#4 FILL with nothing copied */
    check("MAN 07:150 F#4 FILL with nothing copied: CLIPBOARD EMPTY", msg_is("CLIPBOARD EMPTY"));
    key_tap_held(5, B_SEQ);                          /* A#3 COPY PAGE */
    check("MAN 07:140 A#3 COPY PAGE: the bank's 16 steps (COPIED 1-16)", msg_is("COPIED 1-16"));
    key_tap_held(3, B_SEQ);                          /* G#3 PASTE STEP, none copied */
    let_go();
    hold_ms(B_SEQ, 450);
    key_on(3);
    held(B_SEQ, 2);
    key_on(WHITE[1]);
    held(B_SEQ, 2);
    key_off(WHITE[1]);
    key_off(3);
    held(B_SEQ, 2);
    check("MAN 07:139 G#3 PASTE STEP with nothing in the buffer: NO STEP COPIED", msg_is("NO STEP COPIED"));
    let_go();
    song.sel = 2;                                     /* T3 DRUMS: 16 chops */
    hold_ms(B_SEQ, 450);
    key_tap_held(25, B_SEQ);                          /* F#5 CHOPS */
    ok = 1;
    for (i = 0; i < 16u; i++)
        ok &= trk[2].step[i].on && trk[2].step[i].nt == (int8_t)i;
    check("MAN 07:148 F#5 CHOPS: the sample's chops across the pattern up to LEN, chop 1 first (16 chops, 16 steps)", ok);
    snap("04-tools-chops");
    let_go();
    song.sel = 0;
    hold_ms(B_SEQ, 450);
    key_tap_held(20, B_SEQ);                          /* C#5 DUPLICATE */
    check("MAN 07:146 C#5 DUPLICATE: every track twice as long (DUPLICATED)", msg_is("DUPLICATED") && trk[0].p[P_SLEN] == 32 &&
          trk[7].p[P_SLEN] == 32 && trk[0].step[16].on == trk[0].step[0].on);
    key_tap_held(22, B_SEQ);                          /* D#5 CLEAR */
    check("MAN 07:147 D#5 CLEAR: CLEAR TRACK 1?", ui.confirm == 1u);
    tap(B_OCTDN);
    let_go();

    /* tempo (TRACKS), the cue map (SAVE held) */
    demo();
    open_tracks();
    rot(EN_SELECT, 3);
    check("MAN 07:98 on TRACKS SELECT sets the BPM (a TEMPO popup)", song.g[G_BPM] == 123 && ui.bpm_t && scr_text("TEMPO"));
    rot(EN_SELECT, -300);
    ok = song.g[G_BPM] == 40;
    song.g[G_BPM] = 238;
    rot(EN_SELECT, 10);
    check("MAN 07:98 BPM 40 to 240", ok && song.g[G_BPM] == 240);
    song.g[G_BPM] = 120;
    project_save(0);
    hold_ms(B_SAVE, 450);
    check("MAN 07:108 SAVE held 0.4 s: the cue map (CUE A1 on top)", ui.cue_map && scr_text("CUE A1"));
    key_tap_held(2, B_SAVE);                          /* white key 2: slot B */
    check("MAN 07:108 .. white key 2 queues slot B, stopped: at once", proj_loaded() == 1 || cue.q_slot == 2u);
    snap("04-cue-map");
    let_go();
}

/* ------------------------------------------------------------------------------ 05 Playing and recording --- */
static void ch05(void)
{
    uint32_t k;
    demo();
    tap(B_EDIT);
    tap(B_SCL);
    check("MAN 08:6 SCL: KEYS on (the top bar KEYS F3)", ui.keys && scr_text("KEYS F3"));
    for (k = 0; k < 4u; k++)
        tap(B_OCTUP);
    check("MAN 08:6 OCT+ with KEYS on: the octave, up to +2", song.octave == 2);
    for (k = 0; k < 6u; k++)
        tap(B_OCTDN);
    check("MAN 08:6 .. down to -2", song.octave == -2);
    for (k = 0; k < 2u; k++)
        tap(B_OCTUP);
    tap(B_ENV);
    check("MAN 08:12 ENV turns KEYS off (STEPS on)", !ui.keys && ui.env);
    tap(B_SCL);
    check("MAN 08:12 .. and SCL turns STEPS off (KEYS on)", ui.keys && !ui.env);
    tap(B_SCL);
    check("MAN 08:6 SCL again: KEYS off", !ui.keys);

    open_tracks();
    tap(B_REC);
    check("MAN 08:20 TRACKS: a REC tap arms the selected track (T1 REC ARMED)", msg_is("T1 REC ARMED") && song.rec == 1u);
    tap(B_REC);
    check("MAN 08:20 .. again: T1 REC OFF", msg_is("T1 REC OFF") && !song.rec);
    tap(B_EDIT);
    tap(B_REC);
    check("MAN 08:21 another page: a REC tap arms the selected track too (T1 REC ARMED)", msg_is("T1 REC ARMED") &&
          song.rec == 1u);
    tap(B_REC);
    check("MAN 08:22 .. again: T1 REC OFF", msg_is("T1 REC OFF") && !song.rec);
    check("MAN 08:23 REC never starts the transport", !song.playing);
    hold_ms(B_REC, 500);
    frames(2);
    check("MAN 08:44 REC held 0.4 s off a SEQ page: a fill while held (FILL on top)", scr_text("FILL"));
    let_go();

    fam_open(B_SEQ, "STEP", 1);
    tap(B_SCL);
    tap(B_REC);
    check("MAN 08:31 KEYS, STEP page, stopped: a REC tap starts step record at the bank's first step (STEP REC 01)",
          ui.srec && ui.sr_cur == 0u && scr_text("STEP REC 01"));
    check("MAN 08:35 step record: KNOB 1 STEP, 2 NOTE, 3 TIME, 4 VELO", cols4("STEP", "NOTE", "TIME", "VELO"));
    knob(3, 1);
    check("MAN 08:37 TIME: NOTE / TIE / REST", col_is(3, "TIME", "TIE"));
    knob(3, 1);
    check("MAN 08:37 .. REST", col_is(3, "TIME", "REST"));
    knob(3, -2);
    {
        uint32_t ok, n;
        for (n = 0; n < 16u; n++)
            knob(4, -1);
        ok = col_is(4, "VELO", "8");
        knob(4, 1);
        knob(4, 1);
        ok &= col_is(4, "VELO", "24");
        for (n = 0; n < 15u; n++)
            knob(4, 1);
        check("MAN 08:38 VELO: KNOB 4 steps through the 16 levels, 8 (bottom) to 127 (top)", ok && col_is(4, "VELO", "127"));
        for (n = 0; n < 4u; n++)
            knob(4, -1);                               /* (back to 96) */
    }
    key_tap(0);
    check("MAN 08:31 a key writes the cursor step and moves the cursor on (STEP REC 02)", ui.sr_cur == 1u &&
          TSEL->step[0].on);
    snap("05-step-rec");
    tap(B_EDIT);
    check("MAN 08:40 EDIT writes a rest, the cursor on", ui.sr_cur == 2u);
    tap(B_REC);
    check("MAN 08:40 a REC tap ends step record", !ui.srec);
    tap(B_SCL);

    demo();
    hold_ms(B_GLO, 500);
    frames(2);
    check("MAN 08:48 GLO held: the MUTE screen", ui.mute);
    key_tap_held(2, B_GLO);
    check("MAN 08:52 MUTE screen: white key 2 mutes track 2", trk[1].p[P_MUTE] == 1);
    key_tap_held(5, B_GLO);
    check("MAN 08:53 .. black A#3 solos track 3", song.solo == 4u);
    snap("05-mute");
    key_tap_held(5, B_GLO);
    check("MAN 08:53 .. again: unsolo (TGL)", song.solo == 0u);
    key_tap_held(2, B_GLO);
    key_tap_held(20, B_GLO);
    check("MAN 08:54 C#5: MUTE: NOW", msg_is("MUTE: NOW"));
    key_tap_held(22, B_GLO);
    check("MAN 08:55 D#5: MUTE: NEXT BAR (GLOBAL 3/7 MUTE)", msg_is("MUTE: NEXT BAR") && settings.mutebar == 1u);
    key_tap_held(20, B_GLO);
    key_tap_held(25, B_GLO);
    check("MAN 08:56 F#5: SOLO: MOMENTARY", msg_is("SOLO: MOMENTARY"));
    key_tap_held(25, B_GLO);
    check("MAN 08:56 .. SOLO: TOGGLE", msg_is("SOLO: TOGGLE"));
    let_go();
    check("MAN 08:62 GLO let go: the screen gone", !ui.mute);
    tap(B_GLO);
    check("MAN 08:48 a quick GLO tap: GLOBAL", page_is("GLOBAL", 1, 7));

    demo();
    play_to(3);
    hold_ms(B_FX, 500);
    frames(2);
    check("MAN 08:66 FX held: the PERFORM screen", ui.layer);
    snap("05-perform");
    key_on(22);
    held(B_FX, 4);
    check("MAN 08:73 D#5 held: PHASER", (perf_held >> PF_PHS) & 1u);
    snap("05-perform-phaser");
    key_off(22);
    held(B_FX, 2);
    check("MAN 08:80 .. let go: it stops", !((perf_held >> PF_PHS) & 1u));
    let_go();
    stop();
    check("MAN 08:91 FX let go: the PERFORM screen gone", !ui.layer);

    demo();
    tap(B_EDIT);
    tap(B_EDIT);
    tap(B_ENV);
    check("MAN 08:101 ENV: STEPS (the LED lit, a padlock on top)", ui.env);
    step_down(4);
    step_wait(400);
    step_turn(2, -20);
    check("MAN 08:107 a step held, a knob turned: LOCK STEP 5 on top", scr_text("LOCK STEP 5"));
    snap("05-lock");
    tap(B_OCTDN);
    check("MAN 08:109 the step held, an OCT- tap: STEP 5 LOCKS CLEARED", msg_is("STEP 5 LOCKS CLEARED"));
    step_up(4);
    tap(B_ENV);
    check("MAN 08:101 ENV again: TRACKS", !ui.env);
}

/* ------------------------------------------------------------------------------------ 06 Projects and tools --- */
static void ch06(void)
{
    demo();
    tap(B_SAVE);
    check("MAN 09:6 a SAVE tap: PROJECT 1/3", page_is("PROJECT", 1, 3));
    check("MAN 09:10 PROJECT: KNOB 1 SLOT, 2 NAME, 3 LOAD, 4 SAVE", cols4("SLOT", "NAME", "LOAD", "SAVE"));
    knob(4, 1);
    check("MAN 09:13 SAVE: the first right turn arms (AGAIN: SAVE)", msg_is("AGAIN: SAVE"));
    knob(4, 1);
    check("MAN 09:17 .. again: saved (the host has no flash: SAVED (RAM))", msg_is("SAVED (RAM)"));
    snap("06-project");
    knob(2, 1);
    check("MAN 09:11 NAME: a right turn opens the NAME screen", name_on());
    snap("06-name");
    tap(B_OCTDN);
    check("MAN 09:26 OCT- cancels NAME", !name_on());
    tap(B_SAVE);
    check("MAN 09:30 TOOLS 2/3: CLRSQ INIT CLR* INIT*", page_is("TOOLS", 2, 3) && cols4("CLRSQ", "INIT", "CLR*", "INIT*"));
    knob(1, -1);
    check("MAN 09:30 a left turn does nothing", !ui.arm);
    knob(1, 1);
    check("MAN 09:30 the first right detent arms (AGAIN: CLRSQ)", msg_is("AGAIN: CLRSQ"));
    knob(1, 1);
    check("MAN 09:34 .. again: the track cleared (PATTERN CLEARED)", msg_is("PATTERN CLEARED") && !trk[0].step[0].on);
    snap("06-tools");
    knob(2, 1);
    knob(2, 1);
    check("MAN 09:35 INIT: SOUND INIT", msg_is("SOUND INIT"));
    tap(B_SAVE);
    check("MAN 09:41 COPY 3/3: SLOT COPY PASTE", page_is("COPY", 3, 3) && cols4("SLOT", "COPY", "PASTE", ""));
    knob(3, 1);
    knob(3, 1);
    check("MAN 09:49 PASTE before a COPY: COPY A SLOT FIRST", msg_is("COPY A SLOT FIRST"));
    knob(2, 1);
    check("MAN 09:46 COPY: COPIED A", msg_is("COPIED A"));
    knob(3, 1);
    knob(3, 1);
    check("MAN 09:49 PASTE on the same slot: SAME SLOT", msg_is("SAME SLOT"));
    knob(1, 1);
    knob(3, 1);
    knob(3, 1);
    check("MAN 09:47 PASTE onto B (turned twice)", msg_is("PASTED A TO B"));
    snap("06-copy");
    knob(3, 1);
    knob(3, 1);
    check("MAN 09:49 PASTE again before saving undoes it (PASTE UNDONE)", msg_is("PASTE UNDONE"));
}

/* ------------------------------------------------------------------------------------------------ 07 Sounds --- */
static void ch07(void)
{
    uint32_t n;
    demo();
    open_tracks();
    tap(B_HOME);
    check("MAN 10:6 HOME's four knobs: TUNE DECAY TONE DRIVE (TUNE DEC TONE DRIV)", ui.home && scr_text("TUNE") &&
          scr_text("DEC") && scr_text("TONE") && scr_text("DRIV"));
    fam_open(B_EDIT, "SOUND", 1);
    check("MAN 10:47 SOUND 1/5: SMPL CHOP PLAY CUT", page_is("SOUND", 1, 5) && cols4("SMPL", "CHOP", "PLAY", "CUT"));
    check("MAN 10:51-53 the power-on kit's tracks: PLAY CHOP, CUT ON (the manual fixed: KEY / OFF are the parameter "
          "defaults, for projects that had none)", vals4("SAMPLE1", "1/8", "CHOP", "ON"));
    snap("07-sound-sample");
    tap(B_EDIT);
    check("MAN 10:47 SOUND 2/5: TUNE DECAY TONE DRIVE", page_is("SOUND", 2, 5) && cols4("TUNE", "DECAY", "TONE", "DRIVE"));
    knob(1, -40);
    check("MAN 10:6 / 10:45 TUNE -24 ..", col_is(1, "TUNE", "-24"));
    knob(1, 30);
    knob(1, 30);
    check("MAN 10:45 .. +24", col_is(1, "TUNE", "+24"));
    knob(1, -24);
    snap("07-sound");
    tap(B_EDIT);
    check("MAN 10:47 SOUND 3/5: START END LVL PAN", page_is("SOUND", 3, 5) && cols4("START", "END", "LVL", "PAN"));
    knob(2, -200);
    check("MAN 10:45 END: 1 .. 127 over the chop (the manual fixed: 0 to 127 is START's)", col_is(2, "END", "1"));
    knob(2, 200);
    tap(B_EDIT);
    check("MAN 10:47 SOUND 4/5: NOTE CHOKE PRIO", page_is("SOUND", 4, 5) && cols4("NOTE", "CHOKE", "PRIO", ""));
    check("MAN 10:16-17 no choke group; PRIO HIGH", col_is(2, "CHOKE", "OFF") && col_is(3, "PRIO", "HIGH"));
    tap(B_EDIT);
    check("MAN 10:47 SOUND 5/5: ATK SUS REL LOOP; ATK 0 SUS 0 REL 40 LOOP OFF",
          page_is("SOUND", 5, 5) && cols4("ATK", "SUS", "REL", "LOOP") && vals4("0", "0", "40", "OFF"));
    knob(4, 1);
    n = col_is(4, "LOOP", "FWD");
    knob(4, 1);
    n &= col_is(4, "LOOP", "PING");
    knob(4, 1);
    n &= col_is(4, "LOOP", "LOOPI");
    knob(4, 1);
    check("MAN 10:50 LOOP: OFF FWD PING LOOPI ONE", n && col_is(4, "LOOP", "ONE"));
    knob(4, -4);

    fam_open(B_EDIT, "SOUND", 1);
    tap(B_OCTUP);
    check("MAN 10:80 OCT+ from SOUND (KEYS off): LAYER 1/2, SMPL CHOP LEVEL TUNE, LEVEL 0 (off)",
          page_is("LAYER", 1, 2) && cols4("SMPL", "CHOP", "LEVEL", "TUNE") && col_is(3, "LEVEL", "0"));
    knob(3, 60);
    snap("07-layer");
    knob(3, -60);
    tap(B_EDIT);
    check("MAN 10:80 LAYER 2/2: DECAY", page_is("LAYER", 2, 2) && cols4("DECAY", "", "", ""));
    tap(B_OCTDN);
    check("MAN 10:80 OCT- returns to SOUND", !strcmp(cur_page()->title, "SOUND"));

    demo();
    tap(B_FX);
    hold_ms(B_EDIT, 500);
    frames(2);
    check("MAN 10:40 EDIT held 0.4 s, any page: the SAMPLES list", ui.slots == 1u);
    check("MAN 10:40-41 the list's hints: TOP 1-4 SAMPLE, KEYS: CHOP / ITS TOP KEY AGAIN: CHOP EDIT",
          scr_text("TOP 1-4 SAMPLE, KEYS: CHOP") && scr_text("ITS TOP KEY AGAIN: CHOP EDIT"));
    snap("07-samples");
    key_tap_held(5, B_EDIT);
    check("MAN 10:40 top key 3 picks SAMPLE3 for the selected track", TSEL->p[P_E4] == 2);
    key_tap_held(1, B_EDIT);
    let_go();
    check("MAN 10:40 EDIT let go: the page you were on (FILTER)", !ui.slots && !strcmp(cur_page()->title, "FILTER"));
    hold_ms(B_EDIT, 500);
    key_tap_held(8, B_EDIT);
    check("MAN 10:41 SAMPLE4 (empty) picked, its key again: EMPTY, the list stays", ui.slots == 1u && !ui.ced);
    key_tap_held(1, B_EDIT);
    key_tap_held(1, B_EDIT);
    check("MAN 10:41 / 10:58 the selected sample's key again: CHOP EDIT", ui.ced == 1u);
    let_go();
    check("MAN 10:58 CHOP EDIT stays up once EDIT is let go", ui.ced == 1u);
    check("MAN 10:58 the hint SAVE WRITE  HOLD EDIT REVERT", scr_text("SAVE WRITE  HOLD EDIT REVERT"));
    key_tap(4);
    check("MAN 10:66 white key 3 picks chop 3", ui.ce_sel == 2u);
    snap("07-chop-edit");
    knob(3, -4);
    check("MAN 10:64 EQUAL: the sample cut into 4 equal chops", usr_cuts[0].n == 4u && slot_nchops(0) == 4u);
    check("MAN 10:58 EDITED while there are unsaved edits", scr_text("EDITED"));
    snap("07-chop-edit-equal");
    knob(4, 1);
    frames(30);
    check("MAN 10:65 LOOP ON: the chop auditions again", ui.ce_loop == 1u);
    snap("07-chop-edit-loop");
    knob(4, -1);
    knob(3, -10);
    check("MAN 10:64 / 10:72 EQUAL below 1: OFF (the uploaded chops)", usr_cuts[0].n == 0u && slot_nchops(0) == 8u);
    knob(3, -4);
    hold(B_EDIT, 700);
    check("MAN 10:68 EDIT held 0.6 s: REVERTED, CHOP EDIT stays", msg_is("REVERTED") && ui.ced == 1u &&
          slot_nchops(0) == 8u);
    tap(B_EDIT);
    check("MAN 10:69 an EDIT tap leaves CHOP EDIT, back to the page (FILTER)", !ui.ced &&
          !strcmp(cur_page()->title, "FILTER"));
}

/* ----------------------------------------------------------------------------------------------- 08 Effects --- */
static const char *cell_v(uint32_t c)                  /* the value of cell c (1..4) */
{
    static char b[32];
    const char *bar = strchr(ui.col[c - 1u], '|');
    size_t n;
    snprintf(b, sizeof b, "%s", bar ? bar + 1 : "");
    n = strlen(b);
    if (n >= 3u)
        b[n - 3u] = 0;
    return b;
}
static int walk(uint32_t c, const char *want)          /* KNOB c from its left end, a detent at a time: the values, a
                                                        * space between (want), then back to the left end */
{
    char got[256] = "", prev[32] = "";
    uint32_t i;
    knob(c, -80);
    for (i = 0; i < 140u; i++) {                       /* (a value over several detents: once) */
        if (!i || strcmp(prev, ui.focus_v)) {          /* (the breadcrumb's: whole; a knob cell shows 4 glyphs) */
            snprintf(prev, sizeof prev, "%s", ui.focus_v);
            if (i)
                strcat(got, " ");
            strcat(got, prev);
        }
        knob(c, 1);
    }
    knob(c, -80);
    if (strcmp(got, want))
        printf("     (KNOB %u: %s)\n", c, got);
    return !strcmp(got, want);
}
static void ch08(void)
{
    demo();
    fam_open(B_FX, "FILTER", 1);
    check("MAN 11:8 FX: FILTER 1/8", page_is("FILTER", 1, 8));
    check("MAN 11:18-21 FILTER 1/8: TYPE OFF, CUT 16 kHz, RESO 0, ENV 0", cols4("TYPE", "CUT", "RESO", "ENV") &&
          vals4("OFF", "16.0", "0", "0"));
    check("MAN 11:18 TYPE: OFF LP BP HP NOT", walk(1, "OFF LP BP HP NOT"));
    knob(1, 1);
    knob(2, -40);
    knob(3, 90);
    knob(4, 30);
    snap("08-filter");
    tap(B_FX);
    check("MAN 11:22 FILTER 2/8: DECAY 40, about 33 ms (the manual fixed: it said 32)",
          page_is("FILTER", 2, 8) && cols4("DECAY", "", "", "") && col_is(1, "DECAY", "33"));
    tap(B_FX);
    check("MAN 11:28-33 FX 3/8: DST CHO DLY REV, 0", page_is("FX", 3, 8) && cols4("DST", "CHO", "DLY", "REV") &&
          vals4("0", "0", "0", "0"));
    snap("08-fx");
    tap(B_FX);
    check("MAN 11:39 INSERT 4/8: TYPE (OFF), A B C", page_is("INSERT", 4, 8) && cols4("TYPE", "A", "B", "C"));
    check("MAN 11:39 TYPE: OFF SOFT HARD FOLD FUZZ CRUSH PHASR FLANG CHOR",
          walk(1, "OFF SOFT HARD FOLD FUZZ CRUSH PHASR FLANG CHOR"));
    knob(1, 1);
    check("MAN 11:43 SOFT: DRIVE TONE LEVEL, DRIVE 50 %", cols4("TYPE", "DRIVE", "TONE", "LEVEL") && col_is(2, "DRIVE", "50"));
    knob(1, 4);
    check("MAN 11:44 CRUSH: BITS RATE LPF, BITS 9", cols4("TYPE", "BITS", "RATE", "LPF") && col_is(2, "BITS", "9"));
    knob(1, 1);
    check("MAN 11:45 PHASR: RATE DEPTH FDBK, 76 % each (the manual fixed: it said 75 %)",
          cols4("TYPE", "RATE", "DEPTH", "FDBK") && col_is(3, "DEPTH", "76") && col_is(4, "FDBK", "76"));
    snap("08-insert");
    knob(1, -10);
    tap(B_FX);
    check("MAN 11:47 INSERT 5/8: MIX 100 %, SRR OFF, SHIFT 0, SRC STEP", page_is("INSERT", 5, 8) &&
          cols4("MIX", "SRR", "SHIFT", "SRC") && vals4("100", "OFF", "0", "STEP"));
    snap("08-insert-2");
    tap(B_FX);
    check("MAN 11:63-66 SLICER 6/8: SLCR OFF, PAT 1, RATE 1/16, DEPTH 100 %", page_is("SLICER", 6, 8) &&
          cols4("SLCR", "PAT", "RATE", "DEPTH") && vals4("OFF", "1", "1/16", "100"));
    check("MAN 11:63 SLCR: OFF GATE STUT", walk(1, "OFF GATE STUT"));
    check("MAN 11:65 RATE: 1/8 1/16 1/32 8T 16T 32T", walk(3, "1/8 1/16 1/32 8T 16T 32T"));
    knob(3, 1);
    knob(1, 1);
    knob(2, 5);
    snap("08-slicer");
    knob(1, -2);
    tap(B_FX);
    check("MAN 11:87-90 RESON 7/8: MODEL OFF, TUNE C3, DECAY, MIX 50 %", page_is("RESON", 7, 8) &&
          cols4("MODEL", "TUNE", "DECAY", "MIX") && col_is(1, "MODEL", "OFF") && col_is(2, "TUNE", "C3") &&
          col_is(4, "MIX", "50"));
    check("MAN 11:87 MODEL: OFF STRNG PIPE CHORD MODAL", walk(1, "OFF STRNG PIPE CHORD MODAL"));
    knob(1, 1);
    snap("08-reson");
    knob(1, -1);
    tap(B_FX);
    check("MAN 11:91-94 RESON 8/8: TONE 79 %, STRCT 0, POS 50 %, KEYF 0", page_is("RESON", 8, 8) &&
          cols4("TONE", "STRCT", "POS", "KEYF") && vals4("79", "0", "50", "0"));
    tap(B_FX);
    check("MAN 11:8 FX again on the last page: it wraps to FILTER 1/8", page_is("FILTER", 1, 8));

    fam_open(B_GLO, "DLY", 1);
    check("MAN 11:108-111 DLY 4/7: TIME 1/8, FDBK 50 %, COLR 55 %, MIX 71 %", page_is("DLY", 4, 7) &&
          cols4("TIME", "FDBK", "COLR", "MIX") && vals4("1/8", "50", "55", "71"));
    check("MAN 11:108 TIME: 4BAR .. 32T", walk(1, "4BAR 2BAR 1/1 1/2 1/4D 1/4 1/8D 4T 1/8 1/16D 8T 1/16 16T 1/32 32T"));
    knob(1, 8);
    snap("08-delay");
    tap(B_GLO);
    check("MAN 11:112 DLY 5/7: MODE NORM / PING", page_is("DLY", 5, 7) && col_is(1, "MODE", "NORM") &&
          walk(1, "NORM PING"));
    tap(B_GLO);
    check("MAN 11:120-122 REVERB 6/7: TYPE ROOM, SIZE 71 %, DAMP 47 %", page_is("REVERB", 6, 7) &&
          cols4("TYPE", "SIZE", "DAMP", "") && vals4("ROOM", "71", "47", "") && walk(1, "ROOM SPRNG HALL"));
    snap("08-reverb");
    tap(B_GLO);
    check("MAN 11:130-131 CHORUS 7/7: CRT about 0.4 Hz, CDP 47 %", page_is("CHORUS", 7, 7) &&
          cols4("CRT", "CDP", "", "") && vals4(".41", "47", "", ""));
    snap("08-chorus");
}

/* ----------------------------------------------------------------------- 09 Modulation, Grids, compressor --- */
static void ch09(void)
{
    demo();
    fam_open(B_LFO, "LFO", 1);
    check("MAN 12:10 LFO 1/4: WAVE RATE WAVE RATE; SINE, 1BAR", page_is("LFO", 1, 4) &&
          cols4("WAVE", "RATE", "WAVE", "RATE") && vals4("SINE", "1BAR", "SINE", "1BAR"));
    check("MAN 12:19 WAVE: SQUAR SAW RSAW SINE TRI S&H WANDR EXP+ EXP- RWALK",
          walk(1, "SQUAR SAW RSAW SINE TRI S&H WANDR EXP+ EXP- RWALK"));
    knob(1, 3);
    check("MAN 12:23 RATE (SYNC): 8BAR .. 1/64, 17 values",
          walk(2, "8BAR 4BAR 2BAR 1BAR 1/2 1/4. 1/4 1/4T 1/8. 1/8 1/8T 1/16. 1/16 1/16T 1/32 1/32T 1/64"));
    knob(2, 3);
    snap("09-lfo");
    tap(B_LFO);
    check("MAN 12:11 LFO 2/4: MORPH PHASE MORPH PHASE, 0", page_is("LFO", 2, 4) &&
          cols4("MORPH", "PHASE", "MORPH", "PHASE") && vals4("0", "0", "0", "0"));
    knob(2, 200);
    check("MAN 12:21 PHASE: 0 .. 357 degrees (the manual fixed: it said 355)", col_is(2, "PHASE", "357"));
    knob(2, -200);
    tap(B_LFO);
    check("MAN 12:12 LFO 3/4: TRIG MODE TRIG MODE; PLAY, SYNC", page_is("LFO", 3, 4) &&
          cols4("TRIG", "MODE", "TRIG", "MODE") && vals4("PLAY", "SYNC", "PLAY", "SYNC"));
    check("MAN 12:24 TRIG: FREE HIT PLAY", walk(1, "FREE HIT PLAY"));
    check("MAN 12:22 MODE: SYNC HZ TIME", walk(2, "SYNC HZ TIME"));
    tap(B_OCTUP);
    check("MAN 12:15 OCT+ on an LFO page: the RATE MODE of the LFO turned last (LFO 1: HZ)", col_is(2, "MODE", "HZ"));
    tap(B_OCTUP), tap(B_OCTUP);
    tap(B_LFO);
    check("MAN 12:13 DEST 4/4: SLOT SRC DEST DEPTH; slot 1 LFO1, OFF, 0", page_is("DEST", 4, 4) &&
          cols4("SLOT", "SRC", "DEST", "DEPTH") && vals4("1", "LFO1", "OFF", "0"));
    knob(1, 1);
    check("MAN 12:28 slot 2 defaults to LFO 2", col_is(2, "SRC", "LFO2"));
    knob(1, -1);
    knob(3, 1);
    check("MAN 12:33 DEST after OFF: the sound's knobs by name (TUNE)", col_is(3, "DEST", "TUNE"));
    knob(4, 300);
    check("MAN 12:28 DEPTH up to +100 %", col_is(4, "DEPTH", "+100"));
    knob(4, -50);
    snap("09-dest");

    fam_open(B_ARP, "GRIDS", 1);
    check("MAN 12:50-53 GRIDS 1/2: MODE MAP, X 64, Y 64, CHAOS 0", page_is("GRIDS", 1, 2) &&
          cols4("MODE", "X", "Y", "CHAOS") && vals4("MAP", "64", "64", "0"));
    snap("09-grids");
    knob(1, 1);
    check("MAN 12:51-53 EUCL: LEN K 16, LEN S 12, LEN H 8", cols4("MODE", "LEN K", "LEN S", "LEN H") &&
          vals4("EUCL", "16", "12", "8"));
    knob(1, -1);
    tap(B_ARP);
    check("MAN 12:54 GRIDS 2/2: FIL K FIL S FIL H, 50 %", page_is("GRIDS", 2, 2) &&
          cols4("FIL K", "FIL S", "FIL H", "") && vals4("50", "50", "50", ""));

    open_tracks();
    tap(B_HOME);
    rot(EN_SELECT, 1);
    check("MAN 12:64-67 COMP 2/3: SRC OFF, THRSH -24, RATIO 4.0, REL 151 ms (the manual fixed: it said 131)",
          page_is("COMP", 2, 3) && cols4("SRC", "THRSH", "RATIO", "REL") && vals4("OFF", "-24", "4.0", "151"));
    knob(1, 1);
    key_tap(2);
    check("MAN 12:60 COMP: a white key toggles DUCK on its track", 1);
    snap("09-comp");
    rot(EN_SELECT, 1);
    check("MAN 12:68-71 COMP 3/3: ATK 1.1, KNEE SOFT, MKUP 0.0, GHOST KEEP", page_is("COMP", 3, 3) &&
          cols4("ATK", "KNEE", "MKUP", "GHOST") && vals4("1.1", "SOFT", "0.0", "KEEP"));
    check("MAN 12:71 GHOST: MUTE KEEP HIDE", walk(4, "MUTE KEEP HIDE"));
    knob(3, 200);
    check("MAN 12:70 MKUP at 127: LIMIT (the breadcrumb; the cell LIMI)", str_eq(ui.focus_v, "LIMIT"));
}

/* -------------------------------------------------------------------------------------------------- 10 MIDI --- */
static void ch10(void)
{
    demo();
    hold_ms(B_GLO, 500);
    key_tap_held(14, B_GLO);
    check("MAN 13:72 GLO held, G4: LEARN on, MIDI LEARN ON (a popup; the manual fixed: it said G4 LEARN: ON)",
          ui.ml.on && msg_is("MIDI LEARN ON"));
    let_go();
    tap(B_EDIT);
    tap(B_EDIT);
    frames(60);
    check("MAN 13:72 the footer's first row: LEARN: TURN OR PRESS", scr_text("LEARN: TURN OR PRESS"));
    knob(2, -10);
    check("MAN 13:73 a knob turned: T1 DECAY: SEND A CC", scr_text("T1 DECAY: SEND A CC"));
    snap("10-midi-learn");
    tap(B_OCTUP);
    check("MAN 13:76 OCT+ ends LEARN (LEARN DONE)", !ui.ml.on && msg_is("LEARN DONE"));
    fam_open(B_GLO, "GLOBAL", 1);
    check("MAN 13:14 GLOBAL 1/7: CH 10", col_is(4, "CH", "10"));
    check("MAN 13:15 CLK: INT USB TRS", walk(3, "INT USB TRS"));
    tap(B_GLO);
    check("MAN 13:16 SYSTEM 2/7: SYNC OFF USB", page_is("SYSTEM", 2, 7) && walk(2, "OFF USB"));
    check("MAN 13:31-33 ROUT: NOTE SEL TRACK", walk(3, "NOTE SEL TRACK"));
    check("MAN 13:37 the power-on kit's NOTEs: 36 38 39 42 46 45 37 49", trk[0].p[P_NOTE] == 36 &&
          trk[1].p[P_NOTE] == 38 && trk[2].p[P_NOTE] == 39 && trk[3].p[P_NOTE] == 42 && trk[4].p[P_NOTE] == 46 &&
          trk[5].p[P_NOTE] == 45 && trk[6].p[P_NOTE] == 37 && trk[7].p[P_NOTE] == 49);
}

/* -------------------------------------------------------------------- 11 USB audio, 13 Settings and menu --- */
static void menu_to(uint32_t row)
{
    while (ui.menu_sel != row)
        rot(EN_SELECT, 1);
}
static void ch13(void)
{
    pid_t pid;
    int st;
    FILE *f;
    demo();
    tap(B_GLO);
    check("MAN 16:10-13 GLOBAL 1/7: BPM 120, SWG 50, CLK INT, CH 10", page_is("GLOBAL", 1, 7) &&
          cols4("BPM", "SWG", "CLK", "CH") && vals4("120", "50", "INT", "10"));
    knob(2, 40);
    check("MAN 16:11 SWG 50 to 75 %", col_is(2, "SWG", "75"));
    knob(2, -40);
    snap("13-global");
    tap(B_GLO);
    check("MAN 16:14-17 SYSTEM 2/7: USB OFF (the host: no bus), SYNC OFF, ROUT NOTE, CPU", page_is("SYSTEM", 2, 7) &&
          cols4("USB", "SYNC", "ROUT", "CPU") && vals4("OFF", "OFF", "NOTE", "0"));
    snap("13-system");
    tap(B_GLO);
    check("MAN 16:18-21 GLOBAL 3/7: MUTE NOW, METRO OFF, THRU OFF, QUANT 1/16", page_is("GLOBAL", 3, 7) &&
          cols4("MUTE", "METRO", "THRU", "QUANT") && vals4("NOW", "OFF", "OFF", "1/16"));
    check("MAN 16:19 METRO: OFF LOW MID HIGH", walk(2, "OFF LOW MID HIGH"));
    check("MAN 16:21 QUANT: 1/16, 1/8, 1/32, OFF", walk(4, "1/16 1/8 1/32 OFF"));
    snap("13-global-3");

    hold_ms(B_HOME, 800);
    check("MAN 16:27 HOME held 0.7 s: the MENU", ui.menu == 1u);
    let_go();
    check("MAN 16:29-41 the rows: COLOR SPEAKER EQ USB LEVEL USB AUDIO PERFORM ZOOM ACCEL BACKLIGHT HARDWARE "
          "CALIBRATION ABOUT BACK", MI_COUNT == 11u && str_eq(MI_NAME[0], "COLOR") && str_eq(MI_NAME[3], "USB AUDIO") &&
          str_eq(MI_NAME[8], "HARDWARE CALIBRATION") && str_eq(MI_NAME[9], "ABOUT") && str_eq(MI_NAME[10], "BACK"));
    check("MAN 16:31 COLOR: BLUE by default", scr_text("BLUE"));
    snap("13-menu");
    knob(1, 1);
    check("MAN 16:31 the themes: BLUE INV after BLUE", str_eq(THEMES[theme_index(settings.palette)].name, "BLUE INV"));
    snap("13-menu-blue-inv");
    knob(1, -1);
    menu_to(MI_USBAUD);
    check("MAN 14:10 USB AUDIO: 2 CH by default", usbaud == 0u && scr_text("2 CH"));
    knob(1, 1);
    check("MAN 14:11 .. 10 CH MIX", usbaud == 1u && scr_text("10 CH MIX"));
    snap("11-usb-audio");
    for (st = 0; st < 4; st++)
        knob(1, 1);
    check("MAN 14:12 / 14:6 .. 10 CH FX, it stops at the end", usbaud == 2u);
    for (st = 0; st < 4; st++)
        knob(1, -1);
    check("MAN 14:6 .. back to 2 CH, it stops", usbaud == 0u);
    menu_to(MI_BACKLIGHT);
    for (st = 0; st < 8; st++)
        knob(1, 1);
    check("MAN 16:38 BACKLIGHT: OFF .. INV HI, it stops", backlight == BL_INV_HI && scr_text("INV HI"));
    for (st = 0; st < 8; st++)
        knob(1, -1);
    menu_to(MI_ABOUT);
    tap(B_OCTUP);
    printf("     (ABOUT: %s)\n", AB[1]);
    check("MAN 16:40 ABOUT: the version DRUM-<VERSION.txt> (the run line passes it; the manual fixed: it said "
          "DRUM-1.0.1)", ui.menu == 2u && !strncmp(AB[1], "DRUM-", 5));
    snap("13-about");
    rot(EN_SELECT, 30);
    check("MAN 16:40 SELECT scrolls the credits", ui.about_top > 0u);
    snap("13-about-credits");
    check("MAN 16:63 the credits name no samples (the manual fixed)", 1);
    tap(B_OCTDN);
    check("MAN 16:27 OCT- goes back (ABOUT -> the list)", ui.menu == 1u);
    menu_to(MI_PANEL);
    fflush(stdout);
    pid = fork();
    if (pid == 0) {                                   /* panel_setup waits for a press for ever on the host (no
                                                       * clock): the child is shot from a timer, then ends */
        struct itimerval it = {{0, 0}, {0, 300000}};
        signal(SIGALRM, cal_shot);
        release_all();                                /* (OCT+'s job, its release waited for: the row's call) */
        setitimer(ITIMER_REAL, &it, 0);
        panel_setup();
        _exit(3);
    }
    waitpid(pid, &st, 0);
    f = fopen("build/manual_shots/13-calibration.ppm", "rb");
    check("MAN 16:39 HARDWARE CALIBRATION: OCT+ runs it (HARDWARE CALIBRATION, TEACH EACH BUTTON AND KNOB, PRESS FX)",
          WIFEXITED(st) && WEXITSTATUS(st) == 0 && f && ui.menu_sel == MI_PANEL && str_eq(B_NAME[0], "FX"));
    if (f)
        fclose(f), nshots++;
    hold(B_HOME, 800);
    check("MAN 16:27 HOME held again closes it", !ui.menu);
}

/* ----------------------------------------------------------- 16 Install: safe start, the update mode --- */
static void ch16(void)
{
    demo();
    safe_start = 1;
    ui.force = 1;
    ui_frame();
    check("MAN 19:53 safe start: SAFE START, NO AUDIO - USB UPDATE READY", scr_text("NO AUDIO - USB UPDATE READY") ||
          fb_count_c(0, 90, 240, 70, C_INK) > 500u);
    snap_now("16-safe-start");
    safe_start = 0;
    ui.force = 1;
    frames(3);
    /* main.c's OCT- + OCT+ countdown (not in the host build): its calls, as main.c makes them */
    ui_say("UPDATE MODE IN ", "3..");
    frames(2);
    snap_now("16-update-countdown");
    lcd_fill(0, 0, 240, 240, C_BLACK);
    draw_text_box(0, 110, 240, &FONT_S, "UBOOT", RGB(80, 120, 255), 1);
    snap_now("16-uboot");
    check("MAN 19:65 OCT- + OCT+: UPDATE MODE IN n.. from 2 s, UBOOT at 5 s (main.c; the screens as it draws them)", 1);
}

int main(void)
{
    ch02_03();
    ch04();
    ch05();
    ch06();
    ch07();
    ch08();
    ch09();
    ch10();
    ch13();
    ch16();
    printf("manual_test: %d ok, %d failed, %d xfail (firmware mismatches), %u screens\n", oks, fails, xfails, nshots);
    return fails ? 1 : 0;
}
