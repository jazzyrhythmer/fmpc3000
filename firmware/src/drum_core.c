/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE */
/* The 8 drum tracks: power-on kit, hits (voice choice, choke groups, sample layer), and the per-track
 * render fx.c mixes (track_render). A cut voice is not dropped: its last sample decays in dtail. */

static uint32_t dvage;                                   /* hit counter: voice ages, noise seeds */
static uint32_t dblock;                                  /* blocks rendered (drum_block_begin; tests count them) */
static uint8_t safe_start;                            /* SEQ held at power-on: no drum audio (drum_boot_init) */

/* power-on kit (a new project, TOOLS INIT ALL too; FMPC-1): every track SAMPL, PLAY CHOP, CUT ON, its SET from
 * KIT_SET (T1..T4 SAMPLE1..SAMPLE4, T5..T8 SAMPLE4), the knobs' defaults otherwise; the drum kit's MIDI notes (36 38 39
 * 42 46 45 37 49); no track in a choke group (CHOKE's default OFF) */
static const uint8_t KIT_SET[NTRK] = {0, 1, 2, 3, 3, 3, 3, 3};
static const uint8_t KIT_NOTE[NTRK] = {36, 38, 39, 42, 46, 45, 37, 49};

static const dmodel_t *trk_model(const track_t *t) { return &DMODELS[(uint32_t)t->p[P_MODEL] % NMODELS]; }

/* SWING (seq.c, slicer.c, the Grids clock) is MPC 3000's: SWG 50 .. 75 % (params.c F_SWG) puts the off-beat note of
 * each pair at that share of the pair on the 96 PPQN tick grid: tick = round(pair x %), pair 48 ticks for the 16ths, 96
 * for the 8ths. SWG is kept as the offset it always was (v = (% - 50) x 5, 0 .. 125), so projects load as they were */
#define SWING_MAX 125
#define SW_PPQN 96u
static uint32_t beat_samples(void);               /* fx.c: a quarter note, the clock's when following */
static inline int32_t sw_ticks(int32_t v, uint32_t pair)   /* round(pair x %) - pair / 2: the off-beat's delay */
{
    v = v < 0 ? 0 : v > SWING_MAX ? SWING_MAX : v;
    return (int32_t)((pair * (uint32_t)v + 250u) / 500u);
}
/* the delay in ticks of a swing v at resolution u (a beat's 16ths 4, 8ths 2) on the step played as count c, a step num
 * / den beats: only a step on u's off-beat (the 2nd 16th / 8th of a pair) moves; every other step stays straight
 * (MPC 3000: a 1/4 or slower step never swings, nor a 1/8 one at 1/16, nor a triplet on a 16th) */
static inline int32_t sw_res(int32_t v, uint32_t u, uint32_t num, uint32_t den, uint32_t c)
{
    uint32_t h = SW_PPQN / u, tick = (c % den) * (SW_PPQN / den);
    return num == 1u && !(tick % h) && ((tick / h) & 1u) ? sw_ticks(v, 2u * h) : 0;
}
/* the onset delay in samples of the step played as count c (its phase since PLAY: den | 24) delayed by off ticks: its
 * tick in the beat to samples (the fraction of a tick kept: no tick rounded) less its straight start (the steps'
 * remainder carry: k x beat / den), so the bar stays exact at any tempo */
static inline int32_t sw_samples(uint32_t num, uint32_t den, uint32_t c, int32_t off)
{
    uint32_t b = beat_samples(), k = num > 1u ? 0u : c % den;
    return off ? (int32_t)((k * SW_PPQN / den + (uint32_t)off) * b / SW_PPQN - k * b / den) : 0;
}
/* the swing delay (samples) of t's step played as count c, num / den beats a step: the global SWG on the 16ths, the
 * track's on SWRES's (1/16 or 1/8); on the same step their ticks add, capped at the pair's 75 %; and at most a step
 * (a 1/32 or a triplet step shorter than the delay: the next step's onset) */
static inline int32_t swing_delay(const track_t *t, uint32_t num, uint32_t den, uint32_t c)
{
    int32_t ot = sw_res(t->p[P_SSWING], t->p[P_SWRES] ? 2u : 4u, num, den, c), og = sw_res(song.g[G_SWING], 4u, num, den, c);
    int32_t off = ot && og && ot + og > 12 ? 12 : ot + og, st = (int32_t)(SW_PPQN / den);   /* (both: a 16th's, 75 % 12) */
    return sw_samples(num, den, c, off > st ? st : off);   /* never past the next step: it meets it, both play */
}

static void dv_cut(track_t *t, dvoice_t *v)
{
    if (v->active)
        t->dtail += v->last;
    v->active = 0;
    v->last = 0;
}

