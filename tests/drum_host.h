/* Host build of the drum fork's DSP, models, mix and sequencer (no hardware). Same sources as the
 * firmware; reset helpers for independent tests. */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <libproc.h>
#include <sys/resource.h>
#define __attribute__(x)
#define memset felucca_memset
#define memcpy felucca_memcpy
#define memcmp felucca_memcmp
#define DRUM_HOST 1                                  /* (firmware: test hooks) */
#ifndef SMP_USER_XIP                                 /* the user slots' flash: a RAM image (a test of its own flash
                                                      * layout defines it first); tests/fixture_slots.h fills it */
static uint8_t host_usr_img[4u * 0x14000u];
#define SMP_USER_XIP(k) ((const uint8_t *)host_usr_img + (k) * 0x14000u)
#endif
#include "felucca_tables.h"
#include "../firmware/src/libc.c"
#undef memset
#undef memcpy
#undef memcmp
static struct { volatile uint32_t notes, buttons; } fm1_in;
static void fm1_irq_off(void) {}                    /* (the main loop's guard: nothing to guard on the host) */
static uint32_t host_irq_on;                         /* fm1_irq_on calls (boot_test: none before main.c's) */
static void (*host_irq_hook)(void);                 /* tests: what the audio ISR does when the IRQ comes back on */
static void fm1_irq_on(void)
{
    static uint8_t in;
    host_irq_on++;
    if (host_irq_hook && !in) {
        in = 1;
        host_irq_hook();
        in = 0;
    }
}
#include "../firmware/src/core.h"
#include "../firmware/src/dsp.c"
#include "../firmware/src/comp.c"
#include "../firmware/src/eng_sample.c"
#include "../firmware/src/dmodels.c"
#include "../firmware/src/smp_conv.c"
#include "../firmware/src/params.c"
#include "../firmware/src/reson.c"
#include "../firmware/src/filter.c"
#include "../firmware/src/lfo.c"
#include "../firmware/src/drum_core.c"
#include "../firmware/src/slicer.c"
#include "../firmware/src/fx.c"
static void fm1_delay_ms(uint32_t ms) { (void)ms; }
#include "../firmware/src/usb_app8.c"                /* the app's driver: usb_app.c + USB AUDIO 10 CH */
#include "../firmware/src/midi_uart.c"
#include "../firmware/src/grids.c"
#include "../firmware/src/seq.c"
#include "../firmware/src/bench.c"
#ifndef HOST_PROJECT                                  /* (without project.c: the cue never switches) */
static int proj_cue_apply(void) { return CUE_E_NOSLOT; }
#endif

#include "fixture_slots.h"                          /* fx_slots_default: the sounds every track plays (SAMPL only) */

static void host_reset_fx(void)                     /* FX buses, master, slicer, metal: as at power-on */
{
    memset(dly_buf, 0, sizeof dly_buf);
    memset(cho_buf, 0, sizeof cho_buf);
    memset(rev_comb, 0, sizeof rev_comb);
    memset(rev_ap, 0, sizeof rev_ap);
    memset(&fx, 0, sizeof fx);
    memset(&dpp, 0, sizeof dpp);                    /* the delay's MODE: NORMAL running, nothing to clear */
    memset(&hl, 0, sizeof hl);                      /* the reverb's HALL at rest */
    memset(sl, 0, sizeof sl);
    memset(sl_buf, 0, sizeof sl_buf);
    memset(ins, 0, sizeof ins);                     /* the INSERTs (insert.c) at rest */
    lim_env = LIM_T;
    lc_l1 = lc_l2 = lc_r1 = lc_r2 = dc_l = dc_r = dce_l = dce_r = 0;
    memset(lce, 0, sizeof lce);
    dvage = 0;
    mi_r = mi_w = 0;
    kb_prev = 0;
    memset(&kz, 0, sizeof kz);                      /* KEYS: no key sounding */
    fm1_in.notes = 0;
    transport_req = panic_req = 0;
    dblock = 0;
    memset(&grids, 0, sizeof grids);
    memset(&gclk, 0, sizeof gclk);
    memset(&metro, 0, sizeof metro);                /* METRO: no click sounding (fx_metro, the setting, kept) */
    memset(&pf, 0, sizeof pf);                      /* PERFORM (perform.c): nothing held, idle */
    pf.src = pf.next = PF_N;
    pf.lc = PF_TOP;
    memset(&rp, 0, sizeof rp);                      /* REPEAT STEP (seq.c): no track, the rate 1/16 */
    perf_rate = PR_16;
    perf_mask = kb_layer = perf_held = perf_act = perf_kh = perf_mh = 0;
    ml_down = 0;                                    /* MIDI LEARN (midi_learn.c): no button down, nothing queued */
    ml_qr = ml_qw;
    ml_arm = 0;
    ml_heard = 0;
    ml_keys = 0;
    ml_kb_hit = 0;
    mute_mask = kb_mute = kb_mute_hit = 0;          /* the MUTE screen's keys (seq.c): none */
    perf_kill = 0;
    perf_k[0] = perf_k[1] = perf_k[2] = perf_k[3] = 0;
    perf_seq = 0;
    memset(perf_ord, 0, sizeof perf_ord);
    sl_lent = 0;
    memset(&mo, 0, sizeof mo);                     /* MOTION: no events, nothing held */
    memset(&chain, 0, sizeof chain);               /* SONG: none */
    comp_reset();
    comp_was = NTRK;
}

