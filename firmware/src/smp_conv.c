/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 FMPC-1 contributors
 * Drum machine fork: 2026 DEADACTIVE */
/* The SAMPL / LAYER sample knobs' converters (FMPC-1 Plan 1 Task 3: kept from the removed presets.c): a stored knob
 * into its range (knob_in, a project load), a SLOT holding an older KEY note into its sample (smp_slot_conv,
 * smpl_knobs_conv, layer_knobs_conv), a SET's SLOT kept inside the set's samples (smp_set_moved: a knob turned, a CC,
 * the editor, motion). Included after dmodels.c (the model table) and eng_sample.c (the slots), before params.c. */
/* ---- the sample knobs stored before SLOT / START / END (dm_sample.c): a SLOT holding a KEY note, the SAMPLE model's
 * END its "-" knob's 0. smp_slot_conv: a KEY note of set -> its sample (the zone covering it, smp_find's; no zone: the
 * nearest), its pitch from the root moved into *tune (-24..24); kept as the note (which plays exactly as before) when
 * that does not fit, the root is not a whole note, or the set has no sample. Idempotent: a SLOT value stays */
static int32_t smp_slot_conv(uint32_t set, int32_t v, int32_t *tune)
{
    int32_t i = v >= 0 ? smp_slot_of(set, v) : -1, d16 = 0;
    uint32_t zi;
    if (i < 0)
        return v;
    zi = smp_find(set, (uint32_t)v);
    if (zi != 0xFFFFu) {                            /* (no zone there: the nearest, at its root) */
        d16 = v * 16 - smp_zone(zi)->root16;
        if ((d16 & 15) || *tune + d16 / 16 < -24 || *tune + d16 / 16 > 24)
            return v;
    }
    *tune += d16 / 16;
    return SMP_SLOT_V(i);
}
/* a stored knob value v of d, into its range; a SLOT's KEY note kept for smp_slot_conv, the SAMPLE END's 0 -> 127 */
static int32_t knob_in(const param_desc_t *d, int32_t v)
{
    if ((d->fmt == F_SLOT || d->fmt == F_LSLOT) && v >= 0)
        return v > 127 ? 127 : v;
    if (d == &DMODELS[DM_SMPL].edit[7] && v <= 0)
        return d->max;
    return clamp(v, d->min, d->max);
}
/* model m's knobs e[0..7] (P_E0..P_E7, through knob_in): a SAMPLE's KEY note converted, TUNE taking its pitch */
static void smpl_knobs_conv(int16_t *e, uint32_t m)
{
    int32_t tu = e[0];
    if (m % NMODELS != DM_SMPL)
        return;
    e[5] = (int16_t)smp_slot_conv((uint32_t)e[4], e[5], &tu);
    e[0] = (int16_t)tu;
}
static void layer_knobs_conv(int16_t *p)            /* a track's LAYER: its SLOT's KEY note, LAYER TUNE its pitch */
{
    int32_t tu = p[P_LTUNE];
    p[P_LKEY] = (int16_t)smp_slot_conv((uint32_t)p[P_LSET], p[P_LKEY], &tu);
    p[P_LTUNE] = (int16_t)tu;
}

/* knob id of t just set: a SET (the SAMPLE model's, the LAYER's) keeps its SLOT inside the new set's samples (a KEY
 * note: its sample in the new set). The IRQ off, or the ISR */
static void smp_set_moved(track_t *t, uint32_t id)
{
    uint32_t set = id == P_LSET ? (uint32_t)t->p[P_LSET] : (uint32_t)t->p[P_E4], sl = id == P_LSET ? P_LKEY : P_E5;
    int32_t i;
    if (id != P_LSET && (id != P_E4 || (uint32_t)t->p[P_MODEL] % NMODELS != DM_SMPL))
        return;
    i = smp_slot_of(set, t->p[sl]);
    t->p[sl] = (int16_t)SMP_SLOT_V(i < 0 ? 0 : i);
}