static void drum_cut(track_t *t)                         /* every voice of t, with the declick tail */
{
    uint32_t i;
    if (t->rs.ring)
        t->rs.kill = 1;                                  /* RESON: the ring fades out with the voices */
    t->rs.hold = 1;                                      /* ... and the cut voices' declick tail starts no new one */
    for (i = 0; i < NDV; i++) {
        dv_cut(t, &t->v[i]);
        dv_cut(t, &t->lv[i]);
    }
}

static void model_follow(track_t *t)                     /* the model changed: the old voices stop */
{
    if (t->model != (uint8_t)t->p[P_MODEL]) {
        drum_cut(t);
        t->model = (uint8_t)t->p[P_MODEL];
    }
}

#ifndef DRUM_MAXV
#define DRUM_MAXV 8       /* voices sounding at once over all tracks, model + layer (user decision: realistic use fits the
                           * 1566 reference; the extreme case, ~2388, relies on the device's overload shedding, M1-B;
                           * a heavy model's voice counts 2 (M1-C, user decision) */
#endif

/* what a sounding voice counts toward DRUM_MAXV: a layer voice 1, a model voice its model's weight */
static uint32_t dv_weight(const track_t *t, const dvoice_t *v)
{
    uint32_t w = v >= t->lv && v < t->lv + NDV ? 1u : DMODELS[t->model % NMODELS].weight;
    return w ? w : 1u;
}

/* the voice to go first of any track (model or layer): *ot its track; returns the sounding weight. A LOW track's voice
 * before a HIGH one's (P_PRIO), then the oldest */
static uint32_t dv_oldest(track_t **ot, dvoice_t **ov)
{
    uint32_t i, k, n = 0, key, best = 0;
    *ot = 0;
    *ov = 0;
    for (i = 0; i < NTRK; i++)
        for (k = 0; k < 2u * NDV; k++) {
            dvoice_t *v = k < NDV ? &trk[i].v[k] : &trk[i].lv[k - NDV];
            if (!v->active)
                continue;
            n += dv_weight(&trk[i], v);
            key = !trk[i].p[P_PRIO];
            if (!*ov || key < best || (key == best && v->age < (*ov)->age)) {
                *ov = v;
                *ot = &trk[i];
                best = key;
            }
        }
    return n;
}

/* a voice of weight w is about to start: sounding voices stop (declick tail; dv_oldest's order: a LOW track's first,
 * the oldest) until it fits the cap */
static void dv_make_room(uint32_t w)
{
    track_t *ot;
    dvoice_t *ov;
    while (dv_oldest(&ot, &ov) + w > DRUM_MAXV && ov)
        dv_cut(ot, ov);
}

/* audio overload (audio.c, > 85 % of a half): one voice stops (dv_oldest's order: a LOW track's first, the oldest) */
static void drum_shed(void)
{
    track_t *ot;
    dvoice_t *ov;
    if (dv_oldest(&ot, &ov) && ov)
        dv_cut(ot, ov);
}

static dvoice_t *dv_alloc(track_t *t, dvoice_t *pool, uint32_t nv, uint32_t w)   /* free, else the oldest */
{
    uint32_t i;
    dvoice_t *v = &pool[0];
    for (i = 0; i < nv; i++) {
        if (!pool[i].active) {
            dv_make_room(w);
            return &pool[i];
        }
        if (pool[i].age < v->age)
            v = &pool[i];
    }
    dv_cut(t, v);
    return v;
}

static void dv_init(dvoice_t *v, uint32_t vel)
{
    memset(v, 0, sizeof *v);
    v->active = 1;
    v->vel = (uint8_t)(vel > 127u ? 127u : vel < 1u ? 1u : vel);
    v->age = ++dvage;
    v->rng = (int32_t)(dvage * 2654435761u) | 1;
}

/* silent: muted, or another track soloed and not this one (SOLO: the SMC-Mixer; P_MUTE itself unchanged) */
static int trk_silent(const track_t *t)
{
    return t->p[P_MUTE] || (song.solo && !((song.solo >> (uint32_t)(t - trk)) & 1u));
}

