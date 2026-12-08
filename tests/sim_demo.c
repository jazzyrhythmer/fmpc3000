/* SPDX-License-Identifier: GPL-3.0-only
 * Drum machine fork: 2026 DEADACTIVE
 * FMPC-1: 2026 FMPC-1 contributors */
/* The web simulator's first visit: three generated loops in the user slots (tests/fixture_slots.h, the host tests'
 * own: SAMPLE1 CHORDS 8 chops, SAMPLE2 BASS 8, SAMPLE3 DRUMS 16, integer triangle tones), marked dirty so the page keeps them,
 * then four demo projects saved to project slots 1-4 with the firmware's own project_save; slot 1 is then loaded (and
 * remembered as the last project, so a returning visit opens it), so PLAY grooves at once.
 * Every demo is the power-on kit (drum_tracks_init: SAMPL on every track, PLAY CHOP) on its own slots (T1 SAMPLE1, T2
 * SAMPLE2, T3..T8 SAMPLE3: the kit's T4..T8 SAMPLE4 is empty here) with its own steps: 'x' = a hit, 'X' = an accent; a step's chop (its NOTE) from nt[] ('0'..'9', 'a'..'f' = chop
 * 1..16 of the set), or the track's chop[] where nt[] is 0 or the step's char is '.'. */
#include "fixture_slots.h"

typedef struct {
    const char *pat[NTRK];
    const char *nt[NTRK];                                /* per step: the chop (hex digit), '.' = the track's chop */
    uint8_t chop[NTRK];                                  /* the track's chop (0-based) */
    int16_t level;                                       /* every track's LEVEL (P_LEVEL), 0: the default */
} sim_kit_t;

static const sim_kit_t SIM_KITS[4] = {
    {{"X.......x.......", "X..x..x...x..x..", "X...x...x...x...", "....X.......X...", "....x.......x..x",
      "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "..........x.x.xX"},
     {"0.......1.......", "0..0..2...3..1..", 0, 0, 0, 0, 0, 0}, {0, 0, 0, 1, 2, 3, 4, 5}, 0},
    {{"X...x...X...x...", "X.x.X.x.X.x.X.xx", "X...x...x...x...", "....X.......X..x", "....x.......x...",
      "xxxxxxxxxxxxxxXx", "..x...x...x...x.", "...x.....x....x."},
     {"2...2...3...4...", "4.4.4.4.5.5.6.67", 0, 0, 0, 0, 0, 0}, {0, 0, 0, 1, 2, 3, 4, 6}, 0},
    {{"X...............", "x..x..x...x..x..", "X..x..x...x..x..", "....X.......X...", "....x.......x..x",
      "x.x.x.x.x.x.x.x.", "..x...x...x...x.", ".x.....x...x...."},
     {"5...............", "0..2..0...3..2..", 0, 0, 0, 0, 0, 0}, {0, 0, 7, 8, 9, 10, 11, 12}, 0},
    {{"X.......X.......", "X...x...x...x...", "X...x...x...x...", "....X.......X...", "....x.......x..x",
      "x.x.x.x.x.x.x.x.", "..x...x...x...x.", "X..............."},
     {"6.......7.......", "0...0...1...1...", 0, 0, 0, 0, 0, 0}, {0, 0, 0, 1, 13, 3, 4, 15}, 0},
};

static int sim_hex(char c)                               /* '0'..'9', 'a'..'f' -> 0..15; else -1 */
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

static void sim_demo_slots(void)                         /* the three loops, kept by the page as an upload would be */
{
    uint32_t k;
    fx_slots_default();
    for (k = 0; k < SMP_USER_SLOTS; k++)
        sim_mark(smp_user_base(k), smp_user_size(k));
}

static void sim_demo_install(void)
{
    uint32_t s, i, k;
    sim_demo_slots();
    for (s = 0; s < 4u; s++) {
        const sim_kit_t *kit = &SIM_KITS[s];
        drum_tracks_init();
        for (i = 0; i < NTRK; i++) {
            track_t *t = &trk[i];
            t->p[P_E4] = (int16_t)(i < 2u ? i : 2u);       /* (the demo's three slots) */
            if (kit->level)
                t->p[P_LEVEL] = kit->level;
            for (k = 0; k < 16u; k++) {
                int c = kit->nt[i] ? sim_hex(kit->nt[i][k]) : -1;
                t->step[k].on = kit->pat[i][k] != '.';
                t->step[k].acc = kit->pat[i][k] == 'X';
                t->step[k].nt = (int8_t)(c >= 0 ? c : kit->chop[i]);
            }
        }
        trk[3].p[P_REV] = 40;                             /* the sends: snare and clap reverb, hat delay */
        trk[4].p[P_REV] = 50;
        trk[5].p[P_DLY] = 25;
        song.sel = 0;
        project_save(s);
    }
    lastp.set = 1;                                        /* the demos as one install: slot 1 is the one remembered
                                                           * (a returning visit opens it, as before), not slot 4 */
    lastp.slot = 0;
    settings_save();
    drum_tracks_init();
    project_load(0);
}
