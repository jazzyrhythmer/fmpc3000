/* Drum firmware UI checks on the host. */
#include <stdint.h>
static uint8_t usr_img[4u * 0x14000u];               /* the user slots' flash (zero: empty); the SAMPLE hit's picture needs one */
#define SMP_USER_XIP(k) ((const uint8_t *)usr_img + (k) * 0x14000u)
#include "ui_host.h"
#include "fixture_slots.h"

/* the drum voices the checks name, as the synthesis models they were up to FMPC-1's one-model table: each is now SAMPL
 * on a chop of the fixture's DRUMS (tests/fixture_slots.h), one chop per name (as tests/drumsim.c) */
enum { DM_K808 = 1, DM_S808, DM_C808, DM_HATC, DM_HATO, DM_TOM, DM_COWB, DM_CYMB, DM_K909, DM_S909, DM_C909, DM_RIM,
       DM_CLAVE, DM_CONGA, DM_KBOOM, DM_SSNAP, DM_SCRAK, DM_HMETL, DM_HNOIS, DM_KPUNC };
static void old_set_model(track_t *t, uint32_t m) { host_smpl_drum(t, m - 1u); }

static int fails;
static int check(const char *what, int ok)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok)
        fails++;
    return ok;
}

static void snap_page(const char *name);
static void seq_play_to(uint32_t ti, uint32_t step);
static void seq_open(const char *title);
static void srec_open(void);
static uint32_t fb_lit(uint32_t y0, uint32_t y1);
static uint32_t foot_lit(void);
static uint32_t fb_count(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint16_t c);
static void tap(uint32_t b);
#define OK0(e) do { if (!(e)) { printf("     (line %d)\n", __LINE__); ok = 0; } } while (0)
static void hold(uint32_t label);
static void safe_boot(int seq_held);
static void kit_session(void);
static void fx_hold_frames(uint32_t n);
static void vg_settle(void);
static int led_on(uint32_t id)                       /* the LED of button / key id lit (ui_leds' last frame: fm1_led,
                                                      * or the full layer while the scan's hook composes them) */
{
    uint32_t q = led_pos[id];
    return q != 0xFF && (((led_dim_on ? led_lay[q >> 3] : fm1_led[q >> 3]) >> (q & 7u)) & 1u);
}
static int led_breathes(uint32_t id)                 /* .. breathing (led_dim.c's breath layer; item 5) */
{
    uint32_t q = led_pos[id];
    return q != 0xFF && led_dim_on && ((led_lay[q >> 3] >> (24u + (q & 7u))) & 1u);
}

/* SELECT (spec §2): one detent; the pages, BPM on HOME's TRACKS mode */
static void sel(int32_t d)
{
    turn(EN_SELECT, d);
    ui_frame();
}
/* HOME's TRACKS mode (spec §3): HOME taps until it shows (on HOME a tap toggles TRACKS / HOME, elsewhere it opens
 * HOME in the mode last shown) */
static void open_tracks(void)
{
    uint32_t k;
    for (k = 0; k < 3u && !mix_mode(); k++)
        tap(B_HOME);
}

static void test_families(void)
{
    static const struct { uint32_t btn; uint32_t fam; } MAP[] = {
        {B_EDIT, FAM_SND}, {B_FX, FAM_FX},
        {B_SEQ, FAM_SEQ}, {B_GLO, FAM_GLO}, {B_SAVE, FAM_SAVE}, {B_ARP, FAM_GRIDS}, {B_LFO, FAM_LFO},
    };
    uint32_t i, ok = 1;
    ui_host_init();
    for (i = 0; i < sizeof MAP / sizeof MAP[0]; i++) {
        press(MAP[i].btn);
        ui_frame();
        release_all();
        ui_frame();                                  /* (FX opens its pages on the release) */
        ok &= !ui.home && cur_page()->fam == MAP[i].fam;
    }
    check("buttons open their page families (EDIT SOUND, FX, SEQ, GLO, SAVE, ARP GRIDS, LFO LFO)", ok);
    press(B_ENV);
    ui_frame();
    release_all();
    press(B_SCL);
    ui_frame();
    release_all();
    check("ENV (STEPS, 2026-10-24) then SCL: KEYS on (STEPS off), the page stays", !ui.home && cur_page()->fam == FAM_LFO && ui.keys);
    press(B_SCL);                                    /* KEYS off again */
    ui_frame();
    release_all();
    press(B_EDIT);                                   /* (EDIT: SOUND on its release, Plan 2 R4) */
    ui_frame();
    release_all();
    ui_frame();
    press(B_EDIT);
    ui_frame();
    release_all();
    ui_frame();
    check("EDIT again: the second SOUND page", ui.page == page_first(FAM_SND) + 1u && str_eq(cur_page()->title, "SOUND"));
    {
        uint32_t i, ok = 1;
        const char *c;
        for (i = 0; i < NPAGES; i++)                 /* the footer numbers pages ("2/2"): titles carry none */
            for (c = PAGES[i].title; *c; c++)
                ok &= *c < '0' || *c > '9';
        check("page titles have no page number in them", ok);
    }
}

/* EDIT: one list per engine, 4 knobs a page: MODEL, its TUNE DECAY TONE and 4th knob, its extras, then
 * LVL PAN NOTE CHOKE (no MUTE: the TRACKS quick mutes) */
static void edit_next(void)
{
    press(B_EDIT);
    ui_frame();
    release_all();
    ui_frame();                                      /* (EDIT: SOUND on its release, Plan 2 R4) */
}

static void test_sound_pages(void)
{
    uint32_t n, k;
    const page_t *pg;
    ui_host_init();
    edit_next();
    pg = cur_page();
    n = fam_pages(FAM_SND, &k);
    check("EDIT page 1 (SAMPL): the SAMPLE page SET SLOT PLAY CUT (Plan 2 R3); 5 pages",
          n == 5u && k == 1u && page_id(pg, 0) == P_E4 && page_id(pg, 1) == P_E5 && page_id(pg, 2) == P_SPLAY &&
          page_id(pg, 3) == P_SCUT);
    snap_page("engines/zz_smpl_edit_1");
    edit_next();
    pg = cur_page();
    check("EDIT page 2: TUNE DECAY TONE DRIVE",
          page_id(pg, 0) == P_E0 && page_id(pg, 1) == P_E1 && page_id(pg, 2) == P_E2 && page_id(pg, 3) == P_E3);
    snap_page("engines/zz_smpl_edit_2");
    edit_next();
    pg = cur_page();
    check("EDIT page 3: START END LVL PAN",
          page_id(pg, 0) == P_E6 && page_id(pg, 1) == P_E7 && page_id(pg, 2) == P_LEVEL && page_id(pg, 3) == P_PAN);
    snap_page("engines/zz_smpl_edit_3");
    edit_next();
    pg = cur_page();
    n = fam_pages(FAM_SND, &k);
    check("EDIT page 4: NOTE CHOKE PRIO, nothing else (no MUTE)", page_id(pg, 0) == P_NOTE && page_id(pg, 1) == P_CHOKE &&
                                                                 page_id(pg, 2) == P_PRIO && page_id(pg, 3) == 0xFFu &&
                                                                 k == 4u && n == 5u);
    edit_next();
    n = fam_pages(FAM_SND, &k);
    check("EDIT page 5: the last SOUND page", k == 5u && n == 5u && !ui.ced);
    edit_next();
    check("EDIT again on the last page: CHOP EDIT, opened as EDIT's last page (ce_pg)", ui.ced && ui.ce_pg == 1u);
    ui_frame();
    tap(B_EDIT);
    n = fam_pages(FAM_SND, &k);
    check("EDIT tap in CHOP EDIT: out, back to SOUND's first page", !ui.ced && !ui.ce_pg && k == 1u);
    edit_next();
    turn(EN_K1, 1);
    ui_frame();
    check("EDIT page 2: KNOB 1 is TUNE (the model stays SAMPL)", trk[0].p[P_E0] == 1 && trk[0].p[P_MODEL] == DM_SMPL);
}

static void test_track_select(void)
{
    ui_host_init();
    turn(EN_ALGO, 3);
    ui_frame();
    check("ALGORITHM selects tracks (1 -> 2 per detent)", song.sel == 1);
    for (int i = 0; i < 20; i++) {
        turn(EN_ALGO, 1);
        ui_frame();
    }
    check("ALGORITHM stops at track 8", song.sel == NTRK - 1);
}

/* SELECT turns the current section's pages (spec §2), both ways, wrapping at the ends (HOME's second mode: HOME 1/3
 * <-> COMP 2/3 <-> 3/3); on HOME's TRACKS mode it is BPM; PRESETS does nothing; it never changes the engine */
static void test_select_pages(void)
{
    uint32_t m0, pos, k;
    int16_t bpm;
    ui_host_init();
    m0 = (uint32_t)TSEL->p[P_MODEL];
    bpm = song.g[G_BPM];
    sel(1);
    check("SELECT on HOME (mode 2): COMP (HOME 2/3), the engine and BPM unchanged",
          !ui.home && cur_page()->fam == FAM_HOME && page_id(cur_page(), 0) == G_CSRC &&
              (uint32_t)TSEL->p[P_MODEL] == m0 && song.g[G_BPM] == bpm);
    sel(1);
    check("SELECT again: COMP (HOME 3/3)", page_id(cur_page(), 0) == G_CATK);
    sel(1);
    check("SELECT past the last page: wraps to the HOME screen (the section's first)", ui.home);
    sel(-1);
    check("SELECT back on the HOME screen: wraps to the section's last page (COMP 3/3)",
          !ui.home && page_id(cur_page(), 0) == G_CATK);
    sel(-1);
    sel(-1);
    check("SELECT back twice: the HOME screen (mode 2), the engine unchanged", ui.home && (uint32_t)TSEL->p[P_MODEL] == m0);
    tap(B_FX);
    check("FX opens on FILTER 1/2", str_eq(cur_page()->title, "FILTER") && page_id(cur_page(), 0) == P_FTYPE);
    sel(1);                                          /* FILTER 2/2 */
    sel(1);                                          /* FX */
    sel(1);
    check("SELECT on FX: INSERT 1/2 (TYPE A B C)", str_eq(cur_page()->title, "INSERT") && page_id(cur_page(), 0) == P_ITYPE);
    sel(1);                                          /* INSERT 2/2 */
    sel(1);
    check("SELECT on INSERT 2/2: SLICER", str_eq(cur_page()->title, "SLICER"));
    sel(1);
    check("SELECT again: RESON 1/2", str_eq(cur_page()->title, "RESON") && page_id(cur_page(), 0) == P_RMODEL);
    sel(-1);
    check("SELECT back: SLICER", str_eq(cur_page()->title, "SLICER"));
    k = ui.page;
    turn(EN_PRESET, 3);
    ui_frame();
    turn(EN_PRESET, -3);
    ui_frame();
    check("PRESETS: the slot only (the page, the BPM, the track and the engine stay; Plan 2: the slot)",
          ui.page == k && song.g[G_BPM] == bpm && song.sel == 0 && (uint32_t)TSEL->p[P_MODEL] == m0);
    tap(B_SEQ);
    tap(B_FX);
    check("FX again later: the page SELECT left it on (SLICER)", str_eq(cur_page()->title, "SLICER"));
    tap(B_EDIT);                                     /* SOUND 1/3 .. 3/3; page 4 is empty for every engine: skipped */
    for (k = 0; k < 6u && fam_pages(FAM_SND, &pos) != pos; k++)
        sel(1);
    check("SELECT on EDIT: reaches the engine's last SOUND page (empty pages skipped)",
          str_eq(cur_page()->title, "SOUND") && fam_pages(FAM_SND, &pos) == pos && !page_hidden(ui.page));
    {
        uint32_t nch = slot_nchops((uint32_t)TSEL->p[P_E4]), np, last, i;
        int16_t e4 = TSEL->p[P_E4];
        last = fam_pages(FAM_SND, &pos);
        np = last;
        sel(1);
        check("SELECT past SOUND's last page: CHOP EDIT (EDIT's last page: ce_pg)", ui.ced && ui.ce_pg == 1u && nch > 1u);
        for (i = 1; i < nch; i++)
            sel(1);
        check("CHOP EDIT (as a page): SELECT right to the last chop: still in it", ui.ced && ui.ce_pg == 1u);
        sel(1);
        check("CHOP EDIT (as a page): SELECT right past the last chop: closed, SOUND's first page",
              !ui.ced && !ui.ce_pg && fam_pages(FAM_SND, &pos) == np && pos == 1u && !page_hidden(ui.page));
        sel(-1);
        check("SELECT back past SOUND's first page: CHOP EDIT", ui.ced && ui.ce_pg == 1u);
        for (i = 0; i < nch && ui.ced; i++)            /* (it opens on the current chop: left to chop 0, then once more) */
            sel(-1);
        check("CHOP EDIT (as a page): SELECT left at chop 0: closed, SOUND's last visible page",
              !ui.ced && !ui.ce_pg && fam_pages(FAM_SND, &pos) == np && pos == np && !page_hidden(ui.page));
        sel(1);
        ui_frame();
        tap(B_EDIT);
        check("CHOP EDIT (as a page): an EDIT tap: closed, SOUND's first page",
              !ui.ced && !ui.ce_pg && fam_pages(FAM_SND, &pos) == np && pos == 1u);
        TSEL->p[P_E4] = 3;                             /* the fixture's empty slot: no CHOP EDIT, the pages wrap */
        sel(-1);
        check("an empty slot: SELECT before the first page wraps straight round to the last (no CHOP EDIT)",
              !ui.ced && fam_pages(FAM_SND, &pos) == np && pos == np);
        sel(1);
        check("an empty slot: SELECT past the last page: SOUND 1", !ui.ced && fam_pages(FAM_SND, &pos) == np && pos == 1u);
        TSEL->p[P_E4] = e4;
    }
    tap(B_OCTUP);                                    /* the layer */
    sel(1);
    check("SELECT in the layer: LAYER 2/2", str_eq(cur_page()->title, "LAYER") && page_id(cur_page(), 0) == P_LDEC);
    sel(1);
    check("SELECT at LAYER 2/2: wraps to LAYER 1/2", str_eq(cur_page()->title, "LAYER") && page_id(cur_page(), 0) != P_LDEC);
    tap(B_HOME);                                     /* HOME as last shown (mode 2), then its TRACKS mode */
    tap(B_HOME);
    k = ui.page;
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;   /* (a new turn: no acceleration) */
    sel(1);
    check("SELECT on HOME's TRACKS mode: BPM +1, the page stays", mix_mode() && ui.page == k && song.g[G_BPM] == bpm + 1);
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    sel(-2);
    check("SELECT left on TRACKS: BPM -2", mix_mode() && song.g[G_BPM] == bpm - 1);
    turn(EN_PRESET, 2);
    ui_frame();
    check("PRESETS on TRACKS: no BPM, the page stays", mix_mode() && song.g[G_BPM] == bpm - 1);
    turn(EN_ALGO, 2);
    ui_frame();
    check("ALGORITHM on TRACKS: the track (1 -> 2 per read)", song.sel == 1);
}

static void test_home_macros(void)
{
    ui_host_init();
    trk[0].p[P_E1] = 10;
    turn(EN_K2, 5);
    ui_frame();
    check("HOME: KNOB 2 edits DECAY (P_E1) of the selected track", trk[0].p[P_E1] == 15);
}

static void open_step_page(void)
{
    press(B_SEQ);
    ui_frame();
    release_all();
    ui_frame();                                      /* (SEQ turns its pages on the release: SEQ held is TOOLS) */
}

/* the STEP grid's keys: the 16 white keys F3 G3 A3 B3 C4 D4 E4 F4 G4 A4 B4 C5 D5 E5 F5 G5 (key index from F3) */
static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};

static int led_lit(uint32_t id) { return led_on(id); }   /* the LED of button / key id, as ui_leds left it */

/* a key held on the grid for ms (frames advance the host clock), then let go */
static void grid_hold(uint32_t key, uint32_t ms)
{
    uint32_t t;
    keys(1u << key);
    ui_frame();
    for (t = 0; t < ms; t += 50u) {
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    keys(0);
    ui_frame();
}

/* fixes 2026-10-21 item 1: OCT+ held, a step key pressed, let go, OCT+ let go: the step's accent */
static void grid_acc(uint32_t key)
{
    press(B_OCTUP);
    ui_frame();
    keys(1u << key);
    ui_frame();
    keys(0);
    ui_frame();
    release_all();
    ui_frame();
}

/* a tap turns a step on / off; a hold is a tap (fixes 2026-10-21 item 1: a held key is PROB / RATCH's, no accent);
 * OCT+ held + a step key flips its accent (an off step on and accented); OCT+ let go alone: the next bank, with a
 * step accented: none; while OCT+ is held the keys show the bank's accents */
static void test_grid_hold_accent(void)
{
    step_t *s = &trk[0].step[4];
    ui_host_init();
    open_step_page();
    grid_hold(WHITE[4], 0);
    check("grid: a tap turns step 5 on, no accent", s->on && !s->acc);
    grid_hold(WHITE[4], 0);
    check("grid: a tap on an on step turns it off", !s->on && !s->acc);
    grid_hold(WHITE[4], 200);
    check("grid: a 0.2 s press is still a tap (on, no accent)", s->on && !s->acc);
    grid_hold(WHITE[4], 600);
    check("grid: a 0.6 s hold is no tap: the step stays on, no accent", s->on && !s->acc);
    grid_acc(WHITE[4]);
    check("grid: OCT+ held + an on step: accented (it stays on), the bank unchanged", s->on && s->acc && ui.bank == 0u);
    grid_acc(WHITE[4]);
    check("grid: OCT+ held + an accented step: the accent off (it stays on)", s->on && !s->acc);
    s->on = 0;
    s->acc = 0;
    grid_acc(WHITE[4]);
    check("grid: OCT+ held + an off step: on with accent", s->on && s->acc);
    grid_hold(WHITE[4], 0);
    check("grid: a tap on an accented step turns it off", !s->on && !s->acc);
    trk[0].p[P_SLEN] = 32;                           /* two banks */
    trk[0].step[4].on = trk[0].step[4].acc = 1;
    trk[0].step[6].on = 1;
    press(B_OCTUP);
    ui_frame();
    check("OCT+ pressed: no bank yet (it waits for the release); the keys show the accents (step 5 lit, step 7 dark)",
          ui.bank == 0u && led_on(14u + WHITE[4]) && !led_on(14u + WHITE[6]));
    release_all();
    ui_frame();
    check("OCT+ let go alone: the next bank, the keys the steps again", ui.bank == 1u && !led_on(14u + WHITE[4]));
    tap(B_OCTDN);
    grid_acc(WHITE[2]);
    check("OCT+ let go after a step accented: the bank stays", ui.bank == 0u && trk[0].step[2].on && trk[0].step[2].acc);
    trk[0].step[2].on = trk[0].step[2].acc = 0;
    {
        uint32_t ms;
        keys(1u << WHITE[6]);                        /* a step key held long: no tap, no accent */
        ui_frame();
        for (ms = 0; ms < 800u; ms += 50u) {
            host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
            ui_frame();
        }
        check("grid: a key held 0.8 s: step 7 stays on, no accent", trk[0].step[6].on && !trk[0].step[6].acc);
        keys(0);
        ui_frame();
        check("grid: .. and let go: still on (a hold never toggles)", trk[0].step[6].on && !trk[0].step[6].acc);
    }
    trk[0].step[4].on = 1;
    trk[0].step[4].acc = 1;
    trk[0].step[0].on = 1;
    ui.force = 1;
    snap_page("fixes/step_oct_accent_hint");
    trk[0].p[P_SLEN] = 16;
}


/* a step key held + KNOB n (n = 0 CHOP / NOTE, 1 VELO, 2 NUDGE, 3 PROB; 9: SELECT = RATCH) turned `steps` detents, slowly, then let go */
static void grid_hold_turn(uint32_t key, uint32_t knob, int32_t steps)
{
    int32_t i;
    keys(1u << key);
    ui_frame();
    for (i = 0; i < (steps < 0 ? -steps : steps); i++) {
        turn(knob == 9u ? EN_SELECT : EN_K1 + knob, steps < 0 ? -1 : 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;   /* 0.1 s apart: no acceleration */
        ui_frame();
    }
}

static void test_grid_step_edit(void)
{
    step_t *s = &trk[0].step[4];
    ui_host_init();
    open_step_page();
    grid_acc(WHITE[4]);                              /* on, accented (OCT+ held) */
    grid_hold_turn(WHITE[4], 3, -5);                 /* 100 % -> 75 % */
    check("hold + KNOB 4: PROB of the held step (100 % -> 75 %); its accent stays, still on",
          s->on && s->acc && s->cond == cond_store(15) && ui.bank == 0);
    snap_page("seq/20_step_held_prob");
    keys(0);
    ui_frame();
    grid_hold_turn(WHITE[4], 9, 2);                  /* SELECT: RATCH */
    keys(0);
    ui_frame();
    check("hold + SELECT: RATCH of the held step (1 -> 3 hits)", s->rat == 2 && s->on && s->acc);
    grid_hold_turn(WHITE[6], 3, 3);                  /* an off step: on, 100 % -> 1-SHOT -> 1/2 -> 2/2 */
    keys(0);
    ui_frame();
    check("hold + KNOB 4 on an off step turns it on (no accent): PROB past 100 % gives 1-SHOT, 1/2, 2/2",
          trk[0].step[6].on && !trk[0].step[6].acc && trk[0].step[6].cond == 23);
    grid_hold(WHITE[6], 0);
    check("a tap turning a step off resets its PROB / RATCH", !trk[0].step[6].on && trk[0].step[6].cond == 0);
    grid_acc(WHITE[4]);                              /* accent off by OCT+ + the key: PROB / RATCH kept */
    check("OCT+ + the key flips the accent and keeps PROB / RATCH", s->on && !s->acc && s->cond == cond_store(15) && s->rat == 2);
    trk[0].p[P_SLEN] = 24;                           /* two banks; on bank 2 keys 9..16 are outside LEN */
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    grid_hold_turn(WHITE[12], 3, -2);                /* step 29: outside LEN */
    keys(0);
    ui_frame();
    check("hold + KNOB 1 on a key outside LEN edits nothing and does not turn the bank",
          ui.bank == 1 && trk[0].step[28].cond == 0 && !trk[0].step[28].on);
    press(B_OCTDN);
    ui_frame();
    release_all();
    trk[0].p[P_SLEN] = 16;
    trk[0].step[0].on = 1;
    trk[0].step[0].cond = 33;                        /* 3/5 */
    trk[0].step[8].on = trk[0].step[8].acc = 1;
    trk[0].step[8].rat = 3;
    trk[0].step[12].on = 1;
    trk[0].step[12].cond = (uint8_t)cond_store(10);
    trk[0].step[12].rat = 1;
    ui.force = 1;
    snap_page("seq/21_step_prob_ratch");
    open_step_page();                                /* PATTERN */
    snap_page("seq/22_pattern_prob_ratch");
}

/* user 2026-12-10: a step held on a steps page, OCT+ turns to its page 2: KNOB 1-4 lock the step's CUT (FILTER), TUNE,
 * DECAY and DRIV (the track's DIST, P_DIST); the locked values play on that step only. OCT+ again: page 1 (CHOP VELO
 * NUDGE PROB); OCT- on page 2 clears the held step's four locks; another page: page 1 again */
static void lk_held_turn(uint32_t knob, int32_t steps)  /* the keys as they are, KNOB n turned slowly */
{
    int32_t i;
    for (i = 0; i < (steps < 0 ? -steps : steps); i++) {
        turn(EN_K1 + knob, steps < 0 ? -1 : 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
}
static void lk_to_step(uint32_t s, uint32_t into)
{
    uint32_t guard = 0;
    while ((trk[0].seq_idx % 16u != s || trk[0].seq_pos < into) && guard++ < 200000u)
        render_mix(0, 0, CTL);
}
static void test_grid_step_locks(void)
{
    static const uint8_t ID[4] = {P_FCUT, P_E0, P_E1, P_DIST};
    static const int16_t BASE[4] = {100, 0, 64, 0}, WANT[4] = {90, 5, 54, 12};
    int16_t v;
    uint32_t c, k;
    int ok = 1, on4 = 1, off = 1;
    ui_host_init();
    song.g[G_BPM] = 120;
    open_step_page();
    for (k = 0; k < 16u; k += 4u)
        trk[0].step[k].on = 1;
    trk[0].p[P_FTYPE] = FT_LP;
    for (c = 0; c < 4u; c++)
        trk[0].p[ID[c]] = BASE[c];
    keys(1u << WHITE[4]);                            /* step 5 held, OCT+: page 2 */
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("step held + OCT+: page 2 (LOCK STEP 5), no bank turned, no accent",
          ui.step_pg == 1u && ui.bank == 0 && !trk[0].step[4].acc && held_step() == 4u);
    lk_held_turn(0, -10);
    lk_held_turn(1, 5);
    lk_held_turn(2, -10);
    lk_held_turn(3, 12);
    snap_page("seq/23_step_locks");
    keys(0);
    ui_frame();
    for (c = 0; c < 4u; c++)
        ok &= lock_get(0, 4, ID[c], &v) && v == WANT[c] && trk[0].p[ID[c]] == BASE[c];
    check("page 2: KNOB 1-4 lock step 5's CUT TUNE DECAY DRIV (the knobs untouched), the step still on",
          ok && lock_count(0) == 4u && trk[0].step[4].on);
    keys(1u << WHITE[8]);                            /* step 9: a lock, then OCT- clears it (the page stays 2) */
    ui_frame();
    lk_held_turn(0, -3);
    ok = lock_count(0) == 5u && ui.step_pg == 1u;
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    keys(0);
    ui_frame();
    check("page 2 stays on the page; OCT- with a step held clears its CUT TUNE DECAY DRIV locks only",
          ok && lock_count(0) == 4u && !lock_get(0, 8, P_FCUT, &v) && ui.bank == 0 && trk[0].step[8].on);
    transport_req = 1;                               /* playback: step 5's values on step 5 only */
    render_mix(0, 0, CTL);
    lk_to_step(4, 100);
    for (c = 0; c < 4u; c++)
        on4 &= trk[0].p[ID[c]] == WANT[c];
    lk_to_step(5, 100);
    for (c = 0; c < 4u; c++)
        off &= trk[0].p[ID[c]] == BASE[c];
    lk_to_step(8, 100);
    for (c = 0; c < 4u; c++)
        off &= trk[0].p[ID[c]] == BASE[c];
    lk_to_step(0, 100);
    for (c = 0; c < 4u; c++)
        off &= trk[0].p[ID[c]] == BASE[c];
    lk_to_step(4, 2000);
    for (c = 0; c < 4u; c++)
        on4 &= trk[0].p[ID[c]] == WANT[c];
    transport_req = 2;
    render_mix(0, 0, CTL);
    for (c = 0; c < 4u; c++)
        off &= trk[0].p[ID[c]] == BASE[c];
    check("playback: the CUT TUNE DECAY DRIV locks play on step 5 only (steps 6, 9, 1: the knobs' own values; STOP too)",
          on4 && off);
    keys(1u << WHITE[4]);                            /* OCT+ again: page 3, KNOB 1 its RATCH */
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    lk_held_turn(0, 2);
    lk_held_turn(1, 3);
    lk_held_turn(2, 4);
    lk_held_turn(3, 5);
    keys(0);
    ui_frame();
    check("OCT+ again: page 3 (KNOB 1 RATC: step 5 3 hits; KNOB 2-4 lock its PAN ATK REV, the knobs untouched)",
          ui.step_pg == 2u && trk[0].step[4].rat == 2u && lock_count(0) == 7u && lock_get(0, 4, P_PAN, &v) &&
          v > trk[0].p[P_PAN] && lock_get(0, 4, P_SATK, &v) && v > trk[0].p[P_SATK] && lock_get(0, 4, P_REV, &v) &&
          v > trk[0].p[P_REV]);
    keys(1u << WHITE[4]);                            /* OCT- on page 3: its PAN ATK REV locks only */
    ui_frame();
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    keys(0);
    ui_frame();
    check("page 3: OCT- clears the step's PAN ATK REV locks only (the RATC kept)",
          lock_count(0) == 4u && !lock_get(0, 4, P_PAN, &v) && trk[0].step[4].rat == 2u);
    keys(1u << WHITE[4]);                            /* OCT+ on page 3: page 1, KNOB 4 its PROB */
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    lk_held_turn(3, -5);
    keys(0);
    ui_frame();
    check("OCT+ on page 3: page 1 (KNOB 4 PROB again, no lock touched)",
          ui.step_pg == 0u && trk[0].step[4].cond == cond_store(15) && lock_count(0) == 4u);
    keys(1u << WHITE[4]);
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    keys(0);
    ui_frame();
    open_step_page();                                /* PATTERN */
    check("another page: page 1 again", ui.step_pg == 0u);
    lock_clear_track(0);
}

/* owner 2026-10-23: a step key toggles its step only on a SHORT press, decided on the release (down less than
 * STEP_HOLD_MS, no held-step edit meanwhile); a long press or a KNOB 1 / 2 edit while held never toggles (holding is
 * for editing; the STEP n PROB RATCH line once held past STEP_HOLD_MS). Every page whose white keys are the steps. */
static void grid_down(uint32_t key) { keys(fm1_in.notes | 1u << key); ui_frame(); }
static void grid_up(uint32_t key) { keys(fm1_in.notes & ~(1u << key)); ui_frame(); }
static void grid_wait(uint32_t ms)
{
    uint32_t t;
    for (t = 0; t < ms; t += 50u) {
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
}

static void step_hold_on_page(const char *what)
{
    step_t *s = &trk[0].step[3];
    char b[160];
    memset(s, 0, sizeof *s);
    grid_down(WHITE[3]);
    snprintf(b, sizeof b, "%s: a step key pressed: nothing yet (the step decided on the release)", what);
    check(b, !s->on);
    grid_wait(100);
    grid_up(WHITE[3]);
    snprintf(b, sizeof b, "%s: a short press (0.1 s) let go: the step on", what);
    check(b, s->on && !s->acc);
    grid_down(WHITE[3]);
    grid_wait(STEP_HOLD_MS + 100u);
    snprintf(b, sizeof b, "%s: an on step held past STEP_HOLD_MS: still on", what);
    check(b, s->on);
    grid_up(WHITE[3]);
    snprintf(b, sizeof b, "%s: .. let go: still on (a hold never toggles)", what);
    check(b, s->on);
    grid_down(WHITE[3]);
    grid_wait(50);
    grid_up(WHITE[3]);
    snprintf(b, sizeof b, "%s: a short press on an on step: off", what);
    check(b, !s->on);
    grid_down(WHITE[3]);
    grid_wait(STEP_HOLD_MS - 100u);
    snprintf(b, sizeof b, "%s: an off step held under STEP_HOLD_MS: still off", what);
    check(b, !s->on);
    grid_wait(150u);
    snprintf(b, sizeof b, "%s: .. held past STEP_HOLD_MS: on at once, still held (no accent)", what);
    check(b, s->on && !s->acc);
    grid_up(WHITE[3]);
    snprintf(b, sizeof b, "%s: .. let go: stays on", what);
    check(b, s->on);
}

static void test_step_hold(void)
{
    step_t *s = &trk[0].step[4];
    ui_host_init();
    open_step_page();
    check("STEP_HOLD_MS is about 0.3 s", STEP_HOLD_MS >= 200u && STEP_HOLD_MS <= 400u);
    s->on = 1;
    grid_down(WHITE[4]);
    check("STEP: an on step pressed stays on (no toggle on the press)", s->on);
    check("STEP: no held-step line before STEP_HOLD_MS (a tap does not flash it)", held_step() == NSTEP);
    grid_wait(STEP_HOLD_MS + 50u);
    check("STEP: held past STEP_HOLD_MS: still on; the held-step line shows step 5", s->on && held_step() == 4u);
    snap_page("seq/23_step_held_long");
    grid_up(WHITE[4]);
    check("STEP: let go after a hold: still on; no held step", s->on && held_step() == NSTEP);
    grid_down(WHITE[4]);                             /* a quick press + KNOB 1: an edit, no toggle */
    turn(EN_K4, -1);
    ui_frame();
    check("STEP: a quick KNOB 4 turn while pressed edits PROB at once; the line shows", s->on &&
          s->cond == cond_store(19) && held_step() == 4u);
    grid_up(WHITE[4]);
    check("STEP: .. let go within STEP_HOLD_MS: no toggle (edited), PROB kept", s->on && s->cond == cond_store(19));
    memset(&trk[0].step[6], 0, sizeof trk[0].step[6]);
    grid_down(WHITE[6]);                             /* an off step + KNOB 2: on (an off step's edit is no use) */
    turn(EN_SELECT, 1);
    ui_frame();
    check("STEP: an off step held + SELECT: on (no accent) with RATCH 2", trk[0].step[6].on && !trk[0].step[6].acc &&
          trk[0].step[6].rat == 1);
    grid_up(WHITE[6]);
    check("STEP: .. let go: stays on (an edit is no tap)", trk[0].step[6].on && trk[0].step[6].rat == 1);
    s->acc = 0;                                      /* accent: OCT+ held + a key, at the press, as before */
    press(B_OCTUP);
    ui_frame();
    grid_down(WHITE[4]);
    check("OCT+ held + a step key: the accent at the press (still on)", s->on && s->acc);
    grid_up(WHITE[4]);
    release_all();
    ui_frame();
    check("OCT+ + key let go quickly: no tap on the release (on, accented); the bank stays",
          s->on && s->acc && ui.bank == 0u);
    memset(&trk[0].step[8], 0, sizeof trk[0].step[8]);
    trk[0].step[9].on = 1;
    grid_down(WHITE[8]);                             /* two keys: each its own press */
    grid_down(WHITE[9]);
    grid_wait(STEP_HOLD_MS + 50u);
    grid_down(WHITE[10]);
    grid_up(WHITE[10]);
    check("a key tapped while two are held: it toggles (step 11 on)", trk[0].step[10].on);
    grid_up(WHITE[8]);
    grid_up(WHITE[9]);
    check("the two held long: step 9 (off) on by the hold, step 10 (on) unchanged", trk[0].step[8].on &&
          trk[0].step[9].on);
    trk[0].step[10].on = 0;
    grid_down(WHITE[10]);                            /* the page changes under a quick press: no tap */
    press(B_SEQ);
    ui_frame();
    release_all();
    grid_up(WHITE[10]);
    check("a quick press whose page changes before the release: no toggle", !trk[0].step[10].on);
    ui_host_init();
    seq_open("STEP");
    step_hold_on_page("STEP");
    seq_open("PATTERN");
    step_hold_on_page("PATTERN");
    seq_open("MOTION");
    step_hold_on_page("MOTION");
    seq_open("SONG");
    step_hold_on_page("SONG");
    open_tracks();
    check("TRACKS open (keys = the steps)", mix_mode() && step_keys());
    step_hold_on_page("TRACKS");
    seq_open("STEP");                                /* KEYS: the keys are notes, no step changes */
    tap(B_SCL);
    memset(&trk[0].step[3], 0, sizeof trk[0].step[3]);
    grid_down(WHITE[3]);
    grid_wait(50);
    grid_up(WHITE[3]);
    check("KEYS on: a key tap changes no step", ui.keys && !trk[0].step[3].on);
    tap(B_SCL);
}

/* owner 2026-10-23, follow-up: an OFF step held STEP_HOLD_MS turns on there and then (lit, its line), KNOB 1 / 2 its
 * PROB / RATCH; KNOB 3 its accent (right: ACC on, left: off), shown in the held-step line and the knob columns; an
 * ON step's hold changes nothing; OCT+ + a key still flips the accent */
static void test_step_hold_on_acc(void)
{
    step_t *s = &trk[0].step[5];
    char b[40];
    ui_host_init();
    open_step_page();
    memset(s, 0, sizeof *s);
    grid_down(WHITE[5]);
    grid_wait(STEP_HOLD_MS - 100u);
    check("off step held under STEP_HOLD_MS: still off, its key dark, no line", !s->on && !led_on(14u + WHITE[5]) &&
          held_step() == NSTEP);
    grid_wait(150u);
    check("off step held past STEP_HOLD_MS: on (no accent, plain) while held, its key lit, its line",
          s->on && !s->acc && s->cond == 0 && s->rat == 0 && led_on(14u + WHITE[5]) && held_step() == 5u);
    turn(EN_K4, -1);
    host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    turn(EN_SELECT, 1);
    host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    check("held (turned on by the hold): KNOB 4 PROB, SELECT RATCH", s->on && s->cond == cond_store(19) && s->rat == 1);
    turn(EN_K2, 1);
    host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    check("held: KNOB 2 right: VELO 96 -> 104 (loud); PROB / RATCH kept", s->on && step_vel(s) == 104u && step_loud(s) &&
          s->cond == cond_store(19) && s->rat == 1);
    check("held-step line: STEP 6 .. RAT 2  V104", held_text(b) == 5u && strstr(b, "STEP 6") && strstr(b, "RAT 2") &&
          strstr(b, "V104"));
    snap_page("seq/24_step_held_acc");
    check("the longest held-step line fits the screen (STEP 64  1-SHOT  RAT 4  V127)",
          4 + md_text_w(&MD_F3, 2, "STEP 64  1-SHOT  RAT 4  V127") <= 240);
    for (int vi = 0; vi < 5; vi++) {
        turn(EN_K2, 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    check("held: KNOB 2 further right: VELO stops at 127 (code 1)", step_vel(s) == 127u && s->acc && !s->vel1 && !s->vel2);
    for (int vi = 0; vi < 4; vi++) {
        turn(EN_K2, -1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    check("held: KNOB 2 left: VELO back to 96 (code 0), still on; the line says V96", s->on && step_vel(s) == 96u &&
          step_vc(s) == 0u && held_text(b) == 5u && strstr(b, "V96"));
    turn(EN_K3, 2);
    host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    check("held: KNOB 3 is the step's MICRO (+2; step, bank, VELO unchanged)", s->on && step_vel(s) == 96u && ui.bank == 0u &&
          s->micro == 2);
    grid_up(WHITE[5]);
    check("let go: on, PROB / RATCH kept, no accent", s->on && !s->acc && s->cond == cond_store(19) && s->rat == 1);
    memset(&trk[0].step[7], 0, sizeof trk[0].step[7]);
    grid_down(WHITE[7]);                             /* KNOB 3 before STEP_HOLD_MS on an off step: on, accented */
    turn(EN_K2, 1);
    ui_frame();
    check("off step, KNOB 2 right at once: on and louder (VELO 104)", trk[0].step[7].on && step_loud(&trk[0].step[7]));
    grid_up(WHITE[7]);
    check(".. let go quickly: stays on, louder (an edit is no tap)", trk[0].step[7].on && step_loud(&trk[0].step[7]));
    trk[0].step[2].on = 1;                           /* an ON step held: nothing changes (no accent, no plain-again) */
    trk[0].step[2].acc = 1;
    trk[0].step[2].rat = 2;
    grid_down(WHITE[2]);
    grid_wait(STEP_HOLD_MS + 200u);
    grid_up(WHITE[2]);
    check("an on (accented, RATCH 3) step held and let go: unchanged", trk[0].step[2].on && trk[0].step[2].acc &&
          trk[0].step[2].rat == 2);
    grid_acc(WHITE[2]);
    check("OCT+ + the key: the accent off as before (still on)", trk[0].step[2].on && !trk[0].step[2].acc);
    grid_acc(WHITE[2]);
    check("OCT+ + the key again: accented", trk[0].step[2].on && trk[0].step[2].acc);
    seq_open("PATTERN");                             /* (owner 2026-11-01) a held step's KNOB 3 is its accent on every
                                                      * steps page: SWING rests */
    {
        int16_t sw = trk[0].p[P_SSWING];
        trk[0].step[2].acc = 0;
        grid_down(WHITE[2]);
        grid_wait(STEP_HOLD_MS + 50u);
        turn(EN_K2, 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
        turn(EN_K2, 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
        grid_up(WHITE[2]);
        check("PATTERN: a step held + KNOB 2: its VELO (112), SWING untouched", trk[0].p[P_SSWING] == sw && step_vel(&trk[0].step[2]) == 112u &&
              trk[0].step[2].on);
    }
}

static void test_grids_pages(void)
{
    ui_host_init();
    press(B_ARP);
    ui_frame();
    release_all();
    check("ARP opens GRIDS 1/2 (MODE X Y CHAOS)", !ui.home && str_eq(cur_page()->title, "GRIDS") && cur_page()->id[0] == G_GMODE);
    snap_page("grids/01_map_page1");
    turn(EN_K1 + 1, 3);
    ui_frame();
    check("GRIDS MAP: KNOB 2 turns X", song.g[G_GX] == 67);
    turn(EN_K1, 1);
    ui_frame();
    check("GRIDS: KNOB 1 switches MODE to EUCL", song.g[G_GMODE] == 1);
    turn(EN_K1 + 1, -2);
    ui_frame();
    check("GRIDS EUCLID: KNOB 2 turns LEN K (X kept)", song.g[G_GLEN1] == 14 && song.g[G_GX] == 67);
    snap_page("grids/03_euclid_page1");
    press(B_ARP);
    ui_frame();
    release_all();
    check("ARP again: GRIDS 2/2 (FIL K FIL S FIL H)", cur_page()->id[0] == G_GFILL1);
    turn(EN_K1 + 2, 5);
    ui_frame();
    check("GRIDS 2/2: KNOB 3 turns FIL H", song.g[G_GFILL3] == 69);
    trk[0].p[P_SRC] = 1;
    trk[5].p[P_SRC] = 1;
    trk[1].p[P_SRC] = 2;
    trk[3].p[P_SRC] = 3;
    ui.force = 1;
    snap_page("grids/04_euclid_page2_routing");
    song.g[G_GMODE] = 0;
    transport_req = 1;
    seq_play_to(1, 6);
    snap_page("grids/02_map_page2_playing");
    press(B_ARP);
    ui_frame();
    release_all();
    snap_page("grids/05_map_page1_playing");
}

/* a track on a Grids channel: STEP / PATTERN / the footer / the LEDs show the channel, read-only */
static void test_src_readonly(void)
{
    uint32_t k, ok = 1;
    ui_host_init();
    trk[0].step[0].on = 1;
    seq_open("PATTERN");
    turn(EN_K1 + 3, 1);
    ui_frame();
    check("PATTERN: KNOB 4 is SHIFT (Plan 2 R7 follow-up; SRC on INSERT 2/2)",
          page_id(cur_page(), 3) == P_SHIFT && trk[0].p[P_SHIFT] == 1 && trk[0].p[P_SRC] == 0);
    trk[0].p[P_SHIFT] = 0;
    for (k = 0; k < NPAGES && (ui.home || page_id(cur_page(), 3) != P_SRC); k++)
        tap(B_FX);
    turn(EN_K1 + 3, 1);
    ui_frame();
    check("INSERT 2/2: KNOB 4 is SRC (STEP -> G-KCK)", str_eq(cur_page()->title, "INSERT") && trk[0].p[P_SRC] == 1);
    snap_page("grids/07_pattern_src_kick");
    song.g[G_GFILL1] = 127;
    seq_open("STEP");
    check("a Grids track's STEP grid shows the channel: MAP, 32 steps on 2 banks", bank_count() == 2u);
    for (k = 0; k < 16u; k++)
        ok &= led_lit(14u + WHITE[k]) == (int)(grids_preview(0, k) & 1u);
    check("the keys' LEDs show the channel's steps", ok);
    snap_page("grids/06_step_grids_track");
    grid_hold(WHITE[3], 0);
    grid_hold_turn(WHITE[3], 3, 2);
    keys(0);
    ui_frame();
    check("keys and hold + knob do nothing on a Grids track", !trk[0].step[3].on && trk[0].step[3].cond == 0 && trk[0].step[0].on);
    song.g[G_GMODE] = 1;
    song.g[G_GLEN1] = 20;
    ui_frame();
    check("EUCLID: the grid shows LEN K steps (20: 2 banks)", bank_count() == 2u && view_len(&trk[0]) == 20u);
    trk[0].p[P_SRC] = 0;
    ui_frame();
    check("SRC back to STEP: its own steps again", bank_count() == 1u && led_lit(14u + WHITE[0]));
    song.g[G_GMODE] = 0;
    trk[0].p[P_SRC] = 1;
    trk[2].p[P_SRC] = 3;
    open_tracks();                                   /* HOME's TRACKS mode */
    check("TRACKS open for the Grids rows screen", !ui.home && cur_page()->scope == SC_MIX && !song.rec);
    transport_req = 1;
    seq_play_to(1, 5);
    snap_page("grids/08_tracks_grids_rows");
}

/* review #2: a step key held while the track changes (ALGO, or a page change) writes nothing into the new track */
static void test_grid_hold_track_change(void)
{
    step_t before;
    ui_host_init();
    trk[0].p[P_SLEN] = 64;
    trk[1].p[P_SLEN] = 16;
    open_step_page();
    press(B_OCTUP);                                  /* bank 2 of T1: steps 17..32 */
    ui_frame();
    release_all();
    trk[0].step[20].on = 1;
    trk[0].step[20].cond = 33;
    before = trk[1].step[20];
    keys(1u << WHITE[4]);                            /* hold T1 step 21 */
    ui_frame();
    turn(EN_ALGO, 1);                                /* T2 while holding */
    ui_frame();
    turn(EN_K1, 2);
    host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    host_ticks += 600u * 1000u * FM1_TICKS_PER_US;   /* and held past the accent time */
    ui_frame();
    keys(0);
    ui_frame();
    check("a held step key, then another track (ALGO): the new track's steps are untouched (also outside its LEN), "
          "the held one too (no tap on the release)",
          song.sel == 1 && !memcmp(&trk[1].step[20], &before, sizeof before) && trk[0].step[20].cond == 33 &&
              trk[0].step[20].on);
}

static void open_comp(int page2)                    /* HOME's second mode, then SELECT until COMP (2/3, or 3/3) */
{
    uint32_t k;
    for (k = 0; k < 8u && (!comp_mode() || (cur_page()->id[0] == G_CATK) != page2); k++)
        if (ui.home || comp_mode())
            sel(ui.home || page2 ? 1 : -1);
        else
            tap(B_HOME);
}

static void test_comp_pages(void)
{
    uint32_t k, pos, fx_comp = 0;
    ui_host_init();
    for (k = 0; k < 12u; k++) {                      /* FX steps through its pages: COMP is not among them */
        press(B_FX);
        ui_frame();
        release_all();
        ui_frame();
        fx_comp |= !ui.home && cur_page()->graph == GR_COMP;
    }
    check("FX no longer reaches COMP", !fx_comp);
    tap(B_HOME);
    check("HOME from FX: the HOME screen (1/3, the mode last shown)", ui.home);
    sel(1);
    check("SELECT: COMP (HOME 2/3: SRC THRSH RATIO REL), HOME lit",
          !ui.home && str_eq(cur_page()->title, "COMP") && cur_page()->fam == FAM_HOME && cur_page()->id[0] == G_CSRC &&
              fam_pages(FAM_HOME, &pos) == 2u && pos == 1u && led_lit(panel.btn[B_HOME]));
    sel(1);
    check("SELECT again: COMP (HOME 3/3: ATK KNEE MKUP)", !ui.home && cur_page()->id[0] == G_CATK);
    tap(B_HOME);
    check("a HOME tap on COMP: back to the HOME screen (mode 2)", ui.home);
    sel(1);
    sel(-1);
    check("SELECT left from COMP 2/3: the HOME screen (mode 2)", ui.home);
    open_comp(0);
    snap_page("comp/01_off");
    turn(EN_K1, 1);
    ui_frame();
    turn(EN_K1 + 1, -2);
    ui_frame();
    check("COMP: KNOB 1 picks the source (T1), KNOB 2 the threshold", song.g[G_CSRC] == 1 && song.g[G_CTHR] == 24);
    open_comp(1);
    turn(EN_K1 + 1, -1);
    ui_frame();
    check("FX again: COMP 2/2 (ATK KNEE MKUP); KNOB 2 sets the knee HARD",
          cur_page()->id[0] == G_CATK && cur_page()->id[2] == G_CMKUP && song.g[G_CKNEE] == 0);
    snap_page("comp/03_page2_curve_hard");
}

/* COMP 3/3's KNOB 4: GHOST (MUTE KEEP HIDE, KEEP at start); the picture shows the source HEARD / GHOST / MUTED */
static void test_comp_ghost_knob(void)
{
    char v[12];
    const char *u;
    int ok = 1;
    ui_host_init();
    song.g[G_CSRC] = 1;
    trk[1].p[P_DUCK] = 1;
    open_comp(1);
    check("COMP 3/3: KNOB 4 is GHOST, KEEP at start, the source HEARD",
          cur_page()->id[3] == G_CGHOST && str_eq(GP[G_CGHOST].label, "GHOST") && song.g[G_CGHOST] == CG_KEEP &&
              str_eq(comp_src_state(), "HEARD"));
    param_format(&GP[G_CGHOST], CG_MUTE, v, &u);
    ok &= str_eq(v, "MUTE");
    param_format(&GP[G_CGHOST], CG_HIDE, v, &u);
    ok &= str_eq(v, "HIDE");
    check("GHOST values: MUTE KEEP HIDE", ok);
    trk[0].p[P_MUTE] = 1;
    ui_frame();
    check("GHOST KEEP, the source muted: GHOST", str_eq(comp_src_state(), "GHOST"));
    snap_page("comp/05_ghost_keep_muted");
    turn(EN_K1 + 3, -1);
    ui_frame();
    check("KNOB 4 down: MUTE; the muted source MUTED", song.g[G_CGHOST] == CG_MUTE && str_eq(comp_src_state(), "MUTED"));
    snap_page("comp/06_ghost_mute_muted");
    trk[0].p[P_MUTE] = 0;
    turn(EN_K1 + 3, 2);
    ui_frame();
    check("KNOB 4 up twice: HIDE; the unmuted source GHOST", song.g[G_CGHOST] == CG_HIDE && str_eq(comp_src_state(), "GHOST"));
    snap_page("comp/07_ghost_hide");
    open_comp(0);
    snap_page("comp/08_ghost_hide_page1");
    song.g[G_CSRC] = 0;
    check("SRC OFF: no source state", str_eq(comp_src_state(), ""));
    song.g[G_CSRC] = 1;
    project_save(0);
    song.g[G_CGHOST] = CG_MUTE;
    (void)proj_load(0, 1);                           /* (a global edit: as DISCARD EDITS? YES) */
    check("GHOST is saved with the project (FDR6)", song.g[G_CGHOST] == CG_HIDE);
    memset(&proj_slot[0], 0, sizeof proj_slot[0]);  /* the slot empty again for the project tests */
}

/* COMP pages: white keys toggle DUCK (lit = ducked), not on the source; with SRC OFF too; elsewhere they play */
static void test_comp_keys(void)
{
    uint32_t a;
    ui_host_init();
    open_comp(0);
    a = hit_age(&trk[1]);
    keys(1u << KEY_TRK_KEY[1]);
    ui_frame();
    keys(0);
    ui_frame();
    check("COMP (SRC OFF): key 2 sets DUCK on T2, no hit, its LED lit",
          trk[1].p[P_DUCK] == 1 && hit_age(&trk[1]) == a && led_lit(14u + KEY_TRK_KEY[1]));
    song.g[G_CSRC] = 1;
    keys(1u << KEY_TRK_KEY[0]);
    ui_frame();
    keys(0);
    ui_frame();
    check("COMP: the source's key (T1) does not toggle DUCK", trk[0].p[P_DUCK] == 0 && !led_lit(14u + KEY_TRK_KEY[0]));
    keys(1u << KEY_TRK_KEY[1]);
    ui_frame();
    keys(0);
    ui_frame();
    check("COMP: key 2 again: DUCK off", trk[1].p[P_DUCK] == 0 && !led_lit(14u + KEY_TRK_KEY[1]));
    trk[1].p[P_DUCK] = trk[3].p[P_DUCK] = trk[4].p[P_DUCK] = 1;
    old_set_model(&trk[1], DM_HATO);
    trk[0].step[0].on = trk[0].step[4].on = trk[0].step[8].on = trk[0].step[12].on = 1;
    trk[1].step[2].on = trk[1].step[6].on = trk[1].step[10].on = trk[1].step[14].on = 1;
    transport_req = 1;
    seq_play_to(0, 1);
    snap_page("comp/02_pumping");
    song.g[G_CMKUP] = 127;                           /* MKUP at the end: Streams' limiter */
    seq_play_to(0, 5);
    snap_page("comp/04_limiter");
    tap(B_HOME);                                     /* a HOME tap on COMP: the HOME screen */
    track_select(2);                                 /* (pads, user 2026-12-09: the keys play the SELECTED track) */
    a = hit_age(&trk[2]);
    keys(1u << KEY_TRK_KEY[2]);
    ui_frame();
    keys(0);
    check("leaving COMP: the keys play again (the selected track, pads)", hit_age(&trk[2]) != a);
}

/* TOOLS: CLR* clears every pattern and its settings (sounds untouched); INIT* puts everything at power-on;
 * both arm on the first detent and act on the second */
static void test_tools_all(void)
{
    uint32_t k;
    ui_host_init();
    old_set_model(&trk[2], DM_CONGA);
    trk[2].p[P_E0] = 7;
    trk[2].p[P_LEVEL] = 90;
    trk[2].p[P_DIST] = 50;
    trk[2].step[3].on = 1;
    trk[2].step[3].cond = 33;
    trk[2].p[P_SLEN] = 12;
    trk[2].p[P_SDIV] = 1;
    trk[2].p[P_SSWING] = 40;
    trk[2].p[P_SRC] = 2;
    trk[5].step[0].on = 1;
    song.g[G_BPM] = 140;
    song.g[G_GX] = 99;
    song.g[G_CSRC] = 3;
    for (k = 0; k < NPAGES && (ui.home || !str_eq(cur_page()->title, "TOOLS")); k++) {
        tap(B_SAVE);                                 /* (SAVE opens its pages on the release: 2026-10-26) */
    }
    turn(EN_K1 + 2, 1);
    ui_frame();
    check("TOOLS CLR*: the first detent only arms", trk[2].step[3].on && trk[5].step[0].on);
    turn(EN_K1 + 2, 1);
    ui_frame();
    check("TOOLS CLR*: every pattern cleared, LEN 16 / DIV 1/16 / SWG 0 / SRC STEP",
          !trk[2].step[3].on && trk[2].step[3].cond == 0 && !trk[5].step[0].on && trk[2].p[P_SLEN] == 16 &&
              trk[2].p[P_SDIV] == TP[P_SDIV].def && trk[2].p[P_SSWING] == 0 && trk[2].p[P_SRC] == 0);
    check("TOOLS CLR*: sounds, FX, Grids, COMP and BPM untouched",
          trk[2].p[P_E5] == 60 + DM_CONGA - 1 && trk[2].p[P_E0] == 7 && trk[2].p[P_LEVEL] == 90 && trk[2].p[P_DIST] == 50 &&
              song.g[G_BPM] == 140 && song.g[G_GX] == 99 && song.g[G_CSRC] == 3);
    snap_page("tools_all");
    transport_req = 1;
    ui_frame();
    song.rec = 4u;
    song.master_q12 = 900;
    turn(EN_K1 + 3, 1);
    ui_frame();
    check("TOOLS INIT*: the first detent only arms", trk[2].p[P_E5] == 60 + DM_CONGA - 1);
    turn(EN_K1 + 3, 1);
    ui_frame();
    ui_frame();
    check("TOOLS INIT*: everything at power-on (kit, sounds, BPM, Grids, COMP), stopped, nothing armed",
          trk[2].p[P_E4] == KIT_SET[2] && trk[2].p[P_E5] == DMODELS[DM_SMPL].edit[5].def && trk[2].p[P_LEVEL] == TP[P_LEVEL].def && trk[2].p[P_DIST] == 0 &&
              song.g[G_BPM] == GP[G_BPM].def && song.g[G_GX] == GP[G_GX].def && song.g[G_CSRC] == 0 &&
              !song.playing && song.rec == 0 && song.sel == 0);
    check("TOOLS INIT*: the volume knob's level is kept", song.master_q12 == 900u);
}

/* the sample layer lives in EDIT: OCT+ on a SOUND page opens LAYER 1/2, EDIT steps LAYER 1/2 <-> 2/2 (the EDIT
 * LED blinks), OCT- goes back to the SOUND page it came from; EDIT from elsewhere opens SOUND */
static void tap(uint32_t b)
{
    press(b);
    ui_frame();
    release_all();
    ui_frame();
}
/* SOUND page n (0: the SAMPLE page SET SLOT PLAY CUT, 1: TUNE DECAY TONE DRIVE, ...; Plan 2 R3) */
static void open_snd_page(uint32_t n)
{
    tap(B_EDIT);
    ui.page = (uint8_t)(page_first(FAM_SND) + n);
    ui.fam_last[FAM_SND] = ui.page;
    ui.force = 1;
    ui_frame();
}

static void test_layer_in_edit(void)
{
    uint32_t k, on = 0, off = 0, a, b;
    ui_host_init();
    tap(B_EDIT);
    tap(B_EDIT);                                     /* SOUND 2/3 */
    k = ui.page;
    tap(B_OCTUP);
    check("EDIT: OCT+ opens LAYER 1/2", str_eq(cur_page()->title, "LAYER") && cur_page()->id[0] == P_LSET);
    for (k = 0; k < 40u; k++) {                      /* the EDIT LED blinks while in the layer (2 s, 50 ms frames) */
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
        if (led_lit(panel.btn[B_EDIT]))
            on++;
        else
            off++;
    }
    check("LAYER: the EDIT LED blinks", on > 5u && off > 5u);
    snap_page("layer_in_edit");
    tap(B_EDIT);
    check("LAYER: EDIT steps to LAYER 2/2", str_eq(cur_page()->title, "LAYER") && cur_page()->id[0] == P_LDEC);
    tap(B_EDIT);
    check("LAYER: EDIT again back to LAYER 1/2", cur_page()->id[0] == P_LSET);
    tap(B_OCTDN);
    check("LAYER: OCT- back to the SOUND page it came from (2/3)", str_eq(cur_page()->title, "SOUND") &&
                                                                      ui.page == page_first(FAM_SND) + 1u);
    ui_frame();
    check("SOUND: the EDIT LED is steady again", led_lit(panel.btn[B_EDIT]));
    tap(B_OCTUP);
    a = hit_age(&trk[0]);
    b = hit_age(&trk[2]);
    keys(1u << KEY_TRK_KEY[2]);
    ui_frame();
    keys(0);
    ui_frame();
    check("LAYER: a white key plays the selected track, no selection change (pads, user 2026-12-09)",
          song.sel == 0 && hit_age(&trk[0]) != a && hit_age(&trk[2]) == b &&
              str_eq(cur_page()->title, "LAYER"));
    tap(B_FX);
    tap(B_EDIT);
    check("EDIT from another section opens SOUND, not the layer", str_eq(cur_page()->title, "SOUND"));
}

/* the LFO button (fixes 2026-10-21 item 3): one page set with both LFOs, LFO 1 on KNOB 1-2 and LFO 2 on KNOB 3-4
 * (WAVE RATE, MORPH PHASE, TRIG MODE), then DEST: the track's 4 slots (KNOB 1 the slot, 2 SRC, 3 DEST, 4 DEPTH). OCT-
 * does nothing there any more; OCT+ the RATE MODE of the LFO turned last (DEST: the slot's source) */
static void test_lfo_pages(void)
{
    uint32_t w, k, pos, on = 0;
    char v[12];
    const char *u;
    ui_host_init();
    tap(B_LFO);
    check("LFO opens LFO 1/4: WAVE RATE of LFO 1, WAVE RATE of LFO 2",
          str_eq(cur_page()->title, "LFO") && page_id(cur_page(), 0) == P_LFO1 + LF_WAVE &&
              page_id(cur_page(), 1) == P_LFO1 + LF_RATE && page_id(cur_page(), 2) == P_LFO2 + LF_WAVE &&
              page_id(cur_page(), 3) == P_LFO2 + LF_RATE && fam_pages(FAM_LFO, &pos) == 4u && pos == 1u);
    param_format(&TP[P_LFO1 + LF_RATE], 23, v, &u);
    check("LFO RATE in SYNC: 23 = 1BAR", str_eq(v, "1BAR"));
    tap(B_OCTUP);
    param_format(&TP[P_LFO1 + LF_RATE], 127, v, &u);
    check("OCT+ on an LFO page (nothing turned yet): LFO 1 -> Hz (RATE 127 = 40.0 Hz)",
          TSEL->p[P_LFO1 + LF_MODE] == LM_HZ && TSEL->p[P_LFO2 + LF_MODE] == LM_SYNC && str_eq(v, "40.0") &&
              str_eq(u, "Hz"));
    turn(EN_K3, 1);
    ui_frame();
    tap(B_OCTUP);
    check("KNOB 3 turns LFO 2's WAVE; OCT+ then switches LFO 2's mode only",
          TSEL->p[P_LFO2 + LF_WAVE] == LW_TRI && TSEL->p[P_LFO2 + LF_MODE] == LM_HZ &&
              TSEL->p[P_LFO1 + LF_MODE] == LM_HZ);
    tap(B_OCTDN);
    check("OCT- on an LFO page: nothing (the same page, the same knobs)",
          ui.page == page_first(FAM_LFO) && page_id(cur_page(), 0) == P_LFO1 + LF_WAVE &&
              TSEL->p[P_LFO2 + LF_MODE] == LM_HZ && TSEL->p[P_LFO1 + LF_MODE] == LM_HZ);
    ui_frame();
    check("LFO pages: OCT+ breathes (it switches a RATE MODE), OCT- dark (merge of items 3 and 5)",
          led_breathes(panel.btn[B_OCTUP]) && !led_on(panel.btn[B_OCTUP]) && !led_on(panel.btn[B_OCTDN]) &&
              !led_breathes(panel.btn[B_OCTDN]));
    for (k = 0; k < 40u; k++) {                      /* the LFO LED steady (2 s, 50 ms frames) */
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
        on += led_lit(panel.btn[B_LFO]);
    }
    check("LFO pages: the LFO LED steady", on == 40u);
    snap_page("lfo/page1_wave_rate");
    tap(B_LFO);
    check("LFO again: 2/4 MORPH PHASE of LFO 1, MORPH PHASE of LFO 2",
          page_id(cur_page(), 0) == P_LFO1 + LF_MORPH && page_id(cur_page(), 1) == P_LFO1 + LF_PHASE &&
              page_id(cur_page(), 2) == P_LFO2 + LF_MORPH && page_id(cur_page(), 3) == P_LFO2 + LF_PHASE &&
              fam_pages(FAM_LFO, &pos) == 4u && pos == 2u);
    snap_page("lfo/page2_morph_phase");
    tap(B_LFO);
    check("3/4: TRIG MODE of LFO 1, TRIG MODE of LFO 2",
          page_id(cur_page(), 0) == P_LFO1 + LF_TRIG && page_id(cur_page(), 1) == P_LFO1 + LF_MODE &&
              page_id(cur_page(), 2) == P_LFO2 + LF_TRIG && page_id(cur_page(), 3) == P_LFO2 + LF_MODE);
    turn(EN_K2, 1);
    ui_frame();
    check("KNOB 2 on 3/4: LFO 1's MODE (Hz -> TIME)", TSEL->p[P_LFO1 + LF_MODE] == LM_TIME);
    snap_page("lfo/page3_trig_mode");
    tap(B_LFO);
    check("4/4 DEST: KNOB 1 the slot (1), 2 SRC 3 DEST 4 DEPTH of slot 1 (LFO 1's own DEST and DEPTH)",
          str_eq(cur_page()->title, "DEST") && fam_pages(FAM_LFO, &pos) == 4u && pos == 4u && song.lslot == 0u &&
              page_id(cur_page(), 0) == 0xFFu && page_id(cur_page(), 1) == P_LSRC1 &&
              page_id(cur_page(), 2) == P_LFO1 + LF_DEST && page_id(cur_page(), 3) == P_LFO1 + LF_DEPTH);
    turn(EN_K3, 3);
    ui_frame();
    param_format(&TP[P_LFO1 + LF_DEST], TSEL->p[P_LFO1 + LF_DEST], v, &u);
    check("slot 1's DEST shows the track's knob by its label (SAMPL: DEST 3 = TONE)", str_eq(v, "TONE"));
    turn(EN_K1, 2);
    ui_frame();
    check("KNOB 1: slot 3 (its SRC DEST DEPTH on KNOB 2-4)", song.lslot == 2u && page_id(cur_page(), 1) == P_LS3SRC &&
                                                                 page_id(cur_page(), 2) == P_LS3DEST &&
                                                                 page_id(cur_page(), 3) == P_LS3DEPTH);
    turn(EN_K2, 1);
    ui_frame();
    turn(EN_K3, 2);
    ui_frame();
    turn(EN_K4, 8);
    ui_frame();
    check("slot 3: SRC LFO 2, DEST 2, DEPTH 8; slot 1 kept",
          TSEL->p[P_LS3SRC] == 1 && TSEL->p[P_LS3DEST] == 2 && TSEL->p[P_LS3DEPTH] == 8 &&
              TSEL->p[P_LFO1 + LF_DEST] == 3 && TSEL->p[P_LSRC1] == 0);
    tap(B_OCTUP);
    check("OCT+ on DEST: the selected slot's source (LFO 2) Hz -> TIME", TSEL->p[P_LFO2 + LF_MODE] == LM_TIME &&
                                                                         TSEL->p[P_LFO1 + LF_MODE] == LM_TIME);
    turn(EN_K1, 5);
    ui_frame();
    check("KNOB 1 stops at slot 4", song.lslot == 3u && page_id(cur_page(), 3) == P_LS4DEPTH);
    turn(EN_K1, -1);
    ui_frame();
    render_mix(0, 0, CTL * 20);
    snap_page("lfo/dest_page");
    {
        uint32_t s0 = song.sel, h0 = hit_age(&trk[s0]);
        keys(1u << KEY_TRK_KEY[3]);
        ui_frame();
        keys(0);
        ui_frame();
        check("DEST: a white key plays the selected track, no selection change (the slot stays) (pads, user 2026-12-09)",
              song.sel == s0 && hit_age(&trk[s0]) != h0 && song.lslot == 2u && str_eq(cur_page()->title, "DEST"));
    }
    tap(B_LFO);
    check("LFO on DEST: back to 1/4", ui.page == page_first(FAM_LFO));
    for (w = 0; w < LW_COUNT; w++) {                 /* every waveform's page: LFO 1 this wave on TONE, LFO 2 the
                                                      * next one on LVL, playing */
        char name[40];
        uint32_t w2 = (w + 1u) % LW_COUNT;
        ui_host_init();
        TSEL->p[P_LFO1 + LF_WAVE] = (int16_t)w;
        TSEL->p[P_LFO1 + LF_MORPH] = 64;
        TSEL->p[P_LFO1 + LF_DEST] = 3;
        TSEL->p[P_LFO1 + LF_DEPTH] = 40;
        TSEL->p[P_LFO1 + LF_MODE] = LM_HZ;           /* ~8 Hz: the random waves' trail fills in the frames below */
        TSEL->p[P_LFO1 + LF_RATE] = 100;
        TSEL->p[P_LFO2 + LF_WAVE] = (int16_t)w2;
        TSEL->p[P_LFO2 + LF_DEST] = 9;
        TSEL->p[P_LFO2 + LF_DEPTH] = -30;
        TSEL->p[P_LFO2 + LF_MODE] = LM_HZ;
        TSEL->p[P_LFO2 + LF_RATE] = 90;
        TSEL->p[P_LFO2 + LF_TRIG] = LT_FREE;
        tap(B_LFO);
        transport_req = 1;
        seq_play_to(0, 3);
        for (k = 0; k < 300u; k++)
            ui_frame();
        {
            uint32_t j;
            snprintf(name, sizeof name, "lfo/%02u_%s", (unsigned)w, N_LWAVE[w]);
            for (j = 4; name[j]; j++)                /* file names: S&H -> SnH, EXP+ -> EXPu, EXP- -> EXPd */
                name[j] = name[j] == '&' ? 'n' : name[j] == '+' ? 'u' : name[j] == '-' ? 'd' : name[j];
        }
        snap_page(name);
    }
}

/* S&H / WANDER / RWALK: a scope, the live value as a dot at the right edge of the LFO's half and its trail to the
 * left; each LFO its own */
static void test_lfo_trail(void)
{
    static int16_t seen[4000];
    uint32_t k, n = 0, ok = 1, distinct = 0, y, n2;
    int32_t prev = 99999;
    ui_host_init();
    TSEL->p[P_LFO1 + LF_WAVE] = LW_SH;
    TSEL->p[P_LFO1 + LF_DEST] = 9;
    TSEL->p[P_LFO1 + LF_DEPTH] = 64;
    TSEL->p[P_LFO1 + LF_TRIG] = LT_FREE;
    TSEL->p[P_LFO1 + LF_MODE] = LM_HZ;
    for (k = 0; k < 127u && LR_HZ_X100[k] < 1000u; k++)   /* ~10 Hz: ~140 frames (blocks) a cycle */
        ;
    TSEL->p[P_LFO1 + LF_RATE] = (int16_t)k;
    TSEL->p[P_LFO2 + LF_WAVE] = LW_RWALK;            /* LFO 2: its own trail */
    TSEL->p[P_LFO2 + LF_DEST] = 10;
    TSEL->p[P_LFO2 + LF_DEPTH] = 64;
    TSEL->p[P_LFO2 + LF_TRIG] = LT_FREE;
    TSEL->p[P_LFO2 + LF_MODE] = LM_HZ;
    TSEL->p[P_LFO2 + LF_RATE] = (int16_t)k;
    tap(B_LFO);
    for (k = 0; k < 600u; k++) {
        ui_frame();
        seen[n++] = (int16_t)(lfo_out(TSEL, 0) >> 1);
    }
    for (k = 0; k < ui.tr_n[0]; k++) {               /* every trail point is a value the LFO had */
        int16_t tv = ui.tr[0][(ui.tr_h[0] + LTR_N - ui.tr_n[0] + k) % LTR_N];
        uint32_t j, f = 0;
        for (j = 0; j < n && !f; j++)
            f = seen[j] == tv;
        ok &= f;
        distinct += tv != prev;
        prev = tv;
    }
    printf("     LFO trail: %u points, %u changes; LFO 2's %u points\n", (unsigned)ui.tr_n[0], (unsigned)distinct,
           (unsigned)ui.tr_n[1]);
    check("LFO S&H trail: full width, made of the LFO's values, several steps", ui.tr_n[0] == LTR_N && ok && distinct >= 3u);
    check("LFO 2 (RWALK) has its own full trail", ui.tr_n[1] == LTR_N);
    y = (uint32_t)(Y_GRAPH + G_OY + LG_CY - lfo_out(TSEL, 0) * LG_A / 32767);
    check("LFO S&H: the dot at the right edge of LFO 1's half at the live value",
          fb[y * 240u + LG_X0 + LTR_N - 1u] == C_INK);
    check("LFO 1/4 shows TRIG and the routing too (the line under the pictures)",
          ui.page == page_first(FAM_LFO) && fb_lit(Y_GRAPH + G_OY + 84u, Y_GRAPH + G_OY + 96u) > 40u);
    snap_page("lfo/trail_SnH");
    n2 = ui.tr_n[1];
    TSEL->p[P_LFO1 + LF_WAVE] = LW_WANDER;
    ui_frame();
    check("LFO trail: LFO 1's wave changed starts its trail over, LFO 2's goes on", ui.tr_n[0] <= 1u && ui.tr_n[1] >= n2);
    track_select(2);                                 /* (pads, user 2026-12-09: the keys no longer select a track) */
    ui_frame();
    check("LFO trail: another track starts both over", ui.tr_n[0] <= 1u && ui.tr_n[1] <= 1u);
}

/* the EDIT gauge marker: a modulated knob shows its live value */
static void test_lfo_edit_marker(void)
{
    int32_t mv = -1;
    ui_host_init();
    TSEL->p[P_LFO1 + LF_WAVE] = LW_SQUARE;
    TSEL->p[P_LFO1 + LF_MODE] = LM_HZ;
    TSEL->p[P_LFO1 + LF_RATE] = 60;
    TSEL->p[P_LFO1 + LF_DEST] = 2;                   /* DECAY */
    TSEL->p[P_LFO1 + LF_DEPTH] = 40;
    TSEL->p[P_E1] = 64;                              /* (mid-range: SAMPL's default 127 would clamp the upper half) */
    tap(B_EDIT);
    render_mix(0, 0, CTL * 50);
    check("EDIT: a modulated knob reports its live value (for the gauge marker)",
          lfo_live(TSEL, P_E1, &mv) && mv != TSEL->p[P_E1]);
    snap_page("lfo/90_edit_marker");
}

static void test_grid_keys(void)
{
    uint32_t a;
    ui_host_init();
    open_step_page();
    check("SEQ opens the STEP grid (keys belong to it)", str_eq(cur_page()->title, "STEP") && song.seq_mode);
    a = dvage;
    keys(1u << WHITE[2]);                            /* the third white key, A3 */
    ui_frame();
    keys(0);
    ui_frame();
    check("grid: the third white key (A3) sets step 3 on, no drum hit",
          trk[0].step[2].on && !trk[0].step[2].acc && dvage == a);
    {
        uint32_t i, others = 0;
        for (i = 0; i < NSTEP; i++)                  /* only step 3 on: only its key is lit */
            trk[0].step[i].on = i == 2;
        ui_frame();
        for (i = 0; i < 27u; i++)
            others += i != WHITE[2] && led_lit(14u + i);
        check("grid: step 3's LED is the third white key's (A3), no other key lit", led_lit(14u + WHITE[2]) && !others);
    }
    keys(1u << WHITE[2]);
    ui_frame();
    keys(0);
    ui_frame();
    check("grid: a second tap turns the step off", !trk[0].step[2].on && !trk[0].step[2].acc);
    trk[0].p[P_SLEN] = 64;
    press(B_OCTUP);
    ui_frame();
    release_all();
    keys(1u << 0);
    ui_frame();
    keys(0);
    ui_frame();
    check("grid: OCT+ moves to bank 2 (white key 1 = step 17)", ui.bank == 1 && trk[0].step[16].on);
    {
        uint32_t i, on0 = 0, on1 = 0;
        for (i = 0; i < NSTEP; i++)
            on0 += trk[0].step[i].on + trk[0].step[i].acc;
        keys(1u << 1 | 1u << 3 | 1u << 20 | 1u << 25);  /* black keys: F#3 G#3 C#5 F#5 */
        ui_frame();
        keys(0);
        ui_frame();
        for (i = 0; i < NSTEP; i++)
            on1 += trk[0].step[i].on + trk[0].step[i].acc;
        check("grid: black keys change no step", on0 == on1);
    }
    keys(1u << WHITE[15]);                           /* G5, the 16th white key: step 32 of bank 2 */
    ui_frame();
    keys(0);
    ui_frame();
    check("grid: the 16th white key (G5) is step 16 of the bank", trk[0].step[31].on);
    press(B_SEQ);                                    /* PATTERN page: the keys stay the steps (user, 2026-10-08) */
    ui_frame();
    release_all();
    ui_frame();                                      /* (the page on SEQ's release) */
    check("PATTERN page: the keys stay the steps", str_eq(cur_page()->title, "PATTERN") && song.seq_mode == 1u);
}

static void test_bank_follows_len(void)
{
    ui_host_init();
    trk[0].p[P_SLEN] = 64;
    open_step_page();
    tap(B_OCTUP);                                    /* (the bank on OCT+'s release: item 1) */
    tap(B_OCTUP);
    tap(B_OCTUP);
    check("bank 4 of 64 steps", ui.bank == 3);
    trk[0].p[P_SLEN] = 20;                           /* LEN shortened elsewhere (knob, project) */
    ui_frame();
    check("shorter LEN: the bank follows (20 steps = banks 1..2)", ui.bank == 1);
    keys(1u << WHITE[10]);                           /* step 27 > LEN: ignored */
    ui_frame();
    keys(0);
    ui_frame();
    check("grid: a key past LEN changes nothing", !trk[0].step[26].on);
}

/* HOME's two modes (spec §3): 1 TRACKS (the mixer: TRACK LEVEL LEN PAN, the keys as on TRACKS), 2 HOME (the scope,
 * the selected track's macros); a HOME tap on HOME toggles them, elsewhere it opens the mode last shown; power-on:
 * TRACKS */
static void test_home_modes(void)
{
    uint32_t k;
    safe_boot(0);                                    /* power-on */
    ui_frame();
    check("power-on: HOME's TRACKS mode (the TRACKS mixer, the footer TRACKS), HOME lit, REC dark",
          mix_mode() && !ui.home && str_eq(cur_page()->title, "TRACKS") && fam_pages(cur_page()->fam, &k) == 1u &&
              led_lit(panel.btn[B_HOME]) && !led_lit(panel.btn[B_REC]) && song.seq_mode == 1u);
    snap_page("fixes/home_tracks");
    turn(EN_K1, 1);
    ui_frame();
    check("TRACKS mode: KNOB 1 selects the track", song.sel == 1);
    turn(EN_K1, -1);
    ui_frame();
    tap(B_HOME);
    check("a HOME tap on TRACKS: HOME's second mode (the HOME screen), HOME lit, the pads (seq_mode 4)", ui.home &&
          !mix_mode() && led_lit(panel.btn[B_HOME]) && song.seq_mode == 4u);
    snap_page("fixes/home_mode2");
    tap(B_HOME);
    check("a HOME tap on the HOME screen: TRACKS again", mix_mode());
    tap(B_EDIT);
    tap(B_HOME);
    check("from EDIT a HOME tap opens HOME in the mode last shown (TRACKS)", mix_mode());
    tap(B_HOME);
    tap(B_GLO);
    tap(B_HOME);
    check("from GLO a HOME tap opens HOME in the mode last shown (the HOME screen)", ui.home);
    sel(1);
    sel(1);
    tap(B_SEQ);
    tap(B_HOME);
    check("COMP 3/3, then SEQ, then HOME: the HOME screen (COMP is the second mode's)", ui.home);
    tap(B_HOME);
    hold(B_HOME);                                    /* the menu over TRACKS, and closed again */
    check("HOME held on TRACKS: the menu", ui.menu == 1u);
    hold(B_HOME);
    check("the menu closed: HOME in the mode last shown (TRACKS)", !ui.menu && mix_mode());
    {
        static const uint8_t B[] = {B_EDIT, B_FX, B_SEQ, B_GLO, B_SAVE, B_ARP, B_LFO, B_ENV, B_SCL, B_REC};
        uint32_t b, any = 0;
        for (b = 0; b < sizeof B; b++) {             /* each button tapped on and on: never TRACKS */
            ui_host_init();
            for (k = 0; k < 4u; k++) {
                tap(B[b]);
                any |= (uint32_t)mix_mode();
            }
            transport_req = 2;
            ui_frame();
        }
        check("no page button and no REC opens TRACKS (HOME's)", !any);
    }
    ui_host_init();                                  /* the screens with a pattern: TRACKS, then HOME's second mode */
    kit_session();
    open_tracks();
    snap_page("fixes/home_tracks_kit");
    tap(B_HOME);
    snap_page("fixes/home_mode2_kit");
    transport_req = 2;
    ui_frame();
}

/* REC (spec §4): a tap arms / disarms the selected track on every screen (it never starts play: PLAY does); never
 * opens TRACKS; the menu, NAME and a confirm keep it. The selected track on every page (REC ALL removed, test_rec_selected) */
static void test_rec_everywhere(void)
{
    static const struct { const char *what; uint32_t btn, n; } S[] = {
        {"HOME (mode 2)", B_HOME, 0}, {"HOME's TRACKS mode", B_HOME, 1}, {"EDIT", B_EDIT, 1}, {"FX", B_FX, 1},
        {"GLO", B_GLO, 1}, {"SEQ PATTERN", B_SEQ, 2}, {"LFO", B_LFO, 1}, {"SAVE", B_SAVE, 1},
    };
    uint32_t i, j, pg, home;
    char what[96];
    for (i = 0; i < sizeof S / sizeof S[0]; i++) {
        ui_host_init();
        for (j = 0; j < S[i].n; j++)
            tap(S[i].btn);
        turn(EN_ALGO, 1);                            /* track 2 */
        ui_frame();
        pg = ui.page;
        home = ui.home;
        tap(B_REC);
        ui_frame();
        snprintf(what, sizeof what, "%s: a REC tap arms track 2 (T2 REC ARMED), no play, the screen stays, REC lit",
                 S[i].what);
        check(what, song.rec == 2u && str_eq(ui.msg, "T2 REC ARMED") && !song.playing && !transport_req &&
                    ui.page == pg && ui.home == home && led_lit(panel.btn[B_REC]));
        tap(B_REC);
        snprintf(what, sizeof what, "%s: a REC tap again disarms it (T2 REC OFF, still stopped), REC dark", S[i].what);
        check(what, song.rec == 0u && str_eq(ui.msg, "T2 REC OFF") && !song.playing && ui.page == pg &&
                    ui.home == home && !led_lit(panel.btn[B_REC]));
        transport_req = 2;
        ui_frame();
    }
    ui_host_init();
    tap(B_EDIT);
    pg = ui.page;
    hold(B_REC);
    check("REC held long off the SEQ pages: no dialog; a fill while held, no tap on the release (spec 2026-10-26: was "
          "REC ALL)", !ui.confirm && song.rec == 0u && !fill_on && ui.page == pg);
    transport_req = 2;
    ui_frame();
    ui_host_init();
    hold(B_HOME);                                    /* the menu */
    tap(B_REC);
    check("REC in the menu: nothing", ui.menu == 1u && song.rec == 0u && !song.playing);
    hold(B_HOME);
    ui_host_init();
    trk[0].step[0].on = 1;
    seq_open("STEP");
    hold(B_REC);                                     /* REC held on SEQ: CLEAR TRACK? */
    tap(B_REC);
    check("REC on the CLEAR TRACK dialog: nothing (the dialog stays)", ui.confirm == 1u && song.rec == 0u);
    tap(B_OCTDN);
    check("REC held on SEQ: the CLEAR TRACK dialog still (OCT- keeps the steps)", !ui.confirm && trk[0].step[0].on);
}

/* upstream 1.0 (project.c "STOP TO SAVE"): a flash erase silences the audio and stalls the sequencer, so no project
 * is saved while playing, and a settings save waits until the transport stops */
static void test_no_save_while_playing(void)
{
    uint32_t k;
    ui_host_init();
    memset(proj_slot, 0, sizeof proj_slot);
    transport_req = 1;
    ui_frame();
    for (k = 0; k < 8u && (ui.home || page_id(cur_page(), 0) != G_SLOT); k++)
        tap(B_SAVE);
    turn(EN_K1 + 3, 1);                              /* SAVE: GO, and GO again */
    ui_frame();
    turn(EN_K1 + 3, 1);
    ui_frame();
    check("SAVE while playing: refused (STOP TO SAVE), the slot stays empty",
          song.playing && str_eq(ui.msg, "STOP TO SAVE") && !project_used(0));
    settings_save();
    check("a settings save while playing waits", ui.persist_pending == 1u);
    transport_req = 2;
    ui_frame();
    ui_frame();
    check("... and is written once stopped", !song.playing && ui.persist_pending == 0u);
    turn(EN_K1 + 3, 1);
    ui_frame();
    turn(EN_K1 + 3, 1);
    ui_frame();
    check("SAVE stopped: saved", project_used(0));
    memset(proj_slot, 0, sizeof proj_slot);
}

/* upstream 1.0 / 1.1.5 (#23 / #52): knob acceleration only for a turn going on in one direction over a wide range; the
 * first detents, a single quick detent (a bounce) and a reversal are one step each; at most x8 (x4 over a range of 64 or
 * less); MENU switches it off (the curve against upstream's: tests/accel_test.c) */
static int32_t acc_at(int32_t s, int32_t range, uint32_t gap_ms)
{
    host_ticks += gap_ms * 1000u * FM1_TICKS_PER_US;
    return accel(EN_K1, s, range);
}

static void test_knob_accel(void)
{
    int32_t r[6];
    uint32_t k, ok = 1;
    ui_host_init();
    settings.accel = 1;
    for (k = 0; k < 4u; k++)
        ok &= acc_at(1, 127, 100) == 1;
    check("accel: a slow turn (100 ms a detent): one step per detent", ok);
    for (k = 0; k < 6u; k++)                         /* a new turn (after a pause), fast */
        r[k] = acc_at(1, 127, k ? 8u : 300u);
    printf("     accel, a new fast turn (8 ms a detent): %d %d %d %d %d %d\n", r[0], r[1], r[2], r[3], r[4], r[5]);
    check("accel: a fast turn speeds up after its first detents, at most x8",
          r[0] == 1 && r[1] == 1 && r[5] > 1 && r[5] <= 8);
    for (k = 0; k < 6u; k++)                         /* the same over a range of 64: at most x4 */
        r[k] = acc_at(1, 64, k ? 8u : 300u);
    check("accel: over a range of 64 or less, at most x4", r[0] == 1 && r[5] > 1 && r[5] <= 4);
    check("accel: a reversal is one step", acc_at(-1, 127, 8) == -1);
    check("accel: a single quick detent after a pause (a bounce) is one step", acc_at(1, 127, 300) == 1 && acc_at(1, 127, 8) == 1);
    for (k = 0, ok = 1; k < 6u; k++)
        ok &= acc_at(1, 32, 8) == 1;
    check("accel: a small range (32 or less) is never accelerated", ok);
    settings.accel = 0;
    for (k = 0, ok = 1; k < 6u; k++)
        ok &= acc_at(1, 127, 8) == 1;
    check("accel: KNOB ACCEL OFF: one step per detent", ok);
    settings.accel = 1;
    {
        const panel_t keep = panel;
        panel.btn[1] = panel.btn[0];                 /* a calibration with one button learned twice */
        panel_init();
        check("calibration: a button learned twice falls back to the default table", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
        panel = keep;
        panel.enc[2] = panel.enc[1];
        panel_init();
        check("calibration: a knob learned twice falls back to the default table", !memcmp(&panel, &PANEL_DEFAULT, sizeof panel));
        panel = keep;
    }
}

/* HOME's TRACKS mode: a white key is a step of the selected track (nothing armed); the mutes themselves
 * (track_mute_toggle: a mute cuts what rings; NEXT BAR waits for the bar, at once when stopped) until the MUTE screen
 * drives them; leaving TRACKS the keys play again and the mutes stay */
static void test_quick_mute(void)
{
    uint32_t a, k, ok = 1;
    ui_host_init();
    settings.mutebar = 0;
    open_tracks();
    trk[5].p[P_MUTE] = 1;
    a = hit_age(&trk[2]);
    keys(1u << KEY_TRK_KEY[2]);
    ui_frame();
    keys(0);
    ui_frame();
    check("TRACKS: white key 3 is step 3 of the selected track: no select, no mute, no sound",
          song.sel == 0 && trk[2].p[P_MUTE] == 0 && hit_age(&trk[2]) == a && trk[0].step[2].on);
    for (k = 0; k < NTRK; k++)
        ok &= led_lit(14u + KEY_TRK_KEY[k]) == trk[0].step[k].on;
    check("TRACKS: the keys show the steps, not the mutes", ok);
    drum_hit(&trk[2], 127);                          /* track 3 ringing */
    track_mute_toggle(2);
    for (k = 0; k < 5u; k++)
        ui_frame();
    check("a mute: track 3 muted, its ringing voice cut", trk[2].p[P_MUTE] == 1 && !trk[2].v[0].active &&
          !trk[2].v[1].active);
    track_mute_toggle(2);
    check("again: unmuted", trk[2].p[P_MUTE] == 0);
    settings.mutebar = 1;                            /* MUTE: NEXT BAR */
    transport_req = 1;
    seq_play_to(0, 2);
    track_mute_toggle(0);
    ui_frame();
    check("NEXT BAR while playing: the mute waits (track 1 not muted yet)", trk[0].p[P_MUTE] == 0 && (song.mute_q & 1u));
    seq_play_to(0, 15);
    check("still waiting on the bar's last step", trk[0].p[P_MUTE] == 0);
    seq_play_to(0, 0);
    check("at the bar (track 1's step 1): track 1 muted", trk[0].p[P_MUTE] == 1 && !song.mute_q);
    settings.mutebar = 0;
    track_mute_toggle(0);
    check("NOW while playing: unmuted at once", trk[0].p[P_MUTE] == 0);
    transport_req = 2;
    ui_frame();
    settings.mutebar = 1;
    track_mute_toggle(3);
    ui_frame();
    check("NEXT BAR but stopped: a mute is at once", trk[3].p[P_MUTE] == 1);
    settings.mutebar = 0;
    tap(B_HOME);                                     /* HOME's second mode: keys play again; track 6 stays muted */
    a = hit_age(&trk[0]);
    keys(1u << KEY_TRK_KEY[0]);
    ui_frame();
    keys(0);
    ui_frame();
    check("leaving TRACKS: the keys play again, the mutes stay", ui.home && hit_age(&trk[0]) != a &&
          trk[5].p[P_MUTE] == 1 && trk[0].p[P_MUTE] == 0);
}

/* spec §5: the MUTE screen. GLO tapped (let go within 0.4 s, no key meanwhile): the GLOBAL pages, on the release; GLO
 * held 0.4 s, or a key pressed with it: the MUTE screen while GLO is held (the white keys F3..F4 toggle the tracks'
 * mutes, top C# / D# the mode; the keys play nothing); let go: the screen before */
static uint32_t glo_bit(void) { return 1u << panel.btn[B_GLO]; }
static void glo_hold_frames(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_in.buttons |= glo_bit();
        ui_frame();
    }
}
static void glo_key(uint32_t key)                    /* a key tapped while GLO is held */
{
    keys(1u << key);
    glo_hold_frames(2);                              /* (the render hands the key over after the UI's pass) */
    keys(0);
    glo_hold_frames(1);
}
static int mute_box_filled(uint32_t k)               /* track k's box: lit inside (audible), not just its outline */
{
    return fb[(MU_BY(k) + MU_BH - 3u) * 240u + MU_BX(k) + 3u] == C_INK;
}
/* SOLO on the MUTE screen: the black keys F#3 .. A#4 solo tracks 1..8 (TOGGLE: a tap on / off; MOMENTARY: while
 * held), F#5 flips the mode (a device setting, its key lit while MOMENTARY); the soloed keys lit; no sound */
static const uint8_t SOLO_BK[8] = {1, 3, 5, 8, 10, 13, 15, 17};
static void test_mute_screen_solo(void)
{
    uint32_t a, k, ok;
    ui_host_init();
    solo_mom = 0;
    song.solo = 0;
    press(B_GLO);
    glo_hold_frames(450);
    check("SOLO: the MUTE screen up, nothing soloed, F#5 dark (TOGGLE)", ui.mute && !song.solo && !led_lit(14u + 25u));
    a = hit_age(&trk[2]);
    glo_key(SOLO_BK[2]);
    check("SOLO TOGGLE: black key 3 solos track 3, its key lit, no sound, no select",
          song.solo == 1u << 2 && led_lit(14u + SOLO_BK[2]) && hit_age(&trk[2]) == a && song.sel == 0);
    glo_key(SOLO_BK[5]);
    check("SOLO TOGGLE: black key 6 adds track 6", song.solo == (1u << 2 | 1u << 5));
    ok = 1;
    for (k = 0; k < NTRK; k++)
        ok &= trk_silent(&trk[k]) == !(k == 2u || k == 5u);
    check("SOLO: only the soloed tracks are heard", ok);
    snap_page("fixes/mute_screen_solo");
    glo_key(SOLO_BK[2]);
    glo_key(SOLO_BK[5]);
    check("SOLO TOGGLE: the same keys again unsolo", song.solo == 0u && !led_lit(14u + SOLO_BK[2]));
    glo_key(25u);                                    /* F#5 */
    check("F#5 flips the mode to MOMENTARY (saved), its key lit, the top line says so",
          solo_mom == 1u && led_lit(14u + 25u) && str_eq(ui.msg, "SOLO: MOMENTARY"));
    keys(1u << SOLO_BK[0]);
    glo_hold_frames(3);
    check("SOLO MOMENTARY: black key 1 held = track 1 soloed", song.solo == 1u);
    keys(0);
    glo_hold_frames(2);
    check("SOLO MOMENTARY: let go = unsoloed", song.solo == 0u);
    keys(1u << SOLO_BK[7]);
    glo_hold_frames(3);
    release_all();                                   /* GLO let go first, the key still held */
    ui_frame();
    ui_frame();
    check("SOLO MOMENTARY: GLO let go with the key held: still soloed, the screen gone",
          song.solo == 1u << 7 && !ui.mute);
    keys(0);
    ui_frame();
    ui_frame();
    check("SOLO MOMENTARY: the key let go later: unsoloed", song.solo == 0u);
    press(B_GLO);
    glo_hold_frames(450);
    glo_key(25u);
    check("F#5 again: TOGGLE", solo_mom == 0u && !led_lit(14u + 25u) && str_eq(ui.msg, "SOLO: TOGGLE"));
    release_all();
    ui_frame();
}
static void test_mute_screen(void)
{
    uint32_t a, k, ok, l1, l2;
    ui_host_init();
    settings.mutebar = 0;
    kit_session();                                   /* track 7 muted */
    song.rec = 0;
    press(B_GLO);
    ui_frame();
    check("GLO pressed: nothing yet (GLOBAL waits for the release)", ui.home && !ui.mute);
    release_all();
    ui_frame();
    check("GLO tapped: GLOBAL 1/3 on the release, no MUTE screen",
          !ui.home && cur_fam() == FAM_GLO && ui.page == page_first(FAM_GLO) && !ui.mute);
    tap(B_GLO);
    tap(B_GLO);
    check("GLO taps go on: SYSTEM 2/3, GLOBAL 3/3", !ui.home && ui.page == page_first(FAM_GLO) + 2u);
    tap(B_HOME);
    check("(HOME again)", ui.home);
    press(B_GLO);
    glo_hold_frames(150);
    check("GLO held 0.15 s: no screen yet", !ui.mute && ui.home);
    glo_hold_frames(300);
    check("GLO held 0.4 s: the MUTE screen over HOME", ui.mute && ui.home);
    snap_page("fixes/mute_screen");
    ok = 1;
    for (k = 0; k < NTRK; k++)
        ok &= led_lit(14u + KEY_TRK_KEY[k]) == !trk[k].p[P_MUTE] && mute_box_filled(k) == !trk[k].p[P_MUTE];
    check("MUTE screen: boxes filled and keys lit for the audible tracks (track 7 muted: outline, dark)", ok);
    check("MUTE screen: top C# lit (NOW), top D# dark", led_lit(14u + 20u) && !led_lit(14u + 22u));
    a = hit_age(&trk[2]);
    glo_key(KEY_TRK_KEY[2]);
    check("MUTE screen: key 3 mutes track 3; no sound, no track select", trk[2].p[P_MUTE] == 1 &&
          hit_age(&trk[2]) == a && song.sel == 0 && !mute_box_filled(2) && !led_lit(14u + KEY_TRK_KEY[2]));
    glo_key(KEY_TRK_KEY[6]);
    check("MUTE screen: key 7 unmutes track 7", trk[6].p[P_MUTE] == 0 && mute_box_filled(6));
    glo_key(22u);                                    /* top D# */
    check("MUTE screen: top D# = NEXT BAR (the setting), its key lit", settings.mutebar == 1u && led_lit(14u + 22u) &&
          !led_lit(14u + 20u));
    transport_req = 1;
    seq_play_to(0, 2);
    glo_key(KEY_TRK_KEY[0]);
    check("NEXT BAR while playing: track 1's mute waits for the bar", trk[0].p[P_MUTE] == 0 && (song.mute_q & 1u));
    host_ticks += 250u * 1000u * FM1_TICKS_PER_US;
    glo_hold_frames(1);
    l1 = led_lit(14u + KEY_TRK_KEY[0]);
    a = mute_box_filled(0);
    host_ticks += 250u * 1000u * FM1_TICKS_PER_US;
    glo_hold_frames(1);
    l2 = led_lit(14u + KEY_TRK_KEY[0]);
    check("the waiting mute blinks (key LED and box, 250 ms)", l1 != l2 && a != (uint32_t)mute_box_filled(0));
    for (k = 0; k < 400u && mute_box_filled(0); k++)  /* the screenshot in the outline phase */
        glo_hold_frames(1);
    shot("build/ui_shots/fixes/mute_waiting.ppm");
    seq_play_to(0, 0);
    check("at the bar: track 1 muted", trk[0].p[P_MUTE] == 1 && !song.mute_q);
    glo_key(20u);                                    /* top C# */
    check("MUTE screen: top C# = NOW", settings.mutebar == 0u);
    turn(EN_K2, 5);
    a = (uint32_t)trk[0].p[P_E1];
    glo_hold_frames(1);
    check("MUTE screen: the knobs edit nothing under it", (uint32_t)trk[0].p[P_E1] == a);
    release_all();
    ui_frame();
    check("GLO let go: the screen gone, HOME as before (no GLOBAL page: not a tap)", !ui.mute && ui.home);
    transport_req = 2;
    ui_frame();
    settings.mutebar = 0;
}

/* Review focus 1: keys with GLO never play or record; GLO let go with a key held leaves nothing stuck */
static void test_mute_screen_keys(void)
{
    uint32_t a, sel, n, k;
    step_t s0;
    ui_host_init();
    settings.mutebar = 0;
    a = hit_age(&trk[4]);
    sel = song.sel;
    press(B_GLO);
    keys(1u << KEY_TRK_KEY[4]);                      /* GLO and a white key in the same frame */
    glo_hold_frames(2);
    check("GLO + a key in the same frame: the MUTE screen, track 5 muted, no sound, no select",
          ui.mute && trk[4].p[P_MUTE] == 1 && hit_age(&trk[4]) == a && song.sel == sel);
    release_all();                                   /* GLO let go, the key still held */
    ui_frame();
    ui_frame();
    check("GLO let go with the key held: the screen gone, no GLOBAL page, still no sound",
          !ui.mute && ui.home && hit_age(&trk[4]) == a && (kb_mute >> KEY_TRK_KEY[4]) & 1u);
    keys(0);
    ui_frame();
    check("the key let go: nothing held, no sound", !kb_mute && hit_age(&trk[4]) == a);
    trk[4].p[P_MUTE] = 0;
    press(B_GLO);
    glo_hold_frames(100);
    release_all();
    ui_frame();
    check("GLO held 0.1 s alone: a tap, GLOBAL", !ui.home && cur_fam() == FAM_GLO && !ui.mute);
    tap(B_HOME);
    press(B_GLO);
    glo_hold_frames(2);
    glo_key(KEY_TRK_KEY[1]);
    release_all();
    ui_frame();
    check("GLO with a key, let go quickly: no GLOBAL page (not a tap)", ui.home && trk[1].p[P_MUTE] == 1);
    trk[1].p[P_MUTE] = 0;
    ui_frame();
    a = hit_age(&trk[0]);                            /* the ISR before the UI's pass sees GLO */
    fm1_in.buttons |= glo_bit();
    keys(1u << KEY_TRK_KEY[0]);
    render_mix(0, 0, CTL);
    check("GLO + a key before the UI's pass: the key is the screen's, no note", (kb_mute & 1u) && hit_age(&trk[0]) == a);
    glo_hold_frames(2);
    check("then the UI: the MUTE screen, track 1 muted", ui.mute && trk[0].p[P_MUTE] == 1);
    keys(0);
    release_all();
    ui_frame();
    trk[0].p[P_MUTE] = 0;
    tap(B_SCL);                                      /* KEYS on: the keys play the selected track */
    a = hit_age(&trk[0]);
    press(B_GLO);
    keys(1u << 3);
    glo_hold_frames(2);
    keys(0);
    glo_hold_frames(1);
    check("KEYS: GLO + a key plays no note", hit_age(&trk[0]) == a && !kz.key && ui.mute);
    release_all();
    ui_frame();
    tap(B_SCL);                                      /* KEYS off */
    open_tracks();
    tap(B_REC);                                      /* track 1 armed, playing: the keys play and record */
    seq_play_to(0, 3);
    for (k = 0, n = 0; k < 16u; k++)
        n += trk[0].step[k].on;
    a = hit_age(&trk[0]);
    press(B_GLO);
    glo_key(KEY_TRK_KEY[0]);
    for (k = 0, sel = 0; k < 16u; k++)
        sel += trk[0].step[k].on;
    check("TRACKS armed: GLO + key 1 records nothing, plays nothing, mutes track 1",
          sel == n && hit_age(&trk[0]) == a && trk[0].p[P_MUTE] == 1);
    release_all();
    ui_frame();
    check("GLO let go: TRACKS again, still armed", mix_mode() && song.rec == 1u && !ui.mute);
    tap(B_REC);
    transport_req = 2;
    ui_frame();
    trk[0].p[P_MUTE] = 0;
    seq_open("STEP");
    s0 = TSEL->step[0];
    press(B_GLO);
    glo_key(0);
    release_all();
    ui_frame();
    check("STEP grid: GLO + key 1 toggles no step (track 1 muted instead)", TSEL->step[0].on == s0.on &&
          trk[0].p[P_MUTE] == 1);
    trk[0].p[P_MUTE] = 0;
}

/* ---- step tools (spec 2026-10-31 §3): SEQ held 0.4 s (or SEQ + a key) = the TOOLS screen while held; a SEQ tap still
 * turns the SEQ pages (on the release). The keys pressed with SEQ are the screen's until let go: no note, no MIDI,
 * nothing recorded. White keys: the bank's 16 steps (OCT- / OCT+ the bank); black keys: the tools */
enum { TK_CPSTEP = 1, TK_PSTEP = 3, TK_CPPAGE = 5, TK_REPL = 8, TK_MERGE = 10, TK_FILL = 13, TK_CPSEL = 15,
       TK_PSEL = 17, TK_DUP = 20, TK_CLEAR = 22 };
static uint32_t seq_bit(void) { return 1u << panel.btn[B_SEQ]; }
static void seq_hold_frames(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_in.buttons |= seq_bit();
        ui_frame();
    }
}
static void seq_down(uint32_t key) { keys(fm1_in.notes | 1u << key); seq_hold_frames(2); }   /* (the render hands the
                                                      * key over after the UI's pass) */
static void seq_up(uint32_t key) { keys(fm1_in.notes & ~(1u << key)); seq_hold_frames(1); }
static void seq_key(uint32_t key) { seq_down(key); seq_up(key); }   /* a key tapped while SEQ is held */
static void seq_with(uint32_t tool, uint32_t key)    /* a tool key held, a white key tapped, the tool let go */
{
    seq_down(tool);
    seq_key(key);
    seq_up(tool);
}
static void tools_open(void)
{
    press(B_SEQ);
    seq_hold_frames(450);
}
static void tools_close(void)
{
    keys(0);
    release_all();
    ui_frame();
    ui_frame();
}
static void seq_oct(uint32_t b)                      /* OCT- / OCT+ tapped while SEQ is held */
{
    press(b);
    seq_hold_frames(1);
    fm1_in.buttons &= ~(1u << panel.btn[b]);
    seq_hold_frames(1);
}
static void tools_reset(void)                        /* no locks, nothing copied */
{
    memset(&mo, 0, sizeof mo);
    memset(&tl, 0, sizeof tl);
}
static uint32_t step_locks(uint32_t k, uint32_t s, uint8_t *id, int8_t *v)   /* track k's locks at step s, in order */
{
    uint32_t i = lk_seek(&mo.b, k, s), n = 0;
    for (; i < mo.b.count && (uint32_t)(mo.b.key[i] >> 7) == (k << 6 | s); i++)
        if (lk_is_lock(&mo.b, i)) {
            if (id)
                id[n] = (uint8_t)(mo.b.key[i] & 127u);
            if (v)
                v[n] = mo.b.val[i];
            n++;
        }
    return n;
}
static int same_step(uint32_t ka, uint32_t sa, uint32_t kb, uint32_t sb)   /* the steps (all 4 B) and their locks */
{
    uint8_t ia[P_COUNT], ib[P_COUNT];
    int8_t va[P_COUNT], vb[P_COUNT];
    uint32_t na = step_locks(ka, sa, ia, va), nb = step_locks(kb, sb, ib, vb);
    return !memcmp(&trk[ka].step[sa], &trk[kb].step[sb], sizeof(step_t)) && na == nb && !memcmp(ia, ib, na) &&
           !memcmp(va, vb, na);
}
static void rich_step(uint32_t k, uint32_t s, uint32_t seed)   /* a step with everything set, two locks */
{
    step_t *p = &trk[k].step[s];
    memset(p, 0, sizeof *p);
    p->on = 1;
    p->acc = seed & 1u;
    p->tie = (seed >> 2) & 1u;
    p->rat = seed % 4u;
    p->cond = (uint8_t)(seed % 57u);
    p->nt = (int8_t)(seed % 20u) - 5;
    ((uint8_t *)p)[3] = (uint8_t)(seed * 7u + 1u);     /* the step's spare byte: the micro (spec §1) */
    lock_set(k, s, P_E1, (int32_t)(seed % 100u));
    lock_set(k, s, P_FCUT, (int32_t)(seed % 120u) + 1);
}
static int step_clear(uint32_t k, uint32_t s)        /* off, all zero, no locks */
{
    static const step_t z;
    return !memcmp(&trk[k].step[s], &z, sizeof z) && !step_locks(k, s, 0, 0);
}

static void test_tools_seq_tap(void)
{
    uint32_t a, mw, pg, k, on = 0;
    ui_host_init();
    tools_reset();
    press(B_SEQ);
    ui_frame();
    check("TOOLS: SEQ pressed: nothing yet (the SEQ pages wait for the release)", ui.home && !ui.tools);
    release_all();
    ui_frame();
    check("TOOLS: SEQ tapped: STEP on the release, no screen", !ui.home && str_eq(cur_page()->title, "STEP") &&
          !ui.tools);
    tap(B_SEQ);
    check("TOOLS: SEQ taps go on turning the pages: PATTERN", str_eq(cur_page()->title, "PATTERN"));
    pg = ui.page;
    press(B_SEQ);
    seq_hold_frames(150);
    check("TOOLS: SEQ held 0.15 s: no screen yet", !ui.tools && ui.page == pg);
    seq_hold_frames(300);
    check("TOOLS: SEQ held 0.4 s: the TOOLS screen over the page", ui.tools && ui.page == pg);
    release_all();
    ui_frame();
    check("TOOLS: SEQ let go after the screen: the page as before (no tap), the screen gone", !ui.tools &&
          ui.page == pg && !ui.home);
    press(B_SEQ);
    seq_hold_frames(100);
    release_all();
    ui_frame();
    check("TOOLS: SEQ held 0.1 s alone: a tap (PATTERN 2/2: SWRES)", !ui.tools && str_eq(cur_page()->title, "PATTERN") &&
          page_id(cur_page(), 0) == P_SWRES);
    tap(B_HOME);
    song.rec = 0xFFu;                                /* every track armed, playing: the keys would play and record */
    transport_req = 1;
    ui_frame();
    a = hit_age(&trk[0]);
    mw = mo_w;
    press(B_SEQ);
    keys(1u << KEY_TRK_KEY[0]);                      /* SEQ and white key 1 in the same frame */
    seq_hold_frames(2);
    check("TOOLS: SEQ + a key in the same frame: the screen at once", ui.tools && ui.home);
    release_all();                                   /* SEQ let go, the key still held */
    ui_frame();
    ui_frame();
    check("TOOLS: SEQ let go with the key held: the screen gone, no SEQ page (not a tap), the key still the screen's",
          !ui.tools && ui.home && (kb_mute & 1u));
    keys(0);
    ui_frame();
    for (k = 0; k < NSTEP; k++)
        on |= trk[0].step[k].on;
    check("TOOLS: the key let go: nothing held; no hit, no MIDI note out, nothing recorded",
          !kb_mute && hit_age(&trk[0]) == a && mo_w == mw && !on);
    a = hit_age(&trk[1]);                            /* the ISR before the UI's pass sees SEQ */
    fm1_in.buttons |= seq_bit();
    keys(1u << KEY_TRK_KEY[1]);
    render_mix(0, 0, CTL);
    check("TOOLS: SEQ + a key before the UI's pass: the key is the screen's, no note", (kb_mute >> KEY_TRK_KEY[1]) & 1u &&
          hit_age(&trk[1]) == a && mo_w == mw);
    keys(0);
    release_all();
    ui_frame();
    ui_frame();
    transport_req = 2;
    ui_frame();
    song.rec = 0;
    seq_open("STEP");                                /* the SEQ pages: black keys are the variations, white the steps */
    k = cue.q_var;
    press(B_SEQ);
    keys(1u << TK_CPPAGE);
    seq_hold_frames(2);
    keys(1u << (TK_CPPAGE) | 1u << WHITE[3]);
    seq_hold_frames(2);
    keys(0);
    seq_hold_frames(1);
    check("TOOLS on STEP: SEQ + a black key queues no variation, a white key toggles no step", cue.q_var == k &&
          !TSEL->step[3].on && ui.tools);
    release_all();
    ui_frame();
    check("TOOLS: let go on STEP: STEP still (no tap)", str_eq(cur_page()->title, "STEP") && !ui.tools);
    tap(B_REC);                                      /* (REC tapped: armed; REC held on STEP: its CLEAR TRACK) */
    tap(B_REC);
    press(B_REC);
    for (k = 0; k < 800u; k++)
        ui_frame();
    check("TOOLS: REC held on STEP still asks CLEAR TRACK", ui.confirm == 1u);
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
}

/* TOOLS: D#5 CLEAR = REC held on a SEQ page: "CLEAR TRACK n?" for the selected track (OCT+ clears, OCT- keeps) */
static void test_tools_clear(void)
{
    uint32_t k, n;
    ui_host_init();
    tools_reset();
    kit_session();
    song.sel = 2;
    seq_open("STEP");
    tools_open();
    check("TOOLS: D#5 (CLEAR) lit", led_lit(14u + TK_CLEAR));
    seq_key(TK_CLEAR);
    check("TOOLS: D#5 asks CLEAR TRACK 3? (the screen gives way to the dialog)", ui.confirm == 1u &&
          ui.confirm_trk == 2u && !ui.tools);
    tools_close();
    check("TOOLS: SEQ let go: the dialog stays, no page turned", ui.confirm == 1u && str_eq(cur_page()->title, "STEP"));
    tap(B_OCTDN);
    for (k = 0, n = 0; k < NSTEP; k++)
        n += trk[2].step[k].on;
    check("CLEAR from TOOLS: OCT- keeps the steps", !ui.confirm && n > 0u);
    tools_open();
    seq_key(TK_CLEAR);
    tools_close();
    tap(B_OCTUP);
    for (k = 0, n = 0; k < NSTEP; k++)
        n += trk[2].step[k].on;
    check("CLEAR from TOOLS: OCT+ clears track 3's steps", !ui.confirm && n == 0u);
}
static void test_tools_screen(void)
{
    uint32_t k, ok;
    ui_host_init();
    tools_reset();
    kit_session();
    seq_open("STEP");
    lock_set(0, 4, P_E1, 30);
    tools_open();
    check("TOOLS: SEQ's LED lit; COPY STEP / COPY PAGE / COPY SEL / DUPLICATE lit, the pastes dark (nothing copied)",
          led_lit(panel.btn[B_SEQ]) && led_lit(14u + TK_CPSTEP) && led_lit(14u + TK_CPPAGE) &&
              led_lit(14u + TK_CPSEL) && led_lit(14u + TK_DUP) && !led_lit(14u + TK_PSTEP) &&
              !led_lit(14u + TK_REPL) && !led_lit(14u + TK_MERGE) && !led_lit(14u + TK_FILL) && !led_lit(14u + TK_PSEL));
    ok = 1;
    for (k = 0; k < 16u; k++)
        ok &= led_lit(14u + WHITE[k]) == trk[0].step[k].on;
    check("TOOLS: the white keys show the bank's steps", ok);
    snap_page("seqtools/00_tools_empty");
    seq_with(TK_CPSTEP, WHITE[4]);
    seq_key(TK_CPPAGE);
    check("TOOLS: copied: the pastes lit", led_lit(14u + TK_PSTEP) && led_lit(14u + TK_REPL) &&
          led_lit(14u + TK_MERGE) && led_lit(14u + TK_FILL) && led_lit(14u + TK_PSEL));
    {
        int16_t e1 = trk[0].p[P_E1];
        turn(EN_K2, 5);
        seq_hold_frames(1);
        check("TOOLS: KNOB 2 off the selection page: nothing under it moves", trk[0].p[P_E1] == e1);
    }
    for (k = 0; k < 60u; k++)                        /* (the message gone) */
        seq_hold_frames(1);
    snap_page("seqtools/01_tools");
    fm1_in.buttons |= seq_bit();
    tools_close();
}

static void test_tools_step_copy(void)
{
    uint32_t a, k, ok;
    ui_host_init();
    tools_reset();
    seq_open("STEP");
    rich_step(0, 2, 5);
    lock_set(0, 2, P_LEVEL, 7);                      /* three locks */
    a = hit_age(&trk[0]);
    tools_open();
    seq_with(TK_PSTEP, WHITE[5]);
    check("PASTE STEP with nothing copied: nothing changes, says so", step_clear(0, 5) &&
          str_eq(ui.msg, "NO STEP COPIED"));
    seq_with(TK_CPSTEP, WHITE[2]);
    check("COPY STEP held + step 3: copied, says so", str_eq(ui.msg, "STEP 3 COPIED"));
    seq_down(TK_PSTEP);
    seq_key(WHITE[5]);
    seq_key(WHITE[8]);
    seq_key(WHITE[15]);
    seq_up(TK_PSTEP);
    check("PASTE STEP held + steps 6, 9, 16: each the copied step whole (on, accent, slide, tie, ratchet, PROB, note, "
          "micro) with its 3 locks", same_step(0, 2, 0, 5) && same_step(0, 2, 0, 8) && same_step(0, 2, 0, 15) &&
              step_locks(0, 15, 0, 0) == 3u);
    ok = 1;
    for (k = 0; k < NSTEP; k++)
        ok &= k == 2u || k == 5u || k == 8u || k == 15u ? trk[0].step[k].on : step_clear(0, k);
    check("PASTE STEP: nothing else changed; the source kept", ok && step_locks(0, 2, 0, 0) == 3u);
    check("PASTE STEP: the keys played nothing", hit_age(&trk[0]) == a);
    tools_close();
    check("SEQ let go: STEP as before, the pasted steps lit", !ui.tools && str_eq(cur_page()->title, "STEP") &&
          led_lit(14u + WHITE[5]) && led_lit(14u + WHITE[8]));
    rich_step(0, 7, 9);
    lock_set(0, 7, P_PAN, -3);
    tools_open();
    seq_with(TK_PSTEP, WHITE[7]);
    tools_close();
    check("PASTE STEP over a step with locks of its own: replaced whole, its own locks gone", same_step(0, 2, 0, 7));
    turn(EN_ALGO, 1);                                /* track 2: the step buffer goes with the selected track */
    ui_frame();
    tools_open();
    seq_with(TK_PSTEP, WHITE[0]);
    tools_close();
    check("PASTE STEP on another track: the step and its locks there", song.sel == 1u &&
          !memcmp(&trk[1].step[0], &trk[0].step[2], sizeof(step_t)) && step_locks(1, 0, 0, 0) == 3u);
}

static void test_tools_page(void)
{
    uint32_t k, ok;
    step_t keep;
    ui_host_init();
    tools_reset();
    seq_open("STEP");
    TSEL->p[P_SLEN] = 64;
    for (k = 0; k < 16u; k += 3u)                    /* bank 1: steps 1 4 7 10 13 16 */
        rich_step(0, k, k + 1u);
    rich_step(0, 17, 40);                            /* bank 2's own (an off one under the clipboard's) */
    tools_open();
    seq_key(TK_REPL);
    check("PASTE REPLACE with an empty clipboard: nothing changes, says so", trk[0].step[17].on &&
          str_eq(ui.msg, "CLIPBOARD EMPTY"));
    seq_key(TK_CPPAGE);
    check("COPY PAGE: the bank's 16 steps, says so", str_eq(ui.msg, "COPIED 1-16"));
    seq_oct(B_OCTUP);
    check("TOOLS: OCT+ the next bank, the screen stays", ui.bank == 1u && ui.tools);
    seq_key(TK_REPL);
    ok = 1;
    for (k = 0; k < 16u; k++)
        ok &= same_step(0, k, 0, 16u + k);
    check("PASTE REPLACE on bank 2: steps 17-32 = 1-16, locks too; bank 2's own steps and locks gone", ok &&
          str_eq(ui.msg, "PASTED 17-32"));
    rich_step(0, 33, 50);                            /* bank 3: step 34 on (the clipboard's step 2 is off) */
    rich_step(0, 32, 51);                            /* .. step 33 on (the clipboard's step 1 is on) */
    keep = trk[0].step[33];
    seq_oct(B_OCTUP);
    seq_key(TK_MERGE);
    ok = 1;
    for (k = 0; k < 16u; k++)
        if (trk[0].step[k].on)
            ok &= same_step(0, k, 0, 32u + k);
        else if (k != 1u)
            ok &= step_clear(0, 32u + k);
    check("PASTE MERGE on bank 3: the clipboard's set steps (with their locks) in, the others kept", ok &&
          !memcmp(&trk[0].step[33], &keep, sizeof keep) && step_locks(0, 33, 0, 0) == 2u &&
          str_eq(ui.msg, "MERGED 33-48"));
    seq_oct(B_OCTDN);
    seq_oct(B_OCTDN);
    check("TOOLS: OCT- the bank before", ui.bank == 0u);
    tools_close();
    TSEL->p[P_SLEN] = 40;
    rich_step(0, 50, 77);                            /* past LEN */
    keep = trk[0].step[50];
    tools_open();
    seq_key(TK_FILL);
    ok = 1;
    for (k = 16; k < 40u; k++)
        ok &= same_step(0, k % 16u, 0, k);
    check("PASTE FILL at LEN 40: every bank up to LEN = the clipboard, locks too; past LEN untouched", ok &&
          !memcmp(&trk[0].step[50], &keep, sizeof keep) && step_locks(0, 50, 0, 0) == 2u &&
          str_eq(ui.msg, "FILLED 1-40"));
    seq_oct(B_OCTUP);
    seq_oct(B_OCTUP);
    seq_oct(B_OCTUP);
    check("TOOLS: OCT+ stops at LEN's last bank", ui.bank == 2u);
    tools_close();
    check("TOOLS: OCT+ under the screen leaves no bank turn or accent after it", ui.bank == 2u && !acc_oct);
}

static void test_tools_sel(void)
{
    uint32_t k, ok;
    step_t before[NSTEP];
    ui_host_init();
    tools_reset();
    seq_open("STEP");
    TSEL->p[P_SLEN] = 64;
    for (k = 0; k < 16u; k++)
        rich_step(0, k, k * 5u + 2u);
    memcpy(before, trk[0].step, sizeof before);
    tools_open();
    seq_key(TK_CPSEL);
    check("COPY SEL: the selection page, START 1 END 16 (the bank)", tl.sel && tl.s0 == 0u && tl.s1 == 15u);
    turn(EN_K1, 4);
    seq_hold_frames(1);
    turn(EN_K2, -4);
    seq_hold_frames(1);
    check("COPY SEL: KNOB 1 START 5, KNOB 2 END 12", tl.s0 == 4u && tl.s1 == 11u);
    ok = 1;
    for (k = 0; k < 16u; k++)
        ok &= led_lit(14u + WHITE[k]) == (k >= 4u && k <= 11u);
    check("COPY SEL: the selection on the bank's keys (5..12 lit, the rest dark)", ok);
    snap_page("seqtools/02_copy_sel");
    turn(EN_K1, 70);
    seq_hold_frames(1);
    check("COPY SEL: START past END pushes END (64 at most)", tl.s0 == 63u && tl.s1 == 63u);
    turn(EN_K1, -59);
    seq_hold_frames(1);
    turn(EN_K2, -70);
    seq_hold_frames(1);
    check("COPY SEL: END below START pulls START (1 at least)", tl.s0 == 0u && tl.s1 == 0u);
    turn(EN_K1, 4);
    seq_hold_frames(1);
    turn(EN_K2, 7);
    seq_hold_frames(1);
    check("(START 5 END 12 again)", tl.s0 == 4u && tl.s1 == 11u);
    seq_key(TK_CPSEL);
    check("COPY SEL again: the clipboard holds 5-12 (8 steps), the page closed", !tl.sel && tl.cn == 8u &&
          str_eq(ui.msg, "COPIED 5-12"));
    seq_oct(B_OCTUP);
    seq_oct(B_OCTUP);
    seq_oct(B_OCTUP);
    seq_key(TK_PSEL);
    check("PASTE SEL: waits for a step (says so)", tl.arm && str_eq(ui.msg, "PICK A STEP"));
    seq_key(WHITE[11]);                              /* step 60 */
    ok = 1;
    for (k = 0; k < 5u; k++)
        ok &= same_step(0, 4u + k, 0, 59u + k);
    check("PASTE SEL at step 60: steps 60-64 = 5-9 with their locks, clipped at 64", ok && !tl.arm &&
          str_eq(ui.msg, "PASTED 60-64"));
    check("PASTE SEL: nothing wraps round, the rest untouched", !memcmp(trk[0].step, before, 16u * sizeof(step_t)) &&
          step_clear(0, 58) && step_clear(0, 16));
    seq_down(TK_PSEL);
    seq_key(WHITE[0]);                               /* A#4 held + steps 49, 53: each */
    seq_key(WHITE[4]);
    seq_up(TK_PSEL);
    check("PASTE SEL held + two steps: pasted at each (the second over the first)", same_step(0, 4, 0, 48) &&
          same_step(0, 7, 0, 51) && same_step(0, 4, 0, 52) && same_step(0, 7, 0, 55) && same_step(0, 11, 0, 59));
    tools_close();
    check("SEQ let go: no selection page, nothing armed", !tl.sel && !tl.arm && !ui.tools);
}

static void test_tools_duplicate(void)
{
    static const uint8_t LEN[3] = {16, 40, 64};
    uint32_t k, s, ok, n2;
    step_t t2[NSTEP];
    ui_host_init();
    tools_reset();
    for (k = 0; k < 3u; k++) {
        trk[k].p[P_SLEN] = LEN[k];
        for (s = 0; s < LEN[k]; s += 3u)
            rich_step(k, s, k * 64u + s);
    }
    rich_step(1, 50, 99);                            /* past track 2's LEN: overwritten */
    rich_step(3, 5, 7);                              /* track 4 at LEN 16 */
    memcpy(t2, trk[2].step, sizeof t2);
    n2 = lock_count(2);
    tools_open();
    seq_key(TK_DUP);
    tools_close();
    ok = trk[0].p[P_SLEN] == 32;
    for (s = 0; s < 16u; s++)
        ok &= same_step(0, s, 0, 16u + s);
    check("DUPLICATE: LEN 16 -> 32, steps 17-32 = 1-16 with their locks", ok);
    ok = trk[1].p[P_SLEN] == 64;
    for (s = 0; s < 24u; s++)
        ok &= same_step(1, s, 1, 40u + s);
    check("DUPLICATE: LEN 40 -> 64 (at most), steps 41-64 = 1-24 with their locks (what was there gone)", ok);
    check("DUPLICATE: LEN 64 stays, its steps and locks untouched", trk[2].p[P_SLEN] == 64 &&
          !memcmp(trk[2].step, t2, sizeof t2) && lock_count(2) == n2);
    ok = trk[3].p[P_SLEN] == 32 && same_step(3, 5, 3, 21);
    for (k = 4; k < NTRK; k++)
        ok &= trk[k].p[P_SLEN] == 32;
    check("DUPLICATE: every track's pattern (the others at LEN 16 -> 32)", ok && str_eq(ui.msg, "DUPLICATED"));
}

static void test_tools_locks_full(void)
{
    uint32_t id, s, n;
    ui_host_init();
    tools_reset();
    seq_open("STEP");
    rich_step(0, 0, 3);
    lock_set(0, 0, P_LEVEL, 5);
    lock_set(0, 0, P_PAN, 6);
    lock_set(0, 0, P_E2, 7);                         /* 5 locks */
    for (s = 0; s < NSTEP && mo.b.count < LK_MAX - 3u; s++)   /* the bank full but 3 places, with track 8's */
        for (id = 0; id < P_COUNT && mo.b.count < LK_MAX - 3u; id++)
            if (motion_param(id))
                lk_put(&mo.b, lk_key(7, s, id), 1, 1);
    tools_open();
    seq_with(TK_CPSTEP, WHITE[0]);
    seq_with(TK_PSTEP, WHITE[4]);
    n = step_locks(0, 4, 0, 0);
    check("LOCKS FULL: the step pasted with as many of its locks as fit (3 of 5), says so",
          !memcmp(&trk[0].step[4], &trk[0].step[0], sizeof(step_t)) && n == 3u && mo.b.count == LK_MAX &&
              str_eq(ui.msg, "LOCKS FULL"));
    tools_close();
    for (n = 0, id = 0; id < P_COUNT; id++)
        n += (uint32_t)motion_param(id);
    check("TOOLS: the step buffer holds every lockable knob's lock", n <= TL_SLK);
}

/* spec §5: not in the menu, NAME, a confirm or the PERFORM layer */

/* ---- the cue map on SAVE held (spec 2026-10-26): SAVE's tap opens the projects page on its release; held (or with a
 * key) the white keys are the cue's: no note, no MIDI, nothing recorded */
static uint32_t save_bit(void) { return 1u << panel.btn[B_SAVE]; }
static void test_save_tap_opens_projects(void)
{
    uint32_t pg;
    ui_host_init();
    press(B_SAVE);
    ui_frame();
    check("SAVE pressed: no page yet (it may be held for the cue map)", ui.home && !ui.cue_map);
    release_all();
    ui_frame();
    check("SAVE let go within 0.4 s: the projects page", !ui.home && cur_fam() == FAM_SAVE &&
          str_eq(cur_page()->title, "PROJECT"));
    tap(B_SAVE);
    check("a second SAVE tap: TOOLS", !ui.home && str_eq(cur_page()->title, "TOOLS"));
    pg = ui.page;
    press(B_SAVE);
    ui_frame();
    host_ticks += 500u * 1000u * FM1_TICKS_PER_US;
    fm1_in.buttons |= save_bit();
    ui_frame();
    check("SAVE held 0.5 s: the cue map (top line CUE)", ui.cue_map);
    release_all();
    ui_frame();
    check("SAVE let go after the map: no page change, the map gone", !ui.cue_map && ui.page == pg && !ui.home);
}
static void test_cue_keys_no_notes(void)
{
    uint32_t a, k, mw, on = 0;
    ui_host_init();
    song.rec = 0xFFu;                                /* every track armed */
    transport_req = 1;
    ui_frame();
    a = hit_age(&trk[0]);
    mw = mo_w;
    press(B_SAVE);
    keys(1u << STEP_KEY[0]);                         /* SAVE and white key 1 in the same frame */
    ui_frame();
    fm1_in.buttons |= save_bit();
    ui_frame();
    keys(0);
    ui_frame();
    for (k = 0; k < NSTEP; k++)
        on |= trk[0].step[k].on;
    check("SAVE held + white key 1: the cue map's, no hit on track 1, no MIDI note out, nothing recorded",
          ui.cue_map && hit_age(&trk[0]) == a && mo_w == mw && !on);
    release_all();
    ui_frame();
    transport_req = 2;
    ui_frame();
    song.rec = 0;
}
static void test_save_dead(void)
{
    uint32_t a;
    ui_host_init();
    ui.confirm = 1;                                  /* a dialog: SAVE is dead, the keys play as before */
    ui.confirm_trk = 0;
    ui.force = 1;
    ui_frame();
    a = hit_age(&trk[1]);
    press(B_SAVE);
    keys(1u << KEY_TRK_KEY[1]);
    ui_frame();
    fm1_in.buttons |= save_bit();
    host_ticks += 500u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    check("SAVE in a dialog: dead (no map); a key plays its track as before", !ui.cue_map && hit_age(&trk[1]) != a &&
          ui.confirm == 1u);
    keys(0);
    release_all();
    ui_frame();
    ui.confirm = 0;
    ui.force = 1;
    ui_frame();
    check("SAVE let go in the dialog: no page", ui.home);
    ui.menu = 1;
    press(B_SAVE);
    ui_frame();
    host_ticks += 500u * 1000u * FM1_TICKS_PER_US;
    fm1_in.buttons |= save_bit();
    ui_frame();
    release_all();
    ui_frame();
    check("SAVE in the menu: no map, no page", !ui.cue_map && ui.menu);
    ui.menu = 0;
    ui.force = 1;
    ui_frame();
    settings.mutebar = 0;
    press(B_GLO);
    keys(1u << KEY_TRK_KEY[4]);
    glo_hold_frames(2);
    check("GLO held: the MUTE screen's keys still toggle mutes", ui.mute && trk[4].p[P_MUTE] == 1);
    keys(0);
    release_all();
    ui_frame();
    trk[4].p[P_MUTE] = 0;
}
static void test_mute_screen_refused(void)
{
    uint32_t i;
    ui_host_init();
    ui.menu = 1;
    ui.force = 1;
    press(B_GLO);
    glo_hold_frames(450);
    glo_key(KEY_TRK_KEY[0]);
    check("menu: GLO held, no MUTE screen, no mute", !ui.mute && trk[0].p[P_MUTE] == 0);
    menu_close();
    glo_hold_frames(450);
    check("GLO held out of the menu: dead (no screen)", !ui.mute);
    release_all();
    ui_frame();
    check("..and its release is no tap", ui.home);
    ui.confirm = 1;
    ui.force = 1;
    press(B_GLO);
    glo_hold_frames(450);
    check("confirm: no MUTE screen", !ui.mute);
    release_all();
    ui_frame();
    ui.confirm = 0;
    ui.force = 1;
    ui_frame();
    project_save(0);
    name_open(NK_RENAME, 0);
    press(B_GLO);
    glo_hold_frames(450);
    check("NAME: no MUTE screen", !ui.mute && name_on());
    release_all();
    ui_frame();
    name_close();
    ui_frame();
    press(B_FX);
    for (i = 0; i < 500u; i++) {
        fm1_in.buttons |= 1u << panel.btn[B_FX];
        ui_frame();
    }
    press(B_GLO);
    for (i = 0; i < 450u; i++) {
        fm1_in.buttons |= 1u << panel.btn[B_FX] | glo_bit();
        ui_frame();
    }
    check("PERFORM layer: no MUTE screen", ui.layer && !ui.mute);
    release_all();
    ui_frame();
    check("PERFORM layer: GLO a plain button there (its release opens GLOBAL)", !ui.home && cur_fam() == FAM_GLO);
    press(B_GLO);
    glo_hold_frames(450);
    press(B_FX);
    for (i = 0; i < 500u; i++) {
        fm1_in.buttons |= 1u << panel.btn[B_FX] | glo_bit();
        ui_frame();
    }
    check("MUTE screen up: FX opens no layer", ui.mute && !ui.layer && !perf_mask);
    release_all();
    ui_frame();
    ui_frame();
    check("all let go: neither, no page change (not a tap)", !ui.mute && !ui.layer && cur_fam() == FAM_GLO &&
          ui.page == page_first(FAM_GLO));
}

/* HOME's TRACKS mode while a track is armed: the white keys play (and record) their tracks instead of the steps; REC
 * held is no mute key (its release is a REC tap: disarms); disarmed: the steps again */
static void test_tracks_rec_keys(void)
{
    uint32_t a, k, n = 0;
    ui_host_init();
    settings.mutebar = 0;
    for (k = 0; k < 16u; k++)
        trk[1].step[k].on = 0;
    open_tracks();
    turn(EN_K1, 1);                                  /* track 2 */
    ui_frame();
    tap(B_REC);                                      /* arms track 2 */
    tap(B_PLAY);                                     /* (REC starts nothing: PLAY) */
    seq_play_to(1, 3);
    a = hit_age(&trk[1]);
    keys(1u << KEY_TRK_KEY[1]);
    ui_frame();
    keys(0);
    ui_frame();
    for (k = 0; k < 16u; k++)
        n += trk[1].step[k].on;
    check("TRACKS, armed: key 2 plays track 2 and records it", (song.rec & 2u) && hit_age(&trk[1]) != a && n == 1u);
    a = hit_age(&trk[1]);
    n = hit_age(&trk[3]);
    keys(1u << KEY_TRK_KEY[3]);
    ui_frame();
    keys(0);
    ui_frame();
    check("TRACKS, armed: key 4 plays the selected track 2's pad, not track 4; the selection stays (pads, user 2026-12-09)",
          song.sel == 1 && hit_age(&trk[1]) != a && hit_age(&trk[3]) == n);
    press(B_REC);                                    /* REC held: no longer the mute key */
    ui_frame();
    a = hit_age(&trk[1]);
    keys(1u << KEY_TRK_KEY[3]);
    press(B_REC);
    ui_frame();
    keys(0);
    press(B_REC);
    ui_frame();
    check("TRACKS, armed, REC held: key 4 plays the selected track's pad (no mute) (pads, user 2026-12-09)",
          trk[3].p[P_MUTE] == 0 && trk[1].p[P_MUTE] == 0 && hit_age(&trk[1]) != a && (song.rec & 2u));
    release_all();                                   /* REC let go: a tap, track 2 disarmed */
    ui_frame();
    a = hit_age(&trk[5]);
    keys(1u << KEY_TRK_KEY[5]);
    ui_frame();
    keys(0);
    ui_frame();
    check("TRACKS, disarmed: key 6 is step 6 of track 2, no select, no sound",
          song.rec == 0 && song.sel == 1 && hit_age(&trk[5]) == a && song.seq_mode == 1u);
    transport_req = 2;
    ui_frame();
}

/* REC (owner, 2026-10-22): a tap arms / disarms the selected track ("T3 REC ARMED" / "T3 REC OFF") on every page (REC
 * ALL removed, 2026-12-10). REC never starts play */
static uint32_t steps_on(uint32_t t)
{
    uint32_t k, n = 0;
    for (k = 0; k < NSTEP; k++)
        n += trk[t].step[k].on;
    return n;
}
static void steps_clear(void)
{
    uint32_t i;
    for (i = 0; i < NTRK; i++)
        memset(trk[i].step, 0, sizeof trk[i].step);
}
static void key_hit(uint32_t t)                      /* track t's white key struck */
{
    keys(1u << KEY_TRK_KEY[t]);
    ui_frame();
    keys(0);
    ui_frame();
}
static int only_steps(uint32_t mask)                 /* exactly one recorded step on each track of mask, none elsewhere */
{
    uint32_t i, ok = 1;
    for (i = 0; i < NTRK; i++)
        ok &= steps_on(i) == ((mask >> i) & 1u);
    return (int)ok;
}

/* ---- FILL (spec 2026-10-26): REC held 0.4 s off SEQ and SONG plays a fill while held; a shorter press is the tap as
 * before (the selected track armed, on the release); on SEQ / SONG REC held is the confirm as before */
static void rec_hold_ms(uint32_t ms)                 /* REC down for ms (frames of 10 ms), not let go */
{
    uint32_t t;
    press(B_REC);
    ui_frame();
    for (t = 10; t < ms; t += 10) {
        host_ticks += 10u * 1000u * FM1_TICKS_PER_US;
        fm1_in.buttons |= 1u << panel.btn[B_REC];
        ui_frame();
    }
}
static void test_rec_fill_hold(void)
{
    static const struct { const char *what; uint32_t btn, n; } S[] = {
        {"HOME", B_HOME, 0}, {"SOUND", B_EDIT, 1}, {"FX", B_FX, 1}, {"LFO", B_LFO, 1}, {"TRACKS", B_HOME, 1},
    };
    uint32_t i, j, ok = 1;
    char hm[24];
    for (i = 0; i < sizeof S / sizeof S[0]; i++) {
        uint8_t rec;
        ui_host_init();
        for (j = 0; j < S[i].n; j++)
            tap(S[i].btn);
        rec = song.rec;
        rec_hold_ms(300);
        ok &= !fill_on;
        rec_hold_ms(450);
        head_mode(hm);
        ok &= fill_on && str_eq(hm, "FILL");
        release_all();
        ui_frame();
        ok &= !fill_on && song.rec == rec;
        if (!ok) {
            printf("     fill on %s: fill %u rec %u\n", S[i].what, fill_on, song.rec);
            break;
        }
    }
    check("REC held 0.4 s on HOME, SOUND, FX, LFO, TRACKS: FILL while held (top line FILL), off on the release, the "
          "arm state untouched", (int)ok);
}
static void test_rec_hold_vs_tap(void)           /* Review Focus 3 */
{
    uint32_t ok = 1;
    ui_host_init();
    tap(B_FX);
    rec_hold_ms(300);
    OK0(!song.rec);
    release_all();
    ui_frame();
    OK0(song.rec == 1u && !fill_on);                 /* a 0.3 s press: T1 armed on the release */
    rec_hold_ms(500);
    OK0(fill_on && song.rec == 1u);
    release_all();
    ui_frame();
    OK0(!fill_on && song.rec == 1u);                 /* a 0.5 s hold: the fill, T1 still armed */
    tap(B_REC);                                      /* (T1 off) */
    open_tracks();
    track_select(2);
    ui_frame();
    rec_hold_ms(300);
    release_all();
    ui_frame();
    OK0(song.rec == 4u && !fill_on);                  /* TRACKS: a 0.3 s press arms the selected track */
    check("REC: a 0.3 s press off SEQ is the tap (the selected track armed) on the release; a 0.5 s hold is FILL and "
          "leaves the arm state", (int)ok);
}
static void test_rec_seq_unchanged(void)
{
    static const char *const PG[] = {"STEP", "PATTERN", "MOTION", "SONG"};
    uint32_t i, k, ok = 1;
    for (i = 0; i < 4u; i++) {
        ui_host_init();
        for (k = 0; k < NPAGES && (ui.home || !str_eq(cur_page()->title, PG[i])); k++)
            tap(B_SEQ);
        if (!str_eq(cur_page()->title, PG[i])) {
            ok = 0;
            break;
        }
        trk[0].step[0].on = 1;
        rec_hold_ms(750);
        OK0(!fill_on && (i >= 2u || ui.confirm == 1u));   /* never a fill; STEP / PATTERN: CLEAR TRACK? as before */
        release_all();
        ui_frame();
        ui.confirm = 0;
        ui.force = 1;
        ui_frame();
    }
    check("REC held 0.7 s on STEP, PATTERN, MOTION, SONG: the confirm as before, never FILL", (int)ok);
}
static void test_rec_learned_short(void)
{
    uint32_t ok = 1, f;
    ui_host_init();
    tap(B_FX);
    for (f = 0; f < 60u; f++) {                       /* a learned REC (as ml_drain gives it), every frame for 0.6 s */
        ml_q[ml_qw % ML_QN] = ML_A_REC;
        ml_qw++;
        host_ticks += 10u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
        OK0(!fill_on);
    }
    check("a learned REC is a tap, never FILL (as the SMC's REC: rec_tap)", (int)ok);
}

static void test_copy_page(void)
{
    uint32_t ok = 1;
    int16_t *v;
    const param_desc_t *d;
    ui_host_init();
    tap(B_SAVE);
    OK0(str_eq(cur_page()->title, "PROJECT"));
    tap(B_SAVE);
    OK0(str_eq(cur_page()->title, "TOOLS"));
    tap(B_SAVE);
    OK0(str_eq(cur_page()->title, "COPY") && cur_page()->graph == GR_SLOTS);
    d = page_desc(cur_page(), 0, &v);
    OK0(d && str_eq(d->label, "SLOT"));
    d = page_desc(cur_page(), 1, &v);
    OK0(d && str_eq(d->label, "COPY") && v && *v == 0);
    d = page_desc(cur_page(), 2, &v);
    OK0(d && str_eq(d->label, "PASTE") && v && *v == 0);
    snap_page("fixes/save_copy_page");
    tap(B_SAVE);
    OK0(str_eq(cur_page()->title, "PROJECT"));
    check("SAVE taps: PROJECT, TOOLS, COPY (SLOT, COPY, PASTE), PROJECT again", (int)ok);
}
static void test_rec_selected(void)                  /* REC ALL removed (2026-12-10): REC is the selected track's */
{
    ui_host_init();
    settings.mutebar = 0;
    open_tracks();
    track_select(2);
    ui_frame();
    press(B_REC);
    ui_frame();
    check("TRACKS: REC pressed (not let go): nothing yet", song.rec == 0u && !song.playing);
    release_all();
    ui_input();
    check("TRACKS: a REC tap arms the selected track at once (the release's pass): T3 REC ARMED, no play",
          song.rec == 4u && str_eq(ui.msg, "T3 REC ARMED") && !transport_req && !song.playing);
    snap_page("fixes/rec_tracks_armed");
    tap(B_REC);
    check("TRACKS: a REC tap again disarms it: T3 REC OFF, REC dark", song.rec == 0u &&
          str_eq(ui.msg, "T3 REC OFF") && !led_lit(panel.btn[B_REC]));
    tap(B_REC);                                      /* track 3 armed */
    tap(B_FX);                                       /* FX: the keys are the pads */
    tap(B_REC);
    check("FX with T3 armed (REC lit): a REC tap disarms T3 (as on TRACKS): T3 REC OFF, REC dark",
          song.rec == 0u && str_eq(ui.msg, "T3 REC OFF") && !led_lit(panel.btn[B_REC]));
    tap(B_REC);
    check("FX: a REC tap arms the selected track only (no REC ALL): T3 REC ARMED, REC lit, no play",
          song.rec == 4u && str_eq(ui.msg, "T3 REC ARMED") && led_lit(panel.btn[B_REC]) && !transport_req &&
          !song.playing);
    snap_page("fixes/rec_fx_armed");
    tap(B_PLAY);
    steps_clear();
    seq_play_to(0, 3);
    key_hit(0);
    key_hit(3);
    key_hit(7);
    check("FX, T3 armed, playing: the white keys are T3's pads: they record into T3 only, T3 stays selected",
          steps_on(2) >= 1u && steps_on(0) == 0u && steps_on(3) == 0u && steps_on(7) == 0u && song.sel == 2u &&
          song.seq_mode == 4u);
    tap(B_HOME);                                     /* the HOME screen (not its TRACKS mode) */
    if (mix_mode())
        tap(B_HOME);
    track_select(1);
    ui_frame();
    tap(B_REC);
    check("HOME: a REC tap arms the selected track (T2) too, T3 stays armed (T2 REC ARMED), still playing",
          ui.home && !mix_mode() && song.rec == 6u && str_eq(ui.msg, "T2 REC ARMED") && led_lit(panel.btn[B_REC]) && song.playing);
    tap(B_REC);
    check("HOME: again: T2 disarmed, T3 still armed (T2 REC OFF), REC lit", song.rec == 4u &&
          str_eq(ui.msg, "T2 REC OFF") && led_lit(panel.btn[B_REC]));
    track_select(2);
    tap(B_REC);
    check("HOME: T3's tap: nothing armed, REC dark (T3 REC OFF), still playing", song.rec == 0u &&
          str_eq(ui.msg, "T3 REC OFF") && !led_lit(panel.btn[B_REC]) && song.playing);
    steps_clear();
    key_hit(1);
    check(".. the keys only play again", only_steps(0u));
    transport_req = 2;
    ui_frame();
    ui_frame();
    tap(B_REC);
    check("HOME, stopped: a REC tap arms the selected track, play not started", song.rec == 4u && !transport_req &&
          !song.playing);
    ui_frame();
    init_all();
    check("INIT ALL: nothing armed", song.rec == 0u);

    srec_open();                                     /* STEP, KEYS, stopped: the tap started step record */
    check("STEP + KEYS, stopped: a REC tap starts step record, nothing armed", ui.srec && song.rec == 0u);
    tap(B_REC);
    check(".. a REC tap ends it, nothing armed", !ui.srec && song.rec == 0u && !song.playing);

    ui_host_init();
    trk[0].step[0].on = 1;
    seq_open("STEP");
    tap(B_REC);
    check("STEP, KEYS off: a REC tap arms the selected track (T1 REC ARMED, no play)", song.rec == 1u &&
          str_eq(ui.msg, "T1 REC ARMED") && !song.playing);
    hold(B_REC);
    check("STEP: REC held: CLEAR TRACK? (the arm state as it was)", ui.confirm == 1u && song.rec == 1u);
    tap(B_OCTDN);
    tap(B_REC);
    check(".. a tap after: T1 disarmed", song.rec == 0u);

    ui_host_init();
    chain.armed = 1;                                 /* a song armed: REC says STOP TO EDIT */
    tap(B_REC);
    check("a song armed: REC: STOP TO EDIT, nothing armed", str_eq(ui.msg, "STOP TO EDIT") && song.rec == 0u);
    open_tracks();
    tap(B_REC);
    check("a song armed, TRACKS: REC: STOP TO EDIT, nothing armed", str_eq(ui.msg, "STOP TO EDIT") && song.rec == 0u);
    chain.armed = 0;
}

/* FX: RESON 1/2 and 2/2 after SLICER; STRCT is CHORD on CHORD; CHORD on 2 tracks at most (knob and load) */
static void test_reson_pages(void)
{
    uint32_t k, n;
    ui_host_init();
    for (k = 0; k < 12u && (ui.home || page_id(cur_page(), 0) != P_RMODEL); k++)
        tap(B_FX);
    check("FX: RESON 1/2 after SLICER (MODEL TUNE DECAY MIX)",
          str_eq(cur_page()->title, "RESON") && page_id(cur_page(), 0) == P_RMODEL && page_id(cur_page(), 3) == P_RMIX &&
              str_eq(PAGES[ui.page - 1u].title, "SLICER"));
    turn(EN_K1, 1);
    ui_frame();
    check("RESON: KNOB 1 picks STRNG", TSEL->p[P_RMODEL] == RS_STRNG);
    keys(1u << KEY_TRK_KEY[0]);                      /* play it: the ring for the picture */
    ui_frame();
    keys(0);
    for (k = 0; k < 10u; k++)
        ui_frame();
    snap_page("reson/01_strng");
    tap(B_FX);
    check("FX again: RESON 2/2 (TONE STRCT POS)", page_id(cur_page(), 0) == P_RTONE && page_id(cur_page(), 1) == P_RSTRCT);
    TSEL->p[P_RMODEL] = RS_CHORD;
    ui_frame();
    {
        int16_t *vp;
        const param_desc_t *d = page_desc(cur_page(), 1, &vp);
        check("RESON 2/2 on CHORD: the second knob is CHORD", d && str_eq(d->label, "CHORD"));
    }
    snap_page("reson/02_chord_page2");
    check("RESON 2/2: KNOB 4 is KEYF (KEYFOLLOW), 0 % by default", page_id(cur_page(), 3) == P_RKEY && TSEL->p[P_RKEY] == 0);
    TSEL->p[P_RMODEL] = RS_STRNG;
    turn(EN_K4, 200);
    ui_frame();
    {
        char v[12];
        const char *u = 0;
        param_format(&TP[P_RKEY], TSEL->p[P_RKEY], v, &u);
        check("RESON KEYF: the knob runs to 100 %", TSEL->p[P_RKEY] == 127 && str_eq(v, "100"));
    }
    keys(1u << KEY_TRK_KEY[0]);                      /* the ring for the picture */
    ui_frame();
    keys(0);
    for (k = 0; k < 10u; k++)
        ui_frame();
    snap_page("reson/04_keyf");
    TSEL->p[P_RKEY] = 0;
    TSEL->p[P_RMODEL] = RS_CHORD;
    trk[1].p[P_RMODEL] = RS_CHORD;                   /* tracks 1 and 2 CHORD: track 3 cannot */
    trk[2].p[P_RMODEL] = RS_PIPE;
    for (k = 0; k < NPAGES && (ui.home || page_id(cur_page(), 0) != P_RMODEL); k++)
        tap(B_FX);                                   /* round the FX pages back to RESON 1/2 */
    track_select(2);                                 /* (pads, user 2026-12-09: the keys no longer select) */
    ui_frame();
    turn(EN_K1, 1);
    ui_frame();
    check("RESON CHORD cap: a 3rd track's MODEL knob goes past CHORD (full) to MODAL",
          song.sel == 2 && trk[2].p[P_RMODEL] == RS_MODAL);
    snap_page("reson/03_chord_cap");
    turn(EN_K1, -1);
    ui_frame();
    check("RESON CHORD cap: back down, past CHORD (full) to PIPE", trk[2].p[P_RMODEL] == RS_PIPE);
    trk[1].p[P_RMODEL] = RS_STRNG;                   /* a place frees */
    turn(EN_K1, 1);
    ui_frame();
    check("RESON CHORD cap: once a place frees, the 3rd track gets CHORD", trk[2].p[P_RMODEL] == RS_CHORD);
    for (k = 0; k < NTRK; k++)                       /* RESON on 4 tracks at most: a 5th track's knob stays OFF */
        trk[k].p[P_RMODEL] = (int16_t)(k < 4u ? RS_STRNG : RS_OFF);
    track_select(4);
    ui_frame();
    turn(EN_K1, 1);
    ui_frame();
    check("RESON on 4 tracks at most: a 5th track's MODEL knob stays OFF, with the message",
          song.sel == 4 && trk[4].p[P_RMODEL] == RS_OFF && str_eq(ui.msg, "RESON: 4 TRACKS MAX"));
    trk[0].p[P_RMODEL] = RS_OFF;                     /* a place frees */
    turn(EN_K1, 1);
    ui_frame();
    check("RESON on 4 tracks at most: once a place frees, the 5th gets it", trk[4].p[P_RMODEL] == RS_STRNG);
    for (k = 0; k < NTRK; k++)                       /* a project with 8 CHORD tracks loads with 2 CHORD + 2 STRNG */
        trk[k].p[P_RMODEL] = RS_CHORD;
    project_save(0);
    project_load(0);
    for (k = 0, n = 0; k < NTRK; k++)
        n += trk[k].p[P_RMODEL] == RS_CHORD;
    check("RESON caps on load: the first two keep CHORD, the next two play STRNG, the rest OFF (4 tracks at most)",
          n == 2u && trk[0].p[P_RMODEL] == RS_CHORD && trk[1].p[P_RMODEL] == RS_CHORD && trk[2].p[P_RMODEL] == RS_STRNG &&
              trk[3].p[P_RMODEL] == RS_STRNG && trk[4].p[P_RMODEL] == RS_OFF && trk[7].p[P_RMODEL] == RS_OFF);
    memset(&proj_slot[0], 0, sizeof proj_slot[0]);  /* the slot empty again for the project tests */
}

/* HOME: a white key plays the selected track (pads, user 2026-12-09); an LFO on a HOME knob shows its live value on the gauge */
static void test_home_keys_and_lfo(void)
{
    uint32_t a, x, y, amb;
    ui_host_init();
    a = hit_age(&trk[0]);
    amb = hit_age(&trk[3]);
    keys(1u << KEY_TRK_KEY[3]);
    ui_frame();
    keys(0);
    ui_frame();
    check("HOME: white key 4 plays the selected track 1, no selection (pads, user 2026-12-09)",
          ui.home && song.sel == 0 && hit_age(&trk[0]) != a && hit_age(&trk[3]) == amb);
    for (y = 17u, amb = 0; y < 68u; y++)
        for (x = 126; x < 163u; x++)  /* the strip's cell 2: its knob */
            amb += fb[y * 240u + x] == C_INK;
    x = amb;                                         /* (the knob without an LFO dot) */
    check("HOME: no LFO, no marker on the knobs", amb > 0u);
    TSEL->p[P_LFO1 + LF_WAVE] = LW_SQUARE;
    TSEL->p[P_LFO1 + LF_MODE] = LM_HZ;
    TSEL->p[P_LFO1 + LF_RATE] = 60;
    TSEL->p[P_LFO1 + LF_DEST] = 2;                   /* the engine's 2nd knob: HOME's second column */
    TSEL->p[P_LFO1 + LF_DEPTH] = 40;
    for (a = 0; a < 50u; a++)
        ui_frame();
    a = x;
    for (y = 17u, amb = 0; y < 68u; y++)
        for (x = 126; x < 163u; x++)  /* the strip's cell 2: its knob */
            amb += fb[y * 240u + x] == C_INK;
    check("HOME: an LFO on the second knob marks its live value (a hollow dot outside the ring)", amb >= a + 6u);
    snap_page("lfo/91_home_marker");
}

/* GLOBAL 3/3: MUTE NOW / BAR, the device setting the mutes follow (track_mute_toggle) */
static void test_global_mute_setting(void)
{
    uint32_t k;
    ui_host_init();
    settings.mutebar = 0;
    for (k = 0; k < 6u && (ui.home || cur_page()->id[0] != G_MUTEBAR); k++)
        tap(B_GLO);
    check("GLO reaches GLOBAL 3/3 with MUTE", !ui.home && str_eq(cur_page()->title, "GLOBAL") &&
                                                  cur_page()->id[0] == G_MUTEBAR && ui.page == page_first(FAM_GLO) + 2u);
    turn(EN_K1, 1);
    ui_frame();
    check("GLOBAL 3/3: KNOB 1 -> BAR (the setting)", settings.mutebar == 1u);
    snap_page("global_3_mute");
    turn(EN_K1, -1);
    ui_frame();
    check("GLOBAL 3/3: KNOB 1 back -> NOW", settings.mutebar == 0u);
}

/* GLOBAL 3/3, KNOB 2: METRO OFF / LOW / MID / HIGH (spec 2026-10-11-fixes §8), the device setting fx_metro (fx.c's
 * click); not in projects */
static void test_global_metro_setting(void)
{
    uint32_t k, ok = 1;
    int16_t *vp;
    const param_desc_t *d;
    char v[12];
    const char *u;
    static const char *const NAMES[4] = {"OFF", "LOW", "MID", "HIGH"};
    ui_host_init();
    fx_metro = 0;
    for (k = 0; k < 6u && (ui.home || cur_page()->id[0] != G_MUTEBAR); k++)
        tap(B_GLO);
    d = page_desc(cur_page(), 1, &vp);
    check("GLOBAL 3/3: KNOB 2 is METRO, OFF", d && str_eq(d->label, "METRO") && vp && *vp == 0);
    for (k = 0; k < 4u; k++) {
        param_format(d, (int32_t)k, v, &u);
        ok &= str_eq(v, NAMES[k]);
    }
    check("METRO values: OFF LOW MID HIGH", ok);
    turn(EN_K2, 2);
    ui_frame();
    check("GLOBAL 3/3: KNOB 2 -> MID (the setting; the knob shows it)", fx_metro == 2u && song.act[3] == 2);
    snap_page("fixes/global_3_metro");
    turn(EN_K2, 5);
    ui_frame();
    check("KNOB 2 up: HIGH at the end", fx_metro == 3u);
    turn(EN_K2, -9);
    ui_frame();
    check("KNOB 2 down: OFF", fx_metro == 0u && song.act[3] == 0);
    fx_metro = 1;
    ui_frame();
    check("the knob follows the setting (as MUTE's)", song.act[3] == 1);
    fx_metro = 0;
}

static int col_has(uint32_t c, const char *t) { return strstr(ui.col[c], t) != 0; }   /* KNOB c+1's column shows t */
static int grid_mark(uint32_t i, int side)           /* STEP: a mark beside step i's box (bank 1): left -1, right +1 */
{
    int32_t x = 4 + (int32_t)i * 14 + (int32_t)(i / 4u) * 2 + (side < 0 ? -1 : 11), y, n = 0;
    for (y = 30; y < 30 + 48; y++)
        n += fb[(uint32_t)(Y_GRAPH + G_OY + y) * 240u + (uint32_t)x] == C_INK;
    return n > 0;
}
/* (owner 2026-11-01) a step held on any page whose white keys are the steps (TRACKS unarmed, STEP, PATTERN, MOTION,
 * SONG): KNOB 1-4 its CHOP/NOTE VELO NUDGE PROB (SELECT: RATCH), shown in the knob columns, and the page's own values untouched */
static void test_step_hold_every_seq_page(void)
{
    static const char *const PG[] = {"TRACKS", "STEP", "PATTERN", "MOTION", "SONG"};
    uint32_t i;
    for (i = 0; i < sizeof PG / sizeof PG[0]; i++) {
        int16_t p0[P_COUNT], g0[G_COUNT];
        chain_config_t c0;
        step_t *st = &trk[0].step[3];
        int ok, cols;
        char what[96];
        ui_host_init();
        song.rec = 0;
        if (i == 0u)
            open_tracks();
        else
            seq_open(PG[i]);
        memset(trk[0].step, 0, sizeof trk[0].step);
        memcpy(p0, trk[0].p, sizeof p0);
        memcpy(g0, song.g, sizeof g0);
        c0 = chain.cfg;
        grid_down(WHITE[3]);
        grid_wait(400);                              /* held: the step's edit */
        turn(EN_K4, 3);
        ui_frame();
        turn(EN_SELECT, 1);
        ui_frame();
        turn(EN_K2, 1);
        ui_frame();
        turn(EN_K3, 7);
        ui_frame();
        turn(EN_K1, 1);
        ui_frame();
        cols = (col_has(0, "CHOP") || col_has(0, "NOTE")) && col_has(1, "VELO") && col_has(2, "NUDGE") &&
               col_has(3, "PROB");
        grid_up(WHITE[3]);
        ui_frame();
        ok = st->on && st->cond != 0 && st->rat == 1u && step_vel(st) == 104u && st->micro == 7 && st->nt != 0 &&
             !memcmp(p0, trk[0].p, sizeof p0) && !memcmp(g0, song.g, sizeof g0) &&
             !memcmp(&c0, &chain.cfg, sizeof c0) && song.sel == 0;
        str_cpy(what, PG[i], sizeof what);
        str_cpy(what + str_len(what), ": a held step's KNOB 1-4 edit CHOP/NOTE VELO NUDGE PROB (SELECT RATCH), the page's values untouched",
                sizeof what - str_len(what));
        check(what, ok && (i == 0u || str_eq(cur_page()->title, PG[i])));
        str_cpy(what, PG[i], sizeof what);
        str_cpy(what + str_len(what), ": the knob columns show CHOP/NOTE VELO NUDGE PROB while held", sizeof what - str_len(what));
        check(what, cols);
    }
}
/* MICRO (spec 2026-10-31 §1): a held step's KNOB 3, -50 .. +50, its value in the knob column; an off step turned on by
 * it; a nudged step's mark in the grid (left of its box early, right late); a tap off clears it */
static void test_step_micro(void)
{
    step_t *s = &trk[0].step[3];
    int32_t i;
    ui_host_init();
    open_step_page();
    memset(&trk[0].step[0], 0, sizeof trk[0].step);
    grid_down(WHITE[3]);
    turn(EN_K3, -1);
    ui_frame();
    check("MICRO: an off step held + KNOB 3 left: on, micro -1", s->on && s->micro == -1);
    for (i = 0; i < 80; i++) {
        turn(EN_K3, -1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    check("MICRO: down to -50 at most", s->micro == -MICRO_MAX);
    ui.force = 1;
    ui_frame();
    check("NUDGE: KNOB 3's column shows it", col_has(2, "NUDGE") && col_has(2, "-50"));
    snap_page("seq/26_step_micro_held");
    for (i = 0; i < 140; i++) {
        turn(EN_K3, 1);
        host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    check("MICRO: up to +50 at most", s->micro == MICRO_MAX);
    ui.force = 1;
    ui_frame();
    check("MICRO: shown +50", col_has(2, "+50"));
    grid_up(WHITE[3]);
    check("MICRO: let go, kept (on)", s->on && s->micro == MICRO_MAX);
    trk[0].step[5].on = 1;
    trk[0].step[5].micro = -20;
    trk[0].step[8].on = 1;
    ui.force = 1;
    ui_frame();
    snap_page("seq/27_step_micro_marks");
    check("MICRO: a nudged step's mark beside its box (late: right, early: left), none beside a plain one",
          grid_mark(3, 1) && !grid_mark(3, -1) && grid_mark(5, -1) && !grid_mark(5, 1) && !grid_mark(8, 1) &&
          !grid_mark(8, -1));
    grid_hold(WHITE[3], 0);
    check("MICRO: a tap turning the step off clears it (plain again)", !s->on && !s->micro);
}

/* QUANT (spec 2026-10-31 §2): GLOBAL 3/7 KNOB 4, 1/16 (default) 1/8 1/32 OFF, the device setting rec_quant */
static void test_glo_quant(void)
{
    uint32_t k;
    int16_t *vp;
    const param_desc_t *d;
    char v[12];
    const char *u;
    ui_host_init();
    rec_quant = 0;
    for (k = 0; k < 6u && (ui.home || cur_page()->id[0] != G_MUTEBAR); k++)
        tap(B_GLO);
    d = page_desc(cur_page(), 3, &vp);
    param_format(d, 0, v, &u);
    check("GLOBAL 3/7: KNOB 4 is QUANT, 1/16", d && str_eq(d->label, "QUANT") && vp && *vp == 0 && str_eq(v, "1/16"));
    turn(EN_K4, 1);
    ui_frame();
    param_format(d, *vp, v, &u);
    check("QUANT: KNOB 4 -> 1/8 (the setting; the knob shows it)", rec_quant == QUANT_8 && song.act[5] == 1 &&
          str_eq(v, "1/8"));
    turn(EN_K4, 1);
    ui_frame();
    param_format(d, *vp, v, &u);
    check("QUANT: -> 1/32", rec_quant == QUANT_32 && str_eq(v, "1/32"));
    turn(EN_K4, 5);
    ui_frame();
    param_format(d, *vp, v, &u);
    check("QUANT: -> OFF at the end", rec_quant == QUANT_OFF && str_eq(v, "OFF"));
    snap_page("fixes/global_3_quant");
    rec_quant = QUANT_32;
    ui_frame();
    check("QUANT: the knob follows the setting", song.act[5] == QUANT_32);
    turn(EN_K4, -5);
    ui_frame();
    check("QUANT: back to 1/16; MUTE METRO THRU untouched", rec_quant == QUANT_16 &&
          song.act[2] == (int16_t)settings.mutebar && song.act[3] == (int16_t)fx_metro && song.act[4] == (int16_t)midi_thru);
}

/* GLO SYSTEM 2/3: KNOB 2 SYNC (MIDI clock out: OFF USB, + BLE BOTH in the Bluetooth build), KNOB 3 ROUT (MIDI in:
 * NOTE SEL TRACK), project globals; GLOBAL 3/3 KNOB 3: THRU OFF / ON, the device setting midi_thru (midi_out.c) */
static void test_glo_midi_settings(void)
{
    uint32_t k, ok = 1;
    int16_t *vp;
    const param_desc_t *d;
    char v[12];
    const char *u;
    ui_host_init();
    midi_thru = 0;
    for (k = 0; k < 6u && (ui.home || cur_page()->id[1] != G_SYNC); k++)
        tap(B_GLO);
    d = page_desc(cur_page(), 1, &vp);
    check("GLO SYSTEM: KNOB 2 is SYNC, OFF", d && str_eq(d->label, "SYNC") && vp == &song.g[G_SYNC] && *vp == 0);
    param_format(d, 0, v, &u);
    ok &= str_eq(v, "OFF");
    param_format(d, 1, v, &u);
    ok &= str_eq(v, "USB");
    check("SYNC values: OFF USB (no TRS out on the FM-1)", ok && d->max == 1);
    turn(EN_K2, 1);
    ui_frame();
    check("SYNC: KNOB 2 -> USB", song.g[G_SYNC] == 1);
    d = page_desc(cur_page(), 2, &vp);
    check("GLO SYSTEM: KNOB 3 is ROUT, NOTE", d && str_eq(d->label, "ROUT") && vp == &song.g[G_ROUTE] && *vp == 0);
    turn(EN_K3, 1);
    ui_frame();
    param_format(d, song.g[G_ROUTE], v, &u);
    check("ROUT: KNOB 3 -> SEL", song.g[G_ROUTE] == 1 && str_eq(v, "SEL"));
    turn(EN_K3, 5);
    ui_frame();
    param_format(d, song.g[G_ROUTE], v, &u);
    check("ROUT: up to TRACK at the end", song.g[G_ROUTE] == 2 && str_eq(v, "TRACK"));
    snap_page("fixes/glo_system_sync_rout");
    for (k = 0; k < 6u && (ui.home || cur_page()->id[0] != G_MUTEBAR); k++)
        tap(B_GLO);
    d = page_desc(cur_page(), 2, &vp);
    check("GLOBAL 3/3: KNOB 3 is THRU, OFF", d && str_eq(d->label, "THRU") && vp && *vp == 0);
    turn(EN_K3, 1);
    ui_frame();
    check("THRU: KNOB 3 -> ON (the setting; the knob shows it)", midi_thru == 1u && song.act[4] == 1);
    snap_page("fixes/global_3_thru");
    turn(EN_K3, -1);
    ui_frame();
    check("THRU: back OFF", midi_thru == 0u && song.act[4] == 0);
    check("THRU leaves MUTE and METRO alone", song.act[2] == (int16_t)settings.mutebar && song.act[3] == (int16_t)fx_metro);
    song.g[G_SYNC] = song.g[G_ROUTE] = 0;
}

static void test_clear_confirm(void)
{
    uint32_t i;
    ui_host_init();
    trk[0].step[0].on = trk[0].step[5].on = 1;
    open_step_page();
    fm1_in.buttons |= 1u << panel.btn[B_REC];
    for (i = 0; i < 800; i++)                        /* REC held 0.8 s (1 ms per tick) */
        ui_input();
    release_all();
    check("REC held on SEQ: the clear dialog", ui.confirm != 0);
    press(B_OCTUP);
    ui_frame();
    release_all();
    check("OCT+ clears the track's steps", !trk[0].step[0].on && !trk[0].step[5].on && !ui.confirm);
}

static void test_oct_both_reaches_main(void)
{
    ui_host_init();
    open_step_page();
    fm1_in.buttons = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    ui_input();
    check("OCT- + OCT+ held: buttons stay visible to main.c (UBOOT countdown)",
          (fm1_in.buttons & ((1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]))) ==
              ((1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP])));
    release_all();
}

static uint32_t fb_lit(uint32_t y0, uint32_t y1)    /* drawn pixels in rows y0..y1: neither the theme's background
                                                     * nor black (the screens not redrawn yet), the frame's edge
                                                     * columns x 0 / 239 left out */
{
    uint32_t n = 0, i;
    for (i = y0 * 240u; i < y1 * 240u; i++)
        n += fb[i] != C_BG && fb[i] != 0 && i % 240u != 0 && i % 240u != 239u;
    return n;
}

/* spec 2026-10-11-fixes §12: the key backlight. The level ui_leds gave key / button id: 100 full, 25, 5 or 0 (the
 * dimmed layers in led_lay while BACKLIGHT is ON, else fm1_led) */
static uint32_t led_level(uint32_t id)
{
    uint8_t q = led_pos[id];
    uint32_t lay, bit;
    if (q == 0xFF)
        return 0;
    bit = 1u << (q & 7u);
    if (!led_dim_on)
        return fm1_led[q >> 3] & bit ? 100u : 0u;
    lay = led_lay[q >> 3];
    return lay & bit ? 100u : (lay >> 8) & bit ? 25u : (lay >> 16) & bit ? 5u : (lay >> 24) & bit ? 60u : 0u;
}
static int keys_dim_except(uint32_t mask)          /* every key not in mask at 5 % */
{
    uint32_t k, ok = 1;
    for (k = 0; k < 27u; k++)
        if (!((mask >> k) & 1u))
            ok &= led_level(14u + k) == 5u;
    return (int)ok;
}
static void test_backlight_leds(void)
{
    uint32_t k, ok, full[FM1_NCOL], c;
    ui_host_init();
    backlight = 0;
    for (k = 0; k < NSTEP; k++)
        trk[0].step[k].on = 0;
    trk[0].p[P_SLEN] = 32;
    trk[0].step[1].on = trk[0].step[4].on = 1;      /* steps 2 and 5 (5: a beat) */
    ui_frame();                                      /* (the HOME screen: no OCT LED breathes) */
    check("BACKLIGHT OFF, nothing breathing: ui_leds writes fm1_led, no dimming (the hook idle)",
          !led_dim_on && led_level(14u + KEY_TRK_KEY[0]) == 100u && led_level(14u + 1u) == 0u);
    seq_open("STEP");
    ui_frame();
    ok = 1;
    for (c = 0; c < FM1_NCOL; c++)
        ok &= (led_lay[c] & 0xFFFF00u) == 0u;
    check("BACKLIGHT OFF, STEP (2 banks): the hook on for OCT+'s breath alone (item 5): the keys full or dark, no dim",
          led_dim_on && ok && led_breathes(panel.btn[B_OCTUP]) && led_level(14u + STEP_KEY[1]) == 100u &&
          led_level(14u + STEP_KEY[0]) == 0u && led_level(14u + 1u) == 0u);
    backlight = 1;
    ui_frame();
    ok = led_dim_on && led_level(14u + STEP_KEY[1]) == 100u && led_level(14u + STEP_KEY[4]) == 100u;
    ok &= led_level(14u + STEP_KEY[0]) == 25u && led_level(14u + STEP_KEY[8]) == 25u &&
          led_level(14u + STEP_KEY[12]) == 25u;
    for (k = 0; k < 16u; k++)
        if (k != 0u && k != 1u && k != 4u && k != 8u && k != 12u)
            ok &= led_level(14u + STEP_KEY[k]) == 5u;
    for (k = 0; k < 27u; k++)                        /* the black keys */
        if (k != 0u && k != 2u && k != 4u && k != 6u && k != 7u && k != 9u && k != 11u && k != 12u && k != 14u &&
            k != 16u && k != 18u && k != 19u && k != 21u && k != 23u && k != 24u && k != 26u)
            ok &= led_level(14u + k) == 5u;
    check("BACKLIGHT ON, STEP: on steps full, off beats 1 5 9 13 at 25 %, the other keys at 5 %", ok);
    check("BACKLIGHT ON (DIM LO): the buttons: SEQ lit, the idle ones at 5 % (SAVE, OCT-: no bank before), OCT+ breathing",
          led_level(panel.btn[B_SEQ]) == 100u && led_level(panel.btn[B_SAVE]) == 5u &&
          led_level(panel.btn[B_OCTUP]) == 60u && led_level(panel.btn[B_OCTDN]) == 5u);
    for (c = 0; c < FM1_NCOL; c++)
        full[c] = led_lay[c] & 0xFF0000FFu;          /* (the full and breath layers) */
    tap(B_OCTUP);                                    /* bank 2: steps 17..32, step 21 on */
    trk[0].step[20].on = 1;
    ui_frame();
    check("BACKLIGHT ON, bank 2: the beats are 17 21 25 29 (keys 1 5 9 13); step 21 on: full",
          ui.bank == 1u && led_level(14u + STEP_KEY[0]) == 25u && led_level(14u + STEP_KEY[4]) == 100u &&
          led_level(14u + STEP_KEY[8]) == 25u && led_level(14u + STEP_KEY[12]) == 25u &&
          led_level(14u + STEP_KEY[1]) == 5u);
    tap(B_OCTDN);
    backlight = 0;
    ui_frame();
    ok = led_dim_on;
    for (c = 0; c < FM1_NCOL; c++)
        ok &= led_lay[c] == full[c];
    check("BACKLIGHT OFF again: the full and breath layers as with it ON, nothing dim", ok);
    backlight = 1;
    transport_req = 1;                               /* the playhead: on step 2 (on) it goes out, so it dims; on
                                                      * step 3 (off) it lights full */
    seq_play_to(0, 1);
    ui_leds();                                       /* (the frame lit the LEDs before the step moved) */
    ok = led_level(14u + STEP_KEY[1]) == 5u;
    seq_play_to(0, 2);
    ui_leds();
    ok &= led_level(14u + STEP_KEY[2]) == 100u;
    seq_play_to(0, 4);
    ui_leds();
    ok &= led_level(14u + STEP_KEY[4]) == 25u;
    check("BACKLIGHT ON, playing: the playhead lights an off step full; on an on step it dims (5 %, a beat 25 %)", ok);
    transport_req = 2;
    ui_frame();
    ui_frame();
    ui.home = 1;                                     /* HOME's second mode: the keys play */
    ui.hmode = 1;
    ui.force = 1;
    ui_frame();
    keys(1u << 20);                                  /* (C#5: G#3 .. the first 8 black keys show the variations) */
    ui_frame();
    check("BACKLIGHT ON, HOME (the keys play): a held key and the selected track's (item 2) full, every other key 5 %",
          !step_keys() && led_level(14u + 20u) == 100u && led_level(14u + KEY_TRK_KEY[0]) == 100u &&
          keys_dim_except(1u << 20 | 1u << KEY_TRK_KEY[0]));
    keys(0);
    ui_frame();
    {                                                /* the MUTE screen: audible tracks' keys full, the rest 5 % */
        uint32_t m = 0;
        trk[5].p[P_MUTE] = 1;
        press(B_GLO);
        glo_hold_frames(500);
        for (k = 0; k < NTRK; k++)
            if (!trk[k].p[P_MUTE])
                m |= 1u << KEY_TRK_KEY[k];
        m |= 1u << 20;                               /* top C#: MUTE NOW */
        check("BACKLIGHT ON, MUTE screen: audible tracks and the mode key full, every other key 5 %",
              ui.mute && led_level(14u + KEY_TRK_KEY[5]) == 5u && led_level(14u + KEY_TRK_KEY[0]) == 100u &&
              keys_dim_except(m));
        release_all();
        ui_frame();
        trk[5].p[P_MUTE] = 0;
    }
    {                                                /* PERFORM: lit keys full, dark ones 5 % */
        uint32_t m = 0, dim = 0;
        press(B_FX);
        fx_hold_frames(500);
        for (k = 0; k < 27u; k++) {
            uint32_t l = led_level(14u + k);
            m += l == 100u;
            dim += l == 5u;
        }
        check("BACKLIGHT ON, PERFORM: its lit keys full, every other key 5 %", ui.layer && m > 0u && m + dim == 27u);
        release_all();
        ui_frame();
    }
    safe_start = 1;
    ui_frame();
    ok = !led_dim_on;
    for (c = 0; c < FM1_NCOL; c++)
        ok &= fm1_led[c] == 0u;
    check("BACKLIGHT ON in safe start: all LEDs off, the hook idle", ok);
    safe_start = 0;
    backlight = 0;
    ui_frame();
}

/* the beat marks on every screen where the keys are steps (user, 2026-10-12: "the divisions must be visible on every
 * screen when sequencer on keys available"): every page of the table and the HOME screen, KEYS off / on, the track
 * armed or not. Where step_keys(): the bank's on steps full, its unlit steps 1 5 9 13 at 25 %, the rest 5 %, in bank 1
 * and bank 2 (OCT+, as the keys' own bank); elsewhere no key at 25 %. */
static int beats_shown(uint32_t bank)               /* track 0's pattern below; every other key 5 % */
{
    uint32_t k, ok = 1, steps = 0;
    for (k = 0; k < 16u; k++) {
        uint32_t si = bank * 16u + k, l = led_level(14u + STEP_KEY[k]);
        steps |= 1u << STEP_KEY[k];
        ok &= trk[0].step[si].on ? l == 100u : (k & 3u) == 0u ? l == 25u : l == 5u;
    }
    for (k = 0; k < 27u; k++)
        if (!((steps >> k) & 1u))
            ok &= led_level(14u + k) == 5u;
    return (int)ok;
}
static int no_beat_layer(void)
{
    uint32_t k, ok = 1;
    for (k = 0; k < 27u; k++)
        ok &= led_level(14u + k) != 25u;
    return (int)ok;
}
static void test_backlight_beats_everywhere(void)
{
    uint32_t i, kys, arm, n_steps = 0, n_other = 0, seq_seen = 0, mix_seen = 0, ok_steps = 1, ok_other = 1;
    char bad[160] = "";
    ui_host_init();
    for (i = 0; i < NSTEP; i++)
        trk[0].step[i].on = 0;
    trk[0].p[P_SLEN] = 32;
    trk[0].step[1].on = trk[0].step[4].on = 1;       /* bank 1: steps 2, 5 (a beat) */
    trk[0].step[17].on = trk[0].step[28].on = 1;     /* bank 2: steps 18, 29 (a beat) */
    backlight = 1;
    for (kys = 0; kys < 2u; kys++)
        for (arm = 0; arm < 2u; arm++)
            for (i = 0; i <= NPAGES; i++) {          /* (NPAGES: the HOME screen) */
                ui.home = i == NPAGES;
                ui.hmode = ui.home;
                if (i < NPAGES)
                    ui.page = (uint8_t)i;
                ui.keys = (uint8_t)kys;
                song.rec = (uint8_t)arm;
                ui.bank = 0;
                page_entered();
                ui_frame();
                if (step_keys()) {
                    int ok = ui.bank == 0u && beats_shown(0);
                    tap(B_OCTUP);
                    ok &= ui.bank == 1u && beats_shown(1);
                    tap(B_OCTDN);
                    ok &= ui.bank == 0u && beats_shown(0);
                    if (!ok && str_len(bad) < 120u) {
                        str_cpy(bad + str_len(bad), " ", sizeof bad - str_len(bad));
                        str_cpy(bad + str_len(bad), cur_page()->title, sizeof bad - str_len(bad));
                    }
                    ok_steps &= (uint32_t)ok;
                    n_steps++;
                    seq_seen |= cur_page()->fam == FAM_SEQ ? 1u << (ui.page & 31u) : 0u;
                    mix_seen |= cur_page()->scope == SC_MIX;
                } else {
                    ok_other &= (uint32_t)no_beat_layer();
                    n_other++;
                }
            }
    for (i = 0; i < NPAGES; i++)                     /* every SEQ page among them */
        if (PAGES[i].fam == FAM_SEQ)
            ok_steps &= (seq_seen >> i) & 1u;
    if (!ok_steps)
        printf("      (beats missing on:%s)\n", bad);
    check("BACKLIGHT ON, every page and the HOME screen, KEYS off / on, armed or not: where the keys are steps (every "
          "SEQ page, TRACKS unarmed) on steps full, the unlit beats 1 5 9 13 at 25 % in bank 1 and bank 2, the rest 5 %",
          ok_steps && mix_seen && n_steps == 12u);   /* 5 SEQ pages x armed / not, TRACKS unarmed x KEYS off / on */
    check("BACKLIGHT ON: where the keys are not steps (EDIT FX LFO GLOBAL SAVE GRIDS COMP, the HOME screen, KEYS, "
          "TRACKS armed) no key at 25 %", ok_other && n_other > 0u);
    ui.home = 0;                                     /* a SEQ page under the menu, the MUTE screen, PERFORM: their
                                                      * keys are not steps */
    ui.keys = 0;
    song.rec = 0;
    seq_open("STEP");
    ui_frame();
    i = beats_shown(0);
    ui.menu = 1;
    ui.force = 1;
    ui_frame();
    i &= (uint32_t)no_beat_layer();
    ui.menu = 0;
    ui_frame();
    press(B_GLO);
    glo_hold_frames(500);
    i &= ui.mute && no_beat_layer();
    release_all();
    ui_frame();
    press(B_FX);
    fx_hold_frames(500);
    i &= ui.layer && no_beat_layer();
    release_all();
    ui_frame();
    i &= beats_shown(0);
    check("BACKLIGHT ON, over STEP: the menu, the MUTE screen and PERFORM show no beat marks; back on STEP they do", i);
    backlight = 0;
    ui_frame();
}

/* MENU > BACKLIGHT (fixes 2026-10-21 item 9: upstream Felucca's LEDS levels): KNOB 1 steps OFF DIM LO DIM HI INV INV LO
 * INV HI, stopping at the ends; OCT+ steps and wraps; the keys follow at once; the row drawn (default build: ten rows) */
static void test_backlight_menu(void)
{
    uint32_t ok = 1, i;
    ui_host_init();
    backlight = 0;
    check("menu: BACKLIGHT is a row (after ACCEL), a list of six levels (not ON / OFF)",
          str_eq(MI_NAME[MI_BACKLIGHT], "BACKLIGHT") && MI_BACKLIGHT == MI_ACCEL + 1 && !menu_onoff(MI_BACKLIGHT) &&
          BL_COUNT == 6u && str_eq(BL_NAME[BL_DIM_LO], "DIM LO") && str_eq(BL_NAME[BL_INV_HI], "INV HI"));
    ui.menu = 1;
    ui.menu_sel = MI_BACKLIGHT;
    ui.force = 1;
    for (i = 1; i <= 6u; i++) {
        host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
        turn(EN_K1, 1);
        ui_frame();
        ok &= backlight == (i < 6u ? i : 5u) && led_dim_on;
    }
    for (i = 0; i < 7u; i++) {
        host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
        turn(EN_K1, -1);
        ui_frame();
    }
    ok &= backlight == BL_OFF;
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    ok &= backlight == BL_DIM_LO && ui.menu == 1u;
    check("BACKLIGHT: KNOB 1 steps OFF .. INV HI and stops at the ends, OCT+ steps on; the LEDs follow at once", ok);
    backlight = BL_INV_HI;
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("BACKLIGHT: OCT+ from INV HI wraps to OFF", backlight == BL_OFF);
    backlight = BL_DIM_HI;
    ui.force = 1;
    ui_frame();
    snap_page("fixes/menu_backlight");
    check("menu: ten rows, BACK's drawn above the hints",
          fb_count(12, MENU_Y0 + (MI_COUNT - 1u) * MENU_DY, 214, 10, C_INK) > 50u &&
          fb_count(12, MENU_Y0 + (MI_COUNT - 1u) * MENU_DY + 12u, 214, MENU_HY - (MENU_Y0 + (MI_COUNT - 1u) * MENU_DY + 12u),
                   C_INK) == 0u && fb_count(12, MENU_HY, 214, 14, C_INK) > 50u);
    backlight = 0;
    menu_close();
    ui_frame();
}

/* the start screen (main.c fm1_main, spec 2026-10-19-md-ui §9a): the FMPC3000 16-pad logo (user 2026-12-08) still on
 * its frame 0 (no pad hit on it: no accent), the frame; two tones only, in the stored theme. Its first frame
 * (main.c's) has no title yet: the main loop animates it in (test_boot_anim) */
static void test_boot_title(void)
{
    uint32_t t, i, ok = 1;
    for (t = 0; t < NTHEMES; t++) {
        uint32_t stray = 0;
        theme_set(THEME_TAG | t);
        memset(fb, 0, sizeof fb);
        draw_boot_title();
        if (t == 0)
            shot("build/ui_shots/00_boot.ppm");
        for (i = 0; i < 240u * 240u; i++)
            stray += fb[i] != C_BG && fb[i] != C_INK;
        ok &= stray == 0u;
    }
    check("boot: two tones only, in every theme", ok);
    theme_set(THEME_TAG | 2u);
    memset(fb, 0, sizeof fb);
    draw_boot_title();
    shot("build/ui_shots/boot/logo_boot_0.ppm");
    for (ok = 1, i = 0; i < 16u; i++) {              /* pad i (MPC pad i + 1): x 58 + AT[col], y 27 + AT[3 - row] */
        static const uint32_t AT[4] = {0, 33, 65, 98};
        uint32_t x = BOOT_PX + AT[i % 4u], y = BOOT_PY + AT[3u - i / 4u];
        ok &= fb_count(x + 2u, y, 22, 1, C_INK) == 22u && fb_count(x, y + 2u, 1, 22, C_INK) == 22u &&
              fb[y * 240u + x] == C_BG && fb[y * 240u + x + 1u] == C_BG && fb[(y + 1u) * 240u + x + 1u] == C_INK &&
              fb_count(x + 26u, y, 6, 26, C_INK) == 0u;
    }
    check("boot: the FMPC3000 16-pad logo: 4 x 4 pads of 26 px, 6-7 px gaps, as wide as FMPC3000 (x 58..181, rows "
          "34..157), 1 px outlines, the corners cut",
          ok && BOOT_PX == 120 - md_text_w(&MD_F3, 4, BOOT_TITLE) / 2 && md_text_w(&MD_F3, 4, BOOT_TITLE) == 124 &&
          fb_count(40, 20, 18, 134, C_INK) == 0u && fb_count(182, 20, 18, 134, C_INK) == 0u);
    {
        uint32_t c0 = BOOT_PX + 2u, c1 = c0 + 33u, c2 = c0 + 65u, c3 = c0 + 98u;   /* the pads' insides, 22 x 22 */
        uint32_t r3 = BOOT_PY + 2u, r2 = r3 + 33u, r1 = r3 + 65u, r0 = r3 + 98u;
        check("boot: frame 0 (the still): the top row's kick, snare and hat just played (solid), the row under fading "
              "(dither), the rest outlines",
              fb_count(c0, r3, 22, 22, C_INK) == 484u && fb_count(c1, r3, 22, 22, C_INK) == 484u &&
              fb_count(c2, r3, 22, 22, C_INK) == 484u && fb_count(c3, r3, 22, 22, C_INK) == 0u &&
              fb_count(c0, r2, 22, 22, C_INK) == 242u && fb_count(c1, r2, 22, 22, C_INK) == 0u &&
              fb_count(c2, r2, 22, 22, C_INK) == 242u && fb_count(c3, r2, 22, 22, C_INK) == 242u &&
              fb_count(c0, r1, 22, 22, C_INK) + fb_count(c1, r1, 22, 22, C_INK) + fb_count(c2, r1, 22, 22, C_INK) +
              fb_count(c3, r1, 22, 22, C_INK) + fb_count(c0, r0, 22, 22, C_INK) + fb_count(c1, r0, 22, 22, C_INK) +
              fb_count(c2, r0, 22, 22, C_INK) + fb_count(c3, r0, 22, 22, C_INK) == 0u);
    }
    check("boot: the first frame: no title yet, the 1 px frame", fb_count(1, 161, 238, 70, C_INK) == 0u &&
          fb[0] == C_INK && fb[239u * 240u + 120u] == C_INK);
    check("boot: FMPC3000 (4x), BOOT_BY and FMPC3000 INIT (2x) inside the frame (1 px each side, 2 px clear)",
          md_text_w(&MD_F3, 4, BOOT_TITLE) <= 234 && md_text_w(&MD_F3, 2, BOOT_BY) <= 234 &&
          md_text_w(&MD_F3, 2, "FMPC3000 INIT") <= 234);
    printf("  (boot widths: FMPC3000 %d px at 4x, %s %d px, FMPC3000 INIT %d px, of 240)\n",
           (int)md_text_w(&MD_F3, 4, BOOT_TITLE), BOOT_BY, (int)md_text_w(&MD_F3, 2, BOOT_BY),
           (int)md_text_w(&MD_F3, 2, "FMPC3000 INIT"));
    boot_anim.on = 0;
    theme_set(settings.palette);
}

/* user 2026-12-08: the FMPC3000 16-pad logo (gfx.c cv_pads) plays a 16-step beat, a step a frame, pure arithmetic on
 * the frame: every frame differs from the one before, the bar repeats (frame 16 = frame 0), the same frame draws the
 * same; three tones (BG, INK, the accent on the pads hit); half size inside ABOUT's logo-only redraw (rows 17..77,
 * x 82..157) */
static void test_logo_pads(void)
{
    static uint16_t fr[17][240 * 124];
    uint32_t f, i, ok = 1, stray = 0, acc = 0, x0 = 240, x1 = 0, y0 = 124, y1 = 0;
    uint16_t a[240 * 240];
    theme_set(THEME_TAG | 2u);
    for (f = 0; f <= 16u; f++) {
        cv_begin(240, 124, C_BG);
        cv_pads(58, 0, f, 0);
        memcpy(fr[f], cv_px, sizeof fr[f]);
        for (i = 0; i < 240u * 124u; i++) {
            stray += cv_px[i] != swap16(C_BG) && cv_px[i] != swap16(C_INK) && cv_px[i] != swap16(C_ACC);
            acc += cv_px[i] == swap16(C_ACC);
        }
        cv_begin(240, 124, C_BG);
        cv_pads(58, 0, f, 0);
        ok &= !memcmp(fr[f], cv_px, sizeof fr[f]);
    }
    for (f = 1; f < 16u; f++)
        ok &= memcmp(fr[f], fr[f - 1u], sizeof fr[f]) != 0;
    check("logo: every frame of the bar differs from the one before, the same frame draws the same, frame 16 = frame 0",
          ok && memcmp(fr[15], fr[0], sizeof fr[0]) && !memcmp(fr[16], fr[0], sizeof fr[0]));
    check("logo: ink, ground and the accent (the pads hit) only", stray == 0u && acc > 0u);
    for (f = 0; f < 16u; f++) {                      /* half size where ABOUT draws it */
        uint32_t x, y;
        cv_begin(240, 124, C_BG);
        cv_pads(84, 18, f, 1);
        for (y = 0; y < 124u; y++)
            for (x = 0; x < 240u; x++)
                if (cv_px[y * 240u + x] != swap16(C_BG)) {
                    x0 = x < x0 ? x : x0, x1 = x > x1 ? x : x1;
                    y0 = y < y0 ? y : y0, y1 = y > y1 ? y : y1;
                }
    }
    check("logo: half size (12 px pads, 3 px gaps) inside ABOUT's logo redraw, rows 17..77, x 82..157",
          x0 >= 82u && x1 <= 157u && y0 >= 17u && y1 <= 77u && x1 - x0 + 1u == 57u && y1 - y0 + 1u == 57u);
    printf("  (ABOUT logo: x %u..%u, rows %u..%u, %u px of the 76 x 61 = 4636 px redrawn)\n", (unsigned)x0,
           (unsigned)x1, (unsigned)y0, (unsigned)y1, (unsigned)((x1 - x0 + 1u) * (y1 - y0 + 1u)));
    memset(fb, 0, sizeof fb);
    draw_boot_title();
    memcpy(a, fb, sizeof a);
    memset(fb, 0, sizeof fb);
    draw_boot_title();
    check("boot: the frame-0 still is stable (drawn twice, the same)", !memcmp(a, fb, sizeof a));
    boot_anim.on = 0;
    theme_set(settings.palette);
}

/* owner 2026-10-23: every colour in both polarities, the COLOR row in the order RED, RED INV, BLUE, BLUE INV, GREEN,
 * GREEN INV (each colour, then its inverse); the stored index is the one before (the old four keep 0..3, the new
 * inverses take 4, 5) */
static const char *const THEME_SHOWN[6] = {"RED", "RED INV", "BLUE", "BLUE INV", "GREEN", "GREEN INV"};

static uint32_t c8(uint16_t c, uint32_t ch)          /* RGB565 channel ch (0 r, 1 g, 2 b) as 8 bits */
{
    return ch == 0 ? (c >> 11) << 3 : ch == 1 ? ((c >> 5) & 63u) << 2 : (c & 31u) << 3;
}
static uint32_t lum(uint16_t c) { return 2u * c8(c, 0) + 7u * c8(c, 1) + c8(c, 2); }
static int near_c(uint16_t a, uint16_t b)             /* the same colour, retuned a little (as RED's pair) */
{
    uint32_t ch, d, ok = 1;
    for (ch = 0; ch < 3u; ch++) {
        d = c8(a, ch) > c8(b, ch) ? c8(a, ch) - c8(b, ch) : c8(b, ch) - c8(a, ch);
        ok &= d <= 0x30u;
    }
    return (int)ok;
}

/* user 2026-12-08: the start screen animated by the main loop's frames (ui_menu.c boot_anim_*): FMPC3000 a letter every
 * 60 ms, the accent playhead's sweep under it, then BOOT_BY, held, the normal screen at 2.2 s; a key skips it (and does nothing
 * else); the engine renders the same blocks with it as without it (no dropout, no extra latency) */
static uint32_t ba_ink(uint32_t x, uint32_t y, uint32_t w, uint32_t h) { return fb_count(x, y, w, h, C_INK); }
static uint32_t ba_audio(int anim, int32_t *l, int32_t *r, uint32_t nblk)   /* nblk frames, one block each, from power-on */
{
    uint32_t k, frames = 0;
    ui_host_init();
    fx_slots_default();                              /* (the fixture's samples: the kit sounds) */
    kit_session();
    transport_req = 1;                               /* PLAY, taken by the first block */
    fm1_ms = 50000u;
    if (anim)
        draw_boot_title();
    for (k = 0; k < nblk; k++) {
        ui_input();
        ui_leds();
        ui_draw();
        frames += boot_anim.on;
        render_mix(l + k * CTL, r + k * CTL, CTL);
        fm1_ms += 16u;
    }
    transport_req = 0;
    song.playing = 0;
    return frames;
}
static int ba_logo_is(uint32_t f)                     /* the screen's logo (x 58..181, rows 34..157) = its frame f */
{
    uint32_t x, y, ok = 1;
    cv_begin_win(BOOT_PX, BOOT_PY, 124, 124, 0, C_BG);
    cv_pads(BOOT_PX, BOOT_PY, f, 0);
    for (y = 0; y < 124u; y++)
        for (x = 0; x < 124u; x++)
            ok &= fb[(BOOT_PY + y) * 240u + BOOT_PX + x] == swap16(cv_px[y * 124u + x]);
    return (int)ok;
}
static void test_boot_anim(void)
{
    static int32_t l0[160 * CTL], r0[160 * CTL], l1[160 * CTL], r1[160 * CTL];
    uint32_t tw = (uint32_t)md_text_w(&MD_F3, 4, BOOT_TITLE), tx = 120u - tw / 2u, w1 = (uint32_t)md_text_w(&MD_F3, 4, "F");
    uint32_t page, nf, ok;
    uint16_t norm[240 * 240];
    ui_host_init();
    theme_set(THEME_TAG | 2u);                       /* BLUE: white ink, the yellow accent */
    fm1_ms = 10000u;
    draw_boot_title();
    check("boot anim: armed by the start screen, not started before the main loop", boot_anim.on && !boot_anim.started);
    ui_frame();                                      /* t 0: F */
    check("boot anim: 0 ms: the first letter only, no playhead, no byline, the pads on frame 0",
          ba_ink(tx, 163, w1, 20) > 0u && ba_ink(tx + w1 + 4u, 163, tw - w1 - 4u, 20) == 0u &&
          fb_count(1, 185, 238, 8, C_ACC) == 0u && ba_ink(2, 196, 236, 10) == 0u && ba_logo_is(0));
    shot("build/ui_shots/boot/0_early.ppm");
    fm1_ms = 10250u;
    ui_frame();                                      /* 250 ms: FMPC3 */
    nf = (uint32_t)md_text_w(&MD_F3, 4, "FMPC3");
    check("boot anim: 250 ms: five letters, from the left, the pads a step a letter (frame 4)",
          ba_ink(tx, 163, nf, 20) > 0u && ba_ink(tx + nf + 4u, 163, tw - nf - 4u, 20) == 0u && ba_logo_is(4) &&
          !ba_logo_is(0));
    fm1_ms = 10580u;
    ui_frame();                                      /* 580 ms: the whole title, the sweep halfway */
    check("boot anim: 580 ms: the title whole, the playhead sweeping (accent, under it), no byline yet",
          ba_ink(tx + tw - 8u, 163, 8, 20) > 0u && fb_count(tx, 187, 8, 3, C_ACC) == 24u &&
          fb_count(tx + tw - 8u, 187, 8, 3, C_ACC) == 0u && ba_ink(2, 196, 236, 10) == 0u && ba_logo_is(9));
    shot("build/ui_shots/boot/1_mid.ppm");
    shot("build/ui_shots/boot/logo_boot_mid.ppm");
    fm1_ms = 10800u;
    ui_frame();                                      /* 800 ms: the playhead across, the byline */
    check("boot anim: 800 ms: the playhead the title's width, BY JAZZY RHYTHMER under it, still running",
          fb_count(tx, 187, tw, 3, C_ACC) == tw * 3u && fb_count(1, 185, 238, 8, C_ACC) == tw * 3u &&
          ba_ink(2, 196, 236, 10) > 0u && boot_anim.on);
    shot("build/ui_shots/boot/2_final.ppm");
    fm1_ms = 10980u;
    ui_frame();                                      /* 980 ms: the bar played, the pads back on frame 0's look */
    check("boot anim: 980 ms: the pads played one bar and rest on frame 16 (= frame 0, the still), the byline kept",
          ba_logo_is(16) && ba_logo_is(0) && ba_ink(2, 196, 236, 10) > 0u && boot_anim.on);
    shot("build/ui_shots/boot/logo_boot_final.ppm");
    fm1_ms = 11900u;
    ui_frame();                                      /* 1.9 s: the last frame held, to be read (user 2026-12-09) */
    check("boot anim: 1.9 s: the last frame held (pads at rest, playhead, byline), still running",
          ba_logo_is(0) && fb_count(tx, 187, tw, 3, C_ACC) == tw * 3u && ba_ink(2, 196, 236, 10) > 0u && boot_anim.on);
    fm1_ms = 12200u;
    ui_frame();                                      /* 2.2 s: the normal screen */
    memcpy(norm, fb, sizeof norm);
    ui.force = 1;
    ui_frame();
    check("boot anim: 2.2 s: over, the normal screen drawn whole (= a forced redraw)", !boot_anim.on &&
          !memcmp(norm, fb, sizeof norm));

    persist_init = 1;                                /* the first boot after Hortator: FMPC3000 INIT kept under it */
    ui_host_init();
    fm1_ms = 15000u;
    draw_boot_title();
    ok = ba_ink(2, 219, 236, 10) > 0u;
    ui_frame();
    fm1_ms = 15800u;
    ui_frame();
    check("boot anim: FMPC3000 INIT (the data area re-initialised) on its first frame and while it runs",
          ok && ba_ink(2, 219, 236, 10) > 0u && ba_ink(2, 196, 236, 10) > 0u);
    persist_init = 0;
    ui_host_init();                                  /* a key skips it, and does nothing else */
    theme_set(THEME_TAG | 2u);
    fm1_ms = 20000u;
    draw_boot_title();
    ui_frame();
    page = ui.page;
    press(B_EDIT);
    ui_frame();
    release_all();
    ok = !boot_anim.on && ui.page == page;
    ui_frame();
    memcpy(norm, fb, sizeof norm);
    ui.force = 1;
    ui_frame();
    check("boot anim: EDIT pressed at 0 ms: skipped to the normal screen, EDIT not acted on", ok &&
          !memcmp(norm, fb, sizeof norm) && ui.page == page);
    ui_host_init();
    theme_set(THEME_TAG | 2u);
    fm1_ms = 30000u;
    draw_boot_title();
    ui_frame();
    keys(1u << 3);
    ui_frame();
    keys(0);
    check("boot anim: a step key skips it too, no step set", !boot_anim.on && !TSEL->step[3].on);

    nf = ba_audio(1, l1, r1, 160);
    ba_audio(0, l0, r0, 160);
    check("boot anim: ~2.2 s of frames (16 ms each) animated, the audio blocks the same as without it",
          nf >= 136u && nf <= 139u && !memcmp(l0, l1, sizeof l0) && !memcmp(r0, r1, sizeof r0));
    {
        uint32_t i, any = 0;
        for (i = 0; i < 80u * CTL; i++)
            any |= (uint32_t)(l1[i] | r1[i]);
        check("boot anim: .. and the kit is heard while it runs (playing from the first block)", any != 0u);
    }
    ui_host_init();
}

static void test_theme_list(void)
{
    uint32_t i, j, pairs = 0, ok = NTHEMES == 6u;
    char inv[24];
    for (i = 0; i < NTHEMES; i++) {
        size_t n = strlen(THEMES[i].name);
        ok &= n <= 9u;                               /* "GREEN INV" the longest */
        if (n > 4u && str_eq(THEMES[i].name + n - 4u, " INV"))
            continue;
        snprintf(inv, sizeof inv, "%s INV", THEMES[i].name);
        for (j = 0; j < NTHEMES; j++)
            if (str_eq(THEMES[j].name, inv)) {
                const theme_t *a = &THEMES[i], *b = &THEMES[j];
                int swapped = (lum(a->bg) > lum(a->ink)) != (lum(b->bg) > lum(b->ink));
                if (swapped && near_c(a->bg, b->ink) && near_c(a->ink, b->bg))
                    pairs++;
                else
                    printf("      %s / %s: ink and ground not swapped\n", a->name, b->name);
            }
    }
    check("themes: 6, RED BLUE GREEN each with its INV (ink and ground swapped, the colours as the base's)",
          ok && pairs == 3u);
    for (ok = 1, i = 0; i < NTHEMES; i++)
        ok &= THEMES[theme_index(THEME_TAG | THEME_ORDER[i])].bg == THEMES[THEME_ORDER[i]].bg &&
              str_eq(THEMES[THEME_ORDER[i]].name, THEME_SHOWN[i]);
    check("themes: shown RED, RED INV, BLUE, BLUE INV, GREEN, GREEN INV", ok);
}

/* a stored COLOR from any older Hortator loads as the theme it was: the palette ids 0..4 (GREEN AMBER CYAN RED MONO)
 * and THEME_TAG | 0..3 (MD RED, RED ON BLACK, WHITE ON BLUE, BLACK ON GREEN, md-ui) keep their colours; the new
 * inverses are 4, 5; anything else MD RED */
static void test_theme_stored(void)
{
    static const struct { uint32_t stored; uint16_t bg, ink; } C[] = {
        {THEME_TAG | 0u, RGB(0xe0, 0x47, 0x2b), RGB(0x38, 0x10, 0x0a)},
        {THEME_TAG | 1u, RGB(0x17, 0x06, 0x05), RGB(0xf0, 0x53, 0x2f)},
        {THEME_TAG | 2u, RGB(0x1d, 0x3f, 0xb8), RGB(0xff, 0xff, 0xff)},   /* (FMPC-1 Plan 2 R6: MPC blue, white) */
        {THEME_TAG | 3u, RGB(0xa3, 0xbf, 0x3c), RGB(0x1c, 0x2a, 0x08)},
        {0u, RGB(0xa3, 0xbf, 0x3c), RGB(0x1c, 0x2a, 0x08)},              /* GREEN */
        {1u, RGB(0xe0, 0x47, 0x2b), RGB(0x38, 0x10, 0x0a)},              /* AMBER */
        {2u, RGB(0x1d, 0x3f, 0xb8), RGB(0xff, 0xff, 0xff)},              /* CYAN */
        {3u, RGB(0xe0, 0x47, 0x2b), RGB(0x38, 0x10, 0x0a)},              /* RED */
        {4u, RGB(0x17, 0x06, 0x05), RGB(0xf0, 0x53, 0x2f)},              /* MONO */
        {THEME_TAG | 6u, RGB(0x1d, 0x3f, 0xb8), RGB(0xff, 0xff, 0xff)},
        {THEME_TAG | 15u, RGB(0x1d, 0x3f, 0xb8), RGB(0xff, 0xff, 0xff)},
        {0x2Au, RGB(0x1d, 0x3f, 0xb8), RGB(0xff, 0xff, 0xff)},
    };
    uint32_t i, ok = 1, keep = settings.palette;
    for (i = 0; i < sizeof C / sizeof C[0]; i++) {
        settings.palette = C[i].stored;
        settings_init();
        if (C_BG != C[i].bg || C_INK != C[i].ink) {
            ok = 0;
            printf("      stored 0x%02x: the wrong theme\n", (unsigned)C[i].stored);
        }
    }
    check("COLOR: every stored value of an older Hortator loads as the theme it was (0..4, 0x10..0x15; else BLUE, the default)",
          ok);
    for (ok = 1, i = 4u; i < 6u; i++) {
        settings.palette = THEME_TAG | i;
        settings_init();
        ok &= settings.palette == (THEME_TAG | i) && C_BG == THEMES[i].bg && C_INK == THEMES[i].ink;
    }
    check("COLOR: the new inverses stored as 0x14, 0x15 (BLUE INV, GREEN INV), kept across a restart",
          ok && str_eq(THEMES[4].name, "BLUE INV") && str_eq(THEMES[5].name, "GREEN INV"));
    settings.palette = keep;
    settings_init();
}

/* MENU > COLOR steps the 6 themes in their shown order (KNOB 1 and OCT+) and wraps */
static void test_theme_menu(void)
{
    uint32_t k, ok, seen = 0;
    ui_host_init();
    ok = settings.palette == (THEME_TAG | 2u);       /* (BLUE: THEME_SHOWN[2]) */
    ui.menu = 1;
    ui.menu_sel = MI_COLOR;
    ui.force = 1;
    for (k = 1; k <= NTHEMES; k++) {
        press(B_OCTUP);
        ui_frame();
        release_all();
        ui_frame();
        ok &= str_eq(THEMES[theme_index(settings.palette)].name, THEME_SHOWN[(2u + k) % NTHEMES]) &&
              C_BG == THEMES[theme_index(settings.palette)].bg;
        seen |= 1u << theme_index(settings.palette);
    }
    turn(EN_K1, -1);
    ui_frame();
    ok &= str_eq(THEMES[theme_index(settings.palette)].name, "RED INV");
    turn(EN_K1, -1);
    ui_frame();
    ok &= str_eq(THEMES[theme_index(settings.palette)].name, "RED");
    turn(EN_K1, -1);
    ui_frame();
    ok &= str_eq(THEMES[theme_index(settings.palette)].name, "GREEN INV");   /* (wraps) */
    turn(EN_K1, 1);
    ui_frame();
    turn(EN_K1, 1);
    ui_frame();
    ok &= str_eq(THEMES[theme_index(settings.palette)].name, "RED INV");     /* (wraps) */
    turn(EN_K1, 1);
    ui_frame();
    ok &= settings.palette == (THEME_TAG | 2u);
    check("COLOR: a new device is BLUE; OCT+ steps BLUE > BLUE INV > GREEN > GREEN INV > RED > RED INV > BLUE (every "
          "theme once); KNOB 1 left steps back, right on, both wrap", ok && seen == (1u << NTHEMES) - 1u);
    menu_close();
    ui_frame();
}

/* the menu row's value: s in F3 at 2x right-aligned at the row's end (list_row 10..225), the row's pen, 2 px clear */
static int menu_value_is(uint32_t row, const char *s, int sel)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, s) + 4u, h = 14u, x0 = 225u - 4u - (w - 4u) - 2u,
             y0 = MENU_Y0 + row * MENU_DY - 2u, x, y;
    uint16_t pen = sel ? C_BG : C_INK, gr = sel ? C_INK : C_BG;
    cv_begin(w, h, gr);
    md_text(2, 2, &MD_F3, 2, s, pen);
    for (y = 0; y < h; y++)
        for (x = 0; x < w; x++)
            if ((fb[(y0 + y) * 240u + x0 + x] == pen) != (cv_px[y * w + x] == swap16(pen)))
                return 0;
    return 1;
}

/* owner 2026-10-23: the COLOR row shows the theme's name as its value (as SPEAKER EQ's FLAT), no boxes */
static void test_theme_row_name(void)
{
    uint32_t k, ok = 1, clear = 1;
    ui_host_init();
    ui.menu = 1;
    for (k = 0; k < NTHEMES; k++) {
        uint32_t sel;
        settings.palette = THEME_TAG | THEME_ORDER[k];
        theme_set(settings.palette);
        for (sel = 0; sel < 2u; sel++) {
            uint32_t x, w = (uint32_t)md_text_w(&MD_F3, 2, THEME_SHOWN[k]), y = MENU_Y0 + MI_COLOR * MENU_DY;
            ui.menu_sel = sel ? MI_COLOR : MI_SPKEQ;
            ui.force = 1;
            ui_frame();
            if (!menu_value_is(MI_COLOR, THEME_SHOWN[k], (int)sel)) {
                ok = 0;
                printf("      COLOR %s%s: no name\n", THEME_SHOWN[k], sel ? " (cursor)" : "");
            }
            for (x = 80; x < 221u - w - 4u; x++)     /* between COLOR and the name: nothing (no boxes) */
                clear &= fb_count(x, y - 1u, 1, 12, sel ? C_BG : C_INK) == 0u;
        }
    }
    check("MENU: COLOR shows the theme's name (RED .. GREEN INV) right-aligned as the other rows' values, cursor or not",
          ok);
    check("MENU: COLOR draws no boxes (nothing between the label and the name)", clear);
    settings.palette = THEME_TAG | 2u;
    theme_set(settings.palette);
    menu_close();
    ui_frame();
}

/* Review Focus 1: after a theme change every region repaints (nothing keeps the old theme's colours) */
static void test_theme_repaint(void)
{
    uint32_t i, stale = 0;
    ui_host_init();
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    ui.menu = 1;
    ui.menu_sel = MI_COLOR;
    ui.force = 1;
    turn(EN_K1, 1);                                  /* BLUE -> BLUE INV -> GREEN (a detent per frame) */
    ui_frame();
    turn(EN_K1, 1);
    ui_frame();
    menu_close();
    ui_frame();
    ui_frame();
    for (i = 0; i < 240u * 240u; i++)
        stale += fb[i] == THEMES[2].bg || fb[i] == THEMES[2].ink;
    check("theme change: the whole screen repaints in the new theme (no BLUE pixel left)",
          settings.palette == (THEME_TAG | 3u) && stale == 0);
    theme_set(THEME_TAG | 2u);
}

/* spec 2026-10-19-md-ui §5: the pixels of colour c in a screen rectangle */
static uint32_t fb_count(uint32_t x0, uint32_t y0, uint32_t w, uint32_t h, uint16_t c)
{
    uint32_t n = 0, x, y;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += fb[y * 240u + x] == c;
    return n;
}

/* §5 top bar: ink bar 0..15, the state glyph in BG at 4,3: ■ stopped, ▶ playing, ● recording, outlined ● armed;
 * the FX tag (BG box) after the BPM while a PERFORM knob effect is on */
static void test_topbar(void)
{
    uint32_t ok;
    ui_host_init();
    tap(B_EDIT);
    song.playing = 0;
    song.rec = 0;
    ui.force = 1;
    ui_frame();
    check("top bar: an ink bar (rows 0..15 >= 80 % ink)", fb_count(0, 0, 240, 16, C_INK) > 240u * 16u * 8u / 10u);
    check("top bar: stopped: a solid 10x10 square", fb_count(4, 3, 10, 10, C_BG) == 100u);
    song.playing = 1;
    ui_frame();
    ok = fb_count(4, 3, 2, 10, C_BG) == 20u && fb[3u * 240u + 12u] == C_INK;
    check("top bar: playing: the play triangle", ok);
    song.rec = 1u << song.sel;
    ui_frame();
    check("top bar: recording (the selected track armed): a solid circle", fb[7u * 240u + 8u] == C_BG &&
          fb[3u * 240u + 4u] == C_INK);
    song.rec = 1u << ((song.sel + 1u) % NTRK);
    ui_frame();
    check("top bar: REC armed elsewhere: an outlined circle", fb[7u * 240u + 8u] == C_INK && fb[5u * 240u + 4u] == C_BG);
    song.rec = 0;
    perf_k[0] = 1;
    ui_frame();
    check("top bar: a PERFORM knob effect on: the FX tag after the BPM", fb_count(45, 1, 19, 14, C_BG) > 150u);
    perf_k[0] = 0;
    song.playing = 0;
    ui_frame();
}

/* §5 breadcrumb: an ink bar 212..238, T<n>>model>page left, the page number right */
/* s in the breadcrumb's text (BG on the ink bar, F3 2x) at x, y Y_CRUMB + 8, whole: its glyphs and nothing else in its
 * box, and `clear` ink columns after it (not cut, nothing touching) */
static int crumb_at(const char *s, uint32_t x0, uint32_t clear)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, s) + clear, h = 10u, x, y;
    cv_begin(w, h, C_BG);
    md_text(0, 0, &MD_F3, 2, s, C_INK);
    for (y = 0; y < h; y++)
        for (x = 0; x < w && x0 + x < 240u; x++)
            if ((fb[(Y_CRUMB + 8u + y) * 240u + x0 + x] == C_BG) != (cv_px[y * w + x] == swap16(C_INK)))
                return 0;
    return 1;
}
static void test_crumb(void)
{
    char e[24];
    ui_host_init();
    TSEL->p[P_E4] = 3;                               /* SAMPLE4 (empty in the fixture): the longest default name */
    tap(B_EDIT);
    ui.force = 1;
    ui_frame();
    check("breadcrumb: an ink bar (>= 70 % ink)", fb_count(1, Y_CRUMB, 238, 27, C_INK) > 238u * 27u * 7u / 10u);
    check("breadcrumb: T1>SAMPLE4>SOUND whole on the left and the page number 1/5 at the right",
          crumb_at("T1>SAMPLE4>SOUND", 6, 2) && crumb_at("1/5", 234u - (uint32_t)md_text_w(&MD_F3, 2, "1/5"), 2));
    ui.chop_t = 60;                                   /* a chop just played: CHOP:01 at x 120 */
    ui_frame();
    md_fit(e, "T1>SAMPLE4>SOUND", sizeof e, 106);
    check("breadcrumb with CHOP:01: the crumb cut before it (T1>SAMPLE4>SO, 8 px clear), CHOP:01 whole at x 120",
          str_eq(e, "T1>SAMPLE4>SO") && crumb_at(e, 6, 8) && crumb_at("CHOP:01", 120, 2) &&
              6 + md_text_w(&MD_F3, 2, e) + 8 <= 120);
    ui.chop_t = 0;
    ui_frame();
    TSEL->p[P_E4] = 0;                                /* SAMPLE1, CHORDS */
    TSEL->key_nt = 4;
    ui.chop_t = 60;
    ui.force = 1;
    ui_frame();
    md_fit(e, "T1>CHORDS>SOUND", sizeof e, 106);
    check("breadcrumb on CHORDS with CHOP:05: T1>CHORDS>SOU, then CHOP:05 whole, apart",
          str_eq(e, "T1>CHORDS>SOU") && crumb_at(e, 6, 8) && crumb_at("CHOP:05", 120, 2));
    ui.chop_t = 0;
}

/* §5 trig strip: 10x10 on a 14 px pitch + 2 per beat at y 186: accent solid, a plain trig outline + dither, an empty
 * step an outline */
static void test_trig_strip(void)
{
    track_t *t;
    ui_host_init();
    tap(B_EDIT);
    t = TSEL;
    memset(t->step, 0, sizeof t->step);
    t->step[0].on = 1;
    t->step[0].acc = 1;
    t->step[4].on = 1;
    ui.force = 1;
    ui_frame();
    check("trig strip: an accent solid (box 1 at x 6, y 186)", fb_count(6, 186, 10, 10, C_INK) == 100u);
    check("trig strip: a plain trig outline + dither (box 5 at x 64)",
          fb_count(64, 186, 10, 10, C_INK) > 60u && fb_count(64, 186, 10, 10, C_INK) < 76u);
    check("trig strip: an empty step an outline (box 2 at x 20)", fb_count(20, 186, 10, 10, C_INK) == 36u);
}

/* §7 messages: a small popup over the graph area; the top bar keeps its BPM */
static void test_msg_popup(void)
{
    uint32_t k, edge = 0;
    ui_host_init();
    tap(B_EDIT);
    ui.force = 1;
    ui_frame();
    ui_message("SAVED A1");
    ui_frame();
    for (k = 0; k < 240u; k++)                     /* a 2 px right edge: two ink columns with BG left of them */
        if (k > 2u && fb[120u * 240u + k] == C_INK && fb[120u * 240u + k - 1u] == C_INK &&
            fb[120u * 240u + k - 2u] == C_BG && k < 239u)
            edge = k;
    check("message: a popup window over the graph area, its 2 px shadow edge", edge > 150u && edge < 239u);
    check("message: the top bar stays (ink bar with the BPM in BG)", fb_count(18, 3, 22, 10, C_BG) > 20u &&
          fb_count(0, 0, 240, 16, C_INK) > 240u * 16u * 7u / 10u);
    for (k = 0; k < 45u; k++)
        ui_frame();
    check("message: gone after its time (its shadow edge repainted away)", !ui.msg_t &&
          !(fb[120u * 240u + edge] == C_INK && fb[120u * 240u + edge - 1u] == C_INK &&
            fb[120u * 240u + edge - 2u] == C_BG));
}

/* spec 2026-10-19-md-ui §5 knob cell c: its canvas x c*60+1, the knob at (c*60+17, Y_KNOB+28) r 8, the value right
 * of it (right edge x c*60+55, rows Y_KNOB+24..33); a discrete parameter: its text centred, no knob */
static void open_filter(void)
{
    ui_host_init();
    tap(B_FX);
    ui.force = 1;
    ui_frame();
}

static void test_cell_knob_vs_text(void)
{
    open_filter();
    check("cell: FILTER TYPE (an enum) is text, no knob (no tick / ring at x 17)", str_eq(cur_page()->title, "FILTER") &&
          fb[(Y_KNOB + 18u) * 240u + 17u] == C_BG && fb[(Y_KNOB + 20u) * 240u + 17u] == C_BG);
    check("cell: CUT (continuous) a knob: the tick and the ring's top at x 75",
          fb[(Y_KNOB + 18u) * 240u + 75u] == C_INK && fb[(Y_KNOB + 20u) * 240u + 75u] == C_INK &&
          fb[(Y_KNOB + 19u) * 240u + 75u] == C_BG);
    check("cell: labels in ink on the theme's ground", fb_count(61, Y_KNOB + 2u, 58, 10, C_INK) > 20u &&
          fb_count(61, Y_KNOB, 58, 43, C_BG) > 58u * 43u / 2u);
}

static void test_cell_touched(void)
{
    uint32_t box0, box1, box2, k, same = 1;
    uint16_t crumb0[240 * 10];
    open_filter();
    box0 = fb_count(87, Y_KNOB + 22u, 30, 13, C_INK);
    memcpy(crumb0, fb + (Y_CRUMB + 8u) * 240u, sizeof crumb0);
    turn(EN_K2, 1);
    ui_frame();
    box1 = fb_count(87, Y_KNOB + 22u, 30, 13, C_INK);
    for (k = 0; k < 240u * 10u; k++)
        same &= fb[(Y_CRUMB + 8u) * 240u + k] == crumb0[k];
    check("cell touched: the value inverted (an ink box behind it)", ui.hot_t && ui.hot_col == 1u && box1 > box0 + 80u);
    check("cell touched: the breadcrumb shows the parameter's full value (CUT ... HZ, the page number gone)",
          !same && fb_count(200, Y_CRUMB + 8u, 34, 10, C_BG) == 0u && fb_count(6, Y_CRUMB + 8u, 60, 10, C_BG) > 40u);
    for (k = 0; k < 60u && ui.hot_t; k++)
        ui_frame();
    ui_frame();
    box2 = fb_count(87, Y_KNOB + 22u, 30, 13, C_INK);
    same = 1;
    for (k = 0; k < 240u * 10u; k++)
        same &= fb[(Y_CRUMB + 8u) * 240u + k] == crumb0[k];
    check("cell touched: both return when the touch times out", !ui.hot_t && box2 + 80u < box1 && same);
    turn(EN_K2, 1);
    ui_frame();
    sel(1);                                          /* FILTER 2/2 */
    ui_frame();
    check("cell touched, then another page: nothing inverted there", !ui.hot_t &&
          fb_count(87, Y_KNOB + 22u, 30, 13, C_INK) < box1 - 80u);
}

static void test_cell_value_fits(void)
{
    open_filter();
    TSEL->p[P_FCUT] = (int16_t)TP[P_FCUT].max;      /* the widest cutoff */
    ui.force = 1;
    ui_frame();
    check("cell: a long value fits right of the knob (x 86 clear, ink in x 87..117, nothing at x 118..119)",
          fb_count(86, Y_KNOB + 22u, 1, 13, C_INK) == 0u && fb_count(87, Y_KNOB + 22u, 31, 13, C_INK) > 10u &&
          fb_count(118, Y_KNOB + 22u, 2, 13, C_INK) == 0u);
}

/* spec 2026-10-19-md-ui §8, graphs I (two tones): the model's name in F3 4x, left (owner 2026-10-22: every engine
 * view as FM's); STEP's bars; PROJECT's and SONG's cursor rows inverted */
static void test_graph_model_name(void)
{
    uint32_t x, y, y0 = 999, y1 = 0, x0 = 999;
    ui_host_init();
    open_snd_page(1);                                /* (the engine view: SOUND 2/5; 1/5 the SAMPLE page) */
    ui.force = 1;
    ui_frame();
    for (y = Y_GRAPH + G_OY; y < Y_GRAPH + G_OY + 30u; y++)
        for (x = 2; x < 98u; x++)
            if (fb[y * 240u + x] == C_INK) {
                y0 = y < y0 ? y : y0;
                y1 = y > y1 ? y : y1;
                x0 = x < x0 ? x : x0;
            }
    check("SOUND: the model's name in F3 at 4x (20 px tall), left, on the theme's ground", y1 - y0 + 1u == 20u &&
          x0 == 4u &&
          fb_count(2, Y_GRAPH + G_OY, 236, 60, C_BG) > 236u * 60u / 2u);
}

static void test_graph_step_bars(void)
{
    uint32_t a, n;
    ui_host_init();
    memset(TSEL->step, 0, sizeof TSEL->step);
    TSEL->step[0].on = 1;
    TSEL->step[0].acc = 1;
    TSEL->step[4].on = 1;
    open_step_page();
    ui.force = 1;
    ui_frame();
    a = fb_count(4, Y_GRAPH + G_OY + 30u, 11, 40, C_INK);
    n = fb_count(62, Y_GRAPH + G_OY + 40u, 11, 30, C_INK);
    check("STEP: an accent a solid bar", a == 11u * 40u);
    check("STEP: a plain trig an outline + dither (40..75 % ink)", n > 330u * 40u / 100u && n < 330u * 75u / 100u);
}

static void test_graph_slots_cursor(void)
{
    uint32_t r;
    ui_host_init();
    tap(B_SAVE);
    ui.force = 1;
    ui_frame();
    r = song.g[G_SLOT] ? (uint32_t)song.g[G_SLOT] - 1u : 0u;
    check("PROJECT: the cursor's slot row an inverted bar", str_eq(cur_page()->title, "PROJECT") &&
          fb_count(2, Y_GRAPH + 20u + r * 16u, 236, 14, C_INK) > 236u * 14u * 7u / 10u &&
          fb_count(2, Y_GRAPH + 20u + ((r + 1u) % 4u) * 16u, 236, 14, C_INK) < 236u * 14u * 3u / 10u);
}

static void test_graph_song_rows(void)
{
    ui_host_init();
    seq_open("SONG");
    chain.cfg.count = 2;
    chain.cfg.row[0].slot = 0;
    chain.cfg.row[0].repeat = 1;
    chain.cfg.row[1].slot = 1;
    chain.cfg.row[1].repeat = 2;
    ui.song_row = 1;
    ui.force = 1;
    ui_frame();
    check("SONG: the cursor's row an inverted bar, the other plain",
          fb_count(1, Y_GRAPH + 6u + 28u - 3u, 238, 16, C_INK) > 238u * 16u * 7u / 10u &&
          fb_count(1, Y_GRAPH + 6u - 3u, 238, 16, C_INK) < 238u * 16u * 3u / 10u);
    chain.cfg.count = 0;
}

/* spec 2026-10-19-md-ui §8, graphs II: OFF between dither bands; COMP's meters with tick dashes; the LFO's area
 * dithered between the wave and the zero line */
static void test_graph_off_word(void)
{
    uint32_t top, bot, word;
    open_filter();
    TSEL->p[P_FTYPE] = 0;                            /* OFF */
    ui.force = 1;
    ui_frame();
    top = fb_count(81, Y_GRAPH + G_OY + 30u, 78, 3, C_INK);
    bot = fb_count(81, Y_GRAPH + G_OY + 67u, 78, 3, C_INK);
    word = fb_count(87, Y_GRAPH + G_OY + 35u, 66, 30, C_INK);
    check("FILTER OFF: OFF in F3 at 6x, a 3-row dither band above and below it",
          top > 78u * 3u * 4u / 10u && top < 78u * 3u * 6u / 10u && bot > 78u * 3u * 4u / 10u && bot < 78u * 3u * 6u / 10u &&
          word > 66u * 30u / 3u);
}

static void test_graph_comp_meter(void)
{
    uint32_t y;
    ui_host_init();                                  /* (on the HOME screen) */
    sel(1);                                          /* COMP 2/3 */
    ui.force = 1;
    ui_frame();
    y = Y_GRAPH + G_OY + 24u;
    check("COMP: the GR meter's tick dashes every 6 px above it (x 36, 42, 48; none between)",
          str_eq(cur_page()->title, "COMP") && fb[y * 240u + 36u] == C_INK && fb[y * 240u + 42u] == C_INK &&
          fb[y * 240u + 48u] == C_INK && fb[y * 240u + 39u] == C_BG);
}

static void test_graph_lfo_fill(void)
{
    uint32_t mid, above;
    ui_host_init();
    TSEL->p[P_LFO1 + LF_WAVE] = LW_SINE;
    TSEL->p[P_LFO1 + LF_MORPH] = 0;
    TSEL->p[P_LFO1 + LF_PHASE] = 0;
    tap(B_LFO);
    ui.force = 1;
    ui_frame();
    mid = fb_count(LG_X0 + LTR_N / 4u, Y_GRAPH + G_OY + LG_CY - LG_A + 2u, 1, LG_A - 2u, C_INK);   /* (LFO 1's half) */
    above = fb_count(LG_X0, Y_GRAPH + G_OY + 12u, LTR_N, 3, C_INK);   /* (under its name, over the crest) */
    check("LFO: the wave's area dithered down to the zero line (half the column under the crest), nothing above it",
          mid >= 11u && mid <= 17u && above == 0u);
}

/* spec 2026-10-19-md-ui §8: TRACKS keeps every item of its rows (number, arm, model, the bank's 16 steps, the level
 * over a dithered box, the live peak); MUTE's boxes; PERFORM's buttons */
static void test_tracks_row_items(void)
{
    uint32_t y, box, inner;
    ui_host_init();
    open_tracks();
    memset(trk[0].step, 0, sizeof trk[0].step);
    trk[0].step[0].on = 1;
    trk[0].p[P_LEVEL] = 64;
    ui.force = 1;
    ui_frame();
    y = MX_ROW_Y(0);
    box = fb_count(MX_LX, y + 1u, MX_LW, 11, C_INK);
    inner = fb_count(MX_LX + (uint32_t)MX_LW / 2u + 4u, y + 3u, 8, 7, C_INK);   /* past the level: the dither */
    check("TRACKS row: the number + model in ink (x 2..60)", fb_count(2, y, 58, MX_RH, C_INK) > 30u);
    check("TRACKS row: step 1 a cell, steps 2..16 baselines", fb_count(MX_CELL_X(0), y + 4u, 6, 7, C_INK) == 42u &&
          fb_count(MX_CELL_X(1), y + 4u, 6, 6, C_INK) == 0u && fb_count(MX_CELL_X(1), y + 10u, 6, 1, C_INK) == 6u);
    check("TRACKS row: the level a solid bar over a dithered box", box > 60u && inner > 20u && inner < 40u);
}

static void test_tracks_peak_tick(void)
{
    uint32_t y, x, r, d = 0;
    uint16_t a[11][MX_LW];
    ui_host_init();
    open_tracks();
    trk[0].p[P_LEVEL] = 30;
    ui.force = 1;
    ui_frame();
    y = MX_ROW_Y(0) + 1u;                            /* the level box's 11 rows */
    for (r = 0; r < 11u; r++)
        for (x = 0; x < (uint32_t)MX_LW; x++)
            a[r][x] = fb[(y + r) * 240u + MX_LX + x];
    trk[0].peak = 20000;
    ui_frame();
    for (r = 0; r < 11u; r++)
        for (x = 0; x < (uint32_t)MX_LW; x++)
            d += fb[(y + r) * 240u + MX_LX + x] != a[r][x];
    check("TRACKS: a loud track's live peak marks its level box", d >= 4u);
}

static void test_mute_boxes(void)
{
    uint32_t k, ok = 1;
    ui_host_init();
    settings.mutebar = 0;
    press(B_GLO);
    glo_hold_frames(500);
    for (k = 0; k < NTRK; k++)
        ok &= mute_box_filled(k);
    trk[2].p[P_MUTE] = 1;
    glo_hold_frames(2);
    check("MUTE: 8 boxes, an audible track's solid; muting track 3 makes its box an outline", ui.mute && ok &&
          !mute_box_filled(2) && mute_box_filled(1) && fb[MU_BY(2u) * 240u + MU_BX(2u) + 10u] == C_INK);
    trk[2].p[P_MUTE] = 0;
    release_all();
    ui_frame();
}

static void test_perform_buttons(void)
{
    uint32_t x = 4u + 47u, y = Y_GRAPH + 3u, on, off;
    ui_host_init();
    press(B_FX);
    fx_hold_frames(500);
    off = fb_count(x + 2u, y + 2u, 40, PF_CH - 4, C_INK);   /* (inside the cell's frame) */
    perf_held |= 1u << PF_BLACK[1];
    ui.force = 1;
    fx_hold_frames(1);
    on = fb_count(x + 2u, y + 2u, 40, PF_CH - 4, C_INK);
    printf("     PERFORM button R1/16: %u ink pixels inside, %u held (of %u)\n", off, on, 40u * (PF_CH - 4u));
    check("PERFORM: a button an outline, held: solid (ink with its name in BG)", ui.layer && off < 200u && on > 480u);
    perf_held = 0;
    release_all();
    ui_frame();
}

/* spec 2026-10-19-md-ui §9: HOME = the top bar, the MD main-screen strip (bar boxes, the project box, the mode
 * line | LEV | 4 knobs, the values under them), the scope below */
static void test_home_strip(void)
{
    uint32_t nb;
    ui_host_init();
    TSEL->p[P_SLEN] = 32;
    transport_req = 1;
    seq_play_to(song.sel, 20);                       /* the playhead in bank 2 */
    ui.force = 1;
    ui_frame();
    nb = bank_count();
    check("HOME strip: the project box inverted (x 2..60, y 30..53)", ui.home &&
          fb_count(2, 30, 59, 24, C_INK) > 59u * 24u * 6u / 10u && fb_count(2, 30, 59, 24, C_BG) > 40u);
    check("HOME strip: 4 bar boxes (fix 6: not a box per bank), the playing bar (2: step 20) solid", nb == 2u &&
          fb_count(6, 20, 10, 6, C_INK) == 28u && fb_count(19, 20, 10, 6, C_INK) == 60u &&
          fb_count(32, 20, 10, 6, C_INK) == 28u && fb_count(45, 20, 10, 6, C_INK) == 28u);
    check("HOME strip: rules at x 62 / 87 and y 68", fb[40u * 240u + 62u] == C_INK && fb[40u * 240u + 87u] == C_INK &&
          fb_count(1, 68, 238, 1, C_INK) == 238u);
    transport_req = 2;
    ui_frame();
}

static void test_home_knob_values_below(void)
{
    uint32_t c, ok = 1;
    ui_host_init();
    ui.force = 1;
    ui_frame();
    for (c = 0; c < 4u; c++) {
        int16_t *vp;
        const param_desc_t *d = home_param(c, &vp);
        uint32_t cx = 107u + c * 38u;
        if (!d->label || d->fmt == F_ENUM)
            continue;
        ok &= fb[34u * 240u + cx] == C_INK && fb[35u * 240u + cx] == C_BG;   /* the ring's top, r 7 at y 41 */
        ok &= fb_count(cx - 15u, 54, 30, 10, C_INK) > 8u;                  /* the value under it */
    }
    check("HOME strip: each knob a ring (r 7 at y 41), its value under it (y 54)", ok);
}

static void test_home_scope_height(void)
{
    uint32_t i;
    ui_host_init();
    for (i = 0; i < SCOPE_N; i++)
        scope_buf[i] = (int16_t)((i % 32u) < 16u ? 30000 : -30000);
    scope_w = 0;
    ui.force = 1;
    ui_frame();
    check("HOME: the scope fills rows 69..180 (its wave reaches y 72..95 and 160..178)",
          fb_count(2, 72, 236, 24, C_INK) > 20u && fb_count(2, 160, 236, 19, C_INK) > 20u);
    memset(scope_buf, 0, sizeof scope_buf);
}

/* spec 2026-10-19-md-ui §7: confirms and TEMPO as MD popups over the live page; MENU a popup window (the cursor an
 * inverted bar); NAME's block cursor */
static void test_confirm_popup(void)
{
    uint32_t i;
    ui_host_init();
    trk[0].step[0].on = 1;
    open_step_page();
    fm1_in.buttons |= 1u << panel.btn[B_REC];
    for (i = 0; i < 800; i++)
        ui_input();
    release_all();
    ui.force = 1;
    ui_frame();
    check("confirm: a popup over the page (the knob row and the top bar still drawn)", ui.confirm != 0u &&
          fb_count(1, Y_KNOB, 238, 43, C_INK) > 100u && fb_count(0, 0, 240, 16, C_INK) > 2000u);
    check("confirm: the popup's 2 px shadow edge at x 210..211, its title tab over the top edge",
          fb[120u * 240u + 210u] == C_INK && fb[120u * 240u + 211u] == C_INK && fb[120u * 240u + 209u] == C_BG &&
          fb_count(80, 76, 80, 6, C_INK) > 100u);
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
}

static void test_tempo_popup(void)
{
    uint32_t k;
    ui_host_init();
    open_tracks();
    ui.force = 1;
    ui_frame();
    sel(1);                                          /* BPM + 1 */
    ui_frame();
    check("TEMPO: changing BPM opens the TEMPO popup (its shadow edge at x 208..209)", ui.bpm_t &&
          fb[120u * 240u + 208u] == C_INK && fb[120u * 240u + 209u] == C_INK && fb[120u * 240u + 207u] == C_BG);
    for (k = 0; k < 45u; k++)
        ui_frame();
    check("TEMPO: gone when bpm_t runs out", !ui.bpm_t &&
          !(fb[120u * 240u + 208u] == C_INK && fb[120u * 240u + 209u] == C_INK && fb[120u * 240u + 207u] == C_BG));
}

static void test_menu_popup_cursor(void)
{
    uint32_t y;
    ui_host_init();
    ui.menu = 1;
    ui.menu_sel = MI_SPKEQ;
    ui.force = 1;
    ui_frame();
    y = MENU_Y0 + MI_SPKEQ * MENU_DY;
    check("MENU: the cursor's row an inverted bar", fb_count(12, y - 2u, 214, 14, C_INK) > 214u * 14u * 7u / 10u);
    menu_close();
    ui_frame();
}

static void test_name_block_cursor(void)
{
    ui_host_init();
    name_open(NK_RENAME, 0);
    ui_frame();
    check("NAME: an ink title bar; the cursor a solid block under its slot (after PROJECT A: slot 10)",
          name_on() && fb_count(0, 0, 240, 16, C_INK) > 240u * 16u * 7u / 10u &&
          fb_count(12u + 18u * 9u, 70, 18, 3, C_INK) == 54u && fb_count(12u + 18u * 8u, 70, 18, 3, C_INK) == 0u);
    nm.kind = NK_NONE;
    ui.force = 1;
    ui_frame();
}

/* spec 2026-10-19-md-ui §10: the review sheet: the key pages in each theme into build/ui_shots/themes/<theme>/, every
 * one in two tones only (the theme's BG and INK) */
static const char *const THEME_DIR[6] = {"md-red", "red-on-black", "white-on-blue", "black-on-green", "blue-on-white",
                                         "green-on-black"};   /* by stored index */
static uint32_t sheet_t;
static uint32_t sheet_stray;
static void sheet_snap(const char *page)
{
    char path[128];
    uint32_t i, k;
    for (k = 0; k < 3u; k++)
        ui_frame();
    snprintf(path, sizeof path, "build/ui_shots/themes/%s/%s.ppm", THEME_DIR[sheet_t], page);
    shot(path);
    for (i = 0; i < 240u * 240u; i++)
        if (fb[i] != C_BG && fb[i] != C_INK) {
            if (!sheet_stray)
                printf("     two tones: %s/%s has 0x%04x at %u,%u\n", THEME_DIR[sheet_t], page, fb[i], i % 240u, i / 240u);
            sheet_stray++;
        }
}
static void sheet_open(void)                          /* a fresh device in theme sheet_t */
{
    ui_host_init();
    settings.palette = THEME_TAG | sheet_t;
    theme_set(settings.palette);
    ui.force = 1;
}
static void test_theme_sheet(void)
{
    uint32_t i;
    sheet_stray = 0;
    for (sheet_t = 0; sheet_t < NTHEMES; sheet_t++) {
        sheet_open();
        draw_boot_title();
        boot_anim.on = 0;
        shot("build/ui_shots/themes/boot.ppm");
        sheet_snap("00_home");
        sheet_open();
        tap(B_EDIT);
        sheet_snap("01_sound");
        sheet_open();
        tap(B_FX);
        sheet_snap("02_filter");
        sheet_open();
        trk[0].step[0].on = trk[0].step[0].acc = trk[0].step[4].on = 1;
        open_step_page();
        sheet_snap("03_step");
        sheet_open();
        tap(B_LFO);
        sheet_snap("04_lfo");
        sheet_open();
        sel(1);
        sel(1);
        sheet_snap("05_comp");
        sheet_open();
        tap(B_SAVE);
        sheet_snap("06_project");
        sheet_open();
        open_tracks();
        sheet_snap("07_tracks");
        sheet_open();
        press(B_FX);
        fx_hold_frames(500);
        sheet_snap("08_perform");
        release_all();
        sheet_open();
        ui.menu = 1;
        sheet_snap("09_menu");
        menu_close();
        sheet_open();
        trk[0].step[0].on = 1;
        open_step_page();
        fm1_in.buttons |= 1u << panel.btn[B_REC];
        for (i = 0; i < 800; i++)
            ui_input();
        release_all();
        ui.force = 1;
        sheet_snap("10_confirm");
        press(B_OCTDN);
        ui_frame();
        release_all();
        sheet_open();
        name_open(NK_RENAME, 0);
        sheet_snap("11_name");
        nm.kind = NK_NONE;
        sheet_open();
        press(B_GLO);
        glo_hold_frames(500);
        sheet_snap("12_mute");
        release_all();
        sheet_open();
        safe_start = 1;
        sheet_snap("13_safe_start");
        safe_start = 0;
    }
    sheet_t = 0;
    theme_set(THEME_TAG | 2u);
    check("theme sheet: 16 screens in each of the 6 themes, every pixel the theme's BG or INK", sheet_stray == 0u);
}

/* final review fixes (2026-10-19-md-ui): a 4-glyph value whole; ZOOM on HOME; a shorter message repaints; popups do
 * not let the graph under them redraw */
static void test_fix_value_4_glyphs(void)
{
    uint32_t x, y, x0 = 999, x1 = 0;
    ui_host_init();
    open_tracks();
    TSEL->p[P_PAN] = -64;                            /* PAN fully left: -100 */
    ui.force = 1;
    ui_frame();
    for (y = Y_KNOB + 24u; y < Y_KNOB + 34u; y++)
        for (x = 207u; x < 239u; x++)
            if (fb[y * 240u + x] == C_INK) {
                x0 = x < x0 ? x : x0;
                x1 = x > x1 ? x : x1;
            }
    check("cell: PAN fully left shows -100 whole (4 glyphs, 30 px), not -10", x1 - x0 + 1u == 30u);
    TSEL->p[P_PAN] = 0;
}

static void test_fix_zoom_home(void)
{
    ui_host_init();
    settings.zoom = 1;
    ui.force = 1;
    ui_frame();
    turn(EN_K1, 1);
    ui_frame();
    check("ZOOM on HOME: the touched value in a popup over the scope (its shadow edge at x 152..153)", ui.home &&
          fb[110u * 240u + 152u] == C_INK && fb[110u * 240u + 153u] == C_INK && fb[110u * 240u + 151u] == C_BG);
    settings.zoom = 0;
}

static void test_fix_msg_shrink(void)
{
    uint32_t k, e = 0;
    ui_host_init();
    tap(B_EDIT);
    ui.force = 1;
    ui_frame();
    ui_message("A MUCH LONGER MESSAGE");
    ui_frame();
    for (k = 3; k < 239u; k++)
        if (fb[120u * 240u + k] == C_INK && fb[120u * 240u + k - 1u] == C_INK && fb[120u * 240u + k - 2u] == C_BG)
            e = k;
    ui_message("OK");
    ui_frame();
    check("message: a shorter one replacing it leaves no edge of the longer popup", e > 150u &&
          !(fb[120u * 240u + e] == C_INK && fb[120u * 240u + e - 1u] == C_INK && fb[120u * 240u + e - 2u] == C_BG));
}

static void test_fix_popup_holds_graph(void)
{
    uint32_t k, during;
    ui_host_init();
    open_tracks();
    transport_req = 1;
    for (k = 0; k < 5u; k++)
        ui_frame();
    sel(1);                                          /* BPM + 1: TEMPO */
    ui_frame();
    host_graph_blits = 0;
    for (k = 0; k < 6u; k++) {
        trk[k].peak = (int16_t)(8000 + 3000 * (int32_t)k);   /* the meters move */
        ui_frame();
    }
    during = host_graph_blits;
    check("TEMPO over a playing TRACKS: the rows under it are not redrawn (no flicker), the popup stays",
          ui.bpm_t && during == 0u && fb[120u * 240u + 208u] == C_INK && fb[120u * 240u + 209u] == C_INK);
    for (k = 0; k < 45u; k++)
        ui_frame();
    check("TEMPO gone: the rows redrawn again", !ui.bpm_t && host_graph_blits > 0u);
    transport_req = 2;
    ui_frame();
}

/* HOME's LEV (the user, 2026-10-19: "level meter is not working ... on home page"): the selected track's live level as
 * the solid bar, falling back when the sound stops; the level setting a marker wider than the bar */
static void test_home_lev_meter(void)
{
    uint32_t k, hs;
    ui_host_init();
    TSEL->p[P_LEVEL] = 40;
    ui.force = 1;
    ui_frame();
    hs = 40u * 35u / 127u;
    check("HOME LEV: the level setting a 10 px marker (x 70..79), wider than the 6 px bar",
          fb_count(70, 64u - hs, 10, 2, C_INK) == 20u && fb[(65u - hs) * 240u + 69u] == C_BG);
    check("HOME LEV: silent: no bar above the marker", fb[45u * 240u + 74u] == C_BG);
    TSEL->peak = 20000;
    ui_frame();
    check("HOME LEV: a loud hit raises the bar over the setting (live level)", fb[45u * 240u + 74u] == C_INK &&
          fb[45u * 240u + 72u] == C_INK);
    for (k = 0; k < 40u; k++) {
        TSEL->peak = 0;
        ui_frame();
    }
    check("HOME LEV: ... and it falls back when the sound stops", fb[45u * 240u + 74u] == C_BG);
}

static void snap_page(const char *name)
{
    char path[96];
    uint32_t i;
    for (i = 0; i < 3; i++) {
        if (i == 2u && !ui.home && !ui.layer && cur_page()->graph == GR_MODEL)
            vg_settle();                             /* (the engine view's rendered hit whole: the frames' budgets at
                                                      * once) */
        ui_frame();
    }
    snprintf(path, sizeof path, "build/ui_shots/%s.ppm", name);
    shot(path);
}

/* a drum session for the screens: four on the floor, snare and clap on 2 / 4, hats, a tom fill,
 * a muted rim, a crash; track 3 armed */
static void kit_session(void)
{
    static const char *const PAT[NTRK] = {
        "X...x...x...x...",   /* K909: four on the floor, accent on 1 */
        "....x.......X...",   /* S808 */
        "............x...",   /* C808 */
        "x.x.x...x.x.x...",   /* HATC */
        "......x.......x.",   /* HATO */
        ".............xxX",   /* TOM: fill */
        "...x.......x....",   /* RIM (muted) */
        "X...............",   /* CYMB */
    };
    uint32_t i, k;
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < 16; k++) {
            trk[i].step[k].on = PAT[i][k] != '.';
            trk[i].step[k].acc = PAT[i][k] == 'X';
        }
    trk[6].p[P_MUTE] = 1;
    song.rec = 1u << 2;
}

/* TRACKS: one row per track; a step's cell is lit exactly when the step is on */
static void test_tracks_rows(void)
{
    uint32_t r, k, ok = 1;
    ui_host_init();
    kit_session();
    open_tracks();
    for (r = 0; r < NTRK; r++)
        for (k = 0; k < 16; k++)
            ok &= (fb[(MX_ROW_Y(r) + 7u) * 240u + MX_CELL_X(k) + 2u] == C_INK) == trk[r].step[k].on;
    check("TRACKS: 8 rows, each shows its track's 16 steps", ok);
}

static void hold(uint32_t label)                    /* a button held 0.8 s (1 ms per tick), then let go */
{
    uint32_t k;
    press(label);
    for (k = 0; k < 800; k++)
        ui_input();
    release_all();
    ui_frame();
}

/* a screenshot of HOME, every page of PAGES[] (reached with its own button), the menu, ABOUT and
 * the clear dialog: build/ui_shots/NN_title[_n].png */
static void test_screens(void)
{
    uint32_t i, k, n = 0, ok = 1, reach = 1;
    char name[40];
    ui_host_init();
    kit_session();                                   /* a pattern to show */
    transport_req = 1;
    snap_page("00_home");
    ok &= fb_lit(0, 20) > 50 && fb_lit(26, 70) > 200 && fb_lit(202, 240) > 100;
    for (i = 0; i < NPAGES; i++) {
        const page_t *pg = &PAGES[i];
        uint32_t nth = i - page_first(pg->fam), j = 0;
        if (page_hidden(i))                          /* EDIT page 4: no engine has that many knobs yet */
            continue;
        char *d;
        const char *c;
        for (k = 0; k < NPAGES && (cur_page() != pg || ui.home); k++) {   /* its button until it shows */
            if (pg->fam == FAM_MIX) {                /* HOME's TRACKS mode: HOME (toggles) */
                tap(B_HOME);
                continue;
            } else if (pg->fam == FAM_HOME) {        /* COMP: SELECT from HOME's second mode */
                if (ui.home || comp_mode())
                    sel(1);
                else
                    tap(B_HOME);
                continue;
            } else if (pg->fam == FAM_LAY) {         /* the layer: OCT+ from EDIT, then EDIT steps */
                press(ui.home || (cur_page()->fam != FAM_SND && cur_page()->fam != FAM_LAY) ? B_EDIT
                      : cur_page()->fam == FAM_SND ? B_OCTUP : B_EDIT);
            } else {
                press(FAM_BTN[pg->fam]);
            }
            ui_frame();
            release_all();
            ui_frame();                              /* (FX opens its pages on the release) */
        }
        reach &= cur_page() == pg && !ui.home;
        snprintf(name, sizeof name, "%02u_", (unsigned)++n);
        for (d = name + 3, c = pg->title; *c && j < 20u; c++, j++)
            *d++ = *c == '/' ? '-' : (char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);
        *d = 0;
        if (nth && str_eq(PAGES[i - 1u].title, pg->title)) {   /* SOUND 2/3, LAYER 2/2, COMP 2/2: the n-th of its title */
            uint32_t same = 1, q;
            for (q = page_first(pg->fam); q < i; q++)
                same += str_eq(PAGES[q].title, pg->title);
            snprintf(d, sizeof name - (size_t)(d - name), "_%u", (unsigned)same);
        }
        snap_page(name);
        ok &= fb_lit(26, 70) > 100 && fb_lit(202, 240) > 100;
        if (pg->graph == GR_MIX)
            ok &= fb_lit(74, 198) > 300;             /* 8 rows */
    }
    check("every page of PAGES[] is reached with its button", reach);
    check("every page draws header, columns and footer", ok);
    press(B_HOME);
    ui_frame();
    release_all();
    ui_frame();
    hold(B_HOME);                                    /* HOME held: the menu */
    snap_page("90_menu");
    check("HOME held: the menu draws", ui.menu == 1 && fb_lit(20, 230) > 300);
    for (k = 0; k < MI_ABOUT; k++) {                 /* SELECT: one item per detent */
        turn(EN_SELECT, 1);
        ui_frame();
    }
    press(B_OCTUP);
    ui_frame();
    release_all();
    snap_page("91_about");
    check("menu > ABOUT draws", ui.menu == 2 && fb_lit(20, 230) > 300);
    {
        uint16_t a[60 * 80];
        uint32_t y, x, d = 0, n0 = fb_count(80, 18, 80, 60, C_INK);
        for (y = 0; y < 60u; y++)
            for (x = 0; x < 80u; x++)
                a[y * 80u + x] = fb[(18u + y) * 240u + 80u + x];
        fm1_ms += 200u;                              /* 3 frames of the meter (15 fps) */
        ui_frame();
        for (y = 0; y < 60u; y++)
            for (x = 0; x < 80u; x++)
                d += fb[(18u + y) * 240u + 80u + x] != a[y * 80u + x];
        check("ABOUT: the 16-pad logo on top (half size), moving", n0 > 300u && d > 20u);
    }
    turn(EN_SELECT, 12);                             /* the credits scrolled: the middle, the end */
    snap_page("91_about_2");
    turn(EN_SELECT, 80);
    snap_page("91_about_3");
    press(B_OCTDN);
    ui_frame();
    release_all();
    press(B_OCTDN);
    ui_frame();
    release_all();
    seq_open("STEP");                                /* (SEQ comes back to SONG, the last SEQ page: STEP) */
    hold(B_REC);                                     /* REC held on SEQ: the clear dialog */
    snap_page("92_clear_track");
    check("REC held on SEQ: the clear dialog draws", ui.confirm && fb_lit(80, 150) > 100);
    press(B_OCTDN);
    ui_frame();
    release_all();
    check("OCT- cancels the clear dialog (screens in build/ui_shots)", !ui.confirm);
    press(B_HOME);
    ui_frame();
    release_all();
    ui_frame();
    fm1_irq_off();
    old_set_model(TSEL, DM_KBOOM);
    fm1_irq_on();
    for (k = 0; k < NPAGES && (cur_page() != &PAGES[0] || ui.home); k++) {   /* SOUND 1/2: its knobs */
        press(B_EDIT);
        ui_frame();
        release_all();
        ui_frame();
    }
    snap_page("93_sound_kboom");
    check("SAMPL's SOUND page draws (a DRUMS chop: TUNE DECAY TONE DRIVE)", TSEL->model == DM_SMPL &&
          cur_page() == &PAGES[0] && str_eq(PAGES[0].title, "SOUND") && fb_lit(26, 70) > 100 && fb_lit(202, 240) > 100);
}

/* every engine's SOUND pages, chosen and edited through the UI, for looking at: build/ui_shots/engines/
 * NN_name_P_default / _min / _max (page P = 1 or 2; every knob of the page turned to its end) */
static void engine_page_shots(uint32_t mi, uint32_t pg)
{
    char name[64], low[8];
    uint32_t k, j;
    for (j = 0; N_MODEL[mi][j] && j < sizeof low - 1; j++)
        low[j] = (char)(N_MODEL[mi][j] >= 'A' && N_MODEL[mi][j] <= 'Z' ? N_MODEL[mi][j] + 32 : N_MODEL[mi][j]);
    low[j] = 0;
    for (k = 0; k < NPAGES && (cur_page() != &PAGES[pg] || ui.home); k++) {
        press(B_EDIT);
        ui_frame();
        release_all();
        ui_frame();
    }
    snprintf(name, sizeof name, "engines/%02u_%s_%u_default", (unsigned)mi, low, (unsigned)pg + 1u);
    snap_page(name);
    for (k = 0; k < 4; k++)                          /* (not MODEL: it would change the engine) */
        if (page_id(cur_page(), k) != P_MODEL)
            turn(EN_K1 + k, -999);
    ui_frame();
    snprintf(name, sizeof name, "engines/%02u_%s_%u_min", (unsigned)mi, low, (unsigned)pg + 1u);
    snap_page(name);
    for (k = 0; k < 4; k++)
        if (page_id(cur_page(), k) != P_MODEL)
            turn(EN_K1 + k, 999);
    ui_frame();
    snprintf(name, sizeof name, "engines/%02u_%s_%u_max", (unsigned)mi, low, (unsigned)pg + 1u);
    snap_page(name);
}

static void test_engine_screens(void)
{
    uint32_t mi, k, n = 0;
    for (mi = 0; mi < NMODELS; mi++) {
        ui_host_init();
        for (k = 0; k < 4u; k++)                     /* every EDIT page this engine shows */
            if (!page_hidden(page_first(FAM_SND) + k))
                engine_page_shots(mi, page_first(FAM_SND) + k);
        n++;
    }
    printf("     engines: %u engines, SOUND pages at default / min / max in build/ui_shots/engines\n", (unsigned)n);
}

/* ---- the sequencer at work, for looking at: build/ui_shots/seq/ (no checks: the user looks) */
static void seq_play_to(uint32_t ti, uint32_t step)  /* play until track ti's playhead is on step */
{
    uint32_t k;
    for (k = 0; k < 4000u && !(song.playing && trk[ti].seq_idx == step); k++)
        ui_frame();
}

static void seq_open(const char *title)              /* SEQ until the page shows (STEP, PATTERN) */
{
    uint32_t k;
    for (k = 0; k < NPAGES && (!str_eq(cur_page()->title, title) || ui.home); k++) {
        press(B_SEQ);
        ui_frame();
        release_all();
        ui_frame();
    }
}

static void seq_select(uint32_t ti)                  /* the track encoder, one detent at a time */
{
    uint32_t k;
    for (k = 0; k < NTRK && song.sel != ti; k++) {
        turn(EN_ALGO, ti > song.sel ? 1 : -1);
        ui_frame();
    }
}

static void seq_snap_at(uint32_t ti, uint32_t step, const char *name)
{
    char path[64];
    seq_play_to(ti, step);
    snprintf(path, sizeof path, "seq/%s", name);
    snap_page(path);
}

static void test_seq_screens(void)
{
    static const uint32_t S[4] = {0, 4, 8, 12};
    char name[48];
    uint32_t i, k;
    ui_host_init();
    kit_session();
    song.rec = 0;
    trk[5].p[P_SLEN] = 32;                           /* TOM: two banks, a second-bar fill */
    for (k = 16; k < 32; k++)
        trk[5].step[k].on = k == 20 || k == 26 || k >= 29;
    trk[5].step[31].acc = 1;
    trk[4].p[P_SLEN] = 12;                           /* HATO: a 12-step loop, swung */
    trk[4].p[P_SSWING] = 60;
    seq_open("STEP");
    snap_page("seq/01_step_t1_stopped");
    transport_req = 1;
    for (i = 0; i < 4; i++) {                        /* the playhead walks the kick's bar */
        snprintf(name, sizeof name, "%02u_step_t1_play_step%02u", (unsigned)(2 + i), (unsigned)S[i] + 1u);
        seq_snap_at(0, S[i], name);
    }
    seq_select(3);                                   /* HATC: 8ths with gaps */
    seq_snap_at(3, 6, "06_step_t4_hats_step07");
    seq_select(5);                                   /* TOM, 32 steps: bank 2 while its playhead is there */
    press(B_OCTUP);
    ui_frame();
    release_all();
    seq_snap_at(5, 26, "07_step_t6_bank2_step27");
    press(B_OCTDN);
    ui_frame();
    release_all();
    seq_open("PATTERN");
    seq_snap_at(5, 29, "08_pattern_t6_len32_step30");
    seq_select(4);                                   /* HATO: LEN 12, swing 60 */
    seq_snap_at(4, 9, "09_pattern_t5_len12_swing_step10");
    seq_select(0);
    seq_snap_at(0, 4, "10_pattern_t1_step05");
    open_tracks();                                   /* HOME's TRACKS mode: the mixer */
    seq_snap_at(0, 2, "11_tracks_step03");
    seq_snap_at(0, 13, "12_tracks_step14");
    press(B_HOME);
    ui_frame();
    release_all();
    ui_frame();
    seq_snap_at(0, 8, "13_home_play_step09");
    for (k = 0; k < 16; k++)                         /* live recording: the snare's steps cleared, track 2 armed */
        trk[1].step[k].on = trk[1].step[k].acc = 0;
    seq_select(1);
    seq_open("STEP");
    seq_snap_at(1, 0, "14_rec_t2_before");
    seq_open("PATTERN");                             /* off the grid: the keys play (and record) the drums */
    song.rec = 1u << 1;
    for (i = 0; i < 4; i++) {                        /* a player hits the snare key on steps 3, 7, 11, 15 */
        seq_play_to(1, 2 + 4 * i);
        keys(1u << KEY_TRK_KEY[1]);
        ui_frame();
        keys(0);
        ui_frame();
    }
    seq_snap_at(1, 0, "15_rec_t2_pattern_after");
    seq_open("STEP");
    seq_snap_at(1, 1, "16_rec_t2_step_after");
    transport_req = 2;
    for (k = 0; k < 8; k++)
        ui_frame();
    snap_page("seq/17_step_t2_stopped_after");
    printf("     sequencer: screens in build/ui_shots/seq\n");
}

static void test_project_roundtrip(void)
{
    ui_host_init();
    old_set_model(&trk[2], DM_CONGA);
    trk[2].p[P_E0] = -5;
    trk[2].p[P_LLEVEL] = 77;
    trk[2].step[7].on = trk[2].step[7].acc = 1;
    trk[2].p[P_SLEN] = 23;
    trk[2].step[7].cond = 33;                        /* 3/5 */
    trk[2].step[7].rat = 2;                          /* 3 hits */
    trk[2].p[P_SRC] = 2;                             /* G-SNR */
    song.g[G_GMODE] = 1;
    song.g[G_GX] = 99;
    song.g[G_GLEN3] = 5;
    trk[3].p[P_DUCK] = 1;
    song.g[G_CSRC] = 1;
    song.g[G_CRAT] = 99;
    song.g[G_CMKUP] = 50;
    song.g[G_CKNEE] = 0;
    trk[4].p[P_LFO2 + LF_WAVE] = LW_RWALK;
    trk[4].p[P_LFO2 + LF_DEST] = 9;
    trk[4].p[P_LFO2 + LF_DEPTH] = -20;
    trk[4].p[P_LFO2 + LF_MODE] = LM_TIME;
    song.g[G_BPM] = 133;
    song.sel = 2;
    project_save(1);
    ui_host_init();
    check("project: a saved slot reads as used", project_used(1) && !project_used(0));
    project_load(1);
    check("project: load restores models, params, steps, globals, selection",
          trk[2].p[P_MODEL] == DM_SMPL && trk[2].p[P_E5] == -16 + (DM_CONGA - 1) && trk[2].p[P_E4] == 2 &&   /* (SLOT:
                                                     * the KEY 73 the test set loads as its sample, 14/16) */
              trk[2].p[P_E0] == -5 &&
              trk[2].p[P_LLEVEL] == 77 && trk[2].step[7].on && trk[2].step[7].acc && trk[2].p[P_SLEN] == 23 &&
              song.g[G_BPM] == 133 && song.sel == 2);
    check("project: load restores PROB / RATCH, SRC and the Grids settings",
          trk[2].step[7].cond == 33 && trk[2].step[7].rat == 2 && trk[2].p[P_SRC] == 2 && song.g[G_GMODE] == 1 &&
              song.g[G_GX] == 99 && song.g[G_GLEN3] == 5);
    check("project: load restores DUCK and the COMP settings",
          trk[3].p[P_DUCK] == 1 && song.g[G_CSRC] == 1 && song.g[G_CRAT] == 99 && song.g[G_CMKUP] == 50 &&
              song.g[G_CKNEE] == 0);
    check("project: load restores the LFOs",
          trk[4].p[P_LFO2 + LF_WAVE] == LW_RWALK && trk[4].p[P_LFO2 + LF_DEST] == 9 &&
              trk[4].p[P_LFO2 + LF_DEPTH] == -20 && trk[4].p[P_LFO2 + LF_MODE] == LM_TIME);
}

static void test_project_rejects(void)
{
    ui_host_init();
    project_save(0);
    proj_slot[0].t[3].p[P_MODEL] = 99;               /* corrupt the stored data, fix the checksum */
    proj_slot[0].t[3].p[P_E1] = 30000;
    ((uint8_t *)&proj_slot[0].t[3].step[0])[0] = 0xC1u;   /* on + both reserved bits */
    proj_slot[0].t[3].step[1].cond = 200;
    ((uint8_t *)&proj_slot[0].t[3].step[1])[0] = 0x30u;   /* rat 3 */
    proj_slot[0].t[3].p[P_SRC] = 40;
    proj_slot[0].g[G_GLEN1] = -5;
    proj_slot[0].g[G_CSRC] = 77;
    proj_slot[0].t[3].p[P_DUCK] = 5;
    proj_slot[0].t[3].p[P_LFO1 + LF_DEST] = 99;
    proj_slot[0].t[3].p[P_LFO1 + LF_WAVE] = -4;
    proj_slot[0].t[3].p[P_RMODEL] = 99;
    proj_slot[0].t[3].p[P_RTUNE] = 500;
    proj_slot[0].t[3].p[P_RDECAY] = -9;
    proj_slot[0].sum = proj_sum(&proj_slot[0]);
    (void)proj_load(0, 1);                           /* (the edited slot: as DISCARD EDITS? YES) */
    check("project: out-of-range values are clamped on load",
          trk[3].p[P_MODEL] < NMODELS && trk[3].p[P_E1] <= DMODELS[trk[3].p[P_MODEL]].edit[1].max &&
              trk[3].step[0].on == 1 && trk[3].step[1].cond == COND_MAX && trk[3].step[1].rat == 3 &&
              trk[3].p[P_SRC] == 3 && song.g[G_GLEN1] == 1 &&
              song.g[G_CSRC] == 8 && trk[3].p[P_DUCK] == 1 &&
              trk[3].p[P_LFO1 + LF_DEST] == TP[P_LFO1 + LF_DEST].max && trk[3].p[P_LFO1 + LF_WAVE] == 0 &&
              trk[3].p[P_RMODEL] == RS_NMODEL - 1 && trk[3].p[P_RTUNE] == 96 && trk[3].p[P_RDECAY] == 0);
    proj_slot[1].magic = 0x46554E33u;                /* an old Felucca project ("FUN3") */
    check("project: Felucca projects are not used", !project_used(1));
    project_save(2);
    proj_slot[2].sum ^= 1;
    check("project: a bad checksum is not used", !project_used(2));
}

/* SEQ held at power-on: a silent start with USB intact (spec §4) */
static void safe_boot(int seq_held)
{
    ui_host_init();
    fm1_in.buttons = seq_held ? 1u << panel.btn[B_SEQ] : 0u;
    host_scans = 0;
    drum_boot_init();
    fm1_in.buttons = 0;
}

static void test_safe_start(void)
{
    uint32_t i, peak = 0, a;
    safe_boot(1);
    check("safe start: SEQ held through the boot's polled scan (FM1_DEB_RELEASE + 4 scans)",
          safe_start && host_scans == FM1_DEB_RELEASE + 4u);
    a = dvage;
    keys(1u << KEY_TRK_KEY[0]);                      /* a white key */
    ui_frame();
    keys(0);
    midi_in_q[mi_w % MQ] = 0x09u | (0x90u | 9u) << 8 | (uint32_t)trk[1].p[P_NOTE] << 16 | 100u << 24;
    mi_w++;                                          /* a USB-MIDI note on the drum channel (as drum_test's midi_in) */
    drum_hit(&trk[2], 127);                          /* the editor's audition path */
    for (i = 0; i < 40; i++) {
        ui_frame();
        peak |= (uint32_t)abs(mixo[0]) | (uint32_t)abs(mixo[1]);
    }
    check("safe start: keys, MIDI and direct hits start no voice; the mix is silent", dvage == a && peak == 0);
    snap_page("safe_start");
    check("safe start: the SAFE START screen draws", fb_lit(90, 160) > 200);
    for (i = 0; i < SMP_USER_SLOTS; i++)
        peak |= usr_nz[i];
    check("safe start: user sample slots unusable", peak == 0);
    safe_boot(0);
    check("normal start: SEQ not held: no safe mode, the same scans", !safe_start && host_scans == FM1_DEB_RELEASE + 4u);
    {
        panel_t keep = panel;                        /* a recalibrated panel: SEQ on another matrix id */
        uint8_t t = panel.btn[B_SEQ];
        panel.btn[B_SEQ] = panel.btn[B_PLAY];
        panel.btn[B_PLAY] = t;
        safe_boot(1);
        check("safe start: SEQ found through a learned panel map", safe_start);
        panel = keep;
    }
    safe_boot(1);                                    /* an update cancelled in safe start: main.c clears the */
    ui_frame();                                      /* screen and sets ui.force; the safe screen must come back */
    memset(fb, 0, sizeof fb);
    ui.force = 1;
    ui_frame();
    check("safe start: the screen is redrawn after an update session (ui.force)", fb_lit(90, 160) > 200 && !ui.force);
    safe_boot(0);                                    /* leave the other tests a normal start */
    fx_slots_default();                              /* .. and the user slots (safe start made them unusable) */
}

/* H4: the heaviest page's frame (TRACKS while playing, 8 rows) is far inside the 8 s watchdog */
static void test_ui_frame_cost(void)
{
    uint64_t i0, worst = 0, c;
    uint32_t i;
    ui_host_init();
    kit_session();
    transport_req = 1;
    open_tracks();                                   /* HOME's TRACKS mode: the mixer */
    for (i = 0; i < 60; i++) {
        i0 = instr_now();
        ui_input();
        ui_leds();
        ui_draw();
        c = instr_now() - i0;
        worst = c > worst ? c : worst;
        render_mix(0, 0, CTL);
    }
    printf("     ui: heaviest frame %llu host instructions (TRACKS, playing)\n", (unsigned long long)worst);
    check("ui frame cost: under 4,000,000 host instructions (8 s watchdog, 100x margin)", !i0 || worst < 4000000u);
}

/* a white key on a per-track page (SOUND, TRACK, MIDI, LAYER, FX, SLICER) and on the global pages is a pad (pads, user
 * 2026-12-09): it plays the SELECTED track (T1 here) and selects nothing; the STEP grid and PATTERN keep the keys (no
 * note). With every track armed (armed) the same: no REC ALL (removed 2026-12-10) gives the keys back to the tracks.
 * returns 1: T1 played, selection kept; 2: T3 selected and played; 0: nothing played, selection kept; -1: other */
static int key_selects(const char *title, uint32_t fam_btn, uint32_t presses, int armed)
{
    uint32_t a, b, i;
    ui_host_init();
    for (i = 0; i < presses; i++) {
        press(fam_btn);
        ui_frame();
        release_all();
        ui_frame();
    }
    if (!str_eq(cur_page()->title, title)) {
        printf("     (could not open %s, on %s)\n", title, cur_page()->title);
        return -1;
    }
    if (armed) {
        song.rec = 0xFFu;
        song.seq_mode = seq_mode_now();
    }
    a = hit_age(&trk[2]);
    b = hit_age(&trk[0]);
    keys(1u << KEY_TRK_KEY[2]);                      /* the third white key */
    ui_frame();
    keys(0);
    ui_frame();
    if (song.sel == 2 && hit_age(&trk[2]) != a)
        return 2;
    if (song.sel == 0 && hit_age(&trk[0]) != b && hit_age(&trk[2]) == a)
        return 1;
    if (song.sel == 0 && hit_age(&trk[2]) != a)
        return 3;                                    /* (track 3 plays, the selection stays) */
    return song.sel == 0 && hit_age(&trk[0]) == b && hit_age(&trk[2]) == a ? 0 : -1;
}

static void test_key_selects_track(void)
{
    static const struct { const char *title; uint32_t btn, presses; int want; } C[] = {
        {"SOUND", B_EDIT, 1, 1},
        {"FILTER", B_FX, 1, 1}, {"FX", B_FX, 3, 1}, {"INSERT", B_FX, 4, 1}, {"SLICER", B_FX, 6, 1},
        {"RESON", B_FX, 7, 1},
        {"DLY", B_GLO, 4, 1}, {"CHORUS", B_GLO, 7, 1},
        {"PATTERN", B_SEQ, 2, 0},
    };
    uint32_t i, ok = 1, ok2 = 1;
    for (i = 0; i < sizeof C / sizeof C[0]; i++) {
        int got = key_selects(C[i].title, C[i].btn, C[i].presses, 0);
        if (got != C[i].want) {
            printf("     %s: key 3 gave %d (want %d)\n", C[i].title, got, C[i].want);
            ok = 0;
        }
        got = key_selects(C[i].title, C[i].btn, C[i].presses, 1);
        if (got != C[i].want) {
            printf("     %s (every track armed): key 3 gave %d\n", C[i].title, got);
            ok2 = 0;
        }
    }
    check("a white key on a per-track / global page plays the SELECTED track, selects nothing; the grid / PATTERN keep it (pads, user 2026-12-09)", ok);
    check("every track armed (no REC ALL): the same, a white key plays the selected track, selects nothing", ok2);
    ui_host_init();                                  /* HOME: the pads too */
    keys(1u << KEY_TRK_KEY[2]);
    ui_frame();
    keys(0);
    check("HOME: a white key does not select its track (pads, user 2026-12-09)", song.sel == 0);
}

/* MENU > SPEAKER EQ (sound pack): KNOB 1 steps FLAT LOWCUT BASS+ and stops at the ends, OCT+ steps and wraps;
 * the master follows (fx_lowcut); a stored value past BASS+ loads as FLAT */
static void test_speaker_eq(void)
{
    static const int8_t TURN[6] = {1, 1, 1, -1, -1, -1};
    static const uint8_t WANT[6] = {1, 2, 2, 1, 0, 0};
    uint32_t ok = 1, i;
    ui_host_init();
    settings.lowcut = 0;
    fx_lowcut = 0;
    ui.menu = 1;
    ui.menu_sel = MI_SPKEQ;
    ui.force = 1;
    for (i = 0; i < 6u; i++) {
        turn(EN_K1, TURN[i]);
        ui_frame();
        ok &= settings.lowcut == WANT[i] && fx_lowcut == WANT[i];
    }
    check("SPEAKER EQ: KNOB 1 steps FLAT LOWCUT BASS+, stops at the ends; the master follows", ok);
    ok = 1;
    for (i = 0; i < 4u; i++) {
        press(B_OCTUP);
        ui_frame();
        release_all();
        ui_frame();
        ok &= settings.lowcut == (i + 1u) % 3u && fx_lowcut == (i + 1u) % 3u;
    }
    check("SPEAKER EQ: OCT+ steps and wraps", ok);
    settings.lowcut = 2;
    fx_lowcut = 2;
    ui.force = 1;
    snap_page("menu_speaker_eq");
    settings.lowcut = 3;
    settings_init();
    check("SPEAKER EQ: a stored value past BASS+ loads as FLAT", settings.lowcut == 0 && fx_lowcut == 0);
    ui.menu = 0;
    ui.force = 1;
}


/* sound pack: REV/CHO split into REVERB (TYPE SIZE DAMP) and CHORUS (RATE DEPTH); FX reaches both, TYPE turns
 * ROOM / SPRING; screens for the user */
static void fx_open(const char *title)              /* FX until the page shows */
{
    uint32_t k;
    for (k = 0; k < NPAGES && (!str_eq(cur_page()->title, title) || ui.home); k++) {
        press(B_FX);
        ui_frame();
        release_all();
        ui_frame();
    }
}
static void glo_open(const char *title)             /* GLO until the page shows */
{
    uint32_t k;
    for (k = 0; k < NPAGES && (!str_eq(cur_page()->title, title) || ui.home); k++) {
        press(B_GLO);
        ui_frame();
        release_all();
        ui_frame();
    }
}
/* the delay's, the reverb's and the chorus' pages are GLO's, after its own (GLOBAL, SYSTEM, GLOBAL 3/7); FX keeps
 * the per-track pages */
static void test_bus_pages_on_glo(void)
{
    uint32_t k, seen = 0;
    static const char *const WANT[] = {"GLOBAL", "SYSTEM", "GLOBAL", "DLY", "DLY", "REVERB", "CHORUS", "GLOBAL"};
    ui_host_init();
    glo_open("GLOBAL");
    for (k = 0; k < 8u; k++) {
        seen += str_eq(cur_page()->title, WANT[k]) && cur_page()->fam == FAM_GLO;
        press(B_GLO);
        ui_frame();
        release_all();
        ui_frame();
    }
    check("GLO: GLOBAL, SYSTEM, GLOBAL 3/7, then DLY 4/7, DLY 5/7, REVERB 6/7, CHORUS 7/7, then round to GLOBAL",
          seen == 8u);
    for (k = 0, seen = 0; k < NPAGES; k++)
        seen += PAGES[k].fam == FAM_FX && (str_eq(PAGES[k].title, "DLY") || str_eq(PAGES[k].title, "REVERB") ||
                                           str_eq(PAGES[k].title, "CHORUS"));
    check("FX: no DLY, REVERB or CHORUS page any more", seen == 0u);
    for (k = 0, seen = 0; k < NPAGES; k++)
        seen += PAGES[k].fam == FAM_GLO;
    check("GLO: 7 pages", seen == 7u);
}
/* GLO > DLY / REVERB: their graphs (the echo train; the tail), redrawn when their values change; screens for the user */
static uint32_t graph_ink(void)                      /* ink pixels in the graph's area (the frame's edges aside) */
{
    uint32_t x, y, n = 0;
    for (y = Y_GRAPH + 2u; y < Y_GRAPH + H_GRAPH - 2u; y++)
        for (x = 2; x < 238u; x++)
            n += fb[y * 240u + x] == C_INK;
    return n;
}
static uint32_t graph_top(void)                      /* the highest ink row right of the text (x 101 .. 234) */
{
    uint32_t x, y;
    for (y = Y_GRAPH + 2u; y < Y_GRAPH + H_GRAPH - 2u; y++)
        for (x = 101; x < 235u; x++)
            if (fb[y * 240u + x] == C_INK)
                return y;
    return Y_GRAPH + H_GRAPH;
}
static void test_bus_graphs(void)
{
    uint32_t a, b2, k;
    ui_host_init();
    song.g[G_DTIME] = 12;                            /* 1/8D */
    song.g[G_DFDBK] = 80;
    song.g[G_DMIX] = 100;
    glo_open("DLY");
    ui_frame();
    a = graph_ink();
    check("GLO > DLY: an echo-train graph", cur_page()->graph == GR_DLY && a > 400u);
    snap_page("glo_delay_graph");
    song.g[G_DFDBK] = 20;
    ui_frame();
    b2 = graph_ink();
    check("DLY graph: less FDBK, fewer echoes drawn (redrawn on the change)", b2 + 40u < a);
    song.g[G_DFDBK] = 80;
    song.g[G_DMODE] = 1;
    ui_frame();
    snap_page("glo_delay_graph_ping");
    check("DLY graph: PING-PONG redraws", graph_ink() != a);
    song.g[G_DMODE] = 0;
    glo_open("REVERB");
    song.g[G_RTYPE] = 0;
    song.g[G_RSIZE] = 90;
    song.g[G_RDAMP] = 30;
    ui_frame();
    a = graph_ink();
    check("GLO > REVERB: a decay graph", cur_page()->graph == GR_REV && a > 400u);
    snap_page("glo_reverb_graph_room");
    song.g[G_RSIZE] = 10;
    ui_frame();
    check("REVERB graph: a smaller SIZE, a shorter tail", graph_ink() + 100u < a);
    song.g[G_RTYPE] = 1;
    song.g[G_RSIZE] = 100;
    song.g[G_RDAMP] = 90;
    ui_frame();
    snap_page("glo_reverb_graph_spring");
    song.g[G_RTYPE] = 0;
    song.g[G_RSIZE] = 90;
    song.g[G_RDAMP] = 30;
    ui_frame();
    a = graph_ink();
    song.g[G_RTYPE] = 1;
    ui_frame();
    k = graph_ink();
    song.g[G_RTYPE] = 2;
    ui_frame();
    b2 = graph_ink();
    check("REVERB graph: HALL draws its own tail (longer than ROOM's at SIZE 90, not SPRING's)", b2 > a + 100u && b2 != k);
    snap_page("glo_reverb_graph_hall");
    song.g[G_RSIZE] = 10;
    ui_frame();
    check("REVERB graph: HALL, a smaller SIZE, a shorter tail", graph_ink() + 100u < b2);
    song.g[G_RTYPE] = 0;
    glo_open("CHORUS");
    song.g[G_CRATE] = 40;
    song.g[G_CDEPTH] = 100;
    ui_frame();
    a = graph_ink();
    b2 = graph_top();
    check("GLO > CHORUS: a sweep graph", cur_page()->graph == GR_CHO && a > 300u);
    snap_page("glo_chorus_graph");
    song.g[G_CDEPTH] = 10;
    ui_frame();
    check("CHORUS graph: less DEPTH, a shallower sweep (redrawn on the change)", graph_top() > b2 + 30u);
    song.g[G_CDEPTH] = 100;
    song.g[G_CRATE] = 100;
    ui_frame();
    check("CHORUS graph: another RATE redraws", graph_ink() != a);
    snap_page("glo_chorus_graph_fast");
}
static void test_reverb_pages(void)
{
    ui_host_init();
    glo_open("REVERB");
    check("GLO reaches REVERB: TYPE SIZE DAMP", str_eq(cur_page()->title, "REVERB") && cur_page()->id[0] == G_RTYPE &&
          cur_page()->id[1] == G_RSIZE && cur_page()->id[2] == G_RDAMP && cur_page()->id[3] == 0xFF);
    turn(EN_K1, 1);
    ui_frame();
    check("REVERB: KNOB 1 turns TYPE to SPRING", song.g[G_RTYPE] == 1);
    check("REVERB: the TYPE names fit the 5-character value (ROOM, SPRNG, HALL)",
          strlen(N_RTYPE[0]) <= 5u && strlen(N_RTYPE[1]) <= 5u && str_eq(N_RTYPE[1], "SPRNG") &&
          strlen(N_RTYPE[2]) <= 5u && str_eq(N_RTYPE[2], "HALL"));
    snap_page("glo_reverb_spring");
    turn(EN_K1, 1);
    ui_frame();
    check("REVERB: KNOB 1 on to HALL (TYPE's third value)", song.g[G_RTYPE] == 2);
    turn(EN_K1, 1);
    ui_frame();
    check("REVERB: TYPE stops at HALL", song.g[G_RTYPE] == 2);
    snap_page("glo_reverb_hall");
    turn(EN_K1, -2);
    ui_frame();
    glo_open("CHORUS");
    check("GLO reaches CHORUS: RATE DEPTH", str_eq(cur_page()->title, "CHORUS") && cur_page()->fam == FAM_GLO &&
          cur_page()->id[0] == G_CRATE && cur_page()->id[1] == G_CDEPTH && cur_page()->id[2] == 0xFF &&
          cur_page()->id[3] == 0xFF);
    snap_page("glo_chorus");
}

/* the delay's MODE: DLY's second page (after TIME FDBK COLR MIX), KNOB 1 NORM / PING; screens for the user (TIME
 * at a dotted value, MODE PING-PONG) */
static void test_delay_mode_page(void)
{
    ui_host_init();
    glo_open("DLY");
    check("GLO reaches DLY: TIME FDBK COLR MIX", str_eq(cur_page()->title, "DLY") && cur_page()->id[0] == G_DTIME);
    song.g[G_DTIME] = 12;                            /* 1/8D */
    snap_page("glo_delay_time_dotted");
    press(B_GLO);
    ui_frame();
    release_all();
    ui_frame();
    check("GLO: DLY's second page has MODE (KNOB 1), nothing else", str_eq(cur_page()->title, "DLY") &&
          cur_page()->id[0] == G_DMODE && cur_page()->id[1] == 0xFF && cur_page()->id[2] == 0xFF &&
          cur_page()->id[3] == 0xFF);
    check("DLY MODE: NORM at power-on", song.g[G_DMODE] == 0);
    turn(EN_K1, 1);
    ui_frame();
    check("DLY MODE: KNOB 1 turns it to PING, and stops there", song.g[G_DMODE] == 1);
    turn(EN_K1, 1);
    ui_frame();
    check("DLY MODE: (the end)", song.g[G_DMODE] == 1);
    check("DLY MODE: the names fit the value box whole (4 characters: NORM, PING)",
          strlen(N_DMODE[0]) <= 4u && strlen(N_DMODE[1]) <= 4u && str_eq(N_DMODE[1], "PING"));
    snap_page("glo_delay_mode_pingpong");
    glo_open("REVERB");
    check("GLO: REVERB after the two DLY pages", str_eq(cur_page()->title, "REVERB"));
}

/* sound pack: division knobs run by length (4BAR .. 1/32), the stored value stays the id; the gauge follows */
static void test_div_order(void)
{
    static const int16_t WANT[10] = {9, 8, 7, 6, 0, 1, 4, 2, 5, 3};
    const param_desc_t *d = &TP[P_SDIV];
    uint32_t i, ok = 1;
    for (i = 0; i + 1u < 10u; i++)
        ok &= param_turn(d, WANT[i], 1) == WANT[i + 1] && param_turn(d, WANT[i + 1], -1) == WANT[i];
    ok &= param_turn(d, 3, 1) == 3 && param_turn(d, 9, -1) == 9 && param_turn(d, 9, 20) == 3;
    check("DIV: the knob steps 4BAR 2BAR 1/1 1/2 1/4 1/8 8T 1/16 16T 1/32, stopping at the ends", ok);
    check("DLY TIME: the same order, its dotted values between (1/2 1/4D 1/4 1/8D 4T 1/8 ..)",
          param_turn(&GP[G_DTIME], 6, 1) == 11 && param_turn(&GP[G_DTIME], 11, 1) == 0 &&
          param_turn(&GP[G_DTIME], 0, -1) == 11 && param_turn(&GP[G_DTIME], 0, 1) == 12);
    check("DIV gauge: by length (4BAR empty, 1/32 full, 1/4 at 4/9)",
          RATIO(d, 9) == 0 && RATIO(d, 3) == 1000 && RATIO(d, 0) == 444);
    check("other knobs keep their order (SLICER RATE, ids as shown)", param_turn(&TP[P_SLRATE], 1, 1) == 2);
    ui_host_init();
    settings.accel = 0;
    seq_open("PATTERN");
    trk[song.sel].p[P_SDIV] = 9;
    ok = 1;
    for (i = 1; i < 10u; i++) {
        turn(EN_K2, 1);
        ui_frame();
        ok &= trk[song.sel].p[P_SDIV] == WANT[i];
    }
    check("PATTERN DIV: turning right walks the length order", ok);
    trk[song.sel].p[P_SDIV] = 8;
    snap_page("seq/pattern_div_2bar");
    settings.accel = 1;
}

/* MENU > USB AUDIO: the row under USB LEVEL, 2 CH / 10 CH (KNOB 1 right / left, OCT+ toggles); the reconnect is
 * tests/usbmode_test.c's. The menu with 10 CH for the user's eye */
static void test_usb_audio(void)
{
    uint32_t ok = 1;
    ui_host_init();
    usbaud = 0;
    ui.menu = 1;
    ui.menu_sel = MI_USBAUD;
    ui.force = 1;
    ok &= str_eq(MI_NAME[MI_USBAUD], "USB AUDIO") && MI_USBAUD == MI_USB + 1;
    turn(EN_K1, 1);
    ui_frame();
    ok &= usbaud == 1;
    turn(EN_K1, -1);
    ui_frame();
    ok &= usbaud == 0;
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    ok &= usbaud == 1;
    check("USB AUDIO: KNOB 1 right 10 CH MIX / left 2 CH, OCT+ steps", ok);
    ui.force = 1;
    snap_page("menu_usb_audio");
    usbaud = 0;
    ui.menu = 0;
    ui.force = 1;
}

/* MENU > USB LEVEL (USB audio): KNOB 1 right FIXED / left MASTER, OCT+ toggles; the mix follows (fx_usb_fixed); the
 * menu's eight rows for the user's eye */
static void test_usb_level(void)
{
    uint32_t ok = 1;
    ui_host_init();
    settings.usbfix = 0;
    fx_usb_fixed = 0;
    ui.menu = 1;
    ui.menu_sel = MI_USB;
    ui.force = 1;
    turn(EN_K1, 1);
    ui_frame();
    ok &= settings.usbfix == 1 && fx_usb_fixed == 1;
    turn(EN_K1, -1);
    ui_frame();
    ok &= settings.usbfix == 0 && fx_usb_fixed == 0;
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    ok &= settings.usbfix == 1 && fx_usb_fixed == 1;
    check("USB LEVEL: KNOB 1 right FIXED / left MASTER, OCT+ toggles; the mix follows", ok);
    ui.force = 1;
    snap_page("menu_usb_level");
    settings.usbfix = 0;
    fx_usb_fixed = 0;
    ui.menu = 0;
    ui.force = 1;
}

/* MIDI clock: GLOBAL with CLK USB, and the BPM knob while following (a message, the tempo kept) */
static void test_clock_screens(void)
{
    int16_t bpm;
    ui_host_init();
    while (!str_eq(cur_page()->title, "GLOBAL") || ui.home) {
        press(B_GLO);
        ui_frame();
        release_all();
        ui_frame();
    }
    song.g[G_CLOCK] = 1;
    ui.force = 1;
    snap_page("global_clk_usb");
    bpm = song.g[G_BPM];
    turn(EN_K1, 3);
    ui_frame();
    check("CLK USB: GLOBAL's BPM knob keeps the tempo (the clock's) and says so", song.g[G_BPM] == bpm && ui.msg_t &&
          str_eq(ui.msg, "CLK USB"));
    open_tracks();
    ui.msg_t = 0;
    ui.msg[0] = 0;
    sel(3);
    check("CLK USB: SELECT on HOME's TRACKS mode keeps the tempo and says CLK USB", song.g[G_BPM] == bpm && mix_mode() &&
          str_eq(ui.msg, "CLK USB"));
    song.g[G_CLOCK] = 0;
    render_mix(0, 0, CTL);
}

/* PERFORM: FX tapped opens its pages on the release; held, the layer (keys, knobs, LEDs) */
static uint32_t fx_bit(void) { return 1u << panel.btn[B_FX]; }
static void fx_hold_frames(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_in.buttons |= fx_bit();
        ui_frame();
    }
}
static void test_perform_gesture(void)
{
    uint32_t fam;
    ui_host_init();
    press(B_FX);
    ui_frame();
    check("FX pressed: nothing yet (the page waits for the release)", ui.home);
    release_all();
    ui_frame();
    check("FX tapped: the FX pages on the release", !ui.home && cur_fam() == FAM_FX && !ui.layer);
    fam = cur_page() - PAGES;
    press(B_FX);
    fx_hold_frames(500);                              /* well past 0.4 s (1 ms a frame) */
    check("FX held alone: the layer's map", ui.layer == 1u);
    release_all();
    ui_frame();
    check("FX let go after the hold: no page change, the map gone", (uint32_t)(cur_page() - PAGES) == fam && !ui.layer);
    press(B_FX);
    ui_frame();
    turn(EN_K2, 5);
    fx_hold_frames(1);
    check("FX + KNOB 2: CRUSH, the layer open at once", perf_k[1] > 0 && ui.layer == 1u);
    release_all();
    ui_frame();
    check("FX let go (HOLD): CRUSH back off (0, user 2026-12-09), no page change", perf_k[1] == 0 &&
          (uint32_t)(cur_page() - PAGES) == fam);
}

static void test_perform_keys(void)
{
    uint32_t sel;
    ui_host_init();
    sel = song.sel;
    press(B_FX);
    ui_frame();
    keys(1u << 4);                                    /* A3: track 3's key */
    fx_hold_frames(2);                                /* (the render takes the key after the UI's pass) */
    check("FX + a track key: no track select, the layer open, track 3 repeating",
          song.sel == sel && ui.layer == 1u && ((perf_held >> (PF_T1 + 2u)) & 1u));
    check("LEDs: the repeating track's key lit; the rate keys: F5 (1/16) lit, D5 E5 G5 dark", led_on(14u + 4u) &&
          led_on(14u + 24u) && !led_on(14u + 21u) && !led_on(14u + 23u) && !led_on(14u + 26u));
    keys(1u << 4 | 1u << 23);                         /* E5: 1/8, the track key still held */
    fx_hold_frames(2);
    check("FX + E5: the rate 1/8, its key lit, F5's dark; the track still repeating", perf_rate == PR_8 &&
          led_on(14u + 23u) && !led_on(14u + 24u) && ((perf_held >> (PF_T1 + 2u)) & 1u));
    keys(1u << 4);
    fx_hold_frames(2);
    check("E5 let go: the rate stays 1/8", perf_rate == PR_8 && led_on(14u + 23u));
    keys(0);
    fx_hold_frames(1);
    release_all();
    ui_frame();
    check("all let go: nothing held, the map gone", !perf_held && !ui.layer);
    seq_open("STEP");                                 /* the STEP grid: FX + a white key toggles no step */
    {
        step_t s0 = TSEL->step[0];
        press(B_FX);
        ui_frame();
        keys(1u << 0);
        fx_hold_frames(1);
        keys(0);
        fx_hold_frames(1);
        release_all();
        ui_frame();
        check("STEP grid: FX + a white key toggles no step", TSEL->step[0].on == s0.on);
    }
}

/* Review Focus 3 */
static void test_perform_menu_kills(void)
{
    uint32_t i;
    ui_host_init();
    press(B_FX);
    ui_frame();
    keys(1u << 3);                                    /* G#3: REPEAT 1/16 */
    fx_hold_frames(1);
    check("REPEAT held in the layer", (perf_held >> PF_R16) & 1u);
    release_all();
    for (i = 0; i < 1000u && !ui.menu; i++) {         /* HOME held: the menu */
        fm1_in.buttons |= 1u << panel.btn[B_HOME];
        ui_frame();
    }
    release_all();
    ui_frame();                                       /* (the next pass sees the menu: 1 ms) */
    check("the menu opened with an effect key held: effects off, the key still the layer's",
          ui.menu && perf_kill && !perf_act && (kb_layer >> 3) & 1u);
    keys(0);
    ui_frame();
    check("the key let go: nothing held", !perf_held && !kb_layer);
    release_all();
    ui_frame();
    menu_close();
    ui_frame();
    ui_frame();
    check("menu closed, no key held: effects allowed again", !perf_kill);
}

/* MENU > PERFORM: HOLD / PAGE; PAGE: the PERFORM screen stays after FX is let go, until the screen changes */
static void test_perform_page(void)
{
    ui_host_init();
    ui.menu = 1;
    ui.menu_sel = MI_PERF;
    ui.force = 1;
    turn(EN_K1, 1);
    ui_frame();
    check("MENU PERFORM: KNOB 1 right = PAGE", settings.perfpage == 1u);
    snap_page("perform/menu_page");
    turn(EN_K1, -1);
    ui_frame();
    check("MENU PERFORM: KNOB 1 left = HOLD", settings.perfpage == 0u);
    menu_close();
    ui_frame();
    settings.perfpage = 1;
    tap(B_SEQ);                                       /* a page under it */
    press(B_FX);
    fx_hold_frames(500);
    release_all();
    ui_frame();
    check("PAGE: FX held then let go, the PERFORM screen stays", ui.layer && ui.pg_open);
    keys(1u << 3);                                    /* G#3 without FX */
    ui_frame();
    check("PAGE: a black key plays its effect with no button held", ((perf_held >> PF_R16) & 1u) && (kb_layer >> 3) & 1u);
    keys(0);
    ui_frame();
    turn(EN_K2, 10);
    ui_frame();
    check("PAGE: the knobs are the macros without FX, and keep their values", perf_k[1] > 0);
    press(B_PLAY);
    ui_frame();
    release_all();
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("PAGE: PLAY and OCT+ leave it open", ui.pg_open && perf_k[1] > 0);
    tap(B_GLO);
    check("PAGE: another page button closes it, the macros off (0)", !ui.pg_open && !ui.layer && perf_k[1] == 0 &&
          cur_fam() == FAM_GLO);
    press(B_FX);
    fx_hold_frames(500);
    release_all();
    ui_frame();
    tap(B_FX);
    ui_frame();
    check("PAGE: an FX tap closes it and opens the FX pages", !ui.pg_open && cur_fam() == FAM_FX);
    press(B_FX);
    fx_hold_frames(500);
    release_all();
    ui_frame();
    tap(B_HOME);
    ui_frame();
    check("PAGE: HOME closes it", !ui.pg_open && !ui.layer);
    settings.perfpage = 0;
    press(B_FX);
    fx_hold_frames(500);
    release_all();
    ui_frame();
    check("HOLD: the map goes with FX", !ui.layer && !ui.pg_open);
    transport_req = 2;                                /* (PLAY above started the transport: stopped for the next test) */
    render_mix(0, 0, CTL);
}

/* PERFORM screens: the map held alone, with keys held (REPEAT 1/16 running, track 2 repeating), an unavailable REPEAT
 * (40 BPM), Skiff's keys (Plan 2 Task 4: VINYL, GATE and THROW REVERB held, KNOB 4 DEPTH) */
static void test_perform_screens(void)
{
    ui_host_init();
    press(B_FX);
    fx_hold_frames(500);
    snap_page("perform/map");
    check("the map: the footer says [FX] HOLD", fb_lit(Y_TRIG, 240) > 0u && ui.layer);
    keys(1u << 3 | 1u << 2);                          /* G#3 REPEAT 1/16, G3 track 2 */
    fx_hold_frames(2);
    snap_page("perform/keys");
    keys(1u << 26);                                   /* G5: REPEAT STEP 1/32 */
    fx_hold_frames(2);
    keys(1u << 4 | 1u << 7);                          /* A3 C4: tracks 3 and 5 repeating */
    fx_hold_frames(2);
    snap_page("perform/repeat_step");
    check("the map: G5 selects 1/32, tracks 3 and 5 held", perf_rate == PR_32 &&
          perf_held == (PF_BIT(PF_T1 + 2u) | PF_BIT(PF_T1 + 4u)));
    keys(0);
    fx_hold_frames(2);
    song.g[G_BPM] = 40;
    ui.force = 1;
    snap_page("perform/bpm40");
    song.g[G_BPM] = 120;
    keys(1u << 13 | 1u << 15 | 1u << 18);             /* F#4 VINYL, G#4 GATE, B4 THROW REVERB */
    turn(EN_K4, 40);
    fx_hold_frames(2);
    snap_page("perform/skiff_keys");
    check("VINYL, GATE and THROW REVERB held; KNOB 4 still DEPTH", perf_held == (PF_BIT(PF_VIN) | PF_BIT(PF_GATE) |
          PF_BIT(PF_TRV)) && perf_k[3] > 0 && led_on(14u + 13u) && led_on(14u + 18u));
    keys(0);
    release_all();
    ui_frame();
}

/* spec §7: the knob effects (FILTER CRUSH THROW DEPTH) keep their values and keep working after the PERFORM screen
 * closes (FX let go, PAGE closed, the menu, a confirm, NAME); they change only on the PERFORM screen; INIT ALL resets
 * them; the top bar shows FX while any is on. The buffer effects (black keys) still stop as before */
static int head_fx_lit(void)                         /* the top bar's FX tag: a BG box after the BPM (row 1 is
                                                       * all ink without it) */
{
    uint32_t x, n = 0;
    for (x = 30u; x < 90u; x++)
        n += fb[1u * 240u + x] == C_BG;
    return n > 10u;
}
static void test_perform_knobs_stay(void)            /* (user 2026-12-09: the macros go off with the screen) */
{
    uint32_t mode, i;
    int16_t e1;
    ui_host_init();
    ui_frame();
    check("no knob effect on: no FX mark in the top bar", !head_fx_lit());
    press(B_FX);
    turn(EN_K1, -40);                                 /* FILTER: LPF */
    fx_hold_frames(2);
    render_mix(0, 0, CTL);
    check("HOLD: FX held, FILTER on and working", perf_k[0] < 0 && ui.layer && pf.busy && pf.lc < PF_TOP);
    release_all();
    ui_frame();
    check("HOLD: FX let go: FILTER back off (0), the screen gone", !perf_k[0] && !perf_k[1] && !perf_k[2] &&
          !perf_k[3] && !ui.layer);
    for (i = 0; i < 64u; i++)
        render_mix(0, 0, CTL);
    check("..its sweep back open (ramped), nothing left running", pf.lc == PF_TOP && !pf.la);
    ui_frame();
    check("..no FX mark in the top bar", !head_fx_lit());
    perf_k[0] = -40;                                  /* (a learned CC's FILTER: on with no screen) */
    ui.force = 1;
    ui_frame();
    check("a macro on with no screen (a learned CC): the top bar shows FX", head_fx_lit());
    snap_page("fixes/head_fx");
    ui.keys = 1;                                     /* (the top bar at its fullest: armed, KEYS, a song's row) */
    song.rec = 1u;
    ui.force = 1;
    snap_page("fixes/head_fx_keys");
    ui.keys = 0;
    song.rec = 0;
    perf_k[0] = 0;
    ui.force = 1;
    ui_frame();
    e1 = trk[0].p[P_E1];
    turn(EN_K1 + 1, -3);                             /* (SAMPL's DECAY starts at its top, 127) */
    ui_frame();
    check("the screen gone: the knobs edit the page again (HOME: DECAY), the macros untouched",
          trk[0].p[P_E1] != e1 && perf_k[1] == 0 && perf_k[0] == 0);
    for (mode = 0; mode < 3u; mode++) {               /* the menu, a confirm, NAME: the screen goes, the macros off */
        press(B_FX);
        keys(1u << 3);                                /* G#3: REPEAT 1/16 */
        turn(EN_K1, -40);                             /* FILTER */
        turn(EN_K2, 10);                              /* CRUSH */
        fx_hold_frames(2);
        release_all();
        if (mode == 0u) {
            ui.menu = 1;
            ui.force = 1;
        } else if (mode == 1u) {
            ui.confirm = 1;
            ui.force = 1;
        } else {
            project_save(0);
            name_open(NK_RENAME, 0);
        }
        fm1_in.buttons = 0;
        ui_frame();
        render_mix(0, 0, CTL);
        check(mode == 0u ? "the menu: CRUSH and FILTER off, the held REPEAT stops"
              : mode == 1u ? "a confirm: CRUSH and FILTER off, the held REPEAT stops"
                           : "NAME: CRUSH and FILTER off, the held REPEAT stops",
              !perf_k[1] && !perf_k[0] && perf_kill && !perf_act);
        keys(0);
        ui_frame();
        if (mode == 0u)
            menu_close();
        else if (mode == 1u)
            ui.confirm = 0;
        else
            name_close();
        ui.force = 1;
        ui_frame();
    }
    settings.perfpage = 1;                            /* PAGE: off when its screen closes */
    press(B_FX);
    turn(EN_K3, 20);                                  /* THROW */
    fx_hold_frames(2);
    release_all();
    ui_frame();
    check("PAGE: the screen stays after FX, THROW still on", ui.pg_open && perf_k[2] > 0);
    tap(B_EDIT);
    check("PAGE closed by another page: THROW off", !ui.pg_open && !ui.layer && !perf_k[2]);
    settings.perfpage = 0;
    mode = settings.accel;
    settings.accel = 0;                               /* (detents as turned: no acceleration) */
    press(B_FX);
    turn(EN_K1, -40);                                 /* FILTER: LPF */
    fx_hold_frames(2);
    turn(EN_K1, 60);                                  /* .. past 0 (-40 + 60): it stops at 0, the off point */
    fx_hold_frames(2);
    check("FILTER turned across 0 stops at 0 (off), not at the far side", perf_k[0] == 0);
    turn(EN_K1, 10);                                  /* from 0 a turn goes on as before */
    fx_hold_frames(2);
    check("FILTER from 0: a turn moves it (HPF side)", perf_k[0] > 0);
    turn(EN_K1, -30);
    fx_hold_frames(2);
    check("FILTER back across 0: stops at 0 again", perf_k[0] == 0);
    turn(EN_K4, 20);                                  /* DEPTH alone: nothing sounds without a black key */
    fx_hold_frames(2);
    check("DEPTH alone: turned while held", perf_k[3] > 0);
    settings.accel = mode;
    release_all();
    ui_frame();
    ui_frame();
    check("DEPTH: FX let go, back to 0 (100 %), no FX mark", !perf_k[3] && !head_fx_lit());
    perf_k[1] = 30;
    perf_k[3] = 20;
    init_all();
    render_mix(0, 0, CTL);
    check("INIT ALL: the knob effects off", !perf_k[0] && !perf_k[1] && !perf_k[2] && !perf_k[3]);
    ui_frame();
}

/* review: FX pressed and a key at once, before the UI's pass has seen FX: still the layer's (no note) */
static void test_perform_fast_key(void)
{
    uint32_t mo;
    ui_host_init();
    ui_frame();
    usb.config = 1;
    mo = mo_w;
    fm1_in.buttons |= fx_bit();                       /* FX down, the UI has not run since */
    keys(1u << 0);                                    /* F3 in the same moment */
    render_mix(0, 0, CTL);                            /* the audio render first */
    check("FX + a key before the UI's pass: the key is the layer's (track 1's REPEAT STEP), no note (no MIDI)",
          (kb_layer & 1u) && ((perf_held >> PF_T1) & 1u) && mo_w == mo);
    usb.config = 0;
    keys(0);
    release_all();
    ui_frame();
    ui_frame();
}

/* review: FX held into the menu and out again: the press is dead (no map, no layer, no PAGE), the macros off */
static void test_perform_dead_hold(void)
{
    uint32_t p, i;
    for (p = 0; p < 2u; p++) {
        ui_host_init();
        settings.perfpage = p;
        press(B_FX);
        turn(EN_K2, 10);                              /* CRUSH: the layer open at once */
        fx_hold_frames(2);
        for (i = 0; i < 1000u && !ui.menu; i++) {     /* HOME held too: the menu */
            fm1_in.buttons |= 1u << panel.btn[B_HOME];
            fx_hold_frames(1);
        }
        fm1_in.buttons &= ~(1u << panel.btn[B_HOME]);
        fx_hold_frames(2);
        check(p ? "PAGE: FX held into the menu: the screen gone, the CRUSH macro off" : "HOLD: FX held into the menu: the screen gone, the CRUSH macro off",
              ui.menu && perf_k[1] == 0);
        menu_close();
        fx_hold_frames(3);                            /* FX still held, the menu gone */
        check(p ? "PAGE: FX held out of the menu: dead (no PERFORM page, keys not the layer's)"
                : "HOLD: FX held out of the menu: dead (no map, keys not the layer's)",
              !ui.layer && !ui.pg_open && !perf_mask);
        release_all();
        ui_frame();
        settings.perfpage = 0;
    }
}

/* MOTION: knob turns of the armed, selected track record while playing (SOUND, HOME, TRACKS); clears */
static void motion_armed_play(void)
{
    ui_host_init();
    song.rec = 1u;                                    /* track 1 armed */
    transport_req = 1;
    ui_frame();
    ui_frame();
}
static void test_motion_recording(void)
{
    uint32_t i;
    motion_armed_play();
    tap(B_EDIT);                                      /* SOUND 1: MODEL, the model's 1st, 2nd, 3rd knob */
    turn(EN_K3, 4);
    ui_frame();
    check("MOTION: a SOUND knob of the armed track records while playing", motion_count(0) == 1u);
    ui.home = 1;
    ui.force = 1;
    ui_frame();
    turn(EN_K1, 3);
    ui_frame();
    check("MOTION: a HOME knob records", motion_count(0) == 2u);
    open_family(FAM_MIX);
    ui_frame();
    turn(EN_K2, 3);                                   /* TRACKS: LEVEL */
    ui_frame();
    check("MOTION: TRACKS' LEVEL records", motion_count(0) >= 3u);
    for (i = 0; mo.b.count < LK_MAX; i++)             /* the store full with tracks 2 and 3's */
        motion_add(1u + i / 512u, i % 64u, P_E0 + (i / 64u) % 8u, 1);
    open_snd_page(1);
    turn(EN_K4, -4);                                  /* the model's 3rd knob: a new place (E1's is taken) */
    ui_frame();
    check("MOTION FULL: said when a turn finds no free place", str_eq(ui.msg, "MOTION FULL") && !mo.full);
    track_clear(&trk[1]);
    check("CLEAR TRACK (and CLR SEQ / CLR ALL): its motion cleared too", motion_count(1) == 0u && motion_count(0) >= 1u);
    transport_req = 2;
    ui_frame();
}

/* parameter locks (2026-10-24): CLEAR TRACK and TOOLS CLR* remove a track's locks with its motion; MOTION CLEAR
 * keeps them; INIT ALL leaves an empty bank; other tracks' locks are kept */
static void test_clears_and_locks(void)
{
    uint32_t ok;
    ui_host_init();
    lock_set(2, 4, P_E1, 100);
    lock_set(5, 6, P_FCUT, 20);
    motion_add(2, 1, P_E2, 3);
    motion_add(5, 1, P_E2, 3);
    track_clear(&trk[2]);                             /* CLEAR TRACK 3 (REC held on SEQ, YES) */
    ok = lock_count(2) == 0u && motion_count(2) == 0u && lock_count(5) == 1u && motion_count(5) == 1u;
    check("CLEAR TRACK: the track's locks and motion gone, the other tracks' kept", ok);
    motion_clear(5);                                  /* MOTION's CLEAR */
    check("MOTION CLEAR: the track's motion gone, its locks kept", motion_count(5) == 0u && lock_count(5) == 1u);
    lock_set(1, 0, P_E3, 9);
    seq_clear_all();                                  /* TOOLS CLR* */
    check("TOOLS CLR*: every track's locks gone", mo.b.count == 0u);
    lock_set(1, 0, P_E3, 9);
    init_all();                                       /* TOOLS INIT* */
    check("INIT ALL: an empty bank", mo.b.count == 0u && lock_count(1) == 0u);
}

/* the MOTION page: PLAY, EVENTS, CLEAR with its dialog; screens */
static void test_motion_page(void)
{
    ui_host_init();
    seq_open("MOTION");
    check("SEQ reaches the MOTION page", !ui.home && str_eq(cur_page()->title, "MOTION"));
    snap_page("motion/empty");
    motion_add(0, 0, P_E1, 20);
    motion_add(0, 4, P_E1, 60);
    motion_add(0, 9, P_PAN, -30);
    transport_req = 1;
    ui_frame();
    ui.force = 1;
    snap_page("motion/events");
    turn(EN_K1, -1);
    ui_frame();
    check("MOTION KNOB 1 left: PLAY OFF", !motion_on(0));
    turn(EN_K1, 1);
    ui_frame();
    check("MOTION KNOB 1 right: PLAY ON", motion_on(0));
    turn(EN_K4, 1);
    ui_frame();
    check("MOTION KNOB 4: asks before clearing", ui.confirm == 2u && motion_count(0) == 3u);
    snap_page("motion/confirm");
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    check("the dialog: OCT- keeps the motion", !ui.confirm && motion_count(0) == 3u);
    turn(EN_K4, 1);
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("the dialog: OCT+ clears the track's motion", !ui.confirm && motion_count(0) == 0u);
    transport_req = 2;
    ui_frame();
}

static void rec_hold(void)                           /* REC held 0.8 s (1 ms per tick), then let go */
{
    uint32_t i;
    fm1_in.buttons |= 1u << panel.btn[B_REC];
    for (i = 0; i < 800; i++)
        ui_input();
    release_all();
    ui_frame();
}
static void song_slot_saved(uint32_t s, const char *pat)   /* slot s: track 1 playing pat */
{
    uint32_t i;
    memset(trk[0].step, 0, sizeof trk[0].step);
    for (i = 0; pat[i]; i++)
        trk[0].step[i].on = pat[i] != '.';
    project_save(s);
}
static void test_song_page(void)
{
    ui_host_init();
    memset(proj_slot, 0, sizeof proj_slot);
    seq_open("SONG");
    check("SEQ reaches the SONG page", !ui.home && str_eq(cur_page()->title, "SONG"));
    snap_page("song/empty");
    turn(EN_K1 + 1, 1);
    ui_frame();
    check("SONG: KNOB 2 on the + row adds row 1 (A x1)", chain.cfg.count == 1u && chain.cfg.row[0].slot == 0u &&
          chain.cfg.row[0].repeat == 1u);
    turn(EN_K1 + 1, 1);
    ui_frame();
    turn(EN_K1 + 2, 3);
    ui_frame();
    check("SONG: KNOB 2 SLOT, KNOB 3 REPEAT", chain.cfg.row[0].slot == 1u && chain.cfg.row[0].repeat == 4u);
    turn(EN_K1, 1);
    ui_frame();
    turn(EN_K1 + 2, 1);
    ui_frame();
    check("SONG: the next + row: a row from the previous slot (B x1)", chain.cfg.count == 2u &&
          chain.cfg.row[1].slot == 1u && chain.cfg.row[1].repeat == 1u);
    turn(EN_K1, 5);
    ui_frame();
    check("SONG: KNOB 1 stops at the + row", ui.song_row == 2u);
    turn(EN_K1 + 3, 1);
    ui_frame();
    check("SONG: KNOB 4 LOOP ON", chain.cfg.loop == 1u);
    snap_page("song/rows");
}
static void test_song_play_ui(void)
{
    uint32_t b;
    ui_host_init();
    memset(proj_slot, 0, sizeof proj_slot);
    song_slot_saved(0, "x...x...x...x...");
    trk[0].p[P_SLEN] = 7;
    seq_open("SONG");
    tap(B_PLAY);
    check("SONG: PLAY with no rows: ADD A SONG ROW", !song.playing && str_eq(ui.msg, "ADD A SONG ROW"));
    chain.cfg.count = 2;
    chain.cfg.row[0] = (chain_row_t){0, 2};
    chain.cfg.row[1] = (chain_row_t){1, 1};
    tap(B_PLAY);
    check("SONG: PLAY with an empty slot: PATTERN B EMPTY", !song.playing && str_eq(ui.msg, "PATTERN B EMPTY"));
    chain.cfg.row[1].slot = 0;
    tap(B_PLAY);
    for (b = 0; b < 4u; b++)
        ui_frame();
    check("SONG: PLAY starts the song", song.playing && chain.running && trk[0].p[P_SLEN] == 16);
    ui.msg_t = 0;                                    /* (the header: the row playing) */
    ui.force = 1;
    snap_page("song/playing");
    turn(EN_K1 + 2, 1);
    ui_frame();
    check("SONG: an edit while it plays: STOP TO EDIT", chain.cfg.row[0].repeat == 2u && str_eq(ui.msg, "STOP TO EDIT"));
    seq_open("PATTERN");
    turn(EN_K1, 1);
    ui_frame();
    check("PATTERN while a song plays: STOP TO EDIT", trk[0].p[P_SLEN] == 16 && str_eq(ui.msg, "STOP TO EDIT"));
    seq_open("STEP");
    keys(1u << 2);
    ui_frame();
    keys(0);
    ui_frame();
    check("STEP grid while a song plays: STOP TO EDIT, the step unchanged", !trk[0].step[1].on &&
          str_eq(ui.msg, "STOP TO EDIT"));
    tap(B_PLAY);
    ui_frame();
    check("PLAY again: the song stops, LEN back", !song.playing && !chain.running && trk[0].p[P_SLEN] == 7);
}
static void test_song_play_twice(void)
{
    ui_host_init();
    memset(proj_slot, 0, sizeof proj_slot);
    song_slot_saved(0, "x...............");
    chain.cfg.count = 1;
    chain.cfg.row[0] = (chain_row_t){0, 1};
    seq_open("SONG");
    press(B_PLAY);
    ui_input();                                      /* armed, the ISR has not started it yet */
    release_all();
    press(B_PLAY);
    ui_input();                                      /* stopped again before it began */
    release_all();
    render_mix(0, 0, CTL);
    render_mix(0, 0, CTL);
    check("SONG: PLAY twice before it began: nothing playing, nothing armed", !song.playing && !chain_busy());
}
static void test_song_delete(void)
{
    ui_host_init();
    seq_open("SONG");
    chain.cfg.count = 3;
    chain.cfg.row[0] = (chain_row_t){0, 1};
    chain.cfg.row[1] = (chain_row_t){1, 2};
    chain.cfg.row[2] = (chain_row_t){2, 3};
    ui.song_row = 1;
    rec_hold();
    check("SONG: REC held on a row asks DELETE ROW", ui.confirm == 3u);
    snap_page("song/delete");
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("SONG: OCT+ deletes it, the later rows move up", chain.cfg.count == 2u && chain.cfg.row[1].slot == 2u &&
          chain.cfg.row[1].repeat == 3u);
    ui.song_row = 2;
    rec_hold();
    check("SONG: REC held on the + row asks CLEAR SONG", ui.confirm == 4u);
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("SONG: OCT+ clears the song", chain.cfg.count == 0u && ui.song_row == 0u);
}

static void name_type(uint32_t key)                  /* one key tap (key index from F3) */
{
    keys(1u << key);
    ui_frame();
    keys(0);
    ui_frame();
}
static void project_page(void)
{
    uint32_t k;
    for (k = 0; k < 8u && (ui.home || page_id(cur_page(), 0) != G_SLOT); k++)
        tap(B_SAVE);
}
static void save_knob(void)                          /* SAVE: GO, and GO again */
{
    turn(EN_K1 + 3, 1);
    ui_frame();
    turn(EN_K1 + 3, 1);
    ui_frame();
}
static void test_name_save(void)
{
    char b[NAME_LEN + 1u];
    ui_host_init();
    memset(proj_slot, 0, sizeof proj_slot);
    project_page();
    save_knob();
    check("SAVE saves at once (no NAME screen), the project unnamed", !name_on() && project_used(0) &&
          project_name(0, b) && !b[0]);
    turn(EN_K1 + 1, 1);
    ui_frame();
    check("NAME knob on an unnamed slot: NAME opens, prefilled PROJECT A", name_on() && str_eq(nm.s, "PROJECT A"));
    snap_page("name/abc");
    while (nm.len) {                                 /* C# (key 8): DELETE */
        nm.cur = nm.len;
        name_type(8);
    }
    name_type(0);                                    /* F3: AB -> A */
    name_type(0);                                    /* again within 0.8 s: B */
    host_ticks += 900u * 1000u * FM1_TICKS_PER_US;   /* 0.9 s: kept */
    ui_frame();
    name_type(2);                                    /* G3: CD -> C */
    host_ticks += 900u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    name_type(3);                                    /* G#3: SPACE */
    name_type(10);                                   /* D#4: 123 */
    snap_page("name/123");
    name_type(0);                                    /* 1 */
    name_type(2);                                    /* 2 */
    check("NAME: multi-tap, the timeout, SPACE, 123", str_eq(nm.s, "BC 12") && nm.cur == 5u);
    name_type(1);                                    /* F#3: left */
    name_type(8);                                    /* DELETE: the 1 */
    check("NAME: cursor left, DELETE", str_eq(nm.s, "BC 2") && nm.cur == 3u);
    turn(EN_K1, -3);
    ui_frame();
    turn(EN_K1 + 1, 1);
    ui_frame();
    check("NAME: KNOB 1 the cursor, KNOB 2 the character", nm.cur == 0u && nm.s[0] == 'C');
    turn(EN_K1, 10);
    ui_frame();
    name_type(3);                                    /* a trailing space: dropped when written */
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("NAME OCT+: the slot renamed (ends trimmed), the current project's name too", !name_on() &&
          project_name(0, b) && str_eq(b, "CC 2") && str_eq(chain.name, "CC 2"));
    project_page();
    ui.force = 1;
    snap_page("name/project");
    turn(EN_K1 + 1, 1);
    ui_frame();
    check("NAME knob: renames the selected slot, prefilled with its name", name_on() && str_eq(nm.s, "CC 2"));
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    check("NAME OCT-: cancelled, nothing written", !name_on() && str_eq(chain.name, "CC 2"));
    turn(EN_K1, 1);                                  /* slot B: empty */
    ui_frame();
    turn(EN_K1 + 1, 1);
    ui_frame();
    check("NAME knob on an empty slot: EMPTY SLOT", !name_on() && str_eq(ui.msg, "EMPTY SLOT"));
}
static void test_name_keys_silent(void)
{
    uint32_t a;
    ui_host_init();
    project_page();
    project_save(0);
    transport_req = 1;
    ui_frame();
    transport_req = 0;
    name_open(NK_RENAME, 0);
    song.rec = 1u;
    a = hit_age(&trk[0]);
    name_type(0);                                    /* F3: track 1's key */
    press(B_FX);
    ui_frame();
    name_type(1);                                    /* F#3 with FX held: not PERFORM */
    release_all();
    ui_frame();
    check("NAME: the keys never sound, record or start PERFORM", hit_age(&trk[0]) == a && !perf_held &&
          !trk[0].step[0].on && !trk[0].step[1].on && str_eq(nm.s, "PROJECT AA"));
}
static void test_name_stop_to_save(void)
{
    char b[NAME_LEN + 1u];
    ui_host_init();
    memset(proj_slot, 0, sizeof proj_slot);
    project_page();
    project_save(0);
    name_open(NK_RENAME, 0);
    transport_req = 1;
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("NAME OCT+ while playing: STOP TO SAVE, the screen stays", name_on() && project_name(0, b) && !b[0] &&
          str_eq(ui.msg, "STOP TO SAVE"));
    tap(B_PLAY);
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("... stopped (PLAY works in NAME): renamed", !name_on() && project_name(0, b) && str_eq(b, "PROJECT A"));
    name_open(NK_RENAME, 0);
    name_type(0);
    tap(B_HOME);
    ui_frame();
    check("NAME: HOME cancels", !name_on() && project_name(0, b) && str_eq(b, "PROJECT A"));
}

static void test_song_row_after_load(void)
{
    uint32_t i;
    ui_host_init();
    seq_open("SONG");
    chain.cfg.count = 10;
    for (i = 0; i < 10u; i++)
        chain.cfg.row[i] = (chain_row_t){1, 2};
    ui.song_row = 10;                                /* the + row of a 10-row song */
    chain.cfg.count = 1;                             /* a LOAD brings a 1-row song */
    turn(EN_K1 + 1, 1);
    ui_frame();
    check("SONG after a LOAD of a shorter song: a turn on + adds row 2, the song valid",
          chain.cfg.count == 2u && chain_valid(&chain.cfg) && chain.cfg.row[1].repeat == 1u && ui.song_row <= 2u);
}
static void test_name_message_ends(void)
{
    uint32_t i;
    ui_host_init();
    project_page();
    project_save(0);
    name_open(NK_RENAME, 0);
    ui_message("STOP TO SAVE");
    for (i = 0; i < 60u; i++)
        ui_frame();
    check("NAME: a message in its title goes after a while", ui.msg_t == 0u);
    name_close();
}

static void test_reson_model_skips_full(void)
{
    uint32_t k;
    ui_host_init();
    trk[1].p[P_RMODEL] = RS_CHORD;
    trk[2].p[P_RMODEL] = RS_CHORD;                    /* CHORD full (2) */
    for (k = 0; k < NPAGES && (ui.home || !str_eq(cur_page()->title, "RESON")); k++)
        tap(B_FX);
    TSEL->p[P_RMODEL] = RS_PIPE;
    turn(EN_K1, 1);
    ui_frame();
    check("RESON MODEL: past a full CHORD the knob reaches MODAL", TSEL->p[P_RMODEL] == RS_MODAL);
    trk[3].p[P_RMODEL] = RS_MODAL;                    /* MODAL full too (tracks 1 and 4) */
    song.sel = 4;
    TSEL->p[P_RMODEL] = RS_PIPE;
    turn(EN_K1, 1);
    ui_frame();
    check("RESON MODEL: CHORD and MODAL full: stays, says why", TSEL->p[P_RMODEL] == RS_PIPE &&
          (str_eq(ui.msg, "MODAL: 2 TRACKS MAX") || str_eq(ui.msg, "RESON: 4 TRACKS MAX")));
}
static void test_modal_load_clamp(void)
{
    uint32_t k, n = 0;
    ui_host_init();
    for (k = 0; k < 3u; k++)
        trk[k].p[P_RMODEL] = RS_MODAL;
    project_save(0);
    project_load(0);
    for (k = 0; k < NTRK; k++)
        n += trk[k].p[P_RMODEL] == RS_MODAL;
    check("a project with 3 MODAL tracks loads with 2 (the 3rd STRNG)", n == 2u && trk[2].p[P_RMODEL] == RS_STRNG);
}

static void test_phys_screens(void)
{
    uint32_t k;
    ui_host_init();
    TSEL->p[P_RMODEL] = RS_MODAL;
    TSEL->p[P_RSTRCT] = 110;
    for (k = 0; k < NPAGES && (ui.home || !str_eq(cur_page()->title, "RESON")); k++)
        tap(B_FX);
    ui.force = 1;
    snap_page("phys/reson_modal");
    check("RESON with MODAL draws", !ui.home && str_eq(cur_page()->title, "RESON"));
}

/* FILTER: two pages first in FX (TYPE CUT RESO ENV, DECAY), the graph per TYPE */
static void test_filter_screens(void)
{
    static const char *const SHOT[FT_N] = {"filter/off", "filter/lp", "filter/bp", "filter/hp", "filter/notch"};
    uint32_t k, ty;
    int16_t *vp;
    ui_host_init();
    for (k = 0; k < NPAGES && (ui.home || cur_page()->fam != FAM_FX); k++)
        tap(B_FX);
    check("FX: the first page is FILTER 1/2 (TYPE CUT RESO ENV)",
          str_eq(cur_page()->title, "FILTER") && str_eq(page_desc(cur_page(), 0, &vp)->label, "TYPE") &&
          str_eq(page_desc(cur_page(), 3, &vp)->label, "ENV"));
    TSEL->p[P_FCUT] = 70;
    TSEL->p[P_FRESO] = 90;
    TSEL->p[P_FENV] = 30;
    for (ty = 0; ty < FT_N; ty++) {
        TSEL->p[P_FTYPE] = (int16_t)ty;
        ui.force = 1;
        snap_page(SHOT[ty]);
    }
    page_turn(1);
    ui.force = 1;
    snap_page("filter/decay");
    check("FILTER 2/2 holds DECAY", str_eq(cur_page()->title, "FILTER") && str_eq(page_desc(cur_page(), 0, &vp)->label, "DECAY"));
    TSEL->p[P_LFO1 + LF_DEST] = 17;
    for (k = 0; k < NPAGES && (ui.home || cur_page()->fam != FAM_LFO); k++)
        tap(B_LFO);
    page_turn(1);
    ui.force = 1;
    snap_page("filter/lfo_fcut");
    {
        char v[8];
        const char *u;
        param_format(&TP[P_LFO1 + LF_DEST], 17, v, &u);
        check("LFO DEST 17 reads F.CUT", str_eq(v, "F.CUT"));
    }
}

/* INSERT (insert.c, from Skiff / Felucca 1.5): two pages after FX (DIST and the sends), before the SLICER: TYPE A B
 * C (A B C named by the TYPE), then MIX and SRR; the graph per TYPE */
static void test_insert_screens(void)
{
    static const char *const SHOT[IT_N] = {"insert/off", "insert/soft", "insert/hard", "insert/fold", "insert/fuzz",
                                           "insert/crush", "insert/phasr", "insert/flang", "insert/chor"};
    uint32_t k, ty;
    int16_t *vp;
    ui_host_init();
    for (k = 0; k < NPAGES && (ui.home || page_id(cur_page(), 0) != P_ITYPE); k++)
        tap(B_FX);
    check("FX: INSERT 1/2 after FX (TYPE A B C), OFF by default",
          str_eq(cur_page()->title, "INSERT") && page_id(cur_page(), 0) == P_ITYPE && page_id(cur_page(), 3) == P_IC &&
              str_eq(page_desc(cur_page(), 1, &vp)->label, "A") && TSEL->p[P_ITYPE] == IT_OFF);
    turn(EN_K1, 1);
    ui_frame();
    check("INSERT TYPE: one step right is SOFT; A B C read DRIVE TONE LEVEL", TSEL->p[P_ITYPE] == IT_SOFT &&
          str_eq(page_desc(cur_page(), 1, &vp)->label, "DRIVE") && str_eq(page_desc(cur_page(), 2, &vp)->label, "TONE") &&
          str_eq(page_desc(cur_page(), 3, &vp)->label, "LEVEL"));
    TSEL->p[P_SRR] = 30;
    for (ty = 0; ty < IT_N; ty++) {
        TSEL->p[P_ITYPE] = (int16_t)ty;
        ui.force = 1;
        snap_page(SHOT[ty]);
    }
    TSEL->p[P_ITYPE] = IT_CRUSH;
    ui_frame();
    check("INSERT on CRUSH: A B C read BITS RATE LPF", str_eq(page_desc(cur_page(), 1, &vp)->label, "BITS") &&
          str_eq(page_desc(cur_page(), 2, &vp)->label, "RATE") && str_eq(page_desc(cur_page(), 3, &vp)->label, "LPF"));
    page_turn(1);
    ui.force = 1;
    snap_page("insert/mix_srr");
    check("INSERT 2/2: MIX (100 % by default) and SRR (OFF by default)",
          str_eq(cur_page()->title, "INSERT") && page_id(cur_page(), 0) == P_IMIX && page_id(cur_page(), 1) == P_SRR &&
              TP[P_IMIX].def == 127 && TP[P_SRR].def == 0);
    turn(EN_K2, -200);
    ui_frame();
    {
        char v[12];
        const char *u = 0;
        param_format(&TP[P_SRR], TSEL->p[P_SRR], v, &u);
        check("SRR turned down to 0 reads OFF", TSEL->p[P_SRR] == 0 && str_eq(v, "OFF"));
    }
    check("INSERT 2/2 KNOB 3: the track's SHIFT (Plan 2 R7), 0 by default, its label whole in the column",
          page_id(cur_page(), 2) == P_SHIFT && str_eq(page_desc(cur_page(), 2, &vp)->label, "SHIFT") &&
              TSEL->p[P_SHIFT] == 0 && md_text_w(&MD_F3, 2, "SHIFT") <= 59 - 2);
    turn(EN_K1 + 2, 200);
    ui_frame();
    k = (uint32_t)TSEL->p[P_SHIFT];
    turn(EN_K1 + 2, -400);
    ui_frame();
    check("SHIFT turns -50 .. +50 (NUDGE's range), the selected track's only",
          k == 50u && TSEL->p[P_SHIFT] == -50 && trk[(song.sel + 1u) % NTRK].p[P_SHIFT] == 0);
    TSEL->p[P_SHIFT] = 25;
    ui.force = 1;
    snap_page("insert/mix_srr_shift");
    check("INSERT 2/2 KNOB 4: SRC (moved from PATTERN), 0 STEP", page_id(cur_page(), 3) == P_SRC && TSEL->p[P_SRC] == 0);
    seq_open("PATTERN");
    check("PATTERN KNOB 4: the same SHIFT (25 as INSERT set it)", page_id(cur_page(), 3) == P_SHIFT &&
          str_eq(page_desc(cur_page(), 3, &vp)->label, "SHIFT") && TSEL->p[P_SHIFT] == 25);
    turn(EN_K1 + 3, -5);
    ui_frame();
    check("PATTERN KNOB 4 turns it: INSERT reads the same", TSEL->p[P_SHIFT] == 20);
    snap_page("insert/pattern_shift");
    TSEL->p[P_SHIFT] = 0;
    tap(B_SEQ);                                      /* PATTERN's second page: SWRES */
    {
        char v[16];
        const char *u;
        param_format(&TP[P_SWRES], TSEL->p[P_SWRES], v, &u);
        check("PATTERN 2/2 KNOB 1: the track's SWRES, 1/16 by default, its label whole in the column, the rest empty",
              str_eq(cur_page()->title, "PATTERN") && page_id(cur_page(), 0) == P_SWRES &&
                  str_eq(page_desc(cur_page(), 0, &vp)->label, "SWRES") && TSEL->p[P_SWRES] == 0 && str_eq(v, "1/16") &&
                  md_text_w(&MD_F3, 2, "SWRES") <= 59 - 2 && page_id(cur_page(), 1) == 0xFF &&
                  page_id(cur_page(), 2) == 0xFF && page_id(cur_page(), 3) == 0xFF);
        turn(EN_K1, 5);
        ui_frame();
        param_format(&TP[P_SWRES], TSEL->p[P_SWRES], v, &u);
        check("SWRES turns to 1/8 (its end), the selected track's only", TSEL->p[P_SWRES] == 1 && str_eq(v, "1/8") &&
              trk[(song.sel + 1u) % NTRK].p[P_SWRES] == 0);
        snap_page("seq/pattern_swres");
        turn(EN_K1, -5);
        ui_frame();
        check("SWRES turns back to 1/16", TSEL->p[P_SWRES] == 0);
    }
    TSEL->p[P_ITYPE] = IT_OFF;
}

/* INIT SOUND resets the FILTER (spec §3) and the sound (the power-on kit's) */
static void test_initsnd_filter(void)
{
    uint32_t k;
    ui_host_init();
    TSEL->p[P_FTYPE] = FT_HP;
    TSEL->p[P_FCUT] = 40;
    TSEL->p[P_FENV] = -20;
    TSEL->p[P_E0] = 9;
    TSEL->p[P_SHIFT] = -30;                          /* SHIFT: the track's timing, not its sound */
    TSEL->p[P_IMIX] = 60;
    for (k = 0; k < NPAGES && (ui.home || !str_eq(cur_page()->title, "TOOLS")); k++) {
        tap(B_SAVE);                                 /* (SAVE opens its pages on the release: 2026-10-26) */
    }
    turn(EN_K1 + 1, 1);                              /* INIT SOUND: one detent arms, */
    ui_frame();
    turn(EN_K1 + 1, 1);                              /* a second acts */
    ui_frame();
    check("INIT SOUND resets the FILTER (TYPE OFF, CUT 127, ENV 0)",
          TSEL->p[P_FTYPE] == FT_OFF && TSEL->p[P_FCUT] == 127 && TSEL->p[P_FENV] == 0 && TSEL->p[P_FDEC] == 40);
    check("INIT SOUND: the power-on kit's sound (TUNE back, SET from KIT_SET, PLAY CHOP)",
          TSEL->p[P_E0] == DMODELS[DM_SMPL].edit[0].def && TSEL->p[P_E4] == KIT_SET[0] && TSEL->p[P_SPLAY] == 1);
    check("INIT SOUND keeps SHIFT (a timing param, on PATTERN and INSERT; not the sound's) and the INSERT",
          TSEL->p[P_SHIFT] == -30 && TSEL->p[P_IMIX] == 60);
}

/* the knobs follow the screen: while the PERFORM screen shows (FX held, a layer key held, or the PAGE), they are
 * its macros, never the page under it; when it goes, the macros snap back (user report 2026-10-08, PAGE mode) */
static void test_perform_knobs_follow_screen(void)
{
    uint32_t f, i, ch = 0, mode;
    for (mode = 0; mode < 2u; mode++) {              /* 0: HOLD, 1: PAGE */
        int16_t tb[P_COUNT];
        ui_host_init();
        settings.perfpage = (uint32_t)mode;
        tap(B_EDIT);                                 /* SOUND under it */
        for (f = 0; f < 600u; f++) {                 /* FX held past the hold time: the PERFORM screen */
            press(B_FX);
            ui_frame();
        }
        keys(1u << 1);                               /* a black key: the layer's (REPEAT 1/8) */
        press(B_FX);
        ui_frame();
        release_all();                               /* FX let go, the key still held */
        keys(1u << 1);
        ui_frame();
        if (mode) {
            press(B_SEQ);                            /* PAGE: another page under it (a page button) closes the PAGE
                                                      * (SELECT turns none under PERFORM: fixes 2026-10-21 item 7) */
            keys(1u << 1);
            ui_frame();
            release_all();
            keys(1u << 1);
            ui_frame();                              /* (SEQ: its page on the release; a plain button under the
                                                      * layer, spec 2026-10-31 §3) */
        }
        memcpy(tb, TSEL->p, sizeof tb);
        turn(EN_K1, 3);
        turn(EN_K1 + 2, 3);
        keys(1u << 1);
        ui_frame();
        for (i = 0; i < P_COUNT; i++)
            ch |= TSEL->p[i] != tb[i] && ui.layer;
        ch |= ui.layer && (!perf_k[0] || !perf_k[2]);  /* (while it shows: the turns are the macros') */
        keys(0);                                     /* the key let go: the screen goes, the macros off */
        ui_frame();
        ui_frame();
        ch |= ui.layer || perf_k[0] || perf_k[2];
    }
    check("PERFORM shown (FX or a layer key held, or PAGE): the knobs are its macros, not the page under it", !ch);
}

/* bug 2026-10-10 ("the PERFORM knobs change the page's knobs"): FX and a layer key held into the menu, the menu
 * closed with both still held: FX is dead (no map), the key keeps the screen and the knobs. A knob turn then must not
 * mark the dead FX open: once the key is let go the screen goes with it, and the knobs edit the page again with the
 * page shown (never the page under a PERFORM screen) */
static void test_perform_dead_knob(void)
{
    uint32_t mode, i, bad = 0;
    for (mode = 0; mode < 2u; mode++) {
        int16_t tb[P_COUNT];
        ui_host_init();
        settings.perfpage = mode;
        tap(B_EDIT);                                 /* SOUND under it */
        keys(1u << 1);                               /* FX + a black key: the layer's (REPEAT 1/8) */
        fx_hold_frames(3);
        for (i = 0; i < 1000u && !ui.menu; i++) {    /* HOME held too: the menu */
            fm1_in.buttons |= 1u << panel.btn[B_HOME];
            fx_hold_frames(1);
        }
        fm1_in.buttons &= ~(1u << panel.btn[B_HOME]);
        fx_hold_frames(2);
        menu_close();
        fx_hold_frames(3);                           /* FX still held (dead), the key still held */
        turn(EN_K2, 3);                              /* the key's screen: CRUSH */
        fx_hold_frames(2);
        keys(0);                                     /* the key let go, FX still held */
        fx_hold_frames(3);
        memcpy(tb, TSEL->p, sizeof tb);
        turn(EN_K1, 3);
        fx_hold_frames(2);
        for (i = 0; i < P_COUNT; i++)
            bad |= ui.layer && TSEL->p[i] != tb[i];
        bad |= ui.layer;                             /* a dead FX hold shows no map */
        release_all();
        ui_frame();
    }
    check("FX dead (held through the menu), its layer key let go: no PERFORM screen over the page the knobs edit", !bad);
}

/* user 2026-10-08: on every SEQ page (STEP PATTERN MOTION SONG) and on HOME's TRACKS mode (not armed) the 16 white
 * keys are the selected track's steps in the bank (a tap: on / off, OCT+ held + a key: accent); they play nothing and select
 * nothing; OCT+ / OCT- change the bank; the key LEDs show the steps. The track: ALGO (or TRACKS' KNOB 1) */
static void test_step_keys_everywhere(void)
{
    static const char *const SEQ[4] = {"STEP", "PATTERN", "MOTION", "SONG"};
    uint32_t p, k;
    for (p = 0; p < 5u; p++) {
        uint32_t a2, a3, was;
        const char *name = p < 4u ? SEQ[p] : "TRACKS";
        char what[96];
        ui_host_init();
        for (k = 0; k < NSTEP; k++)
            trk[1].step[k].on = trk[1].step[k].acc = 0;
        trk[1].p[P_SLEN] = 32;
        if (p < 4u) {
            seq_open(SEQ[p]);
        } else {
            open_tracks();                           /* HOME's TRACKS mode */
        }
        turn(EN_ALGO, 1);                            /* track 2, nothing played */
        ui_frame();
        a2 = hit_age(&trk[1]);
        a3 = hit_age(&trk[2]);
        was = trk[1].step[2].on;
        keys(1u << STEP_KEY[2]);                     /* the third white key: step 3 */
        ui_frame();
        keys(0);
        ui_frame();
        snprintf(what, sizeof what, "%s: white key 3 toggles step 3 of the selected track, plays / selects nothing", name);
        check(what, trk[1].step[2].on == !was && song.sel == 1 && hit_age(&trk[1]) == a2 && hit_age(&trk[2]) == a3 &&
              song.seq_mode == 1u && led_lit(14u + STEP_KEY[2]));
        tap(B_OCTUP);                                /* bank 2: steps 17..32 */
        grid_acc(STEP_KEY[0]);                       /* OCT+ held + the key: accent (item 1) */
        snprintf(what, sizeof what, "%s: OCT+ alone is the bank; OCT+ held + a key accents the step", name);
        check(what, ui.bank == 1u && trk[1].step[16].on && trk[1].step[16].acc);
    }
}

/* REC is no mute key (spec §4): on HOME's TRACKS mode REC held + a white key toggles a step (nothing armed), REC
 * + top C# / D# change no MUTE setting; the release is a REC tap (arms); a long REC hold there asks nothing */
static void test_tracks_rec_mutes(void)
{
    uint32_t k;
    ui_host_init();
    settings.mutebar = 0;
    open_tracks();
    press(B_REC);
    ui_frame();
    keys(1u << KEY_TRK_KEY[3]);
    press(B_REC);
    ui_frame();
    keys(0);
    press(B_REC);
    ui_frame();
    keys(1u << 22);                                  /* top D# */
    press(B_REC);
    ui_frame();
    keys(0);
    press(B_REC);
    ui_frame();
    check("TRACKS: REC held + key 4 mutes nothing (step 4 toggled), + top D# sets no MUTE mode",
          trk[3].p[P_MUTE] == 0 && settings.mutebar == 0u && trk[0].step[3].on && !ui.confirm && mix_mode());
    release_all();
    ui_frame();
    check("TRACKS: REC let go: a tap (track 1 armed)", song.rec == 1u);
    transport_req = 2;
    ui_frame();
    for (k = 0; k < 60u; k++) {                      /* REC held 1.2 s alone */
        host_ticks += 20u * 1000u * FM1_TICKS_PER_US;
        press(B_REC);
        ui_frame();
    }
    release_all();
    ui_frame();
    check("TRACKS: a long REC hold asks nothing", !ui.confirm);
    transport_req = 2;
    ui_frame();
}

/* FM: SOUND 1/4 MODEL TUNE DECAY INDEX, 2/4 RATIO MDEC SWEEP FBK, 3/4 VEL LVL PAN NOTE, 4/4 CHOKE; the graph shows the
 * ratio and its sidebands */
static uint32_t fm_graph_lit(void)               /* lit pixels right of the model's name: the sideband bars */
{
    uint32_t n = 0, x, y;
    for (y = Y_GRAPH + 30u; y < Y_GRAPH + 100u; y++)
        for (x = 100u; x < 236u; x++)
            n += fb[y * 240u + x] != 0;
    return n;
}

/* review fix: the FM graph keeps clear of CHOKE / SAMPLE LAYER, and INDEX 0 (a pure sine) shows no sidebands */
static uint32_t fm_graph_area(uint32_t y0, uint32_t y1)   /* lit pixels at x 100..235 of rows y0..y1 (graph rows) */
{
    uint32_t n = 0, x, y;
    for (y = Y_GRAPH + y0; y < Y_GRAPH + y1; y++)
        for (x = 100u; x < 236u; x++)
            n += fb[y * 240u + x] == C_INK;
    return n;
}

static uint32_t fm_sidebands_lit(void)               /* lit pixels above the graph's baseline, outside the carrier */
{
    uint32_t y, x, yb = 0, n = 0;
    for (y = Y_GRAPH; y < 240u && !yb; y++) {         /* the baseline: a row lit across x 100..235 */
        uint32_t c = 0;
        for (x = 100u; x < 236u; x++)
            c += fb[y * 240u + x] == C_INK;
        if (c >= 130u)
            yb = y;
    }
    for (y = yb > 60u ? yb - 60u : 0u; y < yb; y++)
        for (x = 100u; x < 236u; x++)
            if (x != 117u && x != 118u)
                n += fb[y * 240u + x] == C_INK;
    return yb ? n : 0xFFFFFFFFu;
}

/* KTRX: SOUND 1/4 holds MODEL TUNE DECAY SWEEP, 2/4 SDEC PUNCH NOISE SUB; the graph draws the pitch and the level,
 * SWEEP raising the pitch curve (more lit rows high in the graph); CHOKE and the layer's label stay out of it */
static uint32_t ktrx_high_lit(void)                  /* lit pixels in the graph's upper half (the pitch above ~2 oct) */
{
    return fm_graph_area(60u, 92u);                   /* (screen rows 134..165: under the title) */
}

/* ---- KEYS (spec §5) */
/* an SCL tap turns KEYS on (its LED, the top bar KEYS F3) and off; the 27 keys play the selected track chromatically
 * (a drum transposed: nt = NOTE - 60, F3 = 53); OCT- / OCT+ shift by an octave, -2..+2; KEYS selects no track */
static void test_keys_map_oct(void)
{
    char b[16];
    uint32_t k, a, ok = 1;
    ui_host_init();
    host_smpl_def(&trk[0]);                          /* PLAY KEY: chromatic (the kit's CHOP plays chops) */
    tap(B_SCL);
    check("KEYS: an SCL tap turns it on: the SCL LED lit, the top bar KEYS F3, the keys KEYS' (seq_mode 3)",
          ui.keys && led_on(panel.btn[B_SCL]) && head_mode(b) && str_eq(b, "KEYS F3") && song.seq_mode == 3u);
    for (k = 0; k < 27u; k++) {
        a = hit_age(&trk[0]);
        keys(1u << k);
        ui_frame();
        keys(0);
        ui_frame();
        ok &= hit_age(&trk[0]) != a && trk[0].nt == (int32_t)k - 7;
    }
    check("KEYS: key k (0 = F3) hits the selected drum transposed to NOTE 53 + k (nt k - 7), every key", ok);
    check("KEYS: the keys select no track (HOME)", song.sel == 0);
    tap(B_OCTUP);
    tap(B_OCTUP);
    tap(B_OCTUP);
    keys(1u);
    ui_frame();
    keys(0);
    ui_frame();
    check("KEYS: OCT+ three times: +2 octaves at most (F3's key plays F5, nt +17), KEYS F5, OCT+ lit",
          song.octave == 2 && trk[0].nt == 17 && head_mode(b) && str_eq(b, "KEYS F5") && led_on(panel.btn[B_OCTUP]));
    for (k = 0; k < 5u; k++)
        tap(B_OCTDN);
    keys(1u);
    ui_frame();
    keys(0);
    ui_frame();
    check("KEYS: OCT- five times: -2 octaves at most (F1, nt -31), KEYS F1",
          song.octave == -2 && trk[0].nt == -31 && head_mode(b) && str_eq(b, "KEYS F1"));
    tap(B_SCL);
    a = hit_age(&trk[0]);
    k = hit_age(&trk[3]);
    keys(1u << KEY_TRK_KEY[3]);
    ui_frame();
    keys(0);
    ui_frame();
    check("KEYS off: the LED dark, no KEYS in the top bar, the keys are the pads again: the selected track plays, no select (pads, user 2026-12-09)",
          !ui.keys && !led_on(panel.btn[B_SCL]) && !head_mode(b) && song.sel == 0 && song.seq_mode == 4u &&
              hit_age(&trk[0]) != a && hit_age(&trk[3]) == k);
    song.rec = 0xFFu;                                /* every track armed: still the pads (no REC ALL, 2026-12-10) */
    song.seq_mode = seq_mode_now();
    a = hit_age(&trk[0]);
    k = hit_age(&trk[3]);
    keys(1u << KEY_TRK_KEY[3]);
    ui_frame();
    keys(0);
    ui_frame();
    check("KEYS off, every track armed: still the pads, the selected track plays, no select (seq_mode 4)",
          song.sel == 0 && song.seq_mode == 4u && hit_age(&trk[0]) != a && hit_age(&trk[3]) == k);
}

/* Review Focus 3: with KEYS on, FX held (PERFORM), TRACKS, COMP, the menu and NAME keep their keys */
static void test_keys_owners(void)
{
    uint32_t a;
    int16_t duck;
    ui_host_init();
    host_smpl_def(&trk[0]);
    tap(B_SCL);
    press(B_FX);
    ui_frame();
    keys(1u << 4);                                   /* A3 with FX held */
    fx_hold_frames(2);
    check("KEYS + FX held: the key is PERFORM's (track 3 repeating while held), no note",
          ((perf_held >> (PF_T1 + 2u)) & 1u) && !trk[0].v[0].active);
    keys(0);
    fx_hold_frames(1);
    release_all();
    ui_frame();
    open_tracks();                                   /* HOME's TRACKS mode, nothing armed: its step grid */
    keys(1u << STEP_KEY[2]);
    ui_frame();
    keys(0);
    ui_frame();
    check("KEYS + TRACKS: a white key is the track's step (seq_mode 1), no note",
          mix_mode() && song.seq_mode == 1u && trk[0].step[2].on && !trk[0].v[0].active);
    open_comp(0);
    duck = trk[3].p[P_DUCK];
    keys(1u << KEY_TRK_KEY[3]);
    ui_frame();
    keys(0);
    ui_frame();
    check("KEYS + COMP: a white key ducks its track, no note", comp_mode() && trk[3].p[P_DUCK] != duck &&
          !trk[0].v[0].active);
    hold(B_HOME);                                    /* the menu */
    check("KEYS + the menu: the keys are not KEYS' (as without it)", ui.menu && !keys_mode() && song.seq_mode == 4u);
    hold(B_HOME);
    project_page();
    project_save(0);
    name_open(NK_RENAME, 0);
    a = trk[0].v[0].age;
    name_type(7);                                    /* C4 */
    check("KEYS + NAME: the keys type, no note", name_on() && song.seq_mode == 1u && trk[0].v[0].age == a);
    name_close();
}

/* main.c's UBOOT (OCT- + OCT+ held 5 s): under KEYS both buttons stay visible; pressed together the octave is back */
static void test_keys_oct_uboot(void)
{
    uint32_t both;
    ui_host_init();
    tap(B_SCL);
    seq_open("STEP");
    both = (1u << panel.btn[B_OCTDN]) | (1u << panel.btn[B_OCTUP]);
    press(B_OCTDN);
    press(B_OCTUP);
    ui_input();
    check("KEYS: OCT- + OCT+ together: the octave back where it was, both buttons visible to main.c (UBOOT), no bank",
          song.octave == 0 && (fm1_in.buttons & both) == both && ui.bank == 0);
    release_all();
}

/* ---- live record (spec §6) */
/* a track records ON + NOTE only: holding its key writes no TIE (PLAY KEY: chromatic) */
static void test_keys_live_rec_drum(void)
{
    track_t *t = &trk[0];
    ui_host_init();
    host_smpl_def(t);
    memset(t->step, 0, sizeof t->step);
    tap(B_SCL);
    song.rec = 1u;
    transport_req = 1;
    seq_play_to(0, 2);
    keys(1u << 9);                                   /* D4, held into step 6 */
    ui_frame();
    seq_play_to(0, 5);
    keys(0);
    ui_frame();
    check("KEYS live record, a drum: ON + NOTE (D4: nt +2) on the nearest step, no TIE on the steps held through",
          t->step[2].on && t->step[2].nt == 2 && !t->step[3].tie && !t->step[3].on && !t->step[4].tie &&
          !t->step[4].on);
    transport_req = 2;
    ui_frame();
}

/* bug 2026-10-10: a step the grid keys turn on is C4 (tap, hold, hold + knob), whatever KEYS played last (FMPC-1:
 * every track; the last KEYS note went to ACID's new steps) */
static void test_step_key_note_drum(void)
{
    track_t *t;
    ui_host_init();
    t = TSEL;
    host_smpl_def(t);                                /* PLAY KEY: D4 is a note */
    memset(t->step, 0, sizeof t->step);
    tap(B_SCL);                                      /* KEYS: D4 played */
    keys(1u << 9);
    ui_frame();
    keys(0);
    ui_frame();
    tap(B_SCL);
    open_step_page();
    grid_hold(WHITE[0], 0);                          /* tap */
    grid_acc(WHITE[1]);                              /* OCT+ held: an accent */
    grid_hold_turn(WHITE[2], 3, -2);                 /* hold + KNOB 4 */
    keys(0);
    ui_frame();
    check("a step the grid keys turn on (tap, hold, hold + knob) is C4 after KEYS played D4",
          t->key_nt == 2 && t->step[0].on && t->step[1].on && t->step[2].on && t->step[0].nt == 0 && t->step[1].nt == 0 &&
              t->step[2].nt == 0);
}

/* bug 2026-10-10: no last KEYS note carries over a LOAD or a cleared pattern */
static void test_key_note_reset(void)
{
    uint32_t k, ok = 1;
    ui_host_init();
    project_save(0);
    for (k = 0; k < NTRK; k++)
        trk[k].key_nt = 5;
    project_load(0);
    for (k = 0; k < NTRK; k++)
        ok &= trk[k].key_nt == 0;
    check("LOAD: every track's last KEYS note back to C4", ok);
    trk[2].key_nt = 5;
    track_clear(&trk[2]);
    check("a track's pattern cleared (CLEAR TRACK, CLR PATTERN): its last KEYS note back to C4", trk[2].key_nt == 0);
    for (k = 0; k < NTRK; k++)
        trk[k].key_nt = 5;
    seq_clear_all();
    for (ok = 1, k = 0; k < NTRK; k++)
        ok &= trk[k].key_nt == 0;
    check("CLR*: every track's last KEYS note back to C4", ok);
}

/* bug 2026-10-10: live record of a drum key (or MIDI) writes the step's NOTE as C4 (the hit sounded at C4): a NOTE
 * left on an off step (a step-record REST, TIME -> REST) does not come back */
static void test_rec_hit_drum_note(void)
{
    track_t *t = &trk[0];
    ui_host_init();
    memset(t->step, 0, sizeof t->step);
    t->step[3].nt = 7;                               /* off, a NOTE left on it */
    song.rec = 1u;
    transport_req = 1;
    seq_play_to(0, 3);
    keys(1u << 0);                                   /* F3: track 1's key (HOME, KEYS off) */
    ui_frame();
    keys(0);
    ui_frame();
    check("drum live record onto a step holding a NOTE: ON at C4", t->step[3].on && t->step[3].nt == 0);
    transport_req = 2;
    ui_frame();
}

/* ---- step record (spec §6) */
static void srec_open(void)                          /* track 1 on PLAY KEY, KEYS, STEP, stopped; a REC tap: step record */
{
    ui_host_init();
    host_smpl_def(TSEL);
    memset(TSEL->step, 0, sizeof TSEL->step);
    tap(B_SCL);
    seq_open("STEP");
    tap(B_REC);
}
static void srec_turn(uint32_t knob, int32_t d)      /* one detent, 0.1 s after the last (no acceleration) */
{
    turn(EN_K1 + knob, d);
    host_ticks += 100u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
}

static void test_srec_keys(void)
{
    char b[16];
    track_t *t;
    srec_open();
    t = TSEL;
    check("step record: a REC tap on STEP (KEYS, stopped) starts it at step 1: STEP REC 01, REC lit, still STEP, nothing armed",
          ui.srec && ui.sr_cur == 0u && head_mode(b) && str_eq(b, "STEP REC 01") && led_on(panel.btn[B_REC]) &&
          !ui.home && cur_page()->scope == SC_GRID && song.rec == 0u);
    t->step[0].micro = 25;                           /* (step record has no timing: micro 0) */
    keys(1u << 7);                                   /* C4 */
    ui_frame();
    check("step record: a key writes its note to the cursor step (ON, C4, micro 0), the cursor waits for its release",
          t->step[0].on && !t->step[0].tie && t->step[0].nt == 0 && !t->step[0].micro && ui.sr_cur == 0u);
    keys(0);
    ui_frame();
    check("step record: let go: the cursor moves on (STEP REC 02)", ui.sr_cur == 1u && head_mode(b) &&
          str_eq(b, "STEP REC 02"));
    keys(1u << 9);                                   /* D4 */
    ui_frame();
    keys(1u << 9 | 1u << 11);                        /* E4 before D4 is let go */
    ui_frame();
    check("step record: a key before the last one is let go: the new note on the next step",
          t->step[1].nt == 2 && t->step[2].on && t->step[2].nt == 4 && ui.sr_cur == 2u);
    keys(1u << 9);                                   /* E4 (the cursor's) let go */
    ui_frame();
    keys(0);                                         /* D4 let go */
    ui_frame();
    check("step record: the cursor's key let go moves it on, the earlier one does nothing", ui.sr_cur == 3u);
    tap(B_OCTUP);
    keys(1u << 7);
    ui_frame();
    keys(0);
    ui_frame();
    check("step record: OCT+ (KEYS): C5 on step 4, the track's last note C5", t->step[3].on && t->step[3].nt == 12 &&
          ui.sr_cur == 4u && song.octave == 1 && t->key_nt == 12);
}

static void test_srec_knobs(void)
{
    uint32_t k;
    track_t *t;
    srec_open();
    t = TSEL;
    t->step[2].on = 1;
    srec_turn(0, 1);
    srec_turn(0, 1);
    check("step record: KNOB 1 moves the cursor (step 3)", ui.sr_cur == 2u);
    srec_turn(1, 1);
    srec_turn(1, 1);
    srec_turn(1, 1);
    check("step record: KNOB 2 the cursor step's NOTE (+3: D#4)", t->step[2].nt == 3);
    srec_turn(2, 1);
    check("step record: KNOB 3 TIME: NOTE -> TIE", !t->step[2].on && t->step[2].tie);
    srec_turn(2, 1);
    check("step record: TIME: TIE -> REST", !t->step[2].on && !t->step[2].tie);
    srec_turn(2, 1);
    check("step record: TIME: REST is the end", !t->step[2].on && !t->step[2].tie);
    srec_turn(2, -1);
    srec_turn(2, -1);
    check("step record: TIME: back to NOTE", t->step[2].on && !t->step[2].tie);
    srec_turn(3, 1);
    check("step record: KNOB 4 VELO: 96 -> 104 (the next level up)", step_vel(&t->step[2]) == 104u);
    for (k = 0; k < 6u; k++)
        srec_turn(3, 1);
    check("step record: VELO: 127 is the end", step_vel(&t->step[2]) == 127u);
    srec_turn(3, -1);
    check("step record: VELO: back down a level (120)", step_vel(&t->step[2]) == 120u);
    for (k = 0; k < 20u; k++)
        srec_turn(3, -1);
    check("step record: VELO: 8 is the bottom", step_vel(&t->step[2]) == 8u);
    for (k = 0; k < 11u; k++)
        srec_turn(3, 1);
    check("step record: VELO: back at the default 96 (code 0)", step_vc(&t->step[2]) == 0u);
    tap(B_EDIT);
    check("step record: an EDIT tap writes a rest and moves on (no SOUND page)", !t->step[2].on && !t->step[2].tie &&
          ui.sr_cur == 3u && ui.srec && cur_page()->scope == SC_GRID);
    {                                                /* final review (ledger P1 T3): EDIT held, 0.3 s and 0.5 s (past
                                                      * the SAMPLES hold): the same rest, once; no SAMPLES list */
        uint32_t ms, ok = 1, c0;
        for (ms = 300; ms <= 500; ms += 200) {
            uint32_t tm;
            c0 = ui.sr_cur;
            t->step[c0].on = 1;
            t->step[c0].acc = 1;
            press(B_EDIT);
            ui_frame();
            for (tm = 10; tm < ms; tm += 10) {
                host_ticks += 10u * 1000u * FM1_TICKS_PER_US;
                fm1_in.buttons |= 1u << panel.btn[B_EDIT];
                ui_frame();
            }
            release_all();
            ui_frame();
            ok &= !t->step[c0].on && !t->step[c0].acc && ui.sr_cur == (c0 + 1u) % view_len(t) && ui.srec && !ui.slots &&
                  cur_page()->scope == SC_GRID;
        }
        check("step record: EDIT held 0.3 s / 0.5 s is the rest too (once, the cursor on; no SAMPLES list)", ok);
        ui.sr_cur = 3u;                              /* (back where the tap above left it) */
    }
    keys(1u << 7);                                   /* C4 on step 4, held ... */
    ui_frame();
    srec_turn(0, -1);                                /* ... while KNOB 1 moves the cursor back */
    keys(0);
    ui_frame();
    check("step record: a key let go after KNOB 1 moved the cursor moves it no further", ui.sr_cur == 2u &&
          t->step[3].on && t->step[3].nt == 0);
}

/* Review Focus 5: every way out ends step record; nothing is written after it */
static void test_srec_exits(void)
{
    track_t *t;
    uint32_t i;
    srec_open();
    tap(B_REC);
    check("step record ends: a REC tap (STEP stays, nothing armed)", !ui.srec &&
          cur_page()->scope == SC_GRID && song.rec == 0u);
    srec_open();
    press(B_PLAY);
    ui_frame();
    release_all();
    ui_frame();
    check("step record ends: PLAY (the transport starts)", !ui.srec && song.playing);
    srec_open();
    press(B_SEQ);
    ui_frame();
    release_all();
    ui_frame();
    check("step record ends: leaving the page (SEQ: PATTERN)", !ui.srec && cur_page()->graph == GR_STEPS);
    srec_open();
    tap(B_HOME);
    check("step record ends: HOME", !ui.srec && ui.home);
    srec_open();
    tap(B_SCL);
    check("step record ends: KEYS off", !ui.srec && !ui.keys);
    srec_open();
    turn(EN_ALGO, 1);
    ui_frame();
    check("step record ends: another track", !ui.srec && song.sel == 1);
    srec_open();
    transport_req = 1;                               /* as a MIDI Start or a song would */
    ui_frame();
    ui_frame();
    check("step record ends: the transport started elsewhere", !ui.srec && song.playing);
    srec_open();
    t = TSEL;
    keys(1u << 7);                                   /* C4 held ... */
    ui_frame();
    tap(B_REC);                                      /* ... over the end */
    keys(0);
    ui_frame();
    keys(1u << 9);                                   /* a key after the end */
    ui_frame();
    keys(0);
    ui_frame();
    check("step record: after its end no key writes a step (only C4 on step 1)", !ui.srec && t->step[0].on &&
          t->step[0].nt == 0 && !t->step[1].on && !t->step[1].tie);
    srec_open();
    for (i = 0; i < 1000u && !ui.menu; i++) {        /* HOME held: the menu */
        fm1_in.buttons |= 1u << panel.btn[B_HOME];
        ui_frame();
    }
    release_all();
    ui_frame();
    check("step record ends: the menu opened (REC dark under it)", ui.menu && !ui.srec && !led_on(panel.btn[B_REC]));
    menu_close();
    ui_frame();
    srec_open();
    press(B_FX);
    fx_hold_frames(500);                             /* PERFORM's layer: its keys, its knobs */
    check("step record ends: FX held (PERFORM's layer)", ui.layer && !ui.srec);
    release_all();
    ui_frame();
    check("step record: FX let go: still off, still STEP", !ui.srec && cur_page()->scope == SC_GRID);
    srec_open();
    name_open(NK_RENAME, 0);
    ui_frame();
    check("step record ends: NAME", !ui.srec);
    name_close();
    ui_frame();
    ui_host_init();
    seq_open("STEP");
    tap(B_REC);
    ui_frame();
    check("KEYS off: a REC tap on STEP: T1 armed, no play (STEP stays)", !ui.srec && song.rec == 1u &&
          !song.playing && cur_page()->scope == SC_GRID);
    transport_req = 2;
    ui_frame();
    ui_host_init();
    tap(B_SCL);
    seq_open("STEP");
    transport_req = 1;
    ui_frame();
    tap(B_REC);
    check("KEYS on, playing: a REC tap on STEP: T1 armed, no step record (STEP stays)", !ui.srec && song.rec == 1u &&
          cur_page()->scope == SC_GRID);
    transport_req = 2;
    ui_frame();
}

/* ---- ACID plan B: the display (spec §7) */
static uint16_t gpx(int32_t x, int32_t gy)          /* the screen pixel at x, graph row gy */
{
    return fb[(uint32_t)(Y_GRAPH + G_OY + gy) * 240u + (uint32_t)x];
}
/* the footer reads the steps the roll and the grid show: a song's row while a song runs */
static void test_foot_note_song(void)
{
    static step_t row[NSTEP];
    const step_t *keep;
    char b[16];
    track_t *t;
    ui_host_init();
    t = TSEL;
    host_smpl_def(t);                                /* PLAY KEY: notes (PLAY CHOP's footer says the chop) */
    memset(t->step, 0, sizeof t->step);
    t->step[3].on = 1;                               /* the track's own step 4: C4 */
    memset(row, 0, sizeof row);
    row[3].on = 1;                                   /* the song row's step 4: F4 */
    row[3].nt = 5;
    keep = chain.src[0].step[0];
    chain.src[0].step[0] = row;
    chain.slot = 0;
    chain.running = 1;
    ui.srec = 1;
    ui.sr_cur = 3;
    check("footer: in a song, the row's step (as the grid shows it): F4", foot_note(b) && str_eq(b, "F4"));
    ui.srec = 0;
    chain.running = 0;
    chain.src[0].step[0] = keep;
    check("footer: ... no song: the track's own (no note shown without step record or a held step)", !foot_note(b));
}

static uint32_t foot_lit(void)                       /* the breadcrumb's text where the note goes (x 120..199) */
{
    uint32_t n = 0, x, y;
    for (y = Y_CRUMB + 8u; y < Y_CRUMB + 18u; y++)
        for (x = 120u; x < 200u; x++)
            n += fb[y * 240u + x] == C_BG;
    return n;
}

/* the footer: the step held on the grid, or step record's cursor step: its note, + ACC SLD, or TIE; a drum's grid
 * shows step record's cursor framed */
static void test_foot_note(void)
{
    char b[16];
    uint32_t ms;
    track_t *t;
    ui_host_init();
    t = TSEL;                                        /* track 1, a drum */
    host_smpl_def(t);                                /* PLAY KEY: notes (PLAY CHOP's footer says the chop) */
    t->key_nt = 1;
    open_step_page();
    keys(1u << WHITE[1]);                            /* a tap: the step on (on the release) */
    ui_frame();
    check("footer: a step key just pressed (maybe a tap) shows no note", !foot_note(b));
    keys(0);
    ui_frame();
    keys(1u << WHITE[1]);                            /* then held past STEP_HOLD_MS */
    ui_frame();
    for (ms = 0; ms < STEP_HOLD_MS; ms += 50u) {
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    check("footer: a step held on the grid shows its note (a drum's new step: C4, not the last key note)",
          foot_note(b) && str_eq(b, "C4") && foot_lit() > 0u);
    keys(0);
    ui_frame();
    press(B_OCTUP);                                  /* OCT+ held + the key: its accent (item 1), held */
    ui_frame();
    keys(1u << WHITE[1]);
    for (ms = 0; ms < 100u; ms += 50u) {
        host_ticks += 50u * 1000u * FM1_TICKS_PER_US;
        ui_frame();
    }
    check("footer: accented with OCT+, held: C4 V127", foot_note(b) && str_eq(b, "C4 V127"));
    keys(0);
    ui_frame();
    release_all();
    ui_frame();
    check("footer: nothing held: no note", !foot_note(b) && !b[0] && foot_lit() == 0u);
    t->step[1].nt = 1;                               /* C#4 (as KEYS record writes it) */
    t->step[2].tie = 1;
    t->step[2].nt = -11;
    t->step[3].on = 1;
    tap(B_SCL);
    tap(B_REC);
    turn(EN_K1, 2);
    ui_frame();
    check("footer: step record's cursor step, a TIE: the note it holds (step 2's C#4, not its own unused C#3)",
          foot_note(b) && str_eq(b, "C#4 TIE"));
    check("drum grid: step record's cursor framed (step 3)", gpx(4 + 2 * 14 - 2, 40) == C_INK);
    turn(EN_K1, 1);
    ui_frame();
    check("footer: ... an ON step: C4", foot_note(b) && str_eq(b, "C4"));
    tap(B_REC);
}

static void test_grid_transposed_mark(void)
{
    ui_host_init();
    memset(TSEL->step, 0, sizeof TSEL->step);
    TSEL->step[1].on = 1;
    TSEL->step[1].nt = 3;
    TSEL->step[2].on = 1;
    open_step_page();
    ui.force = 1;
    ui_frame();
    check("drum grid: a transposed step (NOTE != C4) a small mark under its bar; a C4 step none",
          gpx(4 + 14 + 4, 30 + 42) == C_INK && gpx(4 + 2 * 14 + 4, 30 + 42) != C_INK);
}

/* ---- ACID plan B: the final review's fixes */
/* final review 2: KEYS off, armed: a hit recorded onto a TIE step plays (on, no TIE: acid_step reads TIE first) */
static void test_rec_hit_on_tie(void)
{
    track_t *t = &trk[0];
    ui_host_init();
    host_smpl_def(t);
    memset(t->step, 0, sizeof t->step);
    t->step[3].tie = 1;
    t->step[3].nt = 7;
    song.rec = 1u;
    transport_req = 1;
    seq_play_to(0, 3);
    keys(1u << 0);                                   /* F3: track 1's key (HOME, KEYS off) */
    ui_frame();
    keys(0);
    ui_frame();
    check("live record onto a TIE step: ON, the TIE cleared", t->step[3].on && !t->step[3].tie);
    transport_req = 2;
    ui_frame();
}

/* final review 3: LEN cut under a recording key's phrase start (8 -> 4, the key from step 7): the recording ends, the
 * loop's notes stay (no TIEs round and round) */
static void test_keys_live_rec_len_cut(void)
{
    track_t *t = &trk[0];
    uint32_t k, ok = 1;
    ui_host_init();
    host_smpl_def(t);
    memset(t->step, 0, sizeof t->step);
    t->p[P_SLEN] = 8;
    for (k = 0; k < 4u; k++) {
        t->step[k].on = 1;
        t->step[k].nt = (int8_t)k;
    }
    tap(B_SCL);
    song.rec = 1u;
    transport_req = 1;
    seq_play_to(0, 6);
    keys(1u << 7);                                   /* C4 on step 7, held */
    ui_frame();
    t->p[P_SLEN] = 4;
    for (k = 0; k < 1200u; k++)                      /* held over the 4 steps twice */
        ui_frame();
    keys(0);
    ui_frame();
    for (k = 0; k < 4u; k++)
        ok &= t->step[k].on && !t->step[k].tie && t->step[k].nt == (int8_t)k;
    check("KEYS live record: LEN cut under the held note's start: the loop's notes stay", ok);
    check("KEYS live record: ... the key's own note on step 7", t->step[6].on && t->step[6].nt == 0);
    t->p[P_SLEN] = 16;
    transport_req = 2;
    ui_frame();
}

/* final review 4: step record's EDIT rest clears the step's PROB RATCH ACC (a later key: a plain note) */
static void test_srec_rest_clears(void)
{
    track_t *t;
    srec_open();
    t = TSEL;
    t->step[0].on = 1;
    t->step[0].cond = 5;
    t->step[0].rat = 2;
    t->step[0].acc = 1;
    t->step[0].micro = 30;
    tap(B_EDIT);
    check("step record: EDIT's rest clears PROB, RATCH, ACC, MICRO", !t->step[0].micro && !t->step[0].on && !t->step[0].tie &&
          !t->step[0].cond && !t->step[0].rat && !t->step[0].acc && ui.sr_cur == 1u);
    srec_turn(0, -1);
    keys(1u << 7);
    ui_frame();
    keys(0);
    ui_frame();
    check("step record: a key on that rest: a plain note (no old PROB / RATCH)", t->step[0].on && !t->step[0].cond &&
          !t->step[0].rat);
    tap(B_REC);
}

/* final review 6: KEYS, STEP, a drum track: "REC: STEP RECORD" only where a REC tap starts it (stopped); playing (a REC
 * tap arms the track): KEYS alone */
static uint32_t hint_lit(int32_t x0)               /* the STEP grid's hint row (graph y 84..95) lit from x0 */
{
    uint32_t n = 0;
    int32_t x, y;
    for (y = 84; y < 96; y++)
        for (x = x0; x < 239; x++)                   /* (x 239: the frame's edge) */
            n += gpx(x, y) == C_INK;
    return n;
}
static void test_keys_hint_playing(void)
{
    uint32_t stopped, playing;
    int32_t x0;
    ui_host_init();
    tap(B_SCL);
    seq_open("STEP");
    ui.force = 1;
    ui_frame();
    x0 = md_text_w(&MD_F3, 2, "KEYS") + 6;
    stopped = hint_lit(x0);
    transport_req = 1;
    ui_frame();
    ui_frame();
    playing = hint_lit(x0);
    check("KEYS, STEP, stopped: the hint names REC: STEP RECORD", stopped > 40u);
    check("KEYS, STEP, playing: no REC: STEP RECORD (a REC tap arms)", playing == 0u);
    transport_req = 2;
    ui_frame();
    ui_frame();
}

/* final review 7: step record, two keys in one frame: one note, the highest (as the ISR sounds) */
static void test_srec_chord(void)
{
    track_t *t;
    srec_open();
    t = TSEL;
    keys(1u << 7 | 1u << 11);                        /* C4 + E4 at once */
    ui_frame();
    check("step record: a chord in one frame writes one step: the highest key (E4)",
          t->step[0].on && t->step[0].nt == 4 && !t->step[1].on && ui.sr_cur == 0u);
    keys(1u << 7);                                   /* E4 (the cursor's) let go */
    ui_frame();
    check("step record: ... its release moves the cursor on", ui.sr_cur == 1u);
    keys(0);
    ui_frame();
    check("step record: ... the other key's release moves nothing", ui.sr_cur == 1u && !t->step[1].on);
    tap(B_REC);
}

/* ---- CPU (spec 2026-10-11 §10): PRIO on the SOUND list after CHOKE; the CPU icon after an overload shed */

static void test_prio_sound_list(void)
{
    uint8_t ids[SND_N];
    uint32_t n, pi;
    ui_host_init();
    n = snd_list(TSEL, ids);
    check("PRIO: SAMPL's SOUND list: SET SLOT PLAY CUT first (Plan 2 R3), NOTE CHOKE PRIO, then its ATK SUS REL LOOP page",
          n == SND_N && ids[2] == P_SPLAY && ids[13] == P_CHOKE && ids[14] == P_PRIO && ids[16] == P_SATK);
    old_set_model(TSEL, DM_CYMB);
    for (pi = 0; pi < n && ids[pi] != P_PRIO; pi++)
        ;
    ui.home = 0;                                     /* the SOUND page with PRIO */
    ui.page = (uint8_t)(page_first(FAM_SND) + pi / 4u);
    ui.force = 1;
    ui_frame();
    turn(EN_K1 + pi % 4u, 1);
    ui_frame();
    check("PRIO: its knob sets LOW (the selected track), HIGH back", TSEL->p[P_PRIO] == 1 && trk[1].p[P_PRIO] == 0);
    snap_page("fixes/sound_prio");
    turn(EN_K1 + pi % 4u, -1);
    ui_frame();
    check("PRIO: ... and HIGH again", TSEL->p[P_PRIO] == 0);
}

static uint32_t head_alert(int32_t x0, int32_t x1)   /* the CPU chip's pixels (BG on the ink bar), rows 3..11 */
{
    uint32_t x, y, n = 0;
    for (y = 3; y < 12u; y++)
        for (x = (uint32_t)x0; x <= (uint32_t)x1; x++)
            n += fb[y * 240u + x] == C_BG;
    return n;
}

/* spec 2026-10-19-md-ui §5: the CPU chip right of T<n> (x 166..190), steady for 2 s after a shed */
static void test_cpu_icon(void)
{
    uint32_t a, b, ball, c, d;
    ui_host_init();
    fm1_ms = 5000;
    ui_frame();
    a = head_alert(166, 215);
    song.sheds++;                                    /* audio.c shed a voice */
    ui_frame();
    b = head_alert(166, 190);
    ball = head_alert(166, 215);
    snap_page("fixes/cpu_icon");
    fm1_ms = 6999;
    ui_frame();
    c = head_alert(166, 190);
    fm1_ms = 7000;
    ui_frame();
    d = head_alert(166, 215);
    check("CPU icon: none before a shed; the chip right of T<n> (x 166..190) after one", a == 0u && b > 10u && b == ball);
    check("CPU icon: shown for 2 s, then gone", c == b && d == 0u);
    fm1_ms = 8000;
    song.sheds += 3u;                                /* more sheds: shown again, 2 s from the last */
    ui_frame();
    fm1_ms = 9500;
    song.sheds++;
    ui_frame();
    fm1_ms = 11000;
    ui_frame();
    check("CPU icon: each shed shows it 2 s from then", head_alert(166, 190) == b);
    fm1_ms = 11500;
    ui_frame();
    check("CPU icon: ... and it goes", head_alert(166, 215) == 0u);
    srec_open();                                     /* STEP REC 01 before T1: the chip after T1 */
    fm1_ms = 20000;
    ui_frame();
    song.sheds++;
    ui_frame();
    check("CPU icon: in step record it keeps clear of STEP REC nn and T<n>", ui.srec && head_alert(166, 190) > 10u &&
                                                                           head_alert(137, 149) == 0u);
    snap_page("fixes/cpu_icon_step_rec");
    tap(B_REC);
    fm1_ms = 0;
    ui_frame();
}

/* review fix 5: MIDI LEARN on, EDIT held does nothing more than its tap (LEARN stays on); the tap as always */
static void test_edit_hold_in_learn(void)
{
    uint32_t k;
    ui_host_init();
    ml_toggle();
    check("(MIDI LEARN on)", ui.ml.on);
    tap(B_EDIT);
    check("LEARN: an EDIT tap opens SOUND as always, LEARN stays on", ui.ml.on && !ui.home &&
          cur_page()->fam == FAM_SND);
    k = ui.page;
    hold(B_EDIT);
    check("LEARN: EDIT held is the press's tap (the next SOUND page), LEARN stays on", ui.ml.on &&
          cur_page()->fam == FAM_SND && ui.page == k + 1u);
    ml_toggle();
    tap(B_EDIT);
}

/* the md-ui final review's deferred minors (2026-10-19) */
static uint32_t fb_diff(const uint16_t *a, uint32_t x0, uint32_t y0, uint32_t w, uint32_t h)   /* pixels changed */
{
    uint32_t x, y, n = 0;
    for (y = y0; y < y0 + h; y++)
        for (x = x0; x < x0 + w; x++)
            n += fb[y * 240u + x] != a[y * 240u + x];
    return n;
}

static void test_popups_keep_their_margins(void)
{
    static uint16_t a[240u * 240u];
    uint32_t i;
    ui_host_init();                                  /* the clear confirm: box x 28..211, y 82..156; its tab x 95..144 */
    trk[0].step[0].on = 1;
    open_step_page();
    ui.force = 1;
    ui_frame();
    memcpy(a, fb, sizeof a);
    fm1_in.buttons |= 1u << panel.btn[B_REC];
    for (i = 0; i < 800; i++)
        ui_input();
    release_all();
    ui_frame();
    check("confirm: nothing beside its tab, left of it or under its shadow is wiped",
          ui.confirm && fb_diff(a, 28, 76, 66, 6) + fb_diff(a, 146, 76, 66, 6) + fb_diff(a, 27, 76, 1, 84) +
          fb_diff(a, 27, 157, 186, 3) + fb_diff(a, 212, 76, 1, 84) == 0u);
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    ui_host_init();                                  /* TEMPO: box x 30..209, y 76..166; its tab x 95..144 */
    open_tracks();
    ui.force = 1;
    ui_frame();
    memcpy(a, fb, sizeof a);
    sel(1);
    ui_frame();
    check("TEMPO: nothing beside its tab, left of it or under its shadow is wiped",
          ui.bpm_t && fb_diff(a, 30, 70, 64, 6) + fb_diff(a, 146, 70, 64, 6) + fb_diff(a, 29, 70, 1, 98) +
          fb_diff(a, 29, 167, 182, 1) + fb_diff(a, 210, 70, 1, 98) == 0u);
    for (i = 0; i < 45u; i++)
        ui_frame();
}

static void test_song_rules_under_the_bar(void)
{
    ui_host_init();
    seq_open("SONG");
    ui.song_row = 0;
    ui.force = 1;
    ui_frame();
    check("SONG: the column rules start under the first row's bar (no stubs over it), and run down",
          fb_count(40, Y_GRAPH, 1, 3, C_INK) + fb_count(64, Y_GRAPH, 1, 3, C_INK) +
          fb_count(100, Y_GRAPH, 1, 3, C_INK) == 0u && fb_count(40, 100, 1, 60, C_INK) > 20u);
}

static void test_about_moves_only_the_logo(void)
{
    uint32_t k, px;
    ui_host_init();
    hold(B_HOME);
    for (k = 0; k < MI_ABOUT; k++) {
        turn(EN_SELECT, 1);
        ui_frame();
    }
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    host_blit_px = 0;
    fm1_ms += 70u;                                   /* the logo's next frame */
    ui_frame();
    px = host_blit_px;
    check("ABOUT: a logo frame sends the logo, not the whole screen", ui.menu == 2 && px > 0u && px < 240u * 70u);
    shot("build/ui_shots/boot/logo_about.ppm");
    check("ABOUT: the credits stay", fb_lit(80, 230) > 300);
    press(B_OCTDN);
    ui_frame();
    release_all();
    press(B_OCTDN);
    ui_frame();
    release_all();
}

/* owner 2026-10-22: ABOUT credits everyone whose work went into the firmware, its research and its pages; the credits
 * scroll under the fixed logo with SELECT (one row per detent, clamped at both ends; a scroll bar at the right), back
 * at the top whenever ABOUT opens. Rows of 14 px from y 78, eleven shown (78..228), x 6..228, the bar at x 232..234 */
#define AB_T_Y0 78u
#define AB_T_ROWS 11u

/* s in F3 at 2x anywhere in the credits' area (y 76..238), whole and 2 px clear of other ink: 1, its top-left */
static int about_text_at(const char *s, uint32_t *px, uint32_t *py)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, s) + 4u, h = 14u, x0, y0, x, y;
    int ok;
    cv_begin(w, h, C_BG);
    md_text(2, 2, &MD_F3, 2, s, C_INK);
    for (y0 = AB_T_Y0 - 2u; y0 + h <= 239u; y0++)
        for (x0 = 0; x0 + w <= 240u; x0++) {
            for (ok = 1, y = 0; y < h && ok; y++)
                for (x = 0; x < w && ok; x++)
                    ok = (fb[(y0 + y) * 240u + x0 + x] == C_INK) == (cv_px[y * w + x] == swap16(C_INK));
            if (ok) {
                *px = x0 + 2u;
                *py = y0 + 2u;
                return 1;
            }
        }
    return 0;
}

static void about_open(void)
{
    uint32_t k;
    ui_host_init();
    hold(B_HOME);
    for (k = 0; k < MI_ABOUT; k++) {
        turn(EN_SELECT, 1);
        ui_frame();
    }
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
}

static int about_layout_ok(void)                      /* the credits in their rows, clear of the frame and the bar */
{
    uint32_t r, ok = 1;
    ok &= fb_count(1, AB_T_Y0, 4, 239u - AB_T_Y0, C_INK) == 0u;           /* the left margin */
    ok &= fb_count(229, AB_T_Y0, 3, 239u - AB_T_Y0, C_INK) == 0u;         /* text .. bar */
    ok &= fb_count(235, AB_T_Y0, 4, 239u - AB_T_Y0, C_INK) == 0u;         /* bar .. the right edge */
    ok &= fb_count(1, AB_T_Y0 + AB_T_ROWS * 14u - 4u, 238, 239u - (AB_T_Y0 + AB_T_ROWS * 14u - 4u), C_INK) == 0u;
    for (r = 0; r < AB_T_ROWS; r++)                   /* each row's 4 px gap under its glyphs */
        ok &= fb_count(1, AB_T_Y0 + r * 14u + 10u, 228, 4, C_INK) == 0u;
    return (int)ok;
}

static void test_about_credits_scroll(void)
{
    static const char *const WHO[] = {"FORK: DEADACTIVE", "HORTATOR BY DEADACTIVE", "LEO KUROSHITA", "HUGELTON INSTRUMENTS",
                                      "GITHUB.COM/HUGELTON/FELUCCA", "MUTABLE", "EMILIE GILLET", "PLAITS", "STMLIB",
                                      "GRIDS", "STREAMS", "DAISYSP", "ELECTROSMITH", "SKIN", "RESON",
                                      "PIXEL FONT: DEADACTIVE", "LANDERS'", "GEARMULATOR",
                                      "SUSPECTS", "DSP56300", "ELEKTRON", "NOT AFFILIATED", "JIELI", "APACHE-2.0",
                                      "JL-UBOOT-TOOL", "KAGAIMIQ", "GRIGORYEV", "TERMINUS", "ZHEKOV", "FUKIAI",
                                      "UNIFRAKTUR", "WIEGEL", "GPL-3.0, NO WARRANTY"};
    uint32_t x, y, k, i, pos, ok = 1, okl = 1, found[sizeof WHO / sizeof WHO[0]] = {0}, px;
    uint16_t logo[60 * 76], snap[240 * 162];
    about_open();
    check("ABOUT: the first credit at the top (6, 78), the fork's under it",
          about_text_at("FMPC3000", &x, &y) && x == 6u && y == AB_T_Y0 &&
          about_text_at(FELUCCA_VERSION, &x, &y) && y == AB_T_Y0 + 14u &&
          about_text_at("FORK: DEADACTIVE", &x, &y) && y == AB_T_Y0 + 28u);
    check("ABOUT: the last credit not yet shown", !about_text_at("GPL-3.0, NO WARRANTY", &x, &y));
    check("ABOUT: the scroll bar's thumb at the top", fb_count(232, AB_T_Y0, 3, 6, C_INK) > 0u &&
          fb_count(232, 222, 3, 6, C_INK) == 0u);
    check("ABOUT: the credits in their rows, inside 240 px (top)", about_layout_ok());
    for (y = 0; y < 60u; y++)
        for (x = 0; x < 76u; x++)
            logo[y * 76u + x] = fb[(17u + y) * 240u + 82u + x];
    host_blit_px = 0;
    turn(EN_SELECT, 1);
    ui_frame();
    check("ABOUT: SELECT one detent: the credits one row up", !about_text_at("FMPC3000", &x, &y) &&
          about_text_at(FELUCCA_VERSION, &x, &y) && y == AB_T_Y0 &&
          about_text_at("FORK: DEADACTIVE", &x, &y) && y == AB_T_Y0 + 14u && host_blit_px > 0u);
    for (k = 0, y = 0; y < 60u; y++)
        for (x = 0; x < 76u; x++)
            k += fb[(17u + y) * 240u + 82u + x] != logo[y * 76u + x];
    check("ABOUT: the logo stays put while the credits scroll", k == 0u);
    turn(EN_SELECT, 2);
    ui_frame();
    check("ABOUT: two detents at once: two rows more (the fork's credit scrolled off)",
          !about_text_at("FORK: DEADACTIVE", &x, &y) && !about_text_at(FELUCCA_VERSION, &x, &y));
    turn(EN_SELECT, -3);
    ui_frame();
    check("ABOUT: three detents back: the top again", about_text_at("FMPC3000", &x, &y) &&
          y == AB_T_Y0);
    turn(EN_SELECT, -2);
    ui_frame();
    check("ABOUT: SELECT back at the top: it stays", about_text_at("FMPC3000", &x, &y) && y == AB_T_Y0);
    for (pos = 0; pos < 80u; pos++) {                  /* every position, row by row, to the end */
        okl &= about_layout_ok();
        for (i = 0; i < sizeof WHO / sizeof WHO[0]; i++)
            if (!found[i])
                found[i] = (uint32_t)about_text_at(WHO[i], &x, &y);
        turn(EN_SELECT, 1);
        ui_frame();
    }
    for (i = 0; i < sizeof WHO / sizeof WHO[0]; i++)
        if (!found[i]) {
            ok = 0;
            printf("      ABOUT: no %s\n", WHO[i]);
        }
    check("ABOUT: every credit shows somewhere on the way down", ok);
    check("ABOUT: the credits in their rows, inside 240 px (every position)", okl);
    check("ABOUT: at the end the last credit on the last row", about_text_at("GPL-3.0, NO WARRANTY", &x, &y) &&
          x == 6u && y == AB_T_Y0 + (AB_T_ROWS - 1u) * 14u);
    check("ABOUT: the scroll bar's thumb at the bottom", fb_count(232, AB_T_Y0, 3, 6, C_INK) == 0u &&
          fb_count(232, 222, 3, 6, C_INK) > 0u);
    memcpy(snap, fb + 77u * 240u, sizeof snap);
    host_blit_px = 0;
    turn(EN_SELECT, 3);
    ui_frame();
    check("ABOUT: SELECT past the end: clamped, nothing redrawn", !memcmp(snap, fb + 77u * 240u, sizeof snap) &&
          host_blit_px < 240u * 70u);
    host_blit_px = 0;
    fm1_ms += 70u;                                   /* the logo's next frame, scrolled */
    ui_frame();
    px = host_blit_px;
    check("ABOUT scrolled: a logo frame sends the logo alone, the credits stay", px > 0u && px < 240u * 70u &&
          !memcmp(snap, fb + 77u * 240u, sizeof snap));
    turn(EN_SELECT, -4);
    ui_frame();
    press(B_OCTDN);                                  /* back to the list, ABOUT again: the top */
    ui_frame();
    release_all();
    check("ABOUT: OCT- back to the list", ui.menu == 1u);
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    check("ABOUT reopened: the credits from the top", ui.menu == 2u &&
          about_text_at("FMPC3000", &x, &y) && y == AB_T_Y0);
    press(B_OCTDN);
    ui_frame();
    release_all();
    press(B_OCTDN);
    ui_frame();
    release_all();
    check("ABOUT: OCT- twice closes the menu", ui.menu == 0u);
}

/* fix 6 (owner, 2026-10-21): HOME's 4 boxes above PROJ are the bar position of a 4-bar cycle: always 4, the current bar
 * solid (1/16s since PLAY / 16, mod 4: the selected track's LEN or bank does not matter), advancing with the playhead,
 * box 1 again at every PLAY; stopped: box 1 (where PLAY starts) */
static int hbar_lit(uint32_t c)                       /* box c (x 6 + 13c, y 20, 10 x 6): 1 solid, 0 an outline, -1 else */
{
    uint32_t n = fb_count(6u + c * 13u, 20, 10, 6, C_INK);
    return n == 60u ? 1 : n == 28u ? 0 : -1;
}
static int hbar_only(uint32_t b)                      /* box b solid, the 3 others outlines */
{
    uint32_t c;
    int ok = 1;
    for (c = 0; c < 4u; c++)
        ok &= hbar_lit(c) == (c == b);
    return ok;
}
static void test_home_bar_cycle(void)
{
    uint32_t b, k, ok = 1;
    ui_host_init();
    TSEL->p[P_SLEN] = 16;                            /* one bank: the old boxes showed one */
    ui.force = 1;
    ui_frame();
    check("HOME bars: stopped, 4 boxes, bar 1 solid", ui.home && hbar_only(0));
    transport_req = 1;
    for (b = 0; b < 6u; b++) {                       /* 6 bars: 1 2 3 4 1 2, redrawn as they change (no force) */
        for (k = 0; k < 20000u && (gclk.cnt == 0xFFFFFFFFu || gclk.cnt < b * 16u + 3u); k++)
            ui_frame();
        ui_frame();
        ok &= hbar_only(b % 4u);
        if (!hbar_only(b % 4u))
            printf("      bar %u (1/16 %u): boxes %d %d %d %d\n", b, gclk.cnt, hbar_lit(0), hbar_lit(1), hbar_lit(2),
                   hbar_lit(3));
        if (b == 2u)
            shot("build/ui_shots/fixes/home_bar3.ppm");
    }
    check("HOME bars: playing, the current bar of 4 solid (1 2 3 4 1 2), the others outlines", ok);
    transport_req = 2;
    ui_frame();
    ui_frame();
    check("HOME bars: STOP, bar 1 again", hbar_only(0));
    TSEL->p[P_SLEN] = 64;                            /* 4 banks: still the bar, not the bank */
    transport_req = 1;
    ui_frame();                                      /* (PLAY taken: the count from 0) */
    for (k = 0; k < 20000u && (gclk.cnt == 0xFFFFFFFFu || gclk.cnt < 16u + 3u); k++)
        ui_frame();
    ui_frame();
    ok = hbar_only(1);
    if (!ok)
        printf("      LEN 64 (1/16 %u): boxes %d %d %d %d\n", gclk.cnt, hbar_lit(0), hbar_lit(1), hbar_lit(2), hbar_lit(3));
    transport_req = 1;                               /* PLAY again while playing: from bar 1 */
    ui_frame();
    ui_frame();
    if (!hbar_only(0))
        printf("      again (1/16 %u): boxes %d %d %d %d\n", gclk.cnt, hbar_lit(0), hbar_lit(1), hbar_lit(2), hbar_lit(3));
    check("HOME bars: LEN 64, bar 2 solid; PLAY again: bar 1", ok && hbar_only(0));
    transport_req = 2;
    ui_frame();
}

/* every engine's name 1..5 characters, the engine view's title (DMODELS' name) = N_MODEL (FMPC-1: SAMPL alone) */
static void test_model_names(void)
{
    uint32_t i, okl = 1;
    for (i = 0; i < NMODELS; i++) {
        size_t n = strlen(N_MODEL[i]);
        okl &= n >= 1u && n <= 5u && str_eq(DMODELS[i].name, N_MODEL[i]);
        if (!str_eq(DMODELS[i].name, N_MODEL[i]))
            printf("      %u: DMODELS %s, N_MODEL %s\n", (unsigned)i, DMODELS[i].name, N_MODEL[i]);
    }
    check("every engine's name: 1..5 characters, the engine view's title (DMODELS) = N_MODEL; SAMPL the one",
          okl && NMODELS == 1 && str_eq(N_MODEL[DM_SMPL], "SAMPL"));
}

/* s in F3 at 2x somewhere in the graph's area (the preset's band included), whole and 2 px clear of any other ink */
static int graph_has_text(const char *s)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, s) + 4u, h = 14u, x0, y0, x, y;
    int ok;
    cv_begin(w, h, C_BG);
    md_text(2, 2, &MD_F3, 2, s, C_INK);
    for (y0 = Y_GRAPH; y0 + h <= Y_GRAPH + H_GRAPH; y0++)
        for (x0 = 0; x0 + w <= 240u; x0++) {
            for (ok = 1, y = 0; y < h && ok; y++)
                for (x = 0; x < w && ok; x++)
                    ok = (fb[(y0 + y) * 240u + x0 + x] == C_INK) == (cv_px[y * w + x] == swap16(C_INK));
            if (ok)
                return 1;
        }
    return 0;
}

/* owner 2026-10-22: the engine view shows the model's place in the MODEL list, "#NN/NN" (FMPC-1: "#01/01"), with
 * CHOKE and LAYER on: the number whole, nothing over it */
static void test_engine_number(void)
{
    ui_host_init();
    song.sel = 0;
    open_snd_page(1);
    TSEL->p[P_CHOKE] = 2;
    TSEL->p[P_LLEVEL] = 100;
    ui.force = 1;
    ui_frame();
    check("engine view: SAMPL #01/01 (the MODEL list's one), whole and clear with CHOKE and LAYER",
          graph_has_text("#01/01") && sizeof MODEL_LIST / sizeof MODEL_LIST[0] == 1u);
}

/* ------------------------------------------------------------------ voicegraph (owner 2026-10-22) --- */
/* every engine view as FM's / ACID's / BDTRX's: the name left (F3 4x), "#NN/45" under it, VOICES / CHOKE / LAYER under
 * that, the graph right (x 100..235); a model with no graph of its own draws its rendered hit (ui_draw.c vg_step): the
 * voice's real sound, offline, on a scratch track, as min / max columns */

/* s in F3 at scale sc in the graph's area, whole and 2 px clear of any other ink: 1, its top-left in *px, *py (the
 * first such place, top to bottom) */
static int graph_text_at(const char *s, uint32_t sc, uint32_t *px, uint32_t *py)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, sc, s) + 4u, h = MD_F3.h * sc + 4u, x0, y0, x, y;
    int ok;
    cv_begin(w, h, C_BG);
    md_text(2, 2, &MD_F3, sc, s, C_INK);
    for (y0 = Y_GRAPH; y0 + h <= Y_GRAPH + H_GRAPH; y0++)
        for (x0 = 0; x0 + w <= 240u; x0++) {
            for (ok = 1, y = 0; y < h && ok; y++)
                for (x = 0; x < w && ok; x++)
                    ok = (fb[(y0 + y) * 240u + x0 + x] == C_INK) == (cv_px[y * w + x] == swap16(C_INK));
            if (ok) {
                *px = x0 + 2u;
                *py = y0 + 2u;
                return 1;
            }
        }
    return 0;
}

static int vg_drawn(uint32_t mi) { return mi < NMODELS; }   /* (the rendered hit's: every model) */

static void vg_settle(void)                          /* the rendered hit to its end: the frames' budgets at once */
{
    uint32_t k;
    for (k = 0; k < 4096u; k++) {
        vg_step(TSEL);
        if (!vg.run)
            break;
    }
}

static void engine_view_ready(void)                  /* a frame (the render starts), the render done, a frame */
{
    ui.force = 1;
    ui_frame();
    vg_settle();
    ui_frame();
}

static void vg_label(char *b, size_t n) { snprintf(b, n, "HIT / %u MS", (unsigned)vg.span); }

/* the layout, every model with CHOKE and LAYER on: the name left at 4x (the widest, 76 px, ends left of the graph),
 * the number under it, VOICES / CHOKE / LAYER under that, each whole, 2 px clear of all else; every model a graph; the
 * rendered hit's: columns, its span labelled (100 .. 1000 MS) */
static void test_vg_layout(void)
{
    static const uint16_t SPAN[] = {100, 150, 200, 300, 400, 500, 750, 1000};
    uint32_t i, k, ok = 1, okg = 1;
    char want[12], lab[20];
    ui_host_init();
    fx_slots_default();                              /* (no built-in samples: SAMPL plays the fixture's SAMPLE1) */
    song.sel = 0;
    open_snd_page(1);
    for (i = 0; i < NMODELS; i++) {
        uint32_t mi = MODEL_LIST[i], xn = 0, yn = 0, xx = 0, yy = 0, xv = 0, yv = 0, xc = 0, yc = 0, xl = 0, yl = 0;
        uint32_t lit, cols = 0, x, y, sp = 0, lx = 0, ly = 0;
        const char *vs = DMODELS[mi].voices > 1 ? "2 VOICES" : "1 VOICE";
        int found;
        host_smpl(TSEL);                             /* (chop 1 of the fixture's SAMPLE1) */
        TSEL->p[P_CHOKE] = 2;
        TSEL->p[P_LLEVEL] = 100;
        engine_view_ready();
        snap_page("voicegraph/sampl_choke_layer");
        snprintf(want, sizeof want, "#%02u/%02u", i + 1u, (unsigned)NMODELS);
        found = graph_text_at(N_MODEL[mi], 4, &xn, &yn) && graph_text_at(want, 2, &xx, &yy) &&
                graph_text_at(vs, 2, &xv, &yv) && graph_text_at("CHOKE 2", 2, &xc, &yc) &&
                graph_text_at("+ LAYER", 2, &xl, &yl);
        if (!found || xn != 4u || xx != 4u || xv != 4u || xc != 4u || xl != 4u || yy < yn + 22u || yv < yy + 12u ||
            yc < yv + 12u || yl < yc + 12u || xn + (uint32_t)md_text_w(&MD_F3, 4, N_MODEL[mi]) > 98u) {
            ok = 0;
            printf("      %s: name (%u,%u) %s (%u,%u) %s (%u,%u) CHOKE (%u,%u) LAYER (%u,%u)%s\n", N_MODEL[mi], xn, yn,
                   want, xx, yy, vs, xv, yv, xc, yc, xl, yl, found ? "" : " (not all found clear)");
        }
        lit = fb_count(100, Y_GRAPH + G_OY, 136, H_GRAPH - G_OY, C_INK);
        for (x = 100; x < 236u; x++) {                /* columns with 3+ px under the label: the waveform's */
            uint32_t n = 0;
            for (y = Y_GRAPH + G_OY + 22u; y < Y_GRAPH + H_GRAPH; y++)
                n += fb[y * 240u + x] == C_INK;
            cols += n >= 3u;
        }
        if (vg_drawn(mi)) {
            for (k = 0; k < sizeof SPAN / sizeof SPAN[0]; k++)
                sp |= vg.span == SPAN[k];
            vg_label(lab, sizeof lab);
            if (!sp || !graph_text_at(lab, 2, &lx, &ly) || lx != 100u || cols < 3u || lit < 60u || vg.ok != vg.sig) {
                okg = 0;
                printf("      %s: rendered hit: span %u (%s), label at (%u,%u), %u columns, %u lit\n", N_MODEL[mi],
                       (unsigned)vg.span, sp ? "ok" : "not one of the spans", lx, ly, cols, lit);
            }
        } else if (lit < 60u) {
            okg = 0;
            printf("      %s: its own graph: %u lit\n", N_MODEL[mi], lit);
        }
    }
    check("engine view: every model's name left (F3 4x), its number under it, VOICES / CHOKE / LAYER under that, "
          "each whole and clear (CHOKE and LAYER on)", ok);
    check("engine view: every model a graph right; the rendered hit: columns, the span "
          "labelled HIT / N MS", okg);
}

static void graph_copy(uint16_t *d) { memcpy(d, fb + Y_GRAPH * 240u, 240u * H_GRAPH * sizeof fb[0]); }

/* the same sound draws the same pixels: again after a knob went and came back, after the live state moved on (hits on
 * every track: the voices' ages and seeds), on a forced redraw; another knob value draws another hit (SAMPL on the
 * DRUMS chops) */
static void test_vg_deterministic(void)
{
    static const uint8_t M[] = {DM_HATC, DM_CYMB, DM_K808, DM_TOM, DM_KPUNC, DM_RIM, DM_SSNAP, DM_HNOIS};
    static uint16_t a[240 * H_GRAPH], b[240 * H_GRAPH], c[240 * H_GRAPH];
    uint32_t i, same = 1, differs = 0;
    for (i = 0; i < sizeof M; i++) {
        const param_desc_t *d = &DMODELS[DM_SMPL].edit[1];
        int16_t old;
        ui_host_init();
        fx_slots_default();
        song.sel = 0;
        open_snd_page(1);
        old_set_model(TSEL, M[i]);
        vg.sig = 0;
        engine_view_ready();
        graph_copy(a);
        old = TSEL->p[P_E1];
        TSEL->p[P_E1] = (int16_t)(old != d->max ? d->max : d->min);
        engine_view_ready();
        graph_copy(b);
        TSEL->p[P_E1] = old;
        engine_view_ready();
        graph_copy(c);
        same &= !memcmp(a, c, sizeof a);
        differs += memcmp(a, b, sizeof a) != 0;
        old_set_model(&trk[1], M[i]);
        old_set_model(&trk[2], DM_HATO);
        drum_hit(&trk[0], 127);
        drum_hit(&trk[1], 90);
        drum_hit(&trk[2], 127);
        render_mix(0, 0, 3000);
        vg.sig = 0;
        engine_view_ready();
        graph_copy(c);
        same &= !memcmp(a, c, sizeof a);
        ui.force = 1;
        ui_frame();
        graph_copy(c);
        same &= !memcmp(a, c, sizeof a);
        if (M[i] == DM_CYMB)
            snap_page("voicegraph/cymb_decay");
    }
    check("rendered hit: the same sound the same pixels (after a knob's round trip, live hits, a forced redraw)", same);
    check("rendered hit: another DECAY another picture", differs == sizeof M);
}

/* the render touches nothing live: every track, the song, the voices' age counter, the block counter, the RNG are the
 * same after a whole render of each sound (SAMPL on DRUMS chops): hits sounding on every track, and again once they
 * have all ended */
static void test_vg_state_untouched(void)
{
    static const uint8_t M[] = {DM_K808, DM_CYMB, DM_HNOIS, DM_CONGA};
    static track_t t0[NTRK];
    static song_t s0;
    uint32_t i, k, ok = 1, db0, age0, rng0, j;
    for (i = 0; i < 2u * sizeof M; i++) {
        uint32_t mi = M[i / 2u];
        ui_host_init();
        song.sel = 0;
        open_snd_page(1);
        for (k = 1; k < 3u; k++)
            old_set_model(&trk[k], k == 1u ? DM_CYMB : mi);
        old_set_model(TSEL, mi);
        for (k = 0; k < NTRK; k++)
            drum_hit(&trk[k], 100);
        render_mix(0, 0, 1000);
        for (j = 0; i % 2u && j < 200u; j++)          /* (all ended: 6 s) */
            render_mix(0, 0, 1323);
        memcpy(t0, trk, sizeof t0);
        memcpy(&s0, &song, sizeof s0);
        db0 = dblock;
        age0 = dvage;
        rng0 = rng_state;
        vg.sig = 0;
        vg_settle();
        if (memcmp(t0, trk, sizeof t0) || memcmp(&s0, &song, sizeof s0) || db0 != dblock || age0 != dvage ||
            rng0 != rng_state) {
            ok = 0;
            printf("      chop %u: the render changed live state\n", (unsigned)(mi - 1u));
        }
    }
    check("rendered hit: no live state touched (tracks, voices, song, ages, blocks, RNG)", ok);
}

/* the audio is bit for bit the same with the renders as without: a pattern on 7 tracks (SAMPL on DRUMS chops, sparse)
 * while the selected track (muted, no steps) runs through the chops, its engine view rendering each (the renders
 * interleaved with the audio blocks, as the ISR preempts the UI) */
static uint32_t vg_audio_run(int draw, uint32_t *rendered)
{
    static const uint8_t M[7] = {DM_HATC, DM_HATO, DM_CYMB, DM_TOM, DM_K808, DM_RIM, DM_COWB};
    static const uint16_t STEPS[7] = {0x0101, 0x0010, 0x0001, 0x0404, 0x4040, 0x1000, 0x0002};   /* (bit = step) */
    static int32_t l[256], r[256];
    uint32_t h = 2166136261u, f, k, i, w0;
    ui_host_init();
    for (k = 0; k < 7u; k++) {
        old_set_model(&trk[k], M[k]);
        memset(trk[k].step, 0, sizeof trk[k].step);
        for (i = 0; i < 16u; i++)
            trk[k].step[i].on = (STEPS[k] >> i) & 1u;
        trk[k].p[P_MUTE] = 0;
    }
    memset(trk[7].step, 0, sizeof trk[7].step);
    trk[7].p[P_MUTE] = 1;
    song.sel = 7;
    open_snd_page(1);
    vg.sig = 0;
    w0 = vg.work;
    transport_req = 1;
    for (f = 0; f < 700u; f++) {
        if (f % 15u == 0u)
            old_set_model(&trk[7], DM_K808 + (f / 15u) % 16u);
        ui_input();
        ui_leds();
        render_mix(l, r, 256);
        for (i = 0; i < 256u; i++)
            h = ((h ^ (uint32_t)l[i]) * 16777619u ^ (uint32_t)r[i]) * 16777619u;
        if (draw)
            ui_draw();
        render_mix(l, r, 256);
        for (i = 0; i < 256u; i++)
            h = ((h ^ (uint32_t)l[i]) * 16777619u ^ (uint32_t)r[i]) * 16777619u;
    }
    *rendered = vg.work - w0;
    return h;
}

static void test_vg_live_audio(void)
{
    uint32_t w1, w0, h1 = vg_audio_run(1, &w1), h0 = vg_audio_run(0, &w0);
    printf("     rendered hit: %u samples rendered beside the pattern (none without the view)\n", w1);
    check("rendered hit: the audio bit for bit the same with the engine view's renders as without", h1 == h0 &&
          w1 > 100000u && w0 == 0u);
}

/* progressive: at most VG_STEP samples a frame, a long voice over several frames, the graph as it was meanwhile (no
 * redraw until the render is done); idle frames render nothing and redraw nothing. The cost of each model's hit
 * (host instructions; the FM-1 at ~6.86 ns each, docs/PERFORMANCE.md) */
static void test_vg_budget(void)
{
    uint32_t f, w, maxw = 0, done = 0, blit_frames = 0, b, i, worst = 0;
    uint64_t i0, d, ins_max = 0, frame_max = 0;
    ui_host_init();
    song.sel = 0;
    open_snd_page(1);
    host_smpl_long(TSEL);                            /* (a long voice: SAMPLE1's chop 1 looping) */
    engine_view_ready();
    TSEL->p[P_E0] = (int16_t)(TSEL->p[P_E0] + 1);   /* another TUNE: a new render (as long), the old graph shown */
    vg.sig = 0;
    for (f = 0; f < 200u; f++) {
        w = vg.work;
        b = host_graph_blits;
        ui_frame();
        maxw = vg.work - w > maxw ? vg.work - w : maxw;
        blit_frames += host_graph_blits != b;
        if (!vg.run && vg.ok == vg.sig) {
            done = f + 1u;
            break;
        }
    }
    printf("     rendered hit: a looping SAMPL done in %u frames, %u samples a frame at most, the graph drawn in %u of them\n",
           done, maxw, blit_frames);
    check("rendered hit: progressive, at most VG_STEP samples a frame (a long voice over several frames)",
          maxw <= VG_STEP && done > 3u && done < 60u);
    check("rendered hit: the graph redrawn at the knob's frame and when the render is done, not while it runs",
          blit_frames <= 2u);
    w = vg.work;
    b = host_graph_blits;
    for (f = 0; f < 30u; f++)
        ui_frame();
    check("rendered hit: idle frames render nothing, redraw nothing", vg.work == w && host_graph_blits == b);
    for (i = 0; i < NMODELS; i++) {
        uint32_t mi = MODEL_LIST[i], n;
        if (!vg_drawn(mi))
            continue;
        host_smpl_long(TSEL);                        /* (SAMPL's longest: a looping chop, 1 s) */
        vg.sig = 0;
        w = vg.work;
        i0 = instr_now();
        vg_settle();
        d = instr_now() - i0;
        n = vg.work - w;
        printf("     %-5s %4u MS span, %6u samples, %8llu host instructions (%3llu a sample, ~%5.1f ms on the FM-1), "
               "%2u frames\n", N_MODEL[mi], (unsigned)vg.span, n, (unsigned long long)d,
               (unsigned long long)(n ? d / n : 0), (double)d * 6.86e-6, (n + VG_STEP - 1u) / VG_STEP);
        if (d > ins_max) {
            ins_max = d;
            worst = mi;
        }
        if (n && d * VG_STEP / n > frame_max)
            frame_max = d * VG_STEP / n;
    }
    printf("     rendered hit: the dearest hit %s %llu host instructions (~%.1f ms on the FM-1, over the frames); a "
           "frame's share at most ~%llu (~%.2f ms)\n", N_MODEL[worst], (unsigned long long)ins_max, (double)ins_max * 6.86e-6,
           (unsigned long long)frame_max, (double)frame_max * 6.86e-6);
    check("rendered hit: a frame's share of any model's render under 3 ms on the FM-1 (~437000 host instructions)",
          frame_max < 437000u);
}

/* ------------------------------------------------- Plan 2 Task 2: slot selection (R2 R3 R4) --- */
/* PRESETS steps the selected track's slot (P_E4: SET) 0..3, no wrap, empty slots included, previews its current chop and
 * says the slot (draw_msg: name, chops, seconds, its overview); EDIT held (TL_HOLD_MS) shows the SLOTS list in the graph
 * band (graph_slots: a row a slot, the tracks using it) while held: a white key 1..4 the slot, a black key previews a
 * chop; the first SOUND page is the SAMPLE page: SET SLOT PLAY CUT over the slot's info and overview waveform */
static int overlay_open(void) { return ui.menu || ui.confirm || name_on() || ui.mute || ui.tools; }
static int trk_sounds(uint32_t k)                     /* track k has a voice sounding */
{
    uint32_t i;
    for (i = 0; i < NDV; i++)
        if (trk[k].v[i].active)
            return 1;
    return 0;
}
static void quiet_all(void)                           /* every voice ended (the fixture's chops are short) */
{
    uint32_t i;
    for (i = 0; i < 400u; i++)
        render_mix(0, 0, CTL);
}
static void edit_hold_frames(uint32_t n)              /* EDIT held n frames (pressed before) */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_in.buttons |= 1u << panel.btn[B_EDIT];
        ui_frame();
    }
}
static void edit_hold_ms(uint32_t ms)                 /* EDIT pressed and held ms (1 ms a pass), then a frame */
{
    uint32_t i;
    press(B_EDIT);
    for (i = 0; i < ms; i++)
        ui_input();
    edit_hold_frames(1);
}
static void slot_preset_ready(uint32_t set)           /* the kit on the fixture's slots, T1 selected on SET set */
{
    ui_host_init();
    fx_slots_default();
    song.sel = 0;
    TSEL->p[P_E4] = (int16_t)set;
    quiet_all();
    ui_frame();
}

static void test_slot_presets(void)
{
    slot_preset_ready(0);
    turn(EN_PRESET, 1);
    ui_frame();
    check("PRESETS +1: T1 from SAMPLE1 to SAMPLE2", TSEL->p[P_E4] == 1);
    check("PRESETS: a popup with the slot's name and its chops (2 BASS 8 CHOPS)",
          ui.msg_t && strstr(ui.msg, "BASS") && strstr(ui.msg, "8 CHOPS") && ui.msg_slot == 2u);
    check("PRESETS: the track's current chop previewed (a voice on T1)", trk_sounds(0));
    ui.force = 1;
    ui_frame();
    snap_page("fixes/slot_popup");
    TSEL->p[P_E4] = 3;
    turn(EN_PRESET, 1);
    ui_frame();
    check("PRESETS +1 on SAMPLE4: stays SAMPLE4 (no wrap)", TSEL->p[P_E4] == 3);
    turn(EN_PRESET, -1);
    ui_frame();
    turn(EN_PRESET, -1);
    ui_frame();
    turn(EN_PRESET, -1);
    ui_frame();
    turn(EN_PRESET, -1);
    ui_frame();
    check("PRESETS -1 down to SAMPLE1, stays there", TSEL->p[P_E4] == 0);
}

static void test_slot_empty(void)
{
    uint32_t x, y, lit = 0;
    slot_preset_ready(2);                             /* SAMPLE3 DRUMS; SAMPLE4 empty in the fixture */
    turn(EN_PRESET, 1);
    ui_frame();
    check("PRESETS onto an empty slot: SAMPLE4, the popup says EMPTY", TSEL->p[P_E4] == 3 && ui.msg_t &&
          strstr(ui.msg, "EMPTY") && !trk_sounds(0));
    ui.force = 1;
    ui_frame();
    snap_page("fixes/slot_popup_empty");
    for (x = 0; x < 45u; x++)
        ui_frame();
    tap(B_EDIT);                                      /* the SAMPLE page over the empty slot */
    ui.force = 1;
    ui_frame();
    snap_page("fixes/slot_page_empty");
    for (y = Y_GRAPH + 2u; y < Y_GRAPH + H_GRAPH - 2u; y++)
        for (x = SW_X; x < SW_X + SW_W; x++)
            lit += fb[y * 240u + x] == C_INK;
    check("SAMPLE page, an empty slot: EMPTY on the left, no wave on the right", graph_has_text("EMPTY") && lit == 0u);
    song.sel = 1;                                     /* (T2: SAMPLE2's row inverted, SAMPLE4's plain) */
    edit_hold_ms(600);
    check("SLOTS with an empty slot: drawn, EMPTY in its row", ui.slots && graph_has_text("EMPTY"));
    release_all();
    ui_frame();
}

static void test_slot_edit_hold(void)
{
    uint32_t k;
    slot_preset_ready(0);
    tap(B_EDIT);
    k = ui.page;
    check("EDIT tap: the SOUND pages as before", !ui.home && cur_page()->fam == FAM_SND && !ui.slots);
    edit_hold_ms(600);
    check("EDIT held 600 ms: the SLOTS list (4 rows: the slots' names, the tracks using each)",
          ui.slots && !overlay_open() && graph_has_text("BASS") && graph_has_text("DRUMS") && graph_has_text("T2") &&
          graph_has_text("T3-8"));
    snap_page("fixes/slots_list");
    keys(1u << CUE_BK[2]);                            /* top key 3 */
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    check("SLOTS: top key 3 sets the selected track to SAMPLE3", TSEL->p[P_E4] == 2 && ui.slots);
    quiet_all();
    check("(every voice ended)", !trk_sounds(0));
    keys(1u << STEP_KEY[1]);                          /* white key 2: chop 2 */
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    check("SLOTS: white key 2 previews chop 2 (T1 sounds; its chop the current one)", trk_sounds(0) && TSEL->key_nt == 1);
    quiet_all();
    keys(1u << STEP_KEY[15]);                         /* white key 16: chop 16 (all 16 reachable) */
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    check("SLOTS: white key 16 previews chop 16", TSEL->key_nt == 15);
    release_all();
    ui_frame();
    check("EDIT let go: the list gone, the page as it was (no tap)", !ui.slots && ui.page == k);
    tap(B_EDIT);
    check("EDIT tap again: the next SOUND page", ui.page == k + 1u && !ui.slots);
}

/* Plan 2 Task 6: CHOP EDIT. The SLOTS list, the top key of the slot the track is on (again): the slot's chops; white keys /
 * SELECT pick (and audition), K1 K2 move the chop's cuts, K3 EQUAL N, K4 the audition LOOP; SAVE writes (stopped
 * only), EDIT held reverts, an EDIT tap backs out (the edits kept in RAM) */
static int graph_has_text_inv(const char *s);
static uint32_t ced_writes, ced_off, ced_n;
static uint8_t ced_hdr[32];
static int ced_fake_hdr(uint32_t k, uint32_t off, const uint8_t *p, uint32_t n)   /* (editor_sample.c's, faked) */
{
    (void)k;
    ced_writes++;
    ced_off = off;
    ced_n = n;
    memcpy(ced_hdr, p, n < 32u ? n : 32u);
    return 0;
}
static void ced_enter(uint32_t top)                    /* the list, top key n (the track's slot), EDIT let go */
{
    edit_hold_ms(600);
    keys(1u << CUE_BK[top]);
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    release_all();
    ui_frame();
}
static void test_chop_edit(void)
{
    uint32_t tl, c0, i, ok;
    int32_t pg;
    slot_preset_ready(2);                             /* SAMPLE3 DRUMS (16 chops), T1 on it */
    pg = ui.page;
    edit_hold_ms(600);
    keys(1u << CUE_BK[1]);                            /* another sample's top key: selects it, as before */
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    ok = TSEL->p[P_E4] == 1 && ui.slots == 1u && !ui.ced && graph_has_text("ITS TOP KEY AGAIN: CHOP EDIT") &&
         md_text_w(&MD_F3, 2, "ITS TOP KEY AGAIN: CHOP EDIT") <= 228 && md_text_w(&MD_F3, 2, "TOP 1-4 SAMPLE, KEYS: CHOP") <= 228;
    keys(1u << CUE_BK[2]);
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    release_all();
    ui_frame();
    check("SLOTS: another sample's key selects it (no CHOP EDIT); the hint ITS TOP KEY AGAIN: CHOP EDIT fits",
          ok && TSEL->p[P_E4] == 2 && !ui.ced && !ui.slots && ui.page == (uint32_t)pg);
    ced_enter(2);
    check("CHOP EDIT: the list, the selected sample's key again: SAMPLE3's chops at once (the tab, START END EQUAL LOOP)",
          ui.ced == 3u && ui.slots == 2u && graph_has_text_inv("CHOP EDIT") && graph_has_text("CHOP") &&
              str_eq(ui.col[0], "") == 0 && !strncmp(ui.col[0], "START|", 6) && !strncmp(ui.col[1], "END|", 4) &&
              !strncmp(ui.col[2], "EQUAL|", 6) && !strncmp(ui.col[3], "LOOP|", 5));
    ui_frame();
    check(".. EDIT let go: still there (its press opened nothing else)", ui.ced == 3u);
    turn(EN_K1 + 2u, -8);                             /* EQUAL: 16 -> 8 */
    ui_frame();
    ui_frame();
    tl = slot_tl_len(2);
    check("K3 EQUAL 8: 8 cuts at n / 8, EDITED, the chops' count 8", usr_cuts[2].n == 8u && usr_cuts[2].dirty &&
          slot_nchops(2) == 8u && usr_cuts[2].cut[3] == tl / 2u && graph_has_text("EDITED") && graph_has_text("/08"));
    quiet_all();
    keys(1u << STEP_KEY[1]);                          /* white key 2: chop 2 */
    ui_frame();
    keys(0);
    ui_frame();
    check("white key 2 picks chop 2 and auditions it (T1 sounds; its PLAY kept)", ui.ce_sel == 1u && trk_sounds(0) &&
          graph_has_text("CHOP 02/08"));
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_SELECT, 2);
    ui_frame();
    check("SELECT: chop 4", ui.ce_sel == 3u);
    snap_page("p2t6/chop_edit_equal8");
    c0 = usr_cuts[2].cut[2];                          /* chop 4's start (cut 3) */
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K1, 5);
    ui_frame();
    ui_frame();
    check("K1 START: chop 4's start (the cut before it) later, chop 3's end with it",
          usr_cuts[2].cut[2] == c0 + 5u * (tl / 1024u) && usr_cuts[2].n == 8u);
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K1 + 1u, -3);
    ui_frame();
    ui_frame();
    check("K2 END: its end (the cut after it) earlier", usr_cuts[2].cut[3] == tl / 2u - 3u * (tl / 1024u));
    snap_page("p2t6/chop_edit_moved");
    ui.ce_sel = 0;
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K1, 3);
    ui_frame();
    ui_frame();
    check("the first chop's START does not move (no cut before it; the column dimmed)",
          usr_cuts[2].cut[0] == tl / 8u && ui.col[0][str_len(ui.col[0]) - 3u] == 'A' + 2);
    quiet_all();
    turn(EN_K1 + 3u, 1);
    ui_frame();
    ok = ui.ce_loop && trk_sounds(0);
    ui_frame();                                       /* (heard sounding) */
    quiet_all();
    ui_frame();
    check("K4 LOOP ON: auditions, and again each time it ends", ok && trk_sounds(0));
    {                                                 /* LOOP on a track that cannot sound (muted): not asked again
                                                         * each pass, and the track's note kept */
        int8_t nt0 = TSEL->nt;
        uint32_t asks = 0;
        quiet_all();
        TSEL->p[P_MUTE] = 1;
        for (i = 0; i < 100u; i++) {                  /* (100 passes, ~1 ms each) */
            ui_input();
            asks += prev_req != 0;
            if (prev_req) {
                keyboard_block();
                render_mix(0, 0, CTL);
            }
        }
        TSEL->p[P_MUTE] = 0;
        check("LOOP, the audition unable to sound: asked again a few times a second, not every pass; the note kept",
              asks <= 2u && TSEL->nt == nt0);
    }
    turn(EN_K1 + 3u, -1);
    ui_frame();
    check(".. LOOP OFF", !ui.ce_loop);
    slot_cuts_hdr = 0;                                /* (a build without the editor: nothing writes) */
    press(B_SAVE);
    ui_frame();
    release_all();
    check("SAVE without the editor's flash: WRITE FAILED", ui.msg_t && str_eq(ui.msg, "WRITE FAILED"));
    slot_cuts_hdr = ced_fake_hdr;
    song.playing = 1;
    press(B_SAVE);
    ui_frame();
    release_all();
    song.playing = 0;
    check("SAVE while playing: STOP FIRST, nothing written", str_eq(ui.msg, "STOP FIRST") && !ced_writes);
    press(B_SAVE);
    ui_frame();
    release_all();
    ok = ced_writes == 1u && ced_off == SMP_CUTS_OFF && ced_n == 32u && ced_hdr[0] == 8u && ced_hdr[1] == 0u &&
         (ced_hdr[2] | ced_hdr[3] << 8) == 8192u && ced_hdr[16] == 0xFFu && ced_hdr[31] == 0xFFu;
    check("SAVE stopped: CHOPS WRITTEN; N 8, the cuts x 65536 / the timeline, the rest 0xFF (the header's 32 spare bytes)",
          ok && str_eq(ui.msg, "CHOPS WRITTEN"));
    press(B_EDIT);
    for (i = 0; i < CE_HOLD_MS + 20u; i++)
        ui_input();
    ui_frame();
    check("EDIT held: REVERT (the cuts as written: the fixture's none), still in CHOP EDIT",
          str_eq(ui.msg, "REVERTED") && !usr_cuts[2].n && slot_nchops(2) == 16u && ui.ced == 3u);
    release_all();
    ui_frame();
    check(".. let go: still in CHOP EDIT (the hold was REVERT)", ui.ced == 3u);
    turn(EN_K1 + 2u, -12);                            /* 16 -> 4 */
    ui_frame();
    turn(EN_K1 + 2u, -9);                             /* below 1: OFF */
    ui_frame();
    check("K3 below 1: OFF (the uploaded samples' chops again)", !usr_cuts[2].n && slot_nchops(2) == 16u &&
          !strncmp(ui.col[2], "EQUAL|OFF", 9));
    turn(EN_K1 + 2u, -12);                            /* from OFF: 16 - 12 */
    ui_frame();
    ui_frame();
    solo_mom = 1;                                     /* SOLO MOMENTARY, T2 soloed: a black key of the screen's (T2's
                                                         * solo key) let go is no solo key's */
    song.solo = 1u << 1;
    keys(1u << 3);
    ui_frame();
    keys(0);
    ui_frame();
    ui_frame();
    ok = song.solo == 1u << 1 && !kb_mute_up;
    tap(B_EDIT);
    ui_frame();
    check("SOLO MOMENTARY: black keys let go in CHOP EDIT unsolo nothing (then or on its exit)", ok && song.solo == 1u << 1);
    song.solo = 0;
    solo_mom = 0;
    ced_enter(2);
    check("(CHOP EDIT again)", ui.ced == 3u);
    {                                                 /* from the SLOTS list (ce_pg 0): SELECT clamps at the ends */
        uint32_t j;
        for (j = 0; j < 20u; j++)
            sel(1);
        ok = ui.ced == 3u && !ui.ce_pg;
        for (j = 0; j < 20u; j++)
            sel(-1);
        check("CHOP EDIT from the SLOTS list: SELECT clamps at the last and first chop, it stays open", ok && ui.ced == 3u &&
              !ui.ce_pg);
    }
    tap(B_EDIT);
    check("EDIT tap: out, the page as it was; the edits kept in RAM (EQUAL 4)", !ui.ced && !ui.slots && ui.page == pg &&
          usr_cuts[2].n == 4u && usr_cuts[2].dirty && slot_nchops(2) == 4u && !(mute_mask & MUTE_LATCH));
    keys(1u << 3);
    ui_frame();
    ok = !(kb_mute & (1u << 3)) && !kb_mute_hit;
    keys(0);
    ui_frame();
    check(".. the keys no longer the screen's", ok);
    TSEL->p[P_E4] = 3;                                /* SAMPLE4: empty */
    ced_enter(3);
    check("CHOP EDIT on an empty slot: not opened (EMPTY)", !ui.ced && strstr(ui.msg, "EMPTY"));
    release_all();
    slot_preset_ready(2);                             /* samples not stored in key order: no cuts from them */
    {
        uint32_t o = usr_zone[2][0].off;
        usr_zone[2][0].off = usr_zone[2][1].off;
        usr_zone[2][1].off = o;
        smp_user_gen++;
        smp_slots_sync();
    }
    ced_enter(2);
    ui.ce_sel = 1;
    turn(EN_K1, 1);
    ui_frame();
    check("K1 on samples not in key order: NOT IN ORDER: USE EQUAL (nothing moved)",
          ui.ced == 3u && str_eq(ui.msg, "NOT IN ORDER: USE EQUAL") && !usr_cuts[2].n);
    tap(B_EDIT);
    fx_slots_default();
    ui_frame();
    slot_cuts_hdr = 0;
    ced_writes = 0;
}

/* follow-up: the list's track column, one T then the digits, a run of 3+ as "a-b", never cut (the overview narrows) */
static int graph_has_text_inv(const char *s)          /* graph_has_text in a selected (inverted) row: BG on INK */
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, s), h = 10u, x0, y0, x, y;
    int ok;
    cv_begin(w, h, C_BG);
    md_text(0, 0, &MD_F3, 2, s, C_INK);
    for (y0 = Y_GRAPH; y0 + h <= Y_GRAPH + H_GRAPH; y0++)
        for (x0 = 0; x0 + w <= 240u; x0++) {
            for (ok = 1, y = 0; y < h && ok; y++)
                for (x = 0; x < w && ok; x++)
                    ok = (fb[(y0 + y) * 240u + x0 + x] == C_BG) == (cv_px[y * w + x] == swap16(C_INK));
            if (ok)
                return 1;
        }
    return 0;
}
static void test_slot_trks_column(void)
{
    static const uint8_t W[NTRK] = {2, 2, 1, 2, 2, 1, 2, 2};   /* T1 T2 T4 T5 T7 T8 on DRUMS, T3 T6 on BASS */
    char b[16];
    uint32_t i, ok = 1;
    slot_preset_ready(1);                             /* T1 selected .. */
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_E4] = W[i];
    song.sel = 2;                                     /* .. then T3 (BASS's row inverted, DRUMS's plain) */
    ui.force = 1;
    ui_frame();
    slot_trks(2, b);
    ok &= str_eq(b, "T124578");
    slot_trks(1, b);
    ok &= str_eq(b, "T36");
    edit_hold_ms(600);
    check("SAMPLES list: the track column T124578 (worst case) drawn whole, T36; the title SAMPLES",
          ok && ui.slots && graph_has_text("T124578") && graph_has_text_inv("T36") && graph_has_text_inv("SAMPLES") &&
              graph_has_text("TOP 1-4 SAMPLE, KEYS: CHOP"));
    snap_page("fixes/slots_list_worst");
    release_all();
    ui_frame();
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_E4] = (int16_t)(i & 1u ? 1 : 2);
    slot_trks(2, b);
    ok = str_eq(b, "T1357");
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_E4] = (int16_t)(i < 2u ? 1 : 2);
    slot_trks(2, b);
    ok &= str_eq(b, "T3-8");
    for (i = 0; i < NTRK; i++)
        trk[i].p[P_E4] = 2;
    slot_trks(2, b);
    ok &= str_eq(b, "T1-8");
    ui.force = 1;
    ui_frame();
    edit_hold_ms(600);
    check("SAMPLES list: T1357, T3-8; all 8 on one: T1-8 drawn whole (its row selected)", ok && graph_has_text_inv("T1-8"));
    release_all();
    ui_frame();
}

/* fix round 1: EDIT held shows the list on every page (HOME in the scope's place, TRACKS, MOTION, SONG: their own
 * graphs drew instead before, the keys taken under them); its release repaints the page whole, nothing of it left */
static void slots_from(int home, uint32_t graph, const char *what)
{
    static uint16_t was[240 * 240];
    char b[96];
    uint32_t i;
    slot_preset_ready(0);
    if (!home) {
        for (i = 0; i < NPAGES && PAGES[i].graph != graph; i++)
            ;
        ui.home = 0;
        ui.page = (uint8_t)i;
    }
    ui.force = 1;
    ui_frame();
    edit_hold_ms(600);
    snprintf(b, sizeof b, "%s: EDIT held shows the SLOTS list", what);
    check(b, ui.slots && graph_has_text("KEYS: CHOP") && graph_has_text("BASS") && graph_has_text("DRUMS"));
    if (home)
        snap_page("fixes/slots_home");
    keys(1u << CUE_BK[2]);                            /* top key 3 */
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    snprintf(b, sizeof b, "%s: SLOTS top key 3 sets SAMPLE3", what);
    check(b, TSEL->p[P_E4] == 2);
    quiet_all();
    release_all();
    for (i = 0; i < 60u; i++)                         /* (the meters settled: a partial repaint keeps a leftover) */
        ui_frame();
    memcpy(was, fb, sizeof was);
    ui.force = 1;
    ui_frame();
    snprintf(b, sizeof b, "%s: EDIT let go: the page back whole (as a full repaint), no list left", what);
    check(b, !ui.slots && ui.home == (home != 0) && !graph_has_text("KEYS: CHOP") && !memcmp(was, fb, sizeof was) &&
             (home || cur_page()->graph == graph));
}
static void test_slots_any_page(void)
{
    slots_from(1, 0, "HOME");
    slots_from(0, GR_MIX, "TRACKS");
    slots_from(0, GR_MOTION, "MOTION");
    slots_from(0, GR_SONG, "SONG");
}

static void test_slot_sound_page(void)
{
    const page_t *pg;
    ui_host_init();
    fx_slots_default();
    song.sel = 0;
    tap(B_EDIT);
    pg = cur_page();
    check("SOUND page 1 (the SAMPLE page): SMPL CHOP PLAY CUT", page_id(pg, 0) == P_E4 && page_id(pg, 1) == P_E5 &&
          page_id(pg, 2) == P_SPLAY && page_id(pg, 3) == P_SCUT && col_has(0, "SMPL") && col_has(1, "CHOP") &&
          col_has(2, "PLAY") && col_has(3, "CUT"));
    TSEL->key_nt = 4;
    ui.force = 1;
    ui_frame();
    snap_page("engines/zz_smpl_sample_page");
    check("SAMPLE page: the slot's number and name, its chops, CHOP 05 (the current chop)",
          graph_has_text("1 CHORDS") && graph_has_text("8 CHOPS") && graph_has_text("CHOP 05"));
}

static void test_slot_names(void)
{
    char nm[12];
    ui_host_init();
    fx_slots_default();
    song.sel = 1;
    trk[7].p[P_E4] = 3;
    open_tracks();
    ui.force = 1;
    ui_frame();
    snap_page("fixes/slot_names_tracks");
    check("TRACKS: T1's row shows its slot's uploaded name (CHORDS)", str_eq(trk_name(&trk[0]), "CHORDS") &&
          graph_has_text("CHORDS"));
    check("an empty slot's name: SAMPLE4", str_eq(trk_name(&trk[7]), "SAMPLE4"));
    snprintf(nm, sizeof nm, "%s", trk_name(&trk[2]));
    check("SAMPLE3's: DRUMS", str_eq(nm, "DRUMS"));
}

/* the slot overview: min / max per column over the slot's whole data (each zone its own stream from 0 / 0), as a
 * reference decode here; chop i's span starts at its zone's tick */
static void ref_peaks(uint32_t k, uint8_t *pk)
{
    static int32_t rmn[SW_W], rmx[SW_W];
    const smp_user_hdr_t *h = (const smp_user_hdr_t *)SMP_USER_XIP(k);
    const uint8_t *d = SMP_USER_XIP(k) + SMP_USER_DATA;
    uint32_t z, j, tl = 0, c;
    memset(rmn, 0, sizeof rmn);
    memset(rmx, 0, sizeof rmx);
    for (z = 0; z < h->nz; z++)
        tl = h->zone[z].off * 2u + h->zone[z].n > tl ? h->zone[z].off * 2u + h->zone[z].n : tl;
    for (z = 0; z < h->nz; z++) {
        int32_t p = 0, x = 0;
        for (j = 0; j < h->zone[z].n; j++) {
            uint32_t pos = h->zone[z].off * 2u + j, b = d[pos >> 1], code = (pos & 1u) ? b >> 4 : b & 15u;
            int32_t st = IMA_STEP[x], vd = st >> 3;
            if (code & 4u) vd += st;
            if (code & 2u) vd += st >> 1;
            if (code & 1u) vd += st >> 2;
            p += (code & 8u) ? -vd : vd;
            p = p < -32768 ? -32768 : p > 32767 ? 32767 : p;
            x += IMA_IDX[code & 7u];
            x = x < 0 ? 0 : x > 88 ? 88 : x;
            c = (uint32_t)((uint64_t)pos * SW_W / tl);
            rmn[c] = p < rmn[c] ? p : rmn[c];
            rmx[c] = p > rmx[c] ? p : rmx[c];
        }
    }
    for (c = 0; c < SW_W; c++)
        pk[c] = (uint8_t)(((rmx[c] * 15 + 16384) >> 15) << 4 | ((-rmn[c] * 15 + 16384) >> 15));
}
static void test_slot_peaks(void)
{
    static uint8_t ref[SW_W];
    const uint8_t *pk;
    uint32_t c, ok = 1, flat = 1, i, k, x, y, x0 = 0, xt;
    uint32_t s, e, tl;
    slot_preset_ready(2);
    for (i = 0; i < 400u && !(slot_peaks(0) && slot_peaks(1) && slot_peaks(2)); i++)
        ui_frame();                                   /* (the main loop's: SP_BUDGET samples a pass) */
    printf("      peaks of SAMPLE1..3 in %u passes\n", i);
    for (k = 0; k < 3u; k++) {
        pk = slot_peaks(k);
        ref_peaks(k, ref);
        if (!pk) {
            ok = 0;
            printf("      SAMPLE%u: no peaks\n", k + 1u);
            continue;
        }
        for (c = 0; c < SW_W; c++) {
            int dx = (pk[c] >> 4) - (ref[c] >> 4), dn = (pk[c] & 15) - (ref[c] & 15);
            if (dx < -1 || dx > 1 || dn < -1 || dn > 1) {
                if (ok)
                    printf("      SAMPLE%u column %u: %02x, the reference %02x\n", k + 1u, c, pk[c], ref[c]);
                ok = 0;
            }
            flat &= pk[c] == pk[0];
        }
    }
    check("slot peaks: SAMPLE1..3 worked out in the main loop, as a reference decode (max / min within 1)", ok);
    check("slot peaks: not flat", !flat);
    check("slot peaks: none for the empty SAMPLE4", slot_peaks(3) == 0);
    tl = slot_tl_len(2);
    check("chop 5 of SAMPLE3: zone 5 of the slot's timeline", chop_span(2, 5, &s, &e) &&
          s == usr_zone[2][5].off * 2u && e == s + usr_zone[2][5].n && tl == usr_zone[2][15].off * 2u + usr_zone[2][15].n);
    tap(B_EDIT);
    TSEL->p[P_SPLAY] = 1;
    TSEL->key_nt = 5;
    quiet_all();
    ui.force = 1;
    ui_frame();
    snap_page("engines/zz_smpl_sample_chop6");
    xt = SW_X + (uint32_t)((uint64_t)s * SW_W / tl);
    y = Y_GRAPH + G_OY + SW_CY - SW_A - 1u;           /* a row in the highlight, over the wave */
    for (x = SW_X; x < SW_X + SW_W && !x0; x++)
        if (fb[y * 240u + x] == C_INK)
            x0 = x;
    check("SAMPLE page: chop 6 (key_nt 5) highlighted from zone 5's tick", x0 == xt &&
          fb[(Y_GRAPH + G_OY + SW_CY - SW_A - 4u) * 240u + xt] == C_INK);
    slot_preview(5);                                  /* chop 6 sounding: the playhead in its span */
    render_mix(0, 0, 4u * CTL);
    i = (uint32_t)slot_playhead(TSEL);
    check("SAMPLE page: the playhead inside chop 6 while it plays", trk_sounds(0) && i > s && i < e);
    slot_peaks_invalidate(2);
    check("slot peaks: invalidated, none until the main loop works them out again", slot_peaks(2) == 0);
    for (i = 0; i < 400u && !slot_peaks(2); i++)
        ui_frame();
    check("slot peaks: .. and back", slot_peaks(2) != 0);
    slot_preset_ready(0);                             /* SAMPLE1: 8 chops; chop 13 is none (plays nothing) */
    tap(B_EDIT);
    TSEL->p[P_SPLAY] = 1;
    TSEL->key_nt = 12;
    ui.force = 1;
    ui_frame();
    check("SAMPLE page: a chop past the slot's (13 of 8) reads CHOP --", graph_has_text("CHOP --") &&
          !graph_has_text("CHOP 13"));
}

/* ------------------------------------------------- fixes 2026-10-21 (fix-keys: items 1 2 5 7 9) --- */
/* item 7: PERFORM has its own knobs: while it has them (FX held, the PAGE screen, a layer key held) a turn of KNOB 1..4
 * is a macro's, never the page's under it, even when the detents come in between the pass's two reads (the scan ISR
 * runs while ui_input does: before, the page's loop took the late ones); SELECT turns no page under it */
static void test_fk_perform_own_knobs(void)
{
    int16_t e1, e0;
    uint32_t pg, r;
    ui_host_init();
    e1 = trk[0].p[P_E1];
    press(B_FX);
    ui_frame();
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K2, 2);
    host_enc_late[panel.enc[EN_K2]] = 3 * panel.dir[EN_K2];   /* 3 more detents after fx_layer's read */
    fx_hold_frames(1);
    check("PERFORM (FX held, HOME under it): late KNOB 2 detents in the same pass leave DECAY alone",
          trk[0].p[P_E1] == e1 && perf_k[1] > 0);
    fx_hold_frames(1);
    check("..and are CRUSH's on the next pass (none lost)", perf_k[1] == 5);
    release_all();
    ui_frame();
    perf_k[1] = 0;
    tap(B_FX);                                       /* FILTER 1/2: KNOB 1 TYPE */
    e0 = TSEL->p[P_FTYPE];
    pg = ui.page;
    settings.perfpage = 1;                           /* PAGE: the screen stays after FX */
    press(B_FX);
    fx_hold_frames(500);
    release_all();
    ui_frame();
    for (r = 0; r < 4u; r++) {
        host_ticks += 300u * 1000u * FM1_TICKS_PER_US;   /* (slow turns: no acceleration) */
        turn(EN_K1, 1);
        host_enc_late[panel.enc[EN_K1]] = 2 * panel.dir[EN_K1];
        ui_frame();
    }
    sel(1);
    check("PERFORM PAGE over FILTER: KNOB 1 is FILTER's macro only (TYPE untouched), SELECT turns no page",
          ui.pg_open && ui.layer && TSEL->p[P_FTYPE] == e0 && ui.page == pg && perf_k[0] == 12);
    tap(B_HOME);
    settings.perfpage = 0;
    perf_k[0] = 0;
    ui_frame();
}

/* review of fix-keys (item 7: PERFORM is its own page, never the page under it; item 1: OCT+ alone, the next bank on
 * its release): OCT+ let go under the MUTE screen or PERFORM, or held across either, moves no bank under it */
static void test_fk_oct_under_mute_perform(void)
{
    uint32_t octb = 1u << panel.btn[B_OCTUP], glob = 1u << panel.btn[B_GLO];
    int was;
    ui_host_init();
    trk[0].p[P_SLEN] = 32;                           /* two banks */
    open_step_page();
    press(B_OCTUP);
    ui_frame();
    press(B_GLO);
    ui_frame();
    host_ticks += 500u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    was = ui.mute;
    fm1_in.buttons &= ~octb;                         /* OCT+ let go under the MUTE screen */
    ui_frame();
    check("OCT+ held, GLO held into MUTE, OCT+ let go under it: no bank change", was && ui.bank == 0u);
    release_all();
    ui_frame();
    check("..GLO let go: the STEP page, bank 1", !ui.mute && step_keys() && ui.bank == 0u);
    press(B_OCTUP);
    ui_frame();
    press(B_GLO);
    ui_frame();
    host_ticks += 500u * 1000u * FM1_TICKS_PER_US;
    ui_frame();
    was = ui.mute;
    fm1_in.buttons &= ~glob;                         /* MUTE closed, OCT+ still held */
    ui_frame();
    release_all();                                   /* OCT+ let go on the steps */
    ui_frame();
    check("OCT+ held across the MUTE screen, let go on the steps: no bank change", was && ui.bank == 0u);
    press(B_OCTUP);
    ui_frame();
    press(B_FX);
    fx_hold_frames(500);
    was = ui.layer;
    fm1_in.buttons &= ~octb;                         /* OCT+ let go under PERFORM */
    fx_hold_frames(1);
    check("OCT+ held, FX held into PERFORM, OCT+ let go under it: no bank change", was && ui.bank == 0u);
    release_all();
    ui_frame();
    press(B_FX);
    fx_hold_frames(500);
    press(B_OCTUP);                                  /* OCT+ tapped under PERFORM */
    fx_hold_frames(1);
    fm1_in.buttons &= ~octb;
    fx_hold_frames(1);
    check("OCT+ tapped under PERFORM: no bank change", ui.layer && ui.bank == 0u);
    release_all();
    ui_frame();
    tap(B_OCTUP);
    check("(OCT+ tapped alone on the steps: still the next bank)", step_keys() && ui.bank == 1u);
}

/* FX let go while KNOB 2 turns: the detents read on the pass FX is let go are PERFORM's (CRUSH), never HOME's DECAY */
static void test_fk_fx_release_knobs(void)
{
    int16_t e1;
    ui_host_init();
    e1 = trk[0].p[P_E1];
    press(B_FX);
    fx_hold_frames(500);
    check("(FX held: PERFORM up over HOME)", ui.layer && ui.home);
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    release_all();                                   /* FX let go .. */
    turn(EN_K2, 2);                                  /* .. while KNOB 2 turns */
    host_enc_late[panel.enc[EN_K2]] = 3 * panel.dir[EN_K2];
    ui_frame();
    check("FX let go during a KNOB 2 turn: HOME's DECAY untouched on that pass", ui.home && trk[0].p[P_E1] == e1);
    ui_frame();
    perf_k[1] = 0;
}

/* PRESETS and ALGORITHM turn nothing under PERFORM (FX held, the PAGE screen): no preset loaded, no track change */
static void test_fk_perform_preset_algo(void)
{
    int16_t p[P_COUNT];
    uint32_t sel0;
    ui_host_init();
    sel0 = song.sel;
    memcpy(p, TSEL->p, sizeof p);
    press(B_FX);
    fx_hold_frames(500);
    turn(EN_PRESET, 1);
    turn(EN_ALGO, 1);
    fx_hold_frames(1);
    check("PERFORM (FX held): PRESETS loads no preset, ALGORITHM keeps the track",
          ui.layer && song.sel == sel0 && !memcmp(p, TSEL->p, sizeof p));
    release_all();
    ui_frame();
    tap(B_FX);
    settings.perfpage = 1;                           /* PAGE: the screen stays after FX */
    press(B_FX);
    fx_hold_frames(500);
    release_all();
    ui_frame();
    turn(EN_PRESET, -1);
    turn(EN_ALGO, 1);
    ui_frame();
    check("PERFORM PAGE: PRESETS loads no preset, ALGORITHM keeps the track",
          ui.pg_open && song.sel == sel0 && !memcmp(p, TSEL->p, sizeof p));
    tap(B_HOME);
    settings.perfpage = 0;
    ui_frame();
}

/* item 2 (pads, user 2026-12-09): the HOME screen and the EDIT (SOUND, LAYER), FX and LFO pages light, on a CHOP track,
 * the key of its current chop (STEP_KEY[key_nt & 15]); any other track: the held keys only (no "selected track's
 * key"); it follows ALGORITHM and a pad's chop; KEYS
 * (the keyboard), COMP (DUCK), the step pages and GLOBAL / SAVE / GRIDS keep their own; the menu none */
static int fk_keys_show_only(uint32_t mask)          /* the 27 key LEDs: lit exactly where mask says */
{
    uint32_t k, ok = 1;
    for (k = 0; k < 27u; k++)
        ok &= led_on(14u + k) == (int)((mask >> k) & 1u);
    return (int)ok;
}
static void test_fk_track_keys(void)
{
    uint32_t i, n = 0, ok = 1, other = 1, fams = 0;
    ui_host_init();
    for (i = 0; i <= NPAGES; i++) {                  /* (NPAGES: the HOME screen) */
        uint32_t fam;
        ui.home = i == NPAGES;
        ui.hmode = ui.home;
        if (i < NPAGES)
            ui.page = (uint8_t)i;
        page_entered();
        song.sel = (uint8_t)(i % NTRK);
        TSEL->p[P_SPLAY] = (int16_t)(i & 1u);        /* odd i: a PLAY KEY track (no key lit), even: a CHOP one */
        TSEL->key_nt = (int8_t)(i % 16u);
        ui_frame();
        fam = cur_fam();
        if (ui.home || fam == FAM_SND || fam == FAM_LAY || fam == FAM_FX || fam == FAM_LFO) {
            ok &= fk_keys_show_only(chop_track(TSEL) ? 1u << STEP_KEY[TSEL->key_nt & 15] : 0u);
            fams |= 1u << fam;
            n++;
        } else if (!step_keys() && !comp_mode()) {
            other &= fk_keys_show_only(0);           /* GLOBAL SAVE GRIDS: as before, the keys held only */
        }
    }
    check("item 2: HOME, EDIT (SOUND, LAYER), FX, LFO: a CHOP track's current chop key lit, otherwise none (pads, user 2026-12-09)",
          ok && n > 10u && fams == (1u << FAM_HOME | 1u << FAM_SND | 1u << FAM_LAY | 1u << FAM_FX | 1u << FAM_LFO));
    check("item 2: GLOBAL, SAVE, GRIDS: no track key (the keys held only, as before)", other);
    tap(B_FX);
    song.sel = 0;
    trk[1].p[P_SPLAY] = 1;                           /* (CHOP tracks, their current chops 3 and 0) */
    trk[1].key_nt = 3;
    trk[0].key_nt = 0;
    turn(EN_ALGO, 2);
    ui_frame();
    check("item 2: FX, ALGORITHM to track 2: its current chop's key (D3, chop 4) lit, F3 dark", song.sel == 1u &&
          fk_keys_show_only(1u << STEP_KEY[3]));
    tap(B_EDIT);
    trk[4].p[P_SPLAY] = 1;
    track_select(4);
    keys(1u << KEY_TRK_KEY[4]);                      /* C4: pad 5 of the selected track 5 (chop 5) */
    ui_frame();
    check("item 2: EDIT, track 5's pad pressed: no select (T5 was), its chop 5 key lit (held)", song.sel == 4u &&
          TSEL->key_nt == 4 && fk_keys_show_only(1u << KEY_TRK_KEY[4]));
    keys(1u << KEY_TRK_KEY[4] | 1u << 1);            /* a black key held too: lit while held */
    ui_frame();
    check("item 2: a key held is lit beside the chop's", fk_keys_show_only(1u << KEY_TRK_KEY[4] | 1u << 1));
    keys(0);
    ui_frame();
    check("item 2: let go: track 5's chop key stays lit", fk_keys_show_only(1u << KEY_TRK_KEY[4]));
    tap(B_SCL);                                      /* KEYS: the keyboard's picture (held keys only) */
    check("item 2: KEYS on: no track key (the keyboard)", fk_keys_show_only(0));
    tap(B_SCL);
    tap(B_LFO);
    check("item 2: LFO: track 5's chop key", fk_keys_show_only(1u << KEY_TRK_KEY[4]));
    ui.menu = 1;
    ui.force = 1;
    ui_frame();
    check("item 2: the menu over it: no track key", fk_keys_show_only(0));
    ui.menu = 0;
    ui_frame();
}

/* item 5: OCT- / OCT+ breathe (upstream Felucca's #119, led_dim.c) where pressing them would do something, a way back
 * lit: the steps (a bank that way; OCT+ lit while held, its accent), SOUND (OCT+: LAYER), LAYER (OCT- back), a dialog
 * (NO lit, YES breathing), the menu (BACK lit, OK breathing; ABOUT: back), NAME, MIDI LEARN; KEYS: lit off octave 0
 * as before; HOME, GLOBAL: dark */
static uint32_t fk_oct(void)                         /* 1 OCT- lit, 2 OCT+ lit, 4 OCT+ breathing, 8 OCT- breathing */
{
    return (uint32_t)led_on(panel.btn[B_OCTDN]) | (uint32_t)led_on(panel.btn[B_OCTUP]) << 1 |
           (uint32_t)led_breathes(panel.btn[B_OCTUP]) << 2 | (uint32_t)led_breathes(panel.btn[B_OCTDN]) << 3;
}
static void test_fk_oct_breath(void)
{
    uint32_t k;
    ui_host_init();
    ui_frame();
    check("item 5: the HOME screen: OCT- / OCT+ dark, the hook idle (BACKLIGHT OFF)", fk_oct() == 0u && !led_dim_on);
    trk[0].p[P_SLEN] = 48;
    seq_open("STEP");
    ui_frame();
    check("item 5: STEP, bank 1 of 3: OCT+ breathes (a bank after), OCT- dark", fk_oct() == 4u && led_br_on);
    tap(B_OCTUP);
    check("item 5: bank 2 of 3: both breathe", ui.bank == 1u && fk_oct() == 12u);
    tap(B_OCTUP);
    check("item 5: bank 3 of 3: OCT- breathes, OCT+ dark", ui.bank == 2u && fk_oct() == 8u);
    press(B_OCTUP);
    ui_frame();
    check("item 5: OCT+ held (the accent): lit", fk_oct() == (2u | 8u));
    release_all();
    ui_frame();
    tap(B_OCTDN);
    tap(B_OCTDN);
    trk[0].p[P_SLEN] = 16;
    tap(B_SCL);                                      /* KEYS: the octave, lit off 0 */
    check("item 5: KEYS at octave 0: dark", fk_oct() == 0u);
    tap(B_OCTUP);
    check("item 5: KEYS at octave +1: OCT+ lit (not breathing)", song.octave == 1 && fk_oct() == 2u);
    tap(B_OCTDN);
    tap(B_SCL);
    tap(B_EDIT);
    check("item 5: SOUND: OCT+ breathes (the LAYER pages)", fk_oct() == 4u);
    tap(B_OCTUP);
    check("item 5: LAYER: OCT- lit (back to SOUND)", cur_fam() == FAM_LAY && fk_oct() == 1u);
    tap(B_GLO);
    check("item 5: GLOBAL: dark", fk_oct() == 0u);
    ui.confirm = 1;
    ui.confirm_trk = 0;
    ui.force = 1;
    ui_frame();
    check("item 5: a dialog: OCT- (NO) lit, OCT+ (YES) breathes", fk_oct() == 5u);
    tap(B_OCTDN);
    for (k = 0; k < 1000u && !ui.menu; k++) {         /* HOME held: the menu */
        fm1_in.buttons |= 1u << panel.btn[B_HOME];
        ui_frame();
    }
    release_all();
    ui_frame();
    check("item 5: the menu: OCT- (BACK) lit, OCT+ (OK) breathes", ui.menu == 1u && fk_oct() == 5u);
    ui.menu_sel = MI_ABOUT;
    tap(B_OCTUP);
    check("item 5: ABOUT: OCT- (back) lit alone", ui.menu == 2u && fk_oct() == 1u);
    tap(B_OCTDN);
    menu_close();
    ui_frame();
    ui.ml.on = 1;
    ui_frame();
    check("item 5: MIDI LEARN: OCT- (CLEAR) lit, OCT+ (DONE) breathes", fk_oct() == 5u);
    ui.ml.on = 0;
    ui_frame();
    project_save(0);
    name_open(NK_RENAME, 0);
    ui_frame();
    check("item 5: NAME: OCT- (CANCEL) lit, OCT+ (RENAME) breathes", name_on() && fk_oct() == 5u);
    name_close();
    ui_frame();
}

/* item 9: BACKLIGHT's levels (upstream Felucca's LEDS: OFF DIM LO DIM HI INV, 1.5.6's INV LO INV HI) on STEP with
 * steps 2 and 5 on: the layers each mode gives the keys and the buttons, and the frames of 20 the hook lights them in */
static uint32_t fk_layer(uint32_t id)                /* 0 none, 1 full, 2 mid, 3 glow, 4 breath */
{
    uint8_t q = led_pos[id];
    uint32_t lay, bit;
    if (q == 0xFF || !led_dim_on)
        return q != 0xFF && ((fm1_led[q >> 3] >> (q & 7u)) & 1u);
    bit = 1u << (q & 7u);
    lay = led_lay[q >> 3];
    return lay & bit ? 1u : (lay >> 8) & bit ? 2u : (lay >> 16) & bit ? 3u : (lay >> 24) & bit ? 4u : 0u;
}
static uint32_t fk_frames(uint32_t ph)               /* frames of 20 in a phase mask */
{
    uint32_t f, n = 0;
    for (f = 0; f < 20u; f++)
        n += (ph >> f) & 1u;
    return n;
}
static void test_fk_led_levels(void)
{
    static const char *const WHAT[BL_COUNT] = {
        "OFF: on steps full, the rest dark",
        "DIM LO (the old ON): on steps full, the unlit beats mid (5 of 20 frames), the other keys and the idle buttons "
        "glow (a short pulse every frame)",
        "DIM HI: as DIM LO, brighter: the beats 6 of 20, the glow's pulse longer",
        "INV: the active ones dark, the idle keys and buttons lit",
        "INV LO: the active ones dark, the idle ones mid (2 of 20)",
        "INV HI: the active ones dark, the idle ones mid (5 of 20)"};
    static const uint32_t MID_N[BL_COUNT] = {0, 5, 6, 0, 2, 5}, GLOW_W[BL_COUNT] = {0, LED_GLOW_LO, LED_GLOW_HI, 0, 0, 0};
    uint32_t m;
    ui_host_init();
    trk[0].p[P_SLEN] = 32;
    trk[0].step[1].on = trk[0].step[4].on = 1;       /* step 2; step 5 a beat */
    seq_open("STEP");
    for (m = 0; m < BL_COUNT; m++) {
        uint32_t on = 1u, idle = m == BL_OFF ? 0u : m == BL_INV ? 1u : m >= BL_INV_LO ? 2u : 3u, ok;
        backlight = m;
        ui_frame();
        if (m == BL_INV || m >= BL_INV_LO)
            on = 0u;
        ok = fk_layer(14u + STEP_KEY[1]) == on && fk_layer(14u + STEP_KEY[4]) == on &&
             fk_layer(14u + STEP_KEY[2]) == idle && fk_layer(14u + 1u) == idle &&   /* an off step, a black key */
             fk_layer(14u + STEP_KEY[0]) == (m == BL_DIM_LO || m == BL_DIM_HI ? 2u : idle) &&   /* an unlit beat */
             fk_layer(panel.btn[B_SEQ]) == on && fk_layer(panel.btn[B_SAVE]) == idle &&
             fk_layer(panel.btn[B_OCTUP]) == 4u &&   /* breathing in every mode */
             fk_frames(led_mid_ph) == MID_N[m] && led_glow_w == GLOW_W[m];
        check(WHAT[m], ok);
    }
    backlight = BL_OFF;
    trk[0].p[P_SLEN] = 16;
    ui_frame();
}

/* ---- ENV: the white keys as the selected track's steps on every page (STEPS), or as today (TRACKS) (spec
 * 2026-10-24 parameter locks) */
static void btn_up(uint32_t label) { fm1_in.buttons &= ~(1u << panel.btn[label]); }
static void env_tap(void) { tap(B_ENV); }
static void key_tap(uint32_t key) { grid_down(key); grid_wait(50); grid_up(key); }
static void test_env_toggle(void)
{
    uint32_t ok;
    ui_host_init();
    tap(B_EDIT);                                     /* SOUND */
    song.sel = 0;
    memset(trk[0].step, 0, sizeof trk[0].step);
    memset(trk[2].step, 0, sizeof trk[2].step);
    env_tap();
    ok = ui.env == 1u && led_lit(panel.btn[B_ENV]) && song.seq_mode == 1u;
    key_tap(WHITE[2]);
    ok &= trk[0].step[2].on && song.sel == 0u && !trk[2].step[2].on && str_eq(cur_page()->title, "SOUND");
    check("ENV: STEPS mode (LED lit): on SOUND a white key toggles the selected track's step, selects no track, plays "
          "nothing", ok);
    env_tap();
    ok = ui.env == 0u && !led_lit(panel.btn[B_ENV]) && song.seq_mode == 4u;
    key_tap(WHITE[2]);
    check("ENV again: TRACKS mode: the key is a pad as before ENV (the selected track plays, no select) (pads, user 2026-12-09)",
          ok && song.sel == 0u && trk[0].step[2].on);
}
static void test_env_tracks_unchanged(void)
{
    static const uint32_t FAMS[5] = {FAM_SND, FAM_FX, FAM_LFO, FAM_SEQ, FAM_MIX};
    uint32_t f, ok = 1, seqm, sel, a;
    for (f = 0; f < 5u; f++) {
        uint32_t lv[2];
        ui_host_init();
        open_family(FAMS[f]);
        ui_frame();
        seqm = song.seq_mode;
        lv[0] = led_lit(panel.btn[B_OCTUP]) | led_lit(14u + WHITE[0]) << 1 | led_lit(14u + WHITE[3]) << 2;
        env_tap();
        env_tap();
        lv[1] = led_lit(panel.btn[B_OCTUP]) | led_lit(14u + WHITE[0]) << 1 | led_lit(14u + WHITE[3]) << 2;
        ok &= ui.env == 0u && song.seq_mode == seqm && lv[0] == lv[1];
        sel = song.sel;
        a = hit_age(&trk[sel]);
        key_tap(WHITE[3]);
        ok &= FAMS[f] == FAM_SEQ || FAMS[f] == FAM_MIX ? trk[sel].step[3].on : song.sel == sel && hit_age(&trk[sel]) != a;
    }
    check("ENV toggled twice: every family's keys, LEDs and key mode as before", ok);
}
static void test_env_banks(void)
{
    uint32_t ok;
    ui_host_init();
    tap(B_EDIT);
    TSEL->p[P_SLEN] = 64;
    env_tap();
    press(B_ENV);                                    /* ENV held + OCT+: the next bank */
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    btn_up(B_OCTUP);
    ui_frame();
    ok = ui.bank == 1u && str_eq(cur_page()->title, "SOUND");
    btn_up(B_ENV);
    ui_frame();
    ok &= ui.env == 1u;
    press(B_ENV);
    ui_frame();
    press(B_OCTDN);
    ui_frame();
    release_all();
    ui_frame();
    ok &= ui.bank == 0u && ui.env == 1u;
    check("ENV held + OCT+ / OCT-: the next / previous bank; ENV let go after them: still STEPS", ok);
    env_tap();
    press(B_ENV);
    ui_frame();
    btn_up(B_ENV);
    ui_frame();
    check("(ENV tapped back to STEPS)", ui.env == 1u);
    env_tap();
    tap(B_OCTUP);
    check("ENV off on SOUND: OCT+ is the page's (LAYER), no bank", ui.bank == 0u && str_eq(cur_page()->title, "LAYER"));
}
static void test_env_oct_jobs(void)
{
    uint32_t ok;
    int16_t m;
    ui_host_init();
    tap(B_EDIT);
    TSEL->p[P_SLEN] = 32;
    env_tap();
    press(B_OCTUP);
    ui_frame();
    ok = str_eq(cur_page()->title, "SOUND") && led_lit(panel.btn[B_OCTUP]);
    release_all();
    ui_frame();
    ok &= str_eq(cur_page()->title, "LAYER") && ui.bank == 0u;
    check("STEPS on SOUND: OCT+ alone goes to LAYER on its release (not the press)", ok);
    tap(B_OCTDN);
    check("STEPS on LAYER: OCT- back to SOUND", str_eq(cur_page()->title, "SOUND"));
    TSEL->step[5].acc = 0;
    TSEL->step[5].on = 1;
    press(B_OCTUP);
    ui_frame();
    grid_down(WHITE[5]);
    btn_up(B_OCTUP);
    ui_frame();
    grid_up(WHITE[5]);
    check("STEPS: OCT+ held + a step key: its accent, OCT+'s release no LAYER",
          TSEL->step[5].acc && TSEL->step[5].on && str_eq(cur_page()->title, "SOUND"));
    tap(B_LFO);
    ui.lfo_l = 0;
    m = TSEL->p[P_LFO1 + LF_MODE];
    tap(B_OCTUP);
    check("STEPS on an LFO page: OCT+ alone cycles the RATE MODE", TSEL->p[P_LFO1 + LF_MODE] == (m + 1) % 3);
    open_step_page();
    ui_frame();
    tap(B_OCTUP);
    check("STEPS on SEQ STEP: OCT+ alone is the next bank, as today", ui.bank == 1u && ui.env == 1u);
}
static void test_env_keys_exclusive(void)
{
    ui_host_init();
    tap(B_EDIT);
    tap(B_SCL);
    check("(KEYS on)", ui.keys == 1u);
    env_tap();
    check("ENV with KEYS on: KEYS off, STEPS on", ui.keys == 0u && ui.env == 1u && song.seq_mode == 1u);
    tap(B_SCL);
    check("SCL in STEPS: STEPS off, KEYS on", ui.keys == 1u && ui.env == 0u && song.seq_mode == 3u);
}
static void test_env_not_saved(void)
{
    static uint8_t a[sizeof settings];
    ui_host_init();
    memcpy(a, &settings, sizeof a);
    env_tap();
    check("ENV: not in the settings (not saved), off at power-on",
          ui.env == 1u && !memcmp(a, &settings, sizeof a) && (ui_host_init(), ui.env == 0u));
}
static void test_env_home_and_tracks(void)
{
    uint32_t ok, k;
    ui_host_init();                                  /* the HOME screen */
    song.sel = 1;
    for (k = 0; k < NTRK; k++)
        memset(trk[k].step, 0, sizeof trk[k].step);
    env_tap();
    key_tap(WHITE[6]);
    ok = ui.home && trk[1].step[6].on && song.sel == 1u;
    home_tracks();
    song.rec = 1u << 1;                              /* TRACKS, track 2 armed */
    ui_frame();
    key_tap(WHITE[7]);
    ok &= trk[1].step[7].on && song.seq_mode == 1u;
    check("STEPS: the HOME screen and TRACKS (armed) keys are the selected track's steps", ok);
    song.rec = 0;
    tap(B_EDIT);
    transport_req = 1;
    ui_frame();
    tap(B_REC);                                      /* off TRACKS: the selected track (2) armed */
    ok = song.rec == 2u && song.playing;
    key_tap(WHITE[9]);
    key_tap(WHITE[10]);
    for (k = 0; k < NTRK; k++)
        if (k != 1u)
            ok &= !trk[k].step[0].on && !trk[k].step[4].on && !trk[k].step[8].on && !trk[k].step[12].on;
    ok &= trk[1].step[9].on && trk[1].step[10].on;
    transport_req = 2;
    ui_frame();
    check("STEPS + an armed track playing: the keys toggle steps, record no hits", ok);
    song.rec = 0;
}
/* Review Focus 5: ENV while a step key is held: the hold drops, its release toggles nothing, no lock after */
static void test_env_while_step_held(void)
{
    uint32_t ok;
    int16_t v;
    const page_t *pg;
    int16_t *vp;
    ui_host_init();
    open_snd_page(1);                                /* (TUNE DECAY TONE DRIVE) */
    song.sel = 0;
    memset(trk[0].step, 0, sizeof trk[0].step);
    env_tap();
    grid_down(WHITE[4]);
    grid_wait(400);
    ok = trk[0].step[4].on;                          /* an off step held 0.3 s: on */
    press(B_ENV);
    ui_frame();
    btn_up(B_ENV);
    ui_frame();
    ok &= ui.env == 0u;
    grid_up(WHITE[4]);
    ok &= trk[0].step[4].on;
    pg = cur_page();
    page_desc(pg, 1, &vp);
    v = *vp;
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K2, -1);                                 /* (SAMPL's DECAY starts at its top, 127) */
    ui_frame();
    ok &= *vp == v - 1 && lock_count(0) == 0u && mo.b.count == 0u;
    check("ENV while a step key is held: TRACKS mode, the release leaves the step on, a turn edits the knob (no lock)", ok);
}

/* ---- parameter locks: hold a step in STEPS and turn a knob (spec 2026-10-24) */
static void lock_fresh(void)                         /* STEPS on, track 1, its steps off, an empty bank */
{
    ui_host_init();
    song.sel = 0;
    memset(trk[0].step, 0, sizeof trk[0].step);
    memset(&mo.b, 0, sizeof mo.b);
    env_tap();
}
static void open_page_at(uint32_t i)
{
    ui.page = (uint8_t)i;
    ui.home = 0;
    page_entered();
    ui_frame();
}
/* step 5 held 0.35 s, KNOB c+1 one detent right, let go; the knob's id here (P_COUNT none) */
static uint32_t held_turn(uint32_t c, int32_t dir)
{
    grid_down(WHITE[4]);
    grid_wait(350);
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K1 + c, dir);
    ui_frame();
    return lock_id(c);
}
static int lock_page_ok(const char *what)            /* every knob of this screen, step 5 held */
{
    uint32_t c, ok = 1;
    for (c = 0; c < 4u; c++) {
        static int16_t before[P_COUNT], base[P_COUNT];
        uint32_t id, nlocks;
        int16_t lv = 0, want;
        int16_t *vp = 0;
        const param_desc_t *d;
        if (ui.home)
            d = home_param(c, &vp);
        else if (cur_page()->scope == SC_MIX)
            d = c == 1u ? &TP[P_LEVEL] : c == 3u ? &TP[P_PAN] : 0, vp = c == 1u ? &TSEL->p[P_LEVEL] : c == 3u ? &TSEL->p[P_PAN] : 0;
        else
            d = page_desc(cur_page(), c, &vp);
        memcpy(before, trk[0].p, sizeof before);
        memcpy(base, mo.base[0], sizeof base);
        nlocks = mo.b.count;
        id = held_turn(c, 1);
        grid_up(WHITE[4]);
        if (id < P_COUNT) {
            want = (int16_t)(vp && *vp < d->max ? *vp + 1 : vp ? *vp : 0);
            ok &= lock_get(0, 4, id, &lv) && lv == want && mo.b.count == nlocks + 1u &&
                  !memcmp(before, trk[0].p, sizeof before) && motion_param(id) && trk[0].step[4].on;
            if (!(lock_get(0, 4, id, &lv) && lv == want))
                printf("     %s KNOB %u (id %u): lock %d, want %d\n", what, c + 1u, id, lock_get(0, 4, id, &lv) ? lv : -999, want);
        } else {
            ok &= mo.b.count == nlocks && !memcmp(before, trk[0].p, sizeof before) &&
                  !(vp && vp >= TSEL->p && vp < TSEL->p + P_COUNT && motion_param((uint32_t)(vp - TSEL->p)) && d &&
                    d->label && d->label[0] != '-' && d->max > d->min);
            if (mo.b.count != nlocks || memcmp(before, trk[0].p, sizeof before))
                printf("     %s KNOB %u: not lockable, but changed\n", what, c + 1u);
        }
        (void)base;
        memset(&mo.b, 0, sizeof mo.b);
        memset(trk[0].step, 0, sizeof trk[0].step);
    }
    return (int)ok;
}
static void test_lock_entry_every_page(void)
{
    uint32_t i, l, ok = 1, pages = 0;
    char b[96];
    lock_fresh();
    for (i = 0; i < NPAGES; i++) {
        uint32_t f = PAGES[i].fam;
        if (PAGES[i].scope != SC_TRACK || (f != FAM_SND && f != FAM_LAY && f != FAM_FX && f != FAM_LFO) ||
            page_hidden(i))
            continue;
        for (l = 0; l < (PAGES[i].graph == GR_LDEST ? 4u : 1u); l++) {
            song.lslot = (uint8_t)l;
            open_page_at(i);
            snprintf(b, sizeof b, "%s %u (slot %u)", PAGES[i].title, i, l);
            ok &= (uint32_t)lock_page_ok(b);
            pages++;
        }
    }
    song.lslot = 0;
    home_screen();
    ui_frame();
    ok &= (uint32_t)lock_page_ok("HOME");
    home_tracks();
    ui_frame();
    ok &= (uint32_t)lock_page_ok("TRACKS");
    check("locks: on every SOUND, LAYER, FX, SLICER, RESON, FILTER, LFO, LFO DEST page, HOME and TRACKS a held step + "
          "a recordable knob writes a lock (its own value + 1), the knob and the base untouched; MODEL, TYPE, WAVE, "
          "DEST, SRC and the rest change nothing", ok && pages > 12u);
}
static void test_lock_before_hold(void)
{
    int16_t v = 0;
    uint32_t ok;
    lock_fresh();
    tap(B_EDIT);
    grid_down(WHITE[4]);
    grid_wait(100);
    host_ticks += 300u * 1000u * FM1_TICKS_PER_US;
    turn(EN_K2, 1);
    ui_frame();
    ok = lock_get(0, 4, lock_id(1), &v) && trk[0].step[4].on;
    grid_up(WHITE[4]);
    check("locks: a turn 0.1 s after the press writes the lock, turns the off step on; the release toggles nothing",
          ok && trk[0].step[4].on);
}
static void test_lock_cells(void)
{
    char want[16], val[12], m[16];
    const char *unit;
    uint32_t ok, id;
    int16_t lv = 0;
    lock_fresh();
    tap(B_EDIT);
    id = held_turn(1, 1);                            /* KNOB 2 locked on step 5 */
    ok = lock_get(0, 4, id, &lv);
    grid_up(WHITE[4]);
    grid_wait(2200);                                 /* (the touched mark gone) */
    grid_down(WHITE[4]);
    grid_wait(350);
    param_format(track_desc(TSEL, id), lv, val, &unit);
    snprintf(want, sizeof want, "|%sB", val);
    ok &= strstr(ui.col[1], want) != 0;
    param_format(track_desc(TSEL, lock_id(2)), TSEL->p[lock_id(2)], val, &unit);
    snprintf(want, sizeof want, "|%sA", val);
    ok &= strstr(ui.col[2], want) != 0;
    ok &= head_mode(m) && str_eq(m, "LOCK STEP 5");
    snap_page("locks/sound_held");
    grid_up(WHITE[4]);
    param_format(track_desc(TSEL, id), TSEL->p[id], val, &unit);
    snprintf(want, sizeof want, "|%sA", val);
    ok &= strstr(ui.col[1], want) != 0 && !head_mode(m);
    check("locks: step held: a locked cell shows the lock inverted, the others their value; LOCK STEP 5; let go: the "
          "knobs' values", ok);
}
static void test_lock_full(void)
{
    uint32_t i;
    lock_fresh();
    tap(B_EDIT);
    for (i = 0; mo.b.count < LK_MAX; i++)
        motion_add(1u + i / 512u, i % 64u, P_E0 + (i / 64u) % 8u, 1);
    held_turn(1, 1);
    grid_up(WHITE[4]);
    check("locks: a held turn with 1024 events: LOCKS FULL, nothing added", str_eq(ui.msg, "LOCKS FULL") &&
          mo.b.count == LK_MAX && lock_count(0) == 0u);
}
static void oct_dn_for(uint32_t ms)                  /* OCT- held ms, let go (the step key stays down) */
{
    press(B_OCTDN);
    ui_frame();
    grid_wait(ms);
    btn_up(B_OCTDN);
    ui_frame();
}
static void two_locks(void)                          /* E1 (SOUND 1) and CUT (FILTER) locked at step 5, motion E1 too */
{
    lock_set(0, 4, P_E1, 100);
    lock_set(0, 4, P_FCUT, 20);
    lock_set(0, 5, P_E1, 90);
    motion_add(0, 4, P_E1, 33);
}
static void test_lock_clear_page(void)
{
    uint32_t ok;
    int16_t v;
    lock_fresh();
    open_snd_page(1);                                /* (E1: TUNE DECAY TONE DRIVE) */
    two_locks();
    grid_down(WHITE[4]);
    grid_wait(350);
    oct_dn_for(100);
    ok = !lock_get(0, 4, P_E1, &v) && lock_get(0, 4, P_FCUT, &v) && lock_get(0, 5, P_E1, &v) && motion_count(0) == 1u;
    ok &= str_eq(ui.msg, "STEP 5 LOCKS CLEARED") && str_eq(cur_page()->title, "SOUND");
    grid_up(WHITE[4]);
    check("locks: step held + OCT- tap on SOUND clears that step's SOUND locks only (FILTER's, the next step's and "
          "motion kept)", ok && trk[0].step[4].on);
}
static void test_lock_clear_all(void)
{
    uint32_t ok;
    int16_t v;
    lock_fresh();
    tap(B_EDIT);
    tap(B_OCTUP);                                    /* (STEPS: OCT+ alone, LAYER on its release) */
    check("(LAYER)", str_eq(cur_page()->title, "LAYER"));
    two_locks();
    grid_down(WHITE[4]);
    grid_wait(350);
    press(B_OCTDN);
    ui_frame();
    grid_wait(700);
    ok = !lock_get(0, 4, P_E1, &v) && !lock_get(0, 4, P_FCUT, &v) && lock_get(0, 5, P_E1, &v) && motion_count(0) == 1u &&
         str_eq(ui.msg, "STEP 5 ALL CLEARED");
    btn_up(B_OCTDN);
    ui_frame();
    grid_up(WHITE[4]);
    check("locks: step held + OCT- held 0.6 s clears all its locks; the release after does nothing (still LAYER)",
          ok && str_eq(cur_page()->title, "LAYER"));
}
static void test_lock_oct_dn_alone(void)
{
    lock_fresh();
    tap(B_EDIT);
    tap(B_OCTUP);
    tap(B_OCTDN);
    check("locks: OCT- with no step held on LAYER: back to SOUND", str_eq(cur_page()->title, "SOUND"));
}
static void test_lock_step_page(void)
{
    step_t *s = &trk[0].step[4];
    lock_fresh();
    open_step_page();
    ui_frame();
    held_turn(3, -1);
    held_turn(1, 1);
    turn(EN_SELECT, 1);
    ui_frame();
    held_turn(2, 1);
    grid_up(WHITE[4]);
    check("locks: SEQ STEP in STEPS: held + KNOB 4 / 2 / 3 and SELECT are PROB / VELO / NUDGE / RATCH, no lock",
          s->on && s->cond == cond_store(19) && s->rat == 1u && step_vel(s) == 104u && s->micro == 1 && mo.b.count == 0u);
}
static void test_lock_song_busy(void)
{
    lock_fresh();
    tap(B_EDIT);
    chain.armed = 1;
    held_turn(1, 1);
    grid_up(WHITE[4]);
    chain.armed = 0;
    check("locks: while a song plays (or is armed) a held key gives no lock step: no lock", mo.b.count == 0u &&
          lock_step() == NSTEP);
}

/* ---- locks shown (spec 2026-10-24): the footer's underline under a locked step in STEPS; MOTION's counts */
static uint32_t trig_x(uint32_t i) { return 6u + i * 14u + i / 4u * 2u; }   /* (draw_foot: cv_trigs at x 6, y 5) */
static int lock_mark(uint32_t i)                     /* the underline under trig box i (bank-relative) */
{
    uint16_t ink = fb[(Y_TRIG + 5u) * 240u + trig_x(i)];   /* (the box's top-left: ink) */
    uint32_t x, n = 0;
    for (x = 0; x < 10u; x++)
        n += fb[(Y_TRIG + 17u) * 240u + trig_x(i) + x] == ink;
    return n == 10u;
}
static void test_foot_lock_marks(void)
{
    uint32_t i, ok = 1;
    lock_fresh();
    tap(B_EDIT);
    TSEL->p[P_SLEN] = 32;
    lock_set(0, 3, P_E1, 100);
    lock_set(0, 18, P_FCUT, 10);
    motion_add(0, 7, P_E1, 5);                       /* (motion: no mark) */
    ui_frame();
    ui_frame();
    for (i = 0; i < 16u; i++)
        ok &= lock_mark(i) == (i == 3u);
    check("locks: STEPS, bank 1: a mark under step 4's box only (not under motion's step 8)", ok);
    press(B_ENV);
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    ui_frame();
    for (i = 0, ok = ui.bank == 1u && ui.env == 1u; i < 16u; i++)
        ok &= lock_mark(i) == (i == 2u);
    check("locks: bank 2: the mark under step 19's box (the bank's 3rd)", ok);
    snap_page("locks/foot_bank1");
    env_tap();
    ui_frame();
    for (i = 0, ok = ui.env == 0u; i < 16u; i++)
        ok &= !lock_mark(i);
    check("locks: ENV off (TRACKS): no marks", ok);
}
static void test_motion_page_counts(void)
{
    uint32_t i;
    char m[24], l[24];
    ui_host_init();
    song.sel = 0;
    memset(&mo.b, 0, sizeof mo.b);
    for (i = 0; i < 40u; i++)
        motion_add(0, i, P_E2, 3);
    for (i = 0; i < 212u; i++)
        lock_set(0, i % 64u, P_E0 + i / 64u, 9);
    lock_set(1, 0, P_E0, 9);                         /* (another track's) */
    seq_open("MOTION");
    ui_frame();
    snprintf(m, sizeof m, "MOTION|40");
    snprintf(l, sizeof l, "LOCKS|212");
    check("MOTION page: KNOB 2 MOTION 40, KNOB 3 LOCKS 212 (the selected track's)",
          strstr(ui.col[1], m) == ui.col[1] && strstr(ui.col[2], l) == ui.col[2]);
    snap_page("locks/motion_counts");
    memset(&mo.b, 0, sizeof mo.b);
}

/* device test 2026-10-25 ("ENV acts only from the second push"): the FM-1's tick counter has any low bits at a press
 * (the host's advance in steps of 24000: bit 1 always 0); ENV, and OCT- clearing a held step's locks, act on one
 * press at every phase of the clock */
static void test_env_any_tick_phase(void)
{
    uint32_t ph, ok = 1, n = 0;
    int16_t v;
    ui_host_init();
    open_snd_page(1);                                /* (E1: TUNE DECAY TONE DRIVE) */
    for (ph = 0; ph < 8u; ph++) {
        uint32_t was = ui.env;
        host_ticks = (host_ticks & ~7u) + ph;
        env_tap();
        ok &= ui.env == (was ^ 1u);
        n += ui.env != was;
    }
    check("ENV: one press toggles STEPS at every phase of the tick counter (8 presses, 8 toggles)", ok && n == 8u);
    for (ph = 0; ph < 8u; ph++) {                    /* in STEPS: hold step 5, OCT- tap clears its SOUND locks */
        if (!ui.env)
            env_tap();
        lock_set(0, 4, P_E1, 100);
        grid_down(WHITE[4]);
        grid_wait(350);
        host_ticks = (host_ticks & ~7u) + ph;
        press(B_OCTDN);
        ui_frame();
        grid_wait(100);
        btn_up(B_OCTDN);
        ui_frame();
        grid_up(WHITE[4]);
        ok &= !lock_get(0, 4, P_E1, &v);
    }
    check("locks: step held + OCT- tap clears at every phase of the tick counter", ok);
    memset(&mo.b, 0, sizeof mo.b);
}
/* .. one press after: a bank change with ENV held, a held step, a page change, the menu, power-on */
static int env_one_press(void)
{
    uint32_t was = ui.env;
    host_ticks = (host_ticks & ~7u) + 6u;
    env_tap();
    if (ui.env == was)
        printf("     ENV press did not toggle (env %u, page %s, fx_knobs %u, menu %u)\n", ui.env, cur_page()->title, fx_knobs, ui.menu);
    return ui.env == (was ^ 1u);
}
static void test_env_one_press_after_states(void)
{
    uint32_t ok;
    ui_host_init();                                  /* (power-on) */
    tap(B_EDIT);
    TSEL->p[P_SLEN] = 64;
    ok = env_one_press();                            /* on */
    press(B_ENV);
    ui_frame();
    press(B_OCTUP);
    ui_frame();
    release_all();
    ui_frame();
    ok &= ui.bank == 1u && ui.env == 1u && env_one_press();   /* after ENV + OCT+: off */
    ok &= env_one_press();                           /* on */
    grid_down(WHITE[2]);
    grid_wait(400);
    grid_up(WHITE[2]);
    ok &= env_one_press();                           /* after a held step: off */
    tap(B_FX);
    grid_wait(100);                                  /* (a hand's gap: FX's release frame is PERFORM's) */
    ok &= env_one_press();                           /* after a page change: on */
    hold(B_HOME);
    hold(B_HOME);                                    /* the menu, closed */
    ok &= !ui.menu && env_one_press();               /* after the menu: off */
    check("ENV: one press toggles after ENV + OCT+, a held step, a page change, the menu, power-on", ok);
}
/* .. and lock entry after one ENV press, through the panel's own path (ENV, a step key, KNOB 2) */
static void test_env_one_press_then_lock(void)
{
    int16_t v = 0;
    uint32_t id;
    ui_host_init();
    tap(B_EDIT);
    song.sel = 0;
    memset(&mo.b, 0, sizeof mo.b);
    host_ticks = (host_ticks & ~7u) + 2u;
    env_tap();
    id = held_turn(1, 2);
    grid_up(WHITE[4]);
    check("one ENV press (tick bit 1 set), step 5 held + KNOB 2: a lock on step 5", ui.env == 1u && id < P_COUNT &&
          lock_get(0, 4, id, &v) && lock_count(0) == 1u);
    memset(&mo.b, 0, sizeof mo.b);
}

/* device test 2026-10-25: STEPS shows a padlock in the top bar (x 207..216, rows 3..12, the icons' 5 x 5 at 2x), on
 * every page; TRACKS none */
static uint32_t head_lock_px(void)                   /* the padlock's square: pixels not the bar's ink */
{
    uint16_t ink = fb[(Y_HEAD + 1u) * 240u + 206u];
    uint32_t x, y, n = 0;
    for (y = 3; y < 13u; y++)
        for (x = 207; x < 217u; x++)
            n += fb[(Y_HEAD + y) * 240u + x] != ink;
    return n;
}
static void test_head_lock_icon(void)
{
    static const uint32_t FAMS[4] = {FAM_SND, FAM_FX, FAM_LFO, FAM_SEQ};
    uint32_t f, ok;
    ui_host_init();
    tap(B_EDIT);
    ui_frame();
    ok = head_lock_px() == 0u;
    env_tap();
    ui_frame();
    ok &= head_lock_px() == 76u;
    snap_page("locks/head_sound");
    for (f = 0; f < 4u; f++) {
        open_family(FAMS[f]);
        ui_frame();
        ok &= head_lock_px() == 76u;
    }
    snap_page("locks/head_seq");
    home_screen();
    ui_frame();
    ok &= head_lock_px() == 76u;
    snap_page("locks/head_home");
    env_tap();
    ui_frame();
    ok &= head_lock_px() == 0u;
    check("STEPS: a padlock in the top bar on every page (SOUND, FX, LFO, SEQ, HOME); TRACKS: none", ok);
}

/* release check 2026-10-25: the held step's "LOCK STEP n" line drawn whole (no glyph cut by a neighbour's paint), on
 * the top bar of every page where a step can be held in STEPS, and in HOME's strip */
static uint16_t ref_px[16 * 240];
static int text_whole(const char *t, uint32_t y0, uint32_t y1, uint16_t fg, uint16_t bg)   /* t somewhere in rows y0..y1 */
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 2, t), h = 10u, x, y, i, j, good;
    cv_begin(w, h, bg);
    md_text(0, 0, &MD_F3, 2, t, fg);
    for (i = 0; i < w * h; i++)
        ref_px[i] = (uint16_t)((cv_px[i] >> 8) | (cv_px[i] << 8));
    for (y = y0; y + h <= y1 + 1u; y++)
        for (x = 0; x + w <= 240u; x++) {
            for (j = 0, good = 1; good && j < h; j++)
                for (i = 0; good && i < w; i++)
                    good = fb[(y + j) * 240u + x + i] == ref_px[j * w + i];
            if (good)
                return 1;
        }
    return 0;
}
static int lock_line_whole_now(const char *where);
static int lock_line_whole(const char *where)    /* as the frames left it, and after a full repaint */
{
    int ok = lock_line_whole_now(where);
    ui.force = 1;
    ui_frame();
    return ok && lock_line_whole_now(where);
}
static int lock_line_whole_now(const char *where)
{
    char t[16];
    int ok;
    snprintf(t, sizeof t, "LOCK STEP %u", (unsigned)lock_view_step() + 1u);
    ok = lock_view_step() < NSTEP && text_whole(t, 0, 15, C_BG, C_INK);   /* the top bar: BG on the ink bar */
    if (ok && ui.home) {                                                  /* HOME's strip: its mode line, whole */
        char sh[12];                                                      /* (its 58 px: "LOCK 5") */
        snprintf(sh, sizeof sh, "LOCK %u", (unsigned)lock_view_step() + 1u);
        ok = (text_whole(t, Y_KNOB + 30u, Y_KNOB + 50u, C_INK, C_BG) || text_whole(sh, Y_KNOB + 30u, Y_KNOB + 50u, C_INK, C_BG)) &&
             !text_whole("LOCK ST", Y_KNOB + 30u, Y_KNOB + 50u, C_INK, C_BG);   /* (never cut: "LOCK ST..") */
        ok = ok || (md_text_w(&MD_F3, 2, t) <= 57 && text_whole(t, Y_KNOB + 30u, Y_KNOB + 50u, C_INK, C_BG));
    }
    if (!ok)
        printf("     LOCK STEP line not whole: %s\n", where);
    return ok;
}
static void test_lock_line_whole_every_page(void)
{
    uint32_t i, ok = 1, n = 0;
    lock_fresh();
    for (i = 0; i < NPAGES; i++) {
        uint32_t f = PAGES[i].fam;
        if (f == FAM_SEQ || page_hidden(i))
            continue;
        open_page_at(i);
        grid_down(WHITE[4]);
        grid_wait(400);
        if (lock_page()) {
            ok &= (uint32_t)lock_line_whole(PAGES[i].title);
            n++;
        }
        grid_up(WHITE[4]);
        grid_wait(100);
    }
    home_screen();
    ui_frame();
    grid_down(WHITE[4]);
    grid_wait(400);
    ok &= (uint32_t)lock_line_whole("HOME");
    snap_page("locks/home_held");
    grid_up(WHITE[4]);
    home_tracks();
    ui_frame();
    grid_down(WHITE[4]);
    grid_wait(400);
    ok &= (uint32_t)lock_line_whole("TRACKS");
    grid_up(WHITE[4]);
    check("locks: the LOCK STEP 5 line whole on every page a step can be held in STEPS (top bar; HOME's strip too)",
          ok && n > 15u);
}

/* ---- Plan 2 Task 3: per-step chop. A step held + SELECT: the held steps' chop (PLAY CHOP, 0..chops-1) or note (KEY,
 * semitones), previewed, the track's current chop; a tapped off step gets the current chop (key_nt); the grid shows
 * each on step's chop; TOOLS CHOPS lays the slot's chops over LEN; MIDI note-in sets the current chop (drum_test) */
enum { TK_CHOPS = 25 };                               /* F#5 */
static void chop_ready(uint32_t set)                  /* T1 on slot set, PLAY CHOP, an empty pattern, STEP */
{
    slot_preset_ready(set);
    TSEL->p[P_SPLAY] = 1;
    memset(TSEL->step, 0, sizeof TSEL->step);
    TSEL->key_nt = 0;
    open_step_page();
    quiet_all();
}
static void chop_turn(int32_t d)                      /* KNOB 1 (user 2026-12-09; SELECT is RATCH): a step a detent */
{
    int32_t i;
    for (i = d < 0 ? -d : d; i > 0; i--) {
        turn(EN_K1, d < 0 ? -1 : 1);
        ui_frame();
    }
}
static void chop_sel(int32_t d) { turn(EN_SELECT, d); ui_frame(); }
static void test_chop_select_hold(void)
{
    uint32_t pg;
    char fn[16];
    chop_ready(2);                                    /* SAMPLE3 DRUMS: 16 chops */
    pg = ui.page;
    TSEL->step[4].on = 1;
    grid_down(WHITE[4]);
    chop_turn(4);
    check("chop: step 5 held + KNOB 1 +4: its chop 4 (CHOP 05), previewed, the current chop; the page stays",
          TSEL->step[4].on && TSEL->step[4].nt == 4 && trk_sounds(0) && TSEL->key_nt == 4 && ui.page == pg);
    check("chop: the footer says CHOP:05 while it is held", foot_note(fn) && str_eq(fn, "CHOP:05"));
    grid_up(WHITE[4]);
    check("chop: let go after the turn: no tap (still on, chop 4)", TSEL->step[4].on && TSEL->step[4].nt == 4);
    TSEL->step[4].nt = 1;
    TSEL->step[6].on = 1;
    TSEL->step[6].nt = 3;
    grid_down(WHITE[4]);
    grid_down(WHITE[6]);
    chop_turn(2);
    check("chop: two steps held + KNOB 1 +2: both change (3, 5)", TSEL->step[4].nt == 3 && TSEL->step[6].nt == 5);
    grid_up(WHITE[4]);
    grid_up(WHITE[6]);
    TSEL->key_nt = 9;
    grid_down(WHITE[4]);
    chop_sel(1);
    chop_sel(1);
    check("chop: SELECT with a step held is its RATCH (1 -> 3), no page turn, chop and current chop unchanged",
          TSEL->step[4].rat == 2 && TSEL->step[4].nt == 3 && TSEL->key_nt == 9 && ui.page == pg);
    grid_up(WHITE[4]);
    chop_sel(1);
    check("chop: SELECT with no step held still turns the page", ui.page != pg);
    chop_ready(0);                                    /* SAMPLE1 CHORDS: 8 chops */
    TSEL->step[2].on = 1;
    grid_down(WHITE[2]);
    chop_turn(20);
    check("chop: on a CHOP track the chop stops at the slot's last (8 chops: 7)", TSEL->step[2].nt == 7);
    chop_turn(-30);
    check("chop: .. and at the first (0)", TSEL->step[2].nt == 0);
    grid_up(WHITE[2]);
    TSEL->step[2].nt = 12;                            /* (an old note past the chops: chop (12 & 15) = 12, none) */
    grid_down(WHITE[2]);
    chop_turn(-1);
    check("chop: a step past the slot's chops back inside them (7)", TSEL->step[2].nt == 7);
    grid_up(WHITE[2]);
    TSEL->p[P_SPLAY] = 0;                             /* PLAY KEY: the note in semitones */
    TSEL->step[3].on = 1;
    TSEL->step[3].nt = 0;
    grid_down(WHITE[3]);
    chop_turn(3);
    check("chop: a KEY track: a held step's note up 3 semitones", TSEL->step[3].nt == 3 && TSEL->key_nt == 3);
    chop_turn(-5);
    check("chop: .. and down below C4 (-2), not clamped to the chops", TSEL->step[3].nt == -2);
    chop_turn(127);
    check("chop: .. at most NT_MAX", TSEL->step[3].nt == NT_MAX);
    grid_up(WHITE[3]);
}

static void test_chop_paint(void)
{
    char fn[16];
    uint32_t i;
    chop_ready(2);
    tap(B_EDIT);                                      /* the pads (SOUND): chop 6 played (white key 6); KEYS no longer
                                                       * sets the current chop (pads, user 2026-12-09) */
    keys(1u << WHITE[5]);
    ui_frame();
    keys(0);
    ui_frame();
    check("paint: a pad played chop 6: the current chop 5", TSEL->key_nt == 5);
    check("paint: the footer says CHOP:06 after it was played", foot_note(fn) && str_eq(fn, "CHOP:06"));
    for (i = 0; i < 200u; i++)
        ui_frame();
    check("paint: .. not for ever (the page number back)", !foot_note(fn));
    open_step_page();
    check("paint: back on STEP, the current chop kept (5)", TSEL->key_nt == 5);
    grid_down(WHITE[9]);
    grid_up(WHITE[9]);
    check("paint: an off step tapped: on with the current chop (5)", TSEL->step[9].on && TSEL->step[9].nt == 5);
    grid_down(WHITE[9]);
    grid_up(WHITE[9]);
    check("paint: an on step tapped: off", !TSEL->step[9].on);
    grid_down(WHITE[11]);                             /* an off step held: on with the current chop too */
    grid_wait(STEP_HOLD_MS + 50u);
    grid_up(WHITE[11]);
    check("paint: an off step held: on with the current chop", TSEL->step[11].on && TSEL->step[11].nt == 5);
    chop_ready(0);                                    /* SAMPLE1 CHORDS: 8 chops */
    midi_play(TSEL, 100u, 80 - 60);                   /* MIDI G#5: key_nt 20 */
    grid_down(WHITE[3]);
    grid_up(WHITE[3]);
    midi_play(TSEL, 100u, 75 - 60);                   /* MIDI D#5: key_nt 15, chop 16 (CHORDS has 8) */
    grid_down(WHITE[5]);
    grid_up(WHITE[5]);
    check("paint after MIDI notes 80 and 75 (key_nt 20, 15) on 8 chops: chop 4 (20 & 15), chop 7 (clamped to the last)",
          TSEL->step[3].on && TSEL->step[3].nt == 4 && TSEL->step[5].on && TSEL->step[5].nt == 7);
    quiet_all();
}

/* review I2a: a step held + SELECT on a track the grid shows Grids' steps of (view_src): swallowed, nt as it was, the
 * release no tap (the step stays on); ui_locked (RESTORING): tests/editor_backup_test.c tools_edit */
static void test_chop_turn_view_src(void)
{
    uint32_t pg;
    chop_ready(2);
    pg = ui.page;
    TSEL->step[4].on = 1;
    TSEL->step[4].nt = 1;
    TSEL->p[P_SRC] = 1;                               /* Grids BD */
    grid_down(WHITE[4]);
    chop_turn(3);
    grid_up(WHITE[4]);
    check("chop: SELECT on a held step of a Grids-source track: swallowed (nt 1, still on), the page stays",
          view_src(TSEL) && TSEL->step[4].on && TSEL->step[4].nt == 1 && ui.page == pg);
    TSEL->p[P_SRC] = 0;
}

/* review M2: a load or INIT puts key_nt back to C4 (chop 1): not a chop played, no CHOP:01 in the footer */
static void test_chop_seen_load(void)
{
    uint32_t ok;
    chop_ready(2);
    project_save(0);
    TSEL->key_nt = 5;                                 /* a chop played: CHOP:06 */
    ui_frame();
    ok = ui.chop_t != 0;
    ui.chop_t = 0;
    ui_frame();
    project_load(0);                                  /* key_nt 0 */
    ui_frame();
    ui_frame();
    ok &= TSEL->key_nt == 0 && chop_track(TSEL) && !ui.chop_t;
    TSEL->key_nt = 5;
    ui_frame();
    ui.chop_t = 0;
    init_all();                                       /* TOOLS INIT*: the kit, key_nt 0 */
    ui_frame();
    ui_frame();
    ok &= TSEL->key_nt == 0 && chop_track(TSEL) && !ui.chop_t;
    TSEL->key_nt = 3;                                 /* a chop played after it: shown again */
    ui_frame();
    check("chop footer: a project load and INIT (key_nt back to 0) show no CHOP:01; a chop played after still does",
          ok && ui.chop_t);
    ui.chop_t = 0;
}

/* text s at 1x in the graph band, its top left within x0..x1, y0..y1 (screen), 1 px clear around it */
static int text1_at(const char *s, uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1)
{
    uint32_t w = (uint32_t)md_text_w(&MD_F3, 1, s) + 2u, h = 7u, x, y, i, j;
    int ok;
    cv_begin(w, h, C_BG);
    md_text(1, 1, &MD_F3, 1, s, C_INK);
    for (y = y0 - 1u; y <= y1 - 1u; y++)
        for (x = x0 - 1u; x <= x1 - 1u; x++) {
            for (ok = 1, j = 0; j < h && ok; j++)
                for (i = 0; i < w && ok; i++)
                    ok = (fb[(y + j) * 240u + x + i] == C_INK) == (cv_px[j * w + i] == swap16(C_INK));
            if (ok)
                return 1;
        }
    return 0;
}
static void test_chop_grid(void)
{
    uint32_t y = Y_GRAPH + G_OY + 30u + 38u;          /* (the graph canvas from Y_GRAPH + G_OY) */
    chop_ready(2);
    TSEL->step[0].on = 1;
    TSEL->step[0].nt = 4;
    TSEL->step[5].on = 1;
    TSEL->step[5].nt = 11;
    TSEL->step[6].on = 1;                             /* chop 1 */
    ui.force = 1;
    ui_frame();
    snap_page("seq/chop_numbers");
    check("grid: step 1 shows its chop 5 under it", text1_at("5", 4, 14, y, y + 8u));
    check("grid: step 6 shows its chop 12", text1_at("12", 4 + 5 * 14 + 2, 4 + 5 * 14 + 12, y, y + 8u));
    check("grid: step 7 shows its chop 1", text1_at("1", 4 + 6 * 14 + 2, 4 + 6 * 14 + 12, y, y + 8u));
    check("grid: an off step no number", !text1_at("1", 4 + 1 * 14, 4 + 1 * 14 + 10, y, y + 8u));
}

static void chops_slot_swap(uint32_t k)               /* slot k's first two zones' data swapped (out of order) */
{
    smp_user_hdr_t *h = (smp_user_hdr_t *)(usr_img + k * 0x14000u);
    uint32_t o = h->zone[0].off;
    h->zone[0].off = h->zone[1].off;
    h->zone[1].off = o;
    smp_user_scan(k);
    smp_slots_sync();
}
static void test_tools_chops(void)
{
    uint32_t i, ok = 1;
    step_t before[NSTEP];
    chop_ready(2);                                    /* SAMPLE3 DRUMS: 16 chops in order, LEN 16 */
    TSEL->p[P_SLEN] = 16;
    TSEL->step[3].on = 1;
    TSEL->step[3].nt = 9;
    tools_reset();
    tools_open();
    check("TOOLS CHOPS: lit on a slot with chops", led_lit(14u + TK_CHOPS));
    snap_page("seqtools/03_tools_chops");
    seq_key(TK_CHOPS);
    tools_close();
    for (i = 0; i < 16u; i++)
        ok &= TSEL->step[i].on && TSEL->step[i].nt == (int8_t)i;
    check("TOOLS CHOPS: 16 chops, LEN 16, in order: steps 1..16 = chops 1..16", ok);
    TSEL->p[P_SLEN] = 32;                             /* LEN 32: chop i at step 2i (where its data starts) */
    tools_open();
    seq_key(TK_CHOPS);
    tools_close();
    for (ok = 1, i = 0; i < 32u; i++)
        ok &= (i & 1u) ? !TSEL->step[i].on : TSEL->step[i].on && TSEL->step[i].nt == (int8_t)(i / 2u);
    check("TOOLS CHOPS: LEN 32: chop i at step 2i, the steps between off", ok);
    chops_slot_swap(2);                               /* chop 1's data after chop 2's */
    tools_open();
    seq_key(TK_CHOPS);
    tools_close();
    for (ok = 1, i = 0; i < 32u; i++)
        ok &= i < 16u ? TSEL->step[i].on && TSEL->step[i].nt == (int8_t)i : !TSEL->step[i].on;
    check("TOOLS CHOPS: offsets out of order: one step a chop (steps 1..16), the rest off", ok);
    chops_slot_swap(2);
    TSEL->p[P_E4] = 3;                                /* SAMPLE4: empty */
    memcpy(before, TSEL->step, sizeof before);
    tools_open();
    check("TOOLS CHOPS: dark on an empty slot", !led_lit(14u + TK_CHOPS));
    seq_key(TK_CHOPS);
    check("TOOLS CHOPS: an empty slot: EMPTY", ui.msg_t && str_eq(ui.msg, "EMPTY"));
    tools_close();
    check("TOOLS CHOPS: .. and the pattern unchanged", !memcmp(before, TSEL->step, sizeof before));
}

/* Plan 2 Task 7 (R6): the blue MPC skin. BLUE: ground #1d3fb8, white ink, the playhead in the accent #ffd84a (the
 * other themes: accent = ink); the font as before (user decision: the original font kept) */
static void test_skin(void)
{
    const uint16_t BG = RGB(0x1d, 0x3f, 0xb8), INK = RGB(0xff, 0xff, 0xff), ACC = RGB(0xff, 0xd8, 0x4a);
    uint32_t k, ok = 1, n;
    ui_host_init();
    check("skin: BLUE the default, #1d3fb8 ground, white ink, #ffd84a accent",
          theme_index(settings.palette) == 2u && C_BG == BG && C_INK == INK && C_ACC == ACC);
    for (k = 0; k < NTHEMES; k++)
        ok &= k == 2u ? THEMES[k].acc == ACC : THEMES[k].acc == THEMES[k].ink;
    check("skin: the other themes' accent is their ink", ok);
    check("skin: md_text_w(\"TEMPO 120\") as before (70)", md_text_w(&MD_F3, 2, "TEMPO 120") == 70);
    kit_session();
    ui_frame();
    check("skin: the screen's ground is #1d3fb8", fb_count(0, 0, 240, 240, BG) > 240u * 240u / 4u);
    check("skin: stopped, no accent anywhere", fb_count(0, 0, 240, 240, ACC) == 0u);
    transport_req = 1;
    seq_play_to(0, 5);
    ui_frame();
    n = fb_count(0, Y_TRIG, 240, H_TRIG, ACC);
    check("skin: HOME, playing: the trig strip's playhead outline (14 x 14) in the accent", n == 52u);
    seq_open("STEP");
    seq_play_to(0, 9);
    ui_frame();
    n = fb_count(0, 0, 240, Y_TRIG, ACC);
    check("skin: STEP, playing: the grid's playhead bar (11 x 3) in the accent", n == 33u);
    transport_req = 1;
    ui_frame();
}

/* flow audit A-C (2026-12-08): nothing pressed or queued in CHOP EDIT acts after it, or past it */
static void ced_out_with(uint32_t b)                 /* b pressed in CHOP EDIT, EDIT tapped while held, b let go out */
{
    press(b);
    ui_frame();
    ui_frame();
    press(B_EDIT);
    ui_frame();
    fm1_in.buttons &= ~(1u << panel.btn[B_EDIT]);
    ui_frame();
    ui_frame();
    ui_frame();
    release_all();
    ui_frame();
    ui_frame();
}
static void test_ced_no_leaks(void)
{
    static const struct { uint32_t b; const char *what; } HELD[4] = {
        {B_SEQ, "SEQ"}, {B_GLO, "GLO"}, {B_SAVE, "SAVE"}, {B_ENV, "ENV"}};
    uint32_t i, pg, env0, ok;
    for (i = 0; i < 4u; i++) {                       /* A: held across the exit: no tap there */
        char w[96];
        slot_preset_ready(2);
        ui.home = 0;                                 /* (a SOUND page: a SEQ / GLO / SAVE tap would leave it) */
        ui.page = 0;
        ui.force = 1;
        ui_frame();
        pg = ui.page;
        env0 = ui.env;
        ced_enter((uint32_t)TSEL->p[P_E4]);
        ok = ui.ced != 0;
        ced_out_with(HELD[i].b);
        snprintf(w, sizeof w, "CHOP EDIT: %s pressed in it, let go after exit: no tap (page, ENV, screens as they were)",
                 HELD[i].what);
        check(w, ok && !ui.ced && !ui.home && ui.page == pg && ui.env == env0 && !ui.mute && !ui.tools &&
                     !ui.cue_map && cur_fam() != FAM_SAVE);
    }
    slot_preset_ready(2);                            /* A: ENV pressed in the list, let go in CHOP EDIT */
    ui_frame();
    env0 = ui.env;
    edit_hold_ms(600);
    fm1_in.buttons |= 1u << panel.btn[B_ENV];
    host_btn_edges |= 1u << panel.btn[B_ENV];
    edit_hold_frames(2);
    keys(1u << CUE_BK[TSEL->p[P_E4]]);
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    ok = ui.ced != 0;
    release_all();
    ui_frame();
    ui_frame();
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    check("CHOP EDIT: ENV pressed in the list, let go in it: no STEPS / TRACKS toggle after exit", ok && !ui.ced &&
          ui.env == env0);
    slot_preset_ready(2);                            /* A: OCT+ pressed in the list (STEP, 2 banks), let go in it */
    TSEL->p[P_SLEN] = 32;
    seq_open("STEP");
    ui.bank = 0;
    edit_hold_ms(600);
    fm1_in.buttons |= 1u << panel.btn[B_OCTUP];
    host_btn_edges |= 1u << panel.btn[B_OCTUP];
    edit_hold_frames(2);
    keys(1u << CUE_BK[TSEL->p[P_E4]]);
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    ok = ui.ced != 0;
    release_all();
    ui_frame();
    ui_frame();
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    check("CHOP EDIT: OCT+ pressed in the list, let go in it: no next bank after exit", ok && !ui.ced && ui.bank == 0u);
    TSEL->p[P_SLEN] = 16;
    slot_preset_ready(2);                            /* B: FX held + a white key: the screen's chop, no PERFORM */
    ui_frame();
    ced_enter((uint32_t)TSEL->p[P_E4]);
    press(B_FX);
    ui_frame();
    keys(1u << STEP_KEY[1]);
    render_mix(0, 0, CTL);
    ui_frame();
    ok = !kb_layer && ui.ce_sel == 1u;
    keys(0);
    render_mix(0, 0, CTL);
    release_all();
    ui_frame();
    ui_frame();
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    check("CHOP EDIT: FX held + a white key picks its chop (no PERFORM key); after exit no layer",
          ok && !ui.ced && !ui.layer && !kb_layer);
    slot_preset_ready(2);                            /* C: a learned PLAY plays there; a learned NEXT is dropped */
    ui_frame();
    ced_enter((uint32_t)TSEL->p[P_E4]);
    ml_q[ml_qw % ML_QN] = ML_A_PLAY;
    ml_qw++;
    ui_frame();
    ok = ui.ced && (song.playing || transport_req == 1);
    if (song.playing || transport_req == 1) {
        press(B_PLAY);                               /* (stopped again, in CHOP EDIT) */
        ui_frame();
        release_all();
        ui_frame();
        ui_frame();
    }
    ml_q[ml_qw % ML_QN] = ML_A_NEXT;
    ml_qw++;
    ui_frame();
    ui_frame();
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    check("CHOP EDIT: a learned PLAY acts there (as PLAY); a learned NEXT TRACK dropped, none on exit",
          ok && !ui.ced && !song.playing && transport_req != 1 && song.sel == 0);
}

/* flow audit 2 (user 2026-12-09): every page or path FMPC3000 added: entry, every exit, conflicts. After each exit
 * the state is clean: no overlay up, no modifier latched, no edit mode left, the page as it was */
static int fa_clean(void)                              /* nothing up, nothing latched (CHOP EDIT, the list, MUTE,
                                                        * TOOLS, the cue map, PERFORM, the menu, a dialog) */
{
    return !ui.ced && !ui.slots && !ui.mute && !ui.tools && !ui.cue_map && !ui.layer && !ui.menu && !ui.confirm &&
           !(mute_mask & MUTE_LATCH) && !ui.srec && !kb_layer;
}
static void fa_boot(void)                             /* the start screen's animation running, as after power-on */
{
    ui_host_init();
    fx_slots_default();
    fm1_ms = 40000u;
    draw_boot_title();
    ui_frame();
}
static void fa_frames(uint32_t n, uint32_t held)      /* n frames (1 ms each) with buttons held */
{
    uint32_t i;
    for (i = 0; i < n; i++) {
        fm1_in.buttons |= held;
        ui_frame();
    }
}
static void test_flow_boot(void)
{
    static const struct { uint32_t b; const char *what; } B[7] = {
        {B_HOME, "HOME"}, {B_REC, "REC"}, {B_GLO, "GLO"}, {B_EDIT, "EDIT"}, {B_FX, "FX"}, {B_SEQ, "SEQ"},
        {B_SAVE, "SAVE"}};
    uint32_t i, j, ok;
    char w[120];
    for (j = 0; j < 2u; j++)
        for (i = 0; i < 7u; i++) {                    /* pressed to skip it: tapped (2 frames), or held 0.9 s */
            uint32_t pg, home, hm;
            fa_boot();
            pg = ui.page, home = ui.home, hm = ui.hmode;
            press(B[i].b);
            fa_frames(j ? 900u : 2u, 1u << panel.btn[B[i].b]);
            ok = !boot_anim.on && fa_clean() && ui.page == pg && ui.home == home;   /* (held: no screen either) */
            release_all();
            ui_frame();
            ui_frame();
            snprintf(w, sizeof w, "flow: %s %s to skip the start screen: skipped, nothing else while held or after "
                     "(page, HOME, REC, no screen)", B[i].what, j ? "held 0.9 s" : "tapped");
            check(w, ok && fa_clean() && ui.page == pg && ui.home == home && ui.hmode == hm &&
                         !song.rec && !song.playing);
        }
    fa_boot();
    ok = ui.page;
    turn(EN_SELECT, 2);
    turn(EN_ALGO, 2);
    turn(EN_K1, 3);
    ui_frame();
    fm1_ms += 2400u;                                   /* (it ends on its own) */
    ui_frame();
    ui_frame();
    check("flow: SELECT, ALGORITHM, KNOB 1 turned during the start screen: no page, track or value moved after it",
          !boot_anim.on && ui.page == ok && ui.home && song.sel == 0 && trk[0].p[P_LEVEL] == TP[P_LEVEL].def);
    fa_boot();
    ok = ui.env;
    press(B_ENV);
    ui_frame();
    release_all();
    ui_frame();
    check("flow: ENV pressed to skip it: no STEPS / TRACKS toggle", !boot_anim.on && ui.env == ok);
}
static void test_flow_slots_overlays(void)
{
    uint32_t ok, q;
    slot_preset_ready(2);                              /* the list up (EDIT held), then SAVE held + top key 2 */
    edit_hold_ms(600);
    q = ui.slots == 1u;
    press(B_SAVE);
    fa_frames(500, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_SAVE]);
    keys(1u << CUE_BK[1]);
    fa_frames(2, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_SAVE]);
    keys(0);
    fa_frames(2, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_SAVE]);
    ok = q && !ui.cue_map && TSEL->p[P_E4] == 1;
    release_all();
    ui_frame();
    ui_frame();
    check("flow: SAMPLES list + SAVE held + top key 2: the list's key (SAMPLE2), no cue map under the list",
          ok && fa_clean());
    slot_preset_ready(2);
    edit_hold_ms(600);
    press(B_FX);
    fa_frames(500, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_FX]);
    ok = ui.slots == 1u && !ui.layer;
    release_all();
    ui_frame();
    ui_frame();
    check("flow: SAMPLES list + FX held: the list stays, no PERFORM map under it; nothing after", ok && fa_clean() &&
          !ui.layer);
    slot_preset_ready(2);
    edit_hold_ms(600);
    press(B_GLO);
    fa_frames(500, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_GLO]);
    ok = ui.slots == 1u && !ui.mute;
    release_all();
    ui_frame();
    ui_frame();
    check("flow: SAMPLES list + GLO held: no MUTE screen; GLO let go: no GLOBAL page", ok && fa_clean() &&
          cur_fam() != FAM_GLO);
    slot_preset_ready(2);
    edit_hold_ms(600);
    press(B_SEQ);
    fa_frames(500, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_SEQ]);
    ok = ui.slots == 1u && !ui.tools;
    release_all();
    ui_frame();
    ui_frame();
    check("flow: SAMPLES list + SEQ held: no TOOLS screen; SEQ let go: no SEQ page", ok && fa_clean() &&
          cur_fam() != FAM_SEQ);
    slot_preset_ready(2);                              /* KEYS, STEP, stopped: a REC tap in the list */
    open_step_page();
    keys_toggle();
    edit_hold_ms(600);
    press(B_REC);
    fa_frames(2, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_REC]);
    fm1_in.buttons &= ~(1u << panel.btn[B_REC]);
    fa_frames(2, 1u << panel.btn[B_EDIT]);
    ok = ui.slots == 1u && !ui.srec;
    release_all();
    ui_frame();
    check("flow: SAMPLES list + a REC tap (KEYS, STEP): no step record behind the list", ok && fa_clean());
    slot_preset_ready(2);                              /* HOME held in the list: the menu; EDIT let go there */
    edit_hold_ms(600);
    press(B_HOME);
    fa_frames(800, 1u << panel.btn[B_EDIT] | 1u << panel.btn[B_HOME]);
    ok = ui.menu != 0;
    fm1_in.buttons &= ~(1u << panel.btn[B_HOME]);
    fa_frames(2, 1u << panel.btn[B_EDIT]);
    release_all();
    ui_frame();
    q = !ui.slots && ui.menu;
    hold(B_HOME);
    check("flow: SAMPLES list + HOME held: the menu; EDIT let go in it: the list gone, no SOUND page; HOME held: out",
          ok && q && fa_clean() && ui.home);
}
static void test_flow_ced_exits(void)
{
    uint32_t ok, pg;
    slot_preset_ready(2);                              /* HOME held in CHOP EDIT: no menu; EDIT out: as it was */
    ui_frame();
    pg = ui.page;
    ced_enter((uint32_t)TSEL->p[P_E4]);
    press(B_HOME);
    fa_frames(900, 1u << panel.btn[B_HOME]);
    release_all();
    ui_frame();
    ok = ui.ced && !ui.menu;
    tap(B_EDIT);
    ui_frame();
    check("flow: CHOP EDIT + HOME held: no menu, no HOME tap; EDIT out: the screen as before", ok && fa_clean() &&
          ui.page == pg && ui.home);
    slot_preset_ready(2);                              /* PLAY in it, out while playing, again: plays on */
    ui_frame();
    ced_enter((uint32_t)TSEL->p[P_E4]);
    tap(B_PLAY);
    ui_frame();
    ok = ui.ced && (song.playing || transport_req == 1);
    tap(B_EDIT);
    ui_frame();
    ok &= fa_clean() && (song.playing || transport_req == 1);
    ced_enter((uint32_t)TSEL->p[P_E4]);
    ok &= ui.ced && ui.ce_loop == 0u;
    tap(B_PLAY);
    tap(B_EDIT);
    ui_frame();
    check("flow: CHOP EDIT: PLAY there, out while playing, in again (LOOP off), STOP there, out: clean",
          ok && fa_clean() && !song.playing);
    slot_preset_ready(2);                              /* the slot emptied under it (an upload): out, clean */
    ui_frame();
    ced_enter((uint32_t)TSEL->p[P_E4]);
    ok = ui.ced != 0;
    usr_nz[2] = 0;
    smp_user_gen++;                                   /* (as the editor's upload: the slot's lists again) */
    ui_frame();
    ui_frame();
    check("flow: CHOP EDIT: its slot emptied (an upload): out, nothing latched", ok && fa_clean() && ui.home);
    fx_slots_default();
    slot_preset_ready(3);                              /* SAMPLE4 empty: the key again says EMPTY, no CHOP EDIT */
    edit_hold_ms(600);
    keys(1u << CUE_BK[3]);
    edit_hold_frames(2);
    keys(0);
    edit_hold_frames(2);
    ok = !ui.ced && ui.slots == 1u && strstr(ui.msg, "EMPTY") != 0;
    release_all();
    ui_frame();
    check("flow: an empty slot's key again: EMPTY, no CHOP EDIT; EDIT let go: clean", ok && fa_clean());
    slot_preset_ready(2);                              /* ALGORITHM / PRESETS turned in it: dropped */
    ui_frame();
    ced_enter((uint32_t)TSEL->p[P_E4]);
    turn(EN_ALGO, 2);
    turn(EN_PRESET, 1);
    ui_frame();
    ok = song.sel == 0 && TSEL->p[P_E4] == 2;
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    check("flow: CHOP EDIT: ALGORITHM and PRESETS turned there: dropped (track, slot), none after exit",
          ok && fa_clean() && song.sel == 0 && TSEL->p[P_E4] == 2);
}
static void fa_open_page(uint32_t fam, uint32_t nth)   /* family fam's page nth (0..) */
{
    ui.page = (uint8_t)(page_first(fam) + nth);
    ui.fam_last[fam] = ui.page;
    ui.home = 0;
    page_entered();
    ui_frame();
}
static int fa_knob_moves(uint32_t k, uint32_t id)      /* KNOB k+1 moves the track's id (P_COUNT: none), nothing else */
{
    int16_t p0[P_COUNT];
    uint32_t i, ok;
    memcpy(p0, TSEL->p, sizeof p0);
    turn(EN_K1 + k, 1);
    ui_frame();
    if (id == P_COUNT || TSEL->p[id] == p0[id]) {    /* (at its top: the other way) */
        turn(EN_K1 + k, -2);
        ui_frame();
    }
    for (ok = 1, i = 0; i < P_COUNT; i++)
        ok &= i == id ? TSEL->p[i] != p0[i] : TSEL->p[i] == p0[i];
    memcpy(TSEL->p, p0, sizeof p0);
    return (int)ok;
}
static void test_flow_pages(void)
{
    uint32_t np, pos, k, ok;
    char hd[16];
    const param_desc_t *d;
    int16_t *vp;
    slot_preset_ready(0);
    seq_open("PATTERN");
    np = fam_pages(FAM_SEQ, &pos);
    check("flow: SEQ: five pages; PATTERN 2/5 (LEN DIV SWG SHIFT): the knobs move what the labels say",
          np == 5u && pos == 2u && fa_knob_moves(0, P_SLEN) && fa_knob_moves(1, P_SDIV) && fa_knob_moves(2, P_SSWING) &&
              fa_knob_moves(3, P_SHIFT) && str_eq(page_desc(cur_page(), 3, &vp)->label, "SHIFT"));
    tap(B_SEQ);
    np = fam_pages(FAM_SEQ, &pos);
    d = page_desc(cur_page(), 0, &vp);
    check("flow: SEQ again: PATTERN 3/5, SWRES on KNOB 1 (the label, the value), KNOBS 2..4 move nothing",
          str_eq(cur_page()->title, "PATTERN") && pos == 3u && str_eq(d->label, "SWRES") && fa_knob_moves(0, P_SWRES) &&
              fa_knob_moves(1, P_COUNT) && fa_knob_moves(2, P_COUNT) && fa_knob_moves(3, P_COUNT));
    for (ok = 1, k = 0; k < 3u; k++) {                 /* SEQ on: MOTION, SONG, STEP: PATTERN 3/5 is in the cycle */
        tap(B_SEQ);
        ok &= !ui.home && cur_fam() == FAM_SEQ;
    }
    np = fam_pages(FAM_SEQ, &pos);
    sel(1);
    sel(1);
    k = ui.page;
    sel(-1);
    check("flow: SEQ cycles STEP PATTERN PATTERN MOTION SONG back to STEP; SELECT reaches PATTERN 3/5 both ways",
          ok && pos == 1u && ui.page == page_first(FAM_SEQ) + 1u && k == page_first(FAM_SEQ) + 2u);
    tap(B_FX);
    fa_open_page(FAM_FX, 4);                           /* INSERT 2/2: MIX SRR SHIFT SRC */
    fam_pages(FAM_FX, &pos);
    check("flow: INSERT 5/8: MIX SRR SHIFT SRC, each knob moves its own (SHIFT the same value as PATTERN's)",
          str_eq(cur_page()->title, "INSERT") && pos == 5u && fa_knob_moves(0, P_IMIX) && fa_knob_moves(1, P_SRR) &&
              fa_knob_moves(2, P_SHIFT) && fa_knob_moves(3, P_SRC) &&
              str_eq(page_desc(cur_page(), 2, &vp)->label, "SHIFT") &&
              str_eq(page_desc(cur_page(), 3, &vp)->label, "SRC"));
    ml_toggle();                                       /* MIDI LEARN: the changed knobs pick what they move */
    turn(EN_K3, 1);
    ui_frame();
    ok = ui.ml.on && ui.ml.pick && ui.ml.id == P_SHIFT && !ui.ml.act;
    ml_name(hd);
    ok &= str_eq(hd, "T1 SHIFT");
    seq_open("PATTERN");
    tap(B_SEQ);
    turn(EN_K1, 1);
    ui_frame();
    ml_name(hd);
    ok &= ui.ml.id == P_SWRES && str_eq(hd, "T1 SWRES");
    open_snd_page(0);
    turn(EN_K1, 1);
    ui_frame();
    ml_name(hd);
    ok &= ui.ml.id == P_E4 && str_eq(hd, "T1 SMPL");
    turn(EN_K2, 1);
    ui_frame();
    ml_name(hd);
    ok &= ui.ml.id == P_E5 && str_eq(hd, "T1 CHOP");
    ml_toggle();
    check("flow: MIDI LEARN picks INSERT SHIFT (T1 SHIFT), PATTERN 3/5 SWRES (T1 SWRES), SAMPLE's SMPL / CHOP", ok &&
          !ui.ml.on);
}
static void test_flow_chops_edges(void)
{
    uint32_t i, ok, pg;
    uint16_t norm[240 * 240];
    chop_ready(3);                                     /* SAMPLE4 empty (N = 0): a step held + SELECT */
    pg = ui.page;
    grid_down(WHITE[2]);
    chop_turn(3);
    ok = TSEL->step[2].on && TSEL->step[2].nt == 0 && ui.page == pg;
    grid_up(WHITE[2]);
    ui_frame();
    check("flow: step CHOP on an empty slot (N = 0): the step on at chop 0, no page turn, no tap after",
          ok && TSEL->step[2].on && TSEL->step[2].nt == 0 && ui.page == pg);
    slot_preset_ready(2);                              /* recording: the track armed, playing, CHOP EDIT's keys */
    ui_frame();
    memset(TSEL->step, 0, sizeof TSEL->step);
    tap(B_REC);
    tap(B_PLAY);
    ced_enter((uint32_t)TSEL->p[P_E4]);
    ok = ui.ced && song.rec && (song.playing || transport_req == 1);
    for (i = 0; i < 40u; i++) {
        keys(i & 1u ? 0u : 1u << 3);                  /* a black key (chop 2) and a white key, again and again */
        if (i & 2u)
            keys(i & 1u ? 0u : 1u << STEP_KEY[5]);
        render_mix(0, 0, CTL);
        ui_frame();
    }
    keys(0);
    ui_frame();
    for (i = 0; i < NSTEP; i++)
        ok &= !TSEL->step[i].on;
    tap(B_EDIT);
    ui_frame();
    tap(B_PLAY);
    check("flow: CHOP EDIT while playing with the track armed: its keys record nothing; out: clean", ok && fa_clean());
    slot_preset_ready(2);                              /* the track's slot changed under it (a CC, the editor) */
    ui_frame();
    ced_enter((uint32_t)TSEL->p[P_E4]);
    TSEL->p[P_E4] = 0;
    quiet_all();
    keys(1u << STEP_KEY[1]);
    ui_frame();
    keys(0);
    render_mix(0, 0, CTL);
    ui_frame();
    ok = ui.ced == 3u && ui.ce_sel == 1u && !trk_sounds(0);
    tap(B_EDIT);
    ui_frame();
    check("flow: CHOP EDIT, the track moved to another slot under it: the screen stays on its slot, no audition of "
          "the other one; EDIT out: clean", ok && fa_clean());
    ui_host_init();                                    /* ABOUT: in, credits scrolled, back, in again, HOME held out */
    hold(B_HOME);
    for (i = 0; i < MI_ABOUT; i++)
        sel(1);
    tap(B_OCTUP);
    sel(3);
    ok = ui.menu == 2u && ui.about_top > 0u;
    fm1_ms += 70u;
    ui_frame();
    tap(B_OCTDN);
    ok &= ui.menu == 1u;
    memcpy(norm, fb, sizeof norm);
    ui.force = 1;
    ui_frame();
    ok &= !memcmp(norm, fb, sizeof norm);
    tap(B_OCTUP);
    ok &= ui.menu == 2u && ui.about_top == 0u;
    fm1_ms += 70u;
    ui_frame();
    hold(B_HOME);
    ui_frame();
    memcpy(norm, fb, sizeof norm);
    ui.force = 1;
    ui_frame();
    check("flow: ABOUT: OCT- back to the list (drawn whole), in again from the top, HOME held: out, the screen whole",
          ok && !ui.menu && fa_clean() && ui.home && !memcmp(norm, fb, sizeof norm));
}
static void test_flow_perform(void)
{
    uint32_t ok, i;
    slot_preset_ready(0);                              /* PHASER (A#4... the 10th black key, D#5) held with FX */
    press(B_FX);
    fx_hold_frames(2);
    keys(1u << 22);
    fx_hold_frames(2);
    ok = ui.layer && ((perf_held >> PF_PHS) & 1u);
    release_all();                                     /* FX let go first: the key's effect stays until let go */
    ui_frame();
    ok &= ((perf_held >> PF_PHS) & 1u) != 0u;
    keys(0);
    ui_frame();
    ui_frame();
    check("flow: PERFORM PHASER: FX + its key, FX let go first: on until the key is let go; then nothing latched",
          ok && !perf_held && !kb_layer && fa_clean());
    slot_preset_ready(0);                              /* PHASER held, HOME held (the menu): off there; all let go */
    press(B_FX);
    fx_hold_frames(2);
    keys(1u << 22);
    fx_hold_frames(2);
    press(B_HOME);
    for (i = 0; i < 800u; i++) {
        fm1_in.buttons |= fx_bit() | 1u << panel.btn[B_HOME];
        ui_frame();
    }
    ok = ui.menu && perf_kill && !ui.layer;
    release_all();
    keys(0);
    ui_frame();
    hold(B_HOME);
    ui_frame();
    check("flow: PERFORM PHASER held, HOME held: the menu, the effect off; let go, menu closed: nothing latched, no FX "
          "page", ok && !ui.menu && !perf_held && !kb_layer && fa_clean() && !perf_kill && ui.home);
}
static int fa_whole(void)                              /* the screen as a full redraw draws it (nothing half-drawn) */
{
    static uint16_t was[240 * 240];
    memcpy(was, fb, sizeof was);
    ui.force = 1;
    ui_frame();
    return !memcmp(was, fb, sizeof was);
}
static void test_flow_redraw(void)
{
    uint32_t ok;
    slot_preset_ready(2);                              /* SOUND 1/5 (the SAMPLE page) under each */
    open_snd_page(0);
    ui_frame();
    edit_hold_ms(600);                                 /* the list, then EDIT let go */
    ok = ui.slots == 1u;
    release_all();
    ui_frame();
    ui_frame();
    check("flow redraw: the SAMPLES list let go: the page whole", ok && fa_clean() && fa_whole());
    ced_enter((uint32_t)TSEL->p[P_E4]);                /* CHOP EDIT, a chop picked, out */
    keys(1u << 3);
    ui_frame();
    keys(0);
    ui_frame();
    ok = ui.ced != 0;
    tap(B_EDIT);
    ui_frame();
    ui_frame();
    check("flow redraw: CHOP EDIT left: the page whole", ok && fa_clean() && fa_whole());
    tools_open();                                      /* TOOLS, CHOPS, let go */
    ok = ui.tools;
    seq_key(TK_CHOPS);
    tools_close();
    ui_frame();
    check("flow redraw: TOOLS CHOPS, SEQ let go: the page whole", ok && fa_clean() && fa_whole());
    TSEL->p[P_SPLAY] = 1;                              /* a step held + KNOB 1 (its chop) on STEP, let go */
    open_step_page();
    grid_down(WHITE[1]);
    chop_turn(2);
    grid_up(WHITE[1]);
    ui_frame();
    quiet_all();                                      /* (the preview's voice ended; the popups gone: the graph
                                                       * holds still under one by design) */
    while (ui.msg_t || ui.chop_t)
        ui_frame();
    check("flow redraw: step CHOP turned, the key let go: the page whole", fa_clean() && fa_whole());
    seq_open("PATTERN");                               /* PATTERN 3/5, then SEQ on to MOTION */
    tap(B_SEQ);
    turn(EN_K1, 1);
    ui_frame();
    tap(B_SEQ);
    ui_frame();
    check("flow redraw: PATTERN 3/5 (SWRES turned), SEQ on: MOTION whole", str_eq(cur_page()->title, "MOTION") &&
          fa_whole());
}
static void test_flow_audit2(void)
{
    test_flow_redraw();
    test_flow_perform();
    test_flow_chops_edges();
    test_flow_pages();
    test_flow_boot();
    test_flow_slots_overlays();
    test_flow_ced_exits();
}

int main(void)
{
    fx_slots_default();                              /* the user slots the power-on kit plays (tests/fixture_slots.h) */
    test_safe_start();
    test_key_selects_track();
    test_grid_hold_accent();
    test_grid_step_edit();
    test_grid_step_locks();
    test_step_hold();
    test_step_hold_on_acc();
    test_step_micro();
    test_step_hold_every_seq_page();
    test_grid_hold_track_change();
    test_grids_pages();
    test_src_readonly();
    test_engine_screens();
    test_seq_screens();
    test_families();
    test_sound_pages();
    test_track_select();
    test_home_macros();
    test_grid_keys();
    test_bank_follows_len();
    test_home_modes();
    test_rec_everywhere();
    test_quick_mute();
    test_mute_screen();
    test_mute_screen_solo();
    test_mute_screen_keys();
    test_mute_screen_refused();
    test_tools_seq_tap();                            /* step tools (spec 2026-10-31 §3): SEQ held */
    test_tools_screen();
    test_tools_clear();
    test_tools_step_copy();
    test_tools_page();
    test_tools_sel();
    test_tools_duplicate();
    test_tools_locks_full();
    test_save_tap_opens_projects();
    test_cue_keys_no_notes();
    test_save_dead();
    test_no_save_while_playing();
    test_knob_accel();
    test_home_keys_and_lfo();
    test_tracks_rec_keys();
    test_rec_selected();
    test_rec_fill_hold();
    test_rec_hold_vs_tap();
    test_rec_seq_unchanged();
    test_rec_learned_short();
    test_copy_page();
    test_reson_pages();
    test_select_pages();
    test_global_mute_setting();
    test_global_metro_setting();
    test_glo_midi_settings();
    test_glo_quant();
    test_comp_pages();
    test_comp_ghost_knob();
    test_comp_keys();
    test_tools_all();
    test_layer_in_edit();
    test_lfo_pages();
    test_lfo_trail();
    test_lfo_edit_marker();
    test_clear_confirm();
    test_oct_both_reaches_main();
    test_tracks_rows();
    test_screens();
    test_project_roundtrip();
    test_project_rejects();
    test_ui_frame_cost();
    test_speaker_eq();
    test_bus_pages_on_glo();
    test_reverb_pages();
    test_bus_graphs();
    test_delay_mode_page();
    test_div_order();
    test_usb_level();
    test_usb_audio();
    test_clock_screens();
    test_perform_gesture();
    test_perform_keys();
    test_perform_menu_kills();
    test_perform_page();
    test_perform_screens();
    test_perform_fast_key();
    test_perform_knobs_stay();
    test_perform_dead_hold();
    test_motion_recording();
    test_clears_and_locks();
    test_motion_page();
    test_song_page();
    test_song_play_ui();
    test_song_play_twice();
    test_song_delete();
    test_name_save();
    test_name_keys_silent();
    test_name_stop_to_save();
    test_song_row_after_load();
    test_name_message_ends();
    test_reson_model_skips_full();
    test_modal_load_clamp();
    test_phys_screens();
    test_filter_screens();
    test_insert_screens();
    test_initsnd_filter();
    test_perform_knobs_follow_screen();
    test_perform_dead_knob();
    test_step_keys_everywhere();
    test_tracks_rec_mutes();
    test_keys_map_oct();
    test_keys_owners();
    test_keys_oct_uboot();
    test_keys_live_rec_drum();
    test_step_key_note_drum();
    test_key_note_reset();
    test_rec_hit_drum_note();
    test_srec_keys();
    test_srec_knobs();
    test_srec_exits();
    test_foot_note_song();
    test_foot_note();
    test_grid_transposed_mark();
    test_rec_hit_on_tie();
    test_keys_live_rec_len_cut();
    test_srec_rest_clears();
    test_keys_hint_playing();
    test_srec_chord();
    test_prio_sound_list();
    test_cpu_icon();
    test_backlight_leds();
    test_backlight_beats_everywhere();
    test_backlight_menu();
    test_boot_title();
    test_logo_pads();
    test_boot_anim();
    test_theme_list();
    test_theme_stored();
    test_theme_menu();
    test_theme_row_name();
    test_theme_repaint();
    test_skin();
    test_topbar();
    test_crumb();
    test_trig_strip();
    test_msg_popup();
    test_cell_knob_vs_text();
    test_cell_touched();
    test_cell_value_fits();
    test_graph_model_name();
    test_graph_step_bars();
    test_graph_slots_cursor();
    test_graph_song_rows();
    test_graph_off_word();
    test_graph_comp_meter();
    test_graph_lfo_fill();
    test_tracks_row_items();
    test_tracks_peak_tick();
    test_mute_boxes();
    test_perform_buttons();
    test_home_strip();
    test_home_knob_values_below();
    test_home_scope_height();
    test_confirm_popup();
    test_tempo_popup();
    test_menu_popup_cursor();
    test_name_block_cursor();
    test_theme_sheet();
    test_fix_value_4_glyphs();
    test_fix_zoom_home();
    test_fix_msg_shrink();
    test_fix_popup_holds_graph();
    test_home_lev_meter();
    test_edit_hold_in_learn();
    test_slot_presets();
    test_slot_empty();
    test_slot_edit_hold();
    test_chop_edit();
    test_ced_no_leaks();
    test_flow_audit2();                              /* flow audit 2 (2026-12-09) */
    test_slot_trks_column();
    test_slots_any_page();
    test_slot_sound_page();
    test_slot_names();
    test_slot_peaks();
    test_chop_select_hold();
    test_chop_paint();
    test_chop_seen_load();
    test_chop_turn_view_src();
    test_chop_grid();
    test_tools_chops();
    test_popups_keep_their_margins();
    test_song_rules_under_the_bar();
    test_about_moves_only_the_logo();
    test_about_credits_scroll();
    test_home_bar_cycle();
    test_model_names();
    test_engine_number();
    test_vg_layout();                                /* voicegraph (owner 2026-10-22) */
    test_vg_deterministic();
    test_vg_state_untouched();
    test_vg_live_audio();
    test_vg_budget();
    test_fk_perform_own_knobs();                     /* fixes 2026-10-21 (fix-keys) */
    test_fk_oct_under_mute_perform();                /* (fix-keys review) */
    test_fk_fx_release_knobs();
    test_fk_perform_preset_algo();
    test_fk_track_keys();
    test_fk_oct_breath();
    test_fk_led_levels();
    test_env_toggle();                               /* parameter locks (2026-10-24): ENV */
    test_env_tracks_unchanged();
    test_env_banks();
    test_env_oct_jobs();
    test_env_keys_exclusive();
    test_env_not_saved();
    test_env_home_and_tracks();
    test_env_while_step_held();
    test_lock_entry_every_page();                    /* parameter locks: entry and clearing */
    test_lock_before_hold();
    test_lock_cells();
    test_lock_full();
    test_lock_clear_page();
    test_lock_clear_all();
    test_lock_oct_dn_alone();
    test_lock_step_page();
    test_lock_song_busy();
    test_foot_lock_marks();                          /* .. shown */
    test_motion_page_counts();
    test_env_any_tick_phase();                       /* device test 2026-10-25 */
    test_env_one_press_then_lock();
    test_env_one_press_after_states();
    test_head_lock_icon();
    test_lock_line_whole_every_page();
    printf(fails ? "ui_test: %d FAILED\n" : "ui_test: all passed\n", fails);
    return fails ? 1 : 0;
}