/* one hit of track t at velocity vel (1..127), playing note nt (an offset from C4) */
static void drum_play(track_t *t, uint32_t vel, int32_t nt)
{
    const dmodel_t *m = trk_model(t);
    uint32_t i, nv = m->voices < NDV ? m->voices : NDV;
    dvoice_t *v;
    t->nt = (int8_t)clamp(nt, NT_MIN, NT_MAX);
    if (safe_start)
        return;
    lfo_hit(t);                                     /* HIT LFOs restart, the trigger reads their values */
    if (trk_silent(t) && (uint32_t)(t - trk) != comp_ghost_src())   /* a muted COMP source still plays (GHOST KEEP /
                                                                      * HIDE, fx.c) */
        return;
    trk_filter_hit(t, vel);                             /* FILTER: the hit's sweep (filter.c) */
    if (t->p[P_CHOKE])
        for (i = 0; i < NTRK; i++)
            if (&trk[i] != t && trk[i].p[P_CHOKE] == t->p[P_CHOKE])
                drum_cut(&trk[i]);
    model_follow(t);
    t->rs.hold = 0;                                     /* RESON hears this hit (a model change's cut came first) */
    t->rs.knt = t->nt;                                  /* .. and KEYF follows its note (reson.c reson_key) */
    if ((uint32_t)t->p[P_MODEL] % NMODELS == DM_SMPL && smpl_playable(t))
        for (i = 0; i < NDV; i++)                       /* SAMPLE: CUT ON cuts the voice sounding; a LOOPI one ends
                                                         * at the next hit, CUT or not (declicked: dtail) */
            if (t->v[i].active && (t->p[P_SCUT] == 1 || (t->v[i].k[2] & SE_INF)))
                dv_cut(t, &t->v[i]);
    if ((uint32_t)t->p[P_MODEL] % NMODELS != DM_SMPL || smpl_playable(t)) {   /* nothing to play: no voice */
        v = dv_alloc(t, t->v, nv, m->weight ? m->weight : 1u);
        dv_init(v, vel);
        m->trigger(t, v);
    }
    if (t->p[P_LLEVEL]) {
        uint32_t ls = (uint32_t)t->p[P_LSET] % SMP_NALL, zi;
        int32_t o16 = 0, dc = smp_dchop(ls, -1, t->p[P_LKEY]);   /* (a chop cut on the device: Plan 2 R8) */
        zi = dc >= 0 ? chop_zone(ls, (uint32_t)dc) : smp_slot_zone(ls, t->p[P_LKEY], &o16);   /* (dm_sample.c: SLOT, or
                                                         * a KEY) */
        if (zi != 0xFFFFu && smp_zone(zi)->n && (dc < 0 || usr_cuts[ls].ok)) {   /* (a device chop's states not
                                                         * worked out yet: no voice taken) */
            v = dv_alloc(t, t->lv, nv, 1u);
            dv_init(v, vel);
            if (dc < 0)
                smp_go(v, zi, o16, t->p[P_LTUNE] + clamp(t->nt, -24, 24), 0, 127);   /* as dm_tune; the whole sample */
            else if (!smp_go_chop(v, ls, (uint32_t)dc, t->p[P_LTUNE] + clamp(t->nt, -24, 24), 0, 127, 0, 0, 0))
                dm_end(v);
            v->env[0] = ENV1;
            v->k[0] = dk(t->p[P_LDEC]);
        }
    }
}

/* ---- the SAMPLE model's held notes (dm_sample.c ATK SUS REL): a KEYS key, a pad, a MIDI note holds the gate of the
 * voice its hit started (age above a: dvage before the hit) until let go; a TIE step holds the sounding one on */
#define SH_KEYS (1u << 16)                               /* who holds: the KEYS keyboard */
#define SH_PAD (2u << 16)                                /* .. | the track: its pad */
#define SH_MIDI (3u << 16)                               /* .. | channel << 8 | note */
static int smpl_gated(const track_t *t, const dvoice_t *v)   /* a SAMPLE voice with SUS, its gate open */
{
    return v->active && t->model % NMODELS == DM_SMPL && (v->k[2] & (SE_SUS | SE_REL)) == SE_SUS;
}
static void smpl_hold(track_t *t, uint32_t who, uint32_t a)
{
    uint32_t i;
    for (i = 0; i < NDV; i++)
        if (t->v[i].age > a && smpl_gated(t, &t->v[i])) {
            t->v[i].x[1] = (int32_t)SMPL_HOLD_MAX;
            t->v[i].inc[1] = who;
        }
}
static void smpl_release(uint32_t who)                   /* who let go: the gates it holds close (REL next block) */
{
    uint32_t k, i;
    for (k = 0; k < NTRK; k++)
        for (i = 0; i < NDV; i++)
            if (trk[k].v[i].inc[1] == who && trk[k].v[i].active) {
                trk[k].v[i].x[1] = 0;
                trk[k].v[i].inc[1] = 0;
            }
}
static void smpl_tie(track_t *t, uint32_t len)          /* a TIE step: the newest note goes on through it */
{
    uint32_t i, b = NDV;
    for (i = 0; i < NDV; i++)
        if (smpl_gated(t, &t->v[i]) && (b == NDV || t->v[i].age > t->v[b].age))
            b = i;
    if (b < NDV && !t->v[b].inc[1])
        t->v[b].x[1] += (int32_t)len;
}

