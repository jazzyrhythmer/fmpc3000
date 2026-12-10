/* SPDX-License-Identifier: GPL-3.0-only
 * FMPC3000: 2026 FMPC3000 contributors */
/* The live tracks as text (tests/video_dump.c; tests/video_render.c's dump): each track's sample and chop, LEV, LEN,
 * DIV, SWG, SHIFT, PLAY and its steps ("." off; a CHOP track's hit as its chop 1..9 A..G, another's x, X above VELO
 * 96), then the steps whose VELO / MICRO / RATCH / PROB differ from the plain step. Include after sim_core.c. */
#include <stdio.h>

static void dump_tracks(void)
{
    uint32_t k, i;
    for (k = 0; k < NTRK; k++) {
        const track_t *t = &trk[k];
        uint32_t len = (uint32_t)t->p[P_SLEN], hits = 0;
        char row[NSTEP + 1];
        for (i = 0; i < len && i < NSTEP; i++) {
            const step_t *s = &t->step[i];
            uint32_t c = ((uint32_t)(int32_t)s->nt & 15u) + 1u;   /* a CHOP track's chop: nt & 15 (dm_sample.c) */
            row[i] = !s->on ? '.' : t->p[P_SPLAY] == 1 ? "0123456789ABCDEFG"[c] : step_loud(s) ? 'X' : 'x';
            hits += s->on;
        }
        row[i] = 0;
        printf("T%u %-7s chop%-3d LEV %-4d LEN %-2u DIV %-2d SWG %-3d SHIFT %-3d PLAY %d  %s\n", k + 1,
               t->p[P_MODEL] == 0 ? SMP_ALL_NAMES[t->p[P_E4] & 3] : "model", t->p[P_E5] + 17, t->p[P_LEVEL], len,
               t->p[P_SDIV], t->p[P_SSWING], t->p[P_SHIFT], t->p[P_SPLAY], hits ? row : "(no hits)");
        for (i = 0; i < len && i < NSTEP; i++) {
            const step_t *s = &t->step[i];
            if (s->on && (step_vc(s) || s->micro || s->rat || s->cond))
                printf("     step %2u: note %d VELO %u MICRO %d RATCH %u PROB %u\n", i + 1, s->nt,
                       step_vel(s), s->micro, s->rat + 1u, s->cond);
        }
    }
}

static void dump_params(void)                            /* every track parameter and global, "P<track> <index> <value>" */
{
    uint32_t k, i;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < P_COUNT; i++)
            printf("P%u %u %d\n", k + 1, i, trk[k].p[i]);
    for (i = 0; i < G_COUNT; i++)
        printf("G %u %d\n", i, song.g[i]);
}