static void host_init_live(void)                    /* power-on as the firmware's (bench_reset): today's defaults */
{
    uint32_t k;
    host_reset_fx();
    memset(&song, 0, sizeof song);
    drum_tracks_init();
    for (k = 3; k < NTRK; k++)                      /* (the kit's T4..T8 SAMPLE4 is empty in the fixture: they play its
                                                     * SAMPLE3 DRUMS, as before Plan 2 Task 3; drum_test
                                                     * test_one_model_kit checks drum_tracks_init's own) */
        trk[k].p[P_E4] = 2;
}

static void host_init(void) { host_init_live(); }   /* power-on: the kit (every track SAMPL, its KIT_SET slot; the
                                                     * tests load the slots: tests/fixture_slots.h) */

/* SAMPL at its own defaults (what drum_set_model(t, DM_SMPL) gave before the one-model table): the knobs' defaults,
 * PLAY KEY, CUT OFF (the parameters' defaults; the power-on kit's are CHOP, ON) */
static void host_smpl_def(track_t *t)
{
    drum_kit_sound(t, 0);
    t->p[P_SPLAY] = TP[P_SPLAY].def;
    t->p[P_SCUT] = TP[P_SCUT].def;
}
/* .. at its knobs' defaults up to drum 0.20.0 (what tests/old_defs.h old_set_model(t, DM_SMPL) gave): E5 36 an old
 * KEY value */
static void host_smpl_old(track_t *t)
{
    static const int16_t OLD[8] = {0, 127, 127, 0, 0, 36, 0, 0};
    uint32_t i;
    host_smpl_def(t);
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = OLD[i];
}

/* a track playing chop 1 of SAMPLE1 (key 60) the way SAMPL's old defaults did (the tests that need "a sound"): the
 * power-on kit's sound, PLAY KEY, CUT OFF (hits overlap), SET SAMPLE1, SLOT key 60 */
static void host_smpl(track_t *t)
{
    drum_kit_sound(t, 0);
    t->p[P_SPLAY] = 0;
    t->p[P_SCUT] = 0;
    t->p[P_E4] = 0;
    t->p[P_E5] = 60;
}

/* .. chop `chop` of SAMPLE3 (DRUMS: 16 chops, a tone each) instead: a kit of distinct sounds (where the tests had a
 * kick, a snare, a hat ...) */
static void host_smpl_drum(track_t *t, uint32_t chop)
{
    host_smpl(t);
    t->p[P_E4] = 2;
    t->p[P_E5] = (int16_t)(60u + chop % 16u);
}

/* .. a long sound (where the tests had a ringing cymbal): host_smpl looping FWD at DECAY 127 */
static void host_smpl_long(track_t *t)
{
    host_smpl(t);
    t->p[P_E1] = 127;
    t->p[P_SLOOP] = 1;
}

static int32_t blk[CTL];
static void render_track(track_t *t, int32_t *dst, uint32_t frames)   /* one track, no FX */
{
    uint32_t f, i;
    for (f = 0; f < frames; f += CTL) {
        drum_block_begin();
        track_render(t, blk, CTL);
        for (i = 0; i < CTL && f + i < frames; i++)
            if (dst)
                dst[f + i] = blk[i];
    }
}

/* one track through its inserts (RESON, FILTER, SRR), before the mix: no master DC blocker (its slow tail of an offset
 * the sound left is not the track's sound) */
static void render_trk_ins(track_t *t, int32_t *dst, uint32_t frames)
{
    uint32_t f, i;
    for (f = 0; f < frames; f += CTL) {
        drum_block_begin();
        trk_inserts(t, blk, CTL, track_render(t, blk, CTL));
        for (i = 0; i < CTL && f + i < frames; i++)
            dst[f + i] = blk[i];
    }
}

static void dm_render_n(track_t *t, int32_t *out, uint32_t n)   /* the track's model voices only, CTL blocks (added to
                                                                  * out; no mix, no tail) */
{
    uint32_t i, k;
    for (i = 0; i + CTL <= n; i += CTL)
        for (k = 0; k < NDV; k++)
            if (t->v[k].active)
                DMODELS[t->model].render(t, &t->v[k], out + i, CTL);
}

static int32_t mixo[2 * CTL];
static void render_mix(int32_t *l, int32_t *r, uint32_t frames)      /* the whole mix (events, FX, master) */
{
    uint32_t f, i;
    for (f = 0; f < frames; f += CTL) {
        mix_block(mixo, CTL);
        for (i = 0; i < CTL && f + i < frames; i++) {
            if (l)
                l[f + i] = mixo[2 * i];
            if (r)
                r[f + i] = mixo[2 * i + 1];
        }
    }
}

static uint32_t hit_age(const track_t *t)          /* changes on every hit of t (voice ages) */
{
    uint32_t a = 0, i;
    for (i = 0; i < NDV; i++)
        if (t->v[i].age > a)
            a = t->v[i].age;
    return a;
}

static uint64_t instr_now(void)
{
    struct rusage_info_v4 ri;
    if (!proc_pid_rusage(getpid(), RUSAGE_INFO_V4, (rusage_info_t *)&ri))
        return ri.ri_instructions;
    return 0;
}
