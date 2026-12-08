/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
 * Drum machine fork: 2026 DEADACTIVE
 * FMPC-1: 2026 FMPC-1 contributors */
/* The model table: FMPC-1 has one model, SAMPL. The table and P_MODEL stay (a one-entry table) so no parameter id,
 * project field or editor wire id shifts. */
#include "dm_dsp.c"
#include "phys_dsp.c"          /* the modal core (upstream 1.0's PHYS, MIT DaisySP): RESON MODAL (reson.c) */
#include "dm_sample.c"

enum { DM_SMPL = 0 };
#define NMODELS 1
static const dmodel_t DMODELS[NMODELS] = {DM_SMPL_DEF};
static const char *const N_MODEL[NMODELS] = {"SAMPL"};