/* MIDI, the keys, Grids: C4 */
static void drum_hit(track_t *t, uint32_t vel) { drum_play(t, vel, 0); }

/* the engine view's rendered hit (ui_draw.c vg_step), on the UI thread: t's model, one voice (a two-voice model's one
 * hit; no sample layer, no FX, no RESON, no LFO), struck on the scratch track vg_trk (dm_dsp.c) with t's knobs at C4,
 * velocity vel. Nothing live is touched: no voice from the pool, no voice cap, no choke, no age or seed from dvage (age
 * 1 and its seed, as the first hit after power-on: the same knobs, the same sound). A SAMPLE with no sample: no voice */
static void vg_hit(const track_t *t, uint32_t vel)
{
    dvoice_t *v = &vg_trk.v[0];
    memset(&vg_trk, 0, sizeof vg_trk);
    memcpy(vg_trk.p, t->p, sizeof vg_trk.p);
    vg_trk.model = (uint8_t)((uint32_t)t->p[P_MODEL] % NMODELS);
    if (vg_trk.model == DM_SMPL && !smpl_playable(&vg_trk))
        return;
    v->active = 1;
    v->vel = (uint8_t)vel;
    v->age = 1;
    v->rng = (int32_t)2654435761u | 1;
    DMODELS[vg_trk.model].trigger(&vg_trk, v);
}

/* the next n (<= CTL) samples of the rendered hit into out (cleared first); 0 once its voice has ended */
static uint32_t vg_render(int32_t *out, uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n; i++)
        out[i] = 0;
    if (!vg_trk.v[0].active)
        return 0;
    DMODELS[vg_trk.model].render(&vg_trk, &vg_trk.v[0], out, n);
    return 1;
}

/* track t's voices and tail into out (cleared first); returns non-zero while anything sounds */
static uint32_t track_render(track_t *t, int32_t *out, uint32_t n)
{
    const dmodel_t *m = trk_model(t);
    uint32_t i, nr = 0;
    for (i = 0; i < n; i++)
        out[i] = 0;
    model_follow(t);
    for (i = 0; i < NDV; i++)
        if (t->v[i].active) {
            m->render(t, &t->v[i], out, n);
            nr++;
        }
    for (i = 0; i < NDV; i++)
        if (t->lv[i].active) {
            smp_render(&t->lv[i], out, n, mulq15(t->p[P_LLEVEL] * 258, vel_gain(&t->lv[i])), 32767, 0, 0);
            nr++;
        }
    if (t->dtail) {
        for (i = 0; i < n && t->dtail; i++) {
            int32_t d = t->dtail >> 4;
            out[i] += t->dtail;
            t->dtail -= d ? d : (t->dtail > 0 ? 1 : -1);
        }
        nr++;
    }
    return nr;
}

static void drum_block_begin(void) { dblock++; }

/* track k's sound as the power-on kit's (drum_tracks_init; TOOLS INIT SOUND): SAMPL, its knobs' defaults, SET from
 * KIT_SET, ATK SUS REL LOOP at theirs, PLAY CHOP, CUT ON. CHOKE, the FILTER, the mix: not the sound's (left as they are) */
static void drum_kit_sound(track_t *t, uint32_t k)
{
    const dmodel_t *m = &DMODELS[DM_SMPL];
    uint32_t i;
    drum_cut(t);
    t->p[P_MODEL] = DM_SMPL;
    t->model = DM_SMPL;
    for (i = 0; i < 8u; i++)
        t->p[P_E0 + i] = m->edit[i].def;
    t->p[P_E4] = KIT_SET[k % NTRK];
    for (i = P_SATK; i <= P_SLOOP; i++)
        t->p[i] = TP[i].def;
    t->p[P_SPLAY] = 1;                                  /* CHOP */
    t->p[P_SCUT] = 1;                                   /* ON */
}

static void drum_tracks_init(void)
{
    uint32_t i, k;
    for (i = 0; i < G_COUNT; i++)
        song.g[i] = GP[i].def;
    for (k = 0; k < NTRK; k++) {
        track_t *t = &trk[k];
        memset(t, 0, sizeof *t);
        for (i = 0; i < P_COUNT; i++)
            if (i < P_E0 || i > P_E7)
                t->p[i] = TP[i].def;
        drum_kit_sound(t, k);
        t->p[P_NOTE] = KIT_NOTE[k];
    }
    song.sel = 0;
    song.master_q12 = 2048;
}
