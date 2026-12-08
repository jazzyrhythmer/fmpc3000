# FMPC-1 Plan 1: Fork and strip to sample-only — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** FMPC-1 is Hortator 1.0.1 with every synthesis model, ACID, the built-in PERC sample set and the preset system removed: every track is SAMPL playing user slots, and the host test suite is green.

**Architecture:** Fork upstream into this repo keeping its git history (the guards in `tools/check_untouched.py` need it). Keep the `P_MODEL` parameter id and the model table as a one-entry table (`NMODELS 1`, `DM_SMPL 0`) so no other `P_*` id, project field or editor wire id shifts. SET indexes user slots only. Presets go entirely; the slot-conversion helpers they hosted move to their own file. Saved data gets new magics so a Hortator flash is ignored and re-initialised. Plans 2–6 (4 slots, sample-select UI, chop sequencing, PERFORM FX, skin) build on this.

**Tech Stack:** C (single translation unit `firmware/src/felucca.c`, JieLi pi32v2 target, host builds with Apple clang), Python 3 + Pillow (generators, guards), Node 18+ (web editor/sim tests, optional).

**Spec:** `docs/superpowers/specs/2026-12-08-sample-chop-firmware-design.md` (§5.1 is this plan).

## Global Constraints

- Licence GPL-3.0-only; every new file carries `SPDX-License-Identifier: GPL-3.0-only` and `Copyright (C) 2026 FMPC-1 contributors`; upstream copyright lines stay.
- Never touch the update loader (`firmware/loader/`, `tools/frozen_base.txt`), the flash write path in `storage.c` other than its `ST_MAGIC` line, or flash addresses `0xE0000..` / `0xFC000..`.
- Grids stays (spec, user decision). RESON MODAL stays, so `phys_dsp.c` stays. TIE stays (SAMPL sustain uses it); SLIDE goes.
- Hortator project/preset compatibility is not required (user decision): no converters for old formats.
- Name shown on device and in docs: `FMPC-1`.
- Host test entry point: `sh tests/run_drum_tests.sh` (no JieLi toolchain). Target build `./build.sh` needs Docker + JieLi toolchain + AC79 SDK and is NOT a gate for this plan.

## Review Focus

1. **Empty user slots everywhere.** A fresh FMPC-1 has no samples: every track must be silent without crashing, the SOUND graph must draw "EMPTY", and steps/ratchets/LFOs on an empty slot must not read outside slot memory. → test in Task 1.
2. **A Hortator flash on first boot.** Old projects, presets, variations and settings in flash must be ignored and the data area initialised once, without a boot loop and without touching settings outside the data area. → test in Task 4.
3. **MIDI notes / MIDI LEARN / LFO DEST aimed at removed parameters** (MODEL, ACID knobs, SLIDE): they must be ignored, not index past `NMODELS`. → test in Task 3.
4. **Voice cap and CPU after removal.** SAMPL counts 2 voices; 8 tracks × CHOP with CUT OFF must not exceed the voice cap or the CPU shed threshold more than upstream's 8 × SAMPL case did. → test in Task 2.
5. **Web editor against the new firmware.** The editor must not offer MODEL or presets, and must not send `ED_PRESET_LOAD` / `UP_*`; the firmware must answer those commands with a "not supported" reply rather than act. → tests in Tasks 5 and 6.

---

## File structure

- `firmware/src/smp_conv.c` (new): the slot/knob converters moved out of `presets.c` (`smp_slot_conv`, `knob_in`, `smpl_knobs_conv`, `layer_knobs_conv`, `smp_set_moved`, `senv_pack`, `senv_put`).
- `firmware/src/eng_sample.c`: user slots only; owns `smp_zone_t` and the `SMP_DATA` anchor.
- `firmware/src/dm_sample.c`: no built-in set branches.
- `firmware/src/dmodels.c`: one-entry model table.
- `firmware/src/presets.c`, `ui_preset.c`, `preset_bank.h`: deleted.
- `firmware/src/drum_core.c`, `seq.c`, `ui*.c`, `project.c`, `editor*.c`, `bench.c`, `console.c`, `cue.c`, `song.c`, `motion.c`, `midi_learn.c`, `smc.c`: references removed.
- `tests/fixture_slots.h` (new): builds RAM images of user slots for host tests.
- `tools/`: `gen_samples.py`, `gen_seek.py`, `gen_waves.py`, `gen_presets.py`, `presets.json`, `fetch_cc0.py` deleted; `build.py` stops calling them.
- `web/editor/`, `web/sim/`: models and presets removed.

---

### Task 0: Fork with history and a green baseline

**Files:**
- Modify: repo root (merge upstream), `tests/drum_cost_ref.txt`
- Create: `docs/FMPC-1.md` (one paragraph: what FMPC-1 is, upstream link, GPL note)

**Interfaces:**
- Produces: a repo whose `sh tests/run_drum_tests.sh` exits 0 on this Mac; remote `upstream` = `https://github.com/DeadActive/hortator.git`.

- [ ] **Step 1: Merge upstream with history**

```bash
cd /Volumes/SSD/Development/Game/FMPC-1
git remote add upstream https://github.com/DeadActive/hortator.git
git fetch upstream main
git merge --allow-unrelated-histories -m "Fork Hortator 1.0.1 (44c9ad4)" upstream/main
```
Expected: merge succeeds (only `docs/superpowers/` overlaps, both sides add files; no conflicts).

- [ ] **Step 2: Run the baseline and confirm the one known failure**

Run: `sh tests/run_drum_tests.sh 2>&1 | grep -E "FAIL|FAILED"`
Expected: exactly `FAIL  cost: the extreme case has not grown past its recorded limit` (host cost depends on the compiler; upstream recorded it with another one).

- [ ] **Step 3: Re-record the host cost limits for this compiler**

Find the code that reads `tests/drum_cost_ref.txt` (`tests/drum_test.c:789` `cost_ref`, check at `:865`) and the env var that rewrites it; if none exists, add `COST_UPDATE=1` handling next to `GOLDEN_UPDATE` that writes the measured `extreme` value + 10 % headroom. Run `COST_UPDATE=1 sh tests/run_drum_tests.sh`, then plain.
Expected: `sh tests/run_drum_tests.sh` exits 0 and runs past `drum_test` to the end.

- [ ] **Step 4: Add `docs/FMPC-1.md`, commit**

```bash
git add -A && git commit -m "Baseline: host cost limits for Apple clang; FMPC-1 note"
```

---

### Task 1: User-slot-only sample sets

**Files:**
- Modify: `firmware/src/eng_sample.c:36-115`, `firmware/src/dm_sample.c:26-60,93-101,154,174,219-268,776`, `tools/build.py:101-120`
- Delete: `tools/gen_samples.py`, `tools/gen_seek.py`, `tools/gen_waves.py`, `tools/fetch_cc0.py`, `assets/samples-cc0/`
- Create: `tests/fixture_slots.h`
- Test: `tests/slot_test.c`, `tests/sampenv_test.c`, `tests/sample_set_xcheck.c`, `tests/sample_xcheck.c`, `tests/editor_sample_test.c`

**Interfaces:**
- Produces:
  - `#define SMP_NALL SMP_USER_SLOTS` and `static const char *const SMP_ALL_NAMES[SMP_NALL] = {"USR1","USR2","USR3"};` (Plan 2 makes it 4).
  - `static const uint8_t SMP_DATA[1];` anchor in `eng_sample.c` (zone `off` stays relative to it).
  - `smp_find(uint32_t set, uint32_t key) -> uint32_t` where `set` is a user slot index `0..SMP_NALL-1`.
  - `tests/fixture_slots.h`: `static void fx_slot_load(uint32_t k, const char *name, uint32_t nchops, uint32_t chop_len, uint32_t rate_hz);` writes a valid `FSMP` header + IMA ADPCM data of `nchops` distinct decaying tones into the host flash image at slot `k`, then calls `smp_user_scan(k)`. `static void fx_slots_default(void);` loads slot 0 `"CHORDS"` 8 chops, slot 1 `"BASS"` 8 chops, slot 2 `"DRUMS"` 16 chops, all 22050 Hz, 4410 samples per chop.

- [ ] **Step 1: Write the failing tests in `tests/slot_test.c`** (replace the PERC checks at `:171`, `:207`, `:243-246`, `:315`)

```c
check("SET lists only user slots", SMP_NALL == 3 && !strcmp(SMP_ALL_NAMES[0], "USR1"));
check("empty slot: smp_find finds nothing", smp_find(0, 60) == 0xFFFFu);
fx_slots_default();
check("fixture DRUMS: 16 zones", usr_nz[2] == 16);
check("CHOP: C4 plays chop 1 of DRUMS", smp_find(2, 60) == (0x8000u | 2u << 5 | 0u));
check("CHOP: D#5 plays chop 16 of DRUMS", smp_find(2, 75) == (0x8000u | 2u << 5 | 15u));
```

- [ ] **Step 2: Run to verify it fails**

Run: `sh tests/run_drum_tests.sh 2>&1 | grep -E "slot_test|FAIL" | head`
Expected: compile error (`fx_slots_default` undefined) or FAIL on "SET lists only user slots".

- [ ] **Step 3: Implement**

In `eng_sample.c`: define `smp_zone_t`, `SMP_DATA[1]`, drop `#include "felucca_samples.h"`, `SMP_NSETS`, `SMP_SETS`, `SMP_ZONES`, and the `< 0x8000` branch of `smp_zone()` (all zone indices are user: `0x8000 | k<<5 | z`). In `dm_sample.c`: drop every `set < SMP_NSETS` branch, `sl_builtin`, `felucca_seek.h` and the built-in seek branch; `smp_slots_sync` loops `0..SMP_USER_SLOTS-1`. In `tools/build.py` `generate()`: remove `gen_samples` and `gen_seek` calls. Write `tests/fixture_slots.h` using the encoder already used by the host tests (`tests/editor_sample_test.c` / `tools/sampleio.py user_slot` layout: 32-byte header, 16×28-byte zones, data at +512, CRC32).

- [ ] **Step 4: Fix the other sample tests** — `sampenv_test.c:232,594`, `sample_set_xcheck.c:27`, `sample_xcheck.c`, `editor_sample_test.c`: replace PERC-based renders with `fx_slots_default()` and the DRUMS slot. Add the Review Focus #1 test to `slot_test.c`:

```c
/* empty slots: every track SAMPL on an empty set renders silence, no out-of-range read (ASan build) */
render_all_tracks_steps_ratchets_lfo(SECS(2));   /* helper: 8 tracks, 16 steps on, RATCH 4, LFO on START */
check("empty slots: silent", peak_all() == 0);
```

- [ ] **Step 5: Run**

Run: `sh tests/run_drum_tests.sh`
Expected: `slot_test`, `sampenv_test`, xchecks pass; other failures only in tests Task 2/3 own (note them, do not fix here).

- [ ] **Step 6: Commit** — `git commit -am "Sample sets: user slots only; host fixture slots"` (plus `git rm` of the deleted tools/assets).

---

### Task 2: One-model table, ACID and SLIDE removed

**Files:**
- Modify: `firmware/src/dmodels.c:5-30`, `core.h:142-143,149,163,190-191,222`, `dm_state.h`, `drum_core.c:10-18,46-47,67,86,168-261,283-293,311-359`, `seq.c:181-353` and the gate branches listed in the code map (`367-370, 394-395, 442-445, 484-575, 677-686, 761, 796, 880-884`), `cue.c:68`, `song.c:192`, `ui.c:427-429,656-697`, `ui_input.c:578-581,694-700,1027,1060,1082-1084`, `ui_draw.c:438,444-527,556,681-731,851-1019,1272,2043,2276,2468`, `pages.c:79-97`, `console.c:215`, `bench.c:57-91,192,211-246,285`, `motion.c:158`
- Delete: every `firmware/src/dm_*.c` except `dm_sample.c` and `dm_dsp.c`; tests `acid_test b2trx_test bdefm_test efmn_test efmmetal_test fm_test ktrx_test sdtrx_test trxn_test trxmetal_test trxperc_test drum_fidelity drum_ref* fetch_ref.sh` and their lines in `run_drum_tests.sh`
- Test: `tests/drum_test.c`, `tests/sound_pack_test.c`, `tests/drum_golden.txt`, `tests/target_budget.py` + `target_budget.txt`, and the tests that pick TRX models (`filter_test insert_test metro_test perform_test smc_test usb8_test usb_audio_test bench_host ui_test boot_test cue_test redraw_test drumsim learn_test`)

**Interfaces:**
- Consumes: `fx_slots_default()` (Task 1).
- Produces: `enum { DM_SMPL = 0 }; #define NMODELS 1`; `KIT_SET[NTRK] = {0, 1, 2, 2, 2, 2, 2, 2}` (T1 USR1, T2 USR2, T3–T8 USR3; Plan 2 changes to `{0,1,2,3,2,2,2,2}`); `drum_tracks_init()` sets every track to SAMPL, `P_E0` (SET) from `KIT_SET`, PLAY = CHOP, CUT = ON. `drum_set_model()` deleted (no caller left).

- [ ] **Step 1: Write the failing tests in `tests/drum_test.c`** (replace "power-on kit: the TRX classic kit…")

```c
check("one model: NMODELS 1, SAMPL", NMODELS == 1 && !strcmp(N_MODEL[0], "SAMPL"));
drum_tracks_init();
check("power-on kit: every track SAMPL, CHOP, CUT ON",
      all_tracks(t->p[P_MODEL] == DM_SMPL && t->p[P_SPLAY] == SPLAY_CHOP && t->p[P_SCUT] == 1));
check("power-on kit: SET T1 USR1, T2 USR2, T3..T8 USR3",
      trk[0].p[P_E0] == 0 && trk[1].p[P_E0] == 1 && trk[2].p[P_E0] == 2 && trk[7].p[P_E0] == 2);
```
(`P_SPLAY`, `P_SCUT`, `SPLAY_CHOP`: use the names `dm_sample.c` already defines for PLAY and CUT; `all_tracks` is a local macro looping `trk[0..NTRK-1]`.)

- [ ] **Step 2: Run to verify it fails** — `sh tests/run_drum_tests.sh 2>&1 | grep FAIL` → the three checks fail.

- [ ] **Step 3: Implement** the removals listed under Files. Rules: SLIDE flag bit and every gate path go; TIE stays (`seq.c:372 smpl_tie`, `drum_core.c:221`). `ACID_WOW`, `acid_decay`, `ktrx_tau`, `FM_RATIO_Q8` references go with their branches. `pages.c` `snd_list` drops `P_MODEL` (the SOUND page starts at TUNE). The piano roll goes; STEP on every track is the plain grid. Model names drawn at `ui_draw.c:1272,2043,2468` become the slot name `SMP_ALL_NAMES[set]` for now (Plan 3 redesigns).

- [ ] **Step 4: Re-baseline sound and cost**

Run: `GOLDEN_UPDATE=1 sh tests/run_drum_tests.sh && COST_UPDATE=1 sh tests/run_drum_tests.sh` then `BUDGET_UPDATE=1` for `target_budget` only if `build/felucca.dis` exists (it does not without the JieLi build: drop `target_budget` from the host run and leave a note in `docs/FMPC-1.md` that it runs with `tests/run_tests.sh`).
Expected: `drum_golden.txt` has exactly one model entry (SAMPL) on the fixture slots; `git diff --stat tests/drum_golden.txt` shows the 44 removed entries.

- [ ] **Step 5: Add Review Focus #4 test to `drum_test.c`**

```c
/* 8 tracks CHOP, CUT OFF, every step on with RATCH 4: no more voices than the cap, cost <= upstream 8 x SAMPL */
check("8 x CHOP CUT OFF: voices <= cap", max_voices_seen <= VOICE_CAP);
check("8 x CHOP CUT OFF: cost within drum_cost_ref.txt 'smpl8'", worst <= cost_ref("smpl8"));
```

- [ ] **Step 6: Run** — `sh tests/run_drum_tests.sh` → exit 0 except preset/editor/project tests owned by Tasks 3–6 (list them in the commit message).

- [ ] **Step 7: Commit** — `git commit -am "Models: SAMPL only; ACID, SLIDE and synthesis models removed"`

---

### Task 3: Presets removed; converters kept

**Files:**
- Create: `firmware/src/smp_conv.c` (moved from `presets.c:85-100,251-301`)
- Delete: `firmware/src/presets.c`, `firmware/src/ui_preset.c`, `firmware/src/preset_bank.h`, `tools/gen_presets.py`, `tools/presets.json`, `tests/preset_test.c`, `tests/preset_old_022.h`
- Modify: `felucca.c:24` (include `smp_conv.c` instead), `ui.c:37-43,138-152,229`, `ui_input.c:63-98,137-138,266,617-619,739,814,911,923,1088,1118,1227,1287-1289,1395-1399,1456,1501-1505,1557`, `ui_tools.c:327`, `ui_learn.c:310`, `ui_draw.c:663-675,1913,2498,2721,2828,3068-3117`, `smc.c:86`, `midi_learn.c:105-107`, `editor.c:327-360,398-401,583-585`, `project.c:81-83,379-380,430,667-668,767,933-939,982-983,1177-1187,1341-1397,1889-2016,2207,2368`, `cue.c:30`, `run_drum_tests.sh:7`
- Test: `tests/ui_test.c`, `tests/learn_test.c`, `tests/drum_test.c`

**Interfaces:**
- Produces: `smp_conv.c` with unchanged signatures of the moved functions. `track_t` loses `pre`, `pre_ed`. PRESETS encoder and EDIT-hold become no-ops in this plan (Plan 3 assigns them: PRESETS = slot, EDIT hold = SLOTS overview).

- [ ] **Step 1: Write the failing tests**

In `tests/ui_test.c` (replace the preset-list cases near `:8618-8637`):
```c
ui_hold_button(BTN_EDIT, 600);
check("EDIT held: no preset list", !ui_overlay_open());
ui_turn(ENC_PRESETS, +3);
check("PRESETS turn: sound unchanged (until Plan 3)", sound_hash(0) == h0);
```
In `tests/learn_test.c` (Review Focus #3):
```c
learn_bind_cc(1, 20, P_MODEL);
midi_cc(1, 20, 127);
check("learned CC on MODEL: ignored, stays SAMPL", trk[0].p[P_MODEL] == DM_SMPL);
check("MIDI note on a track: no index past NMODELS (ASan)", (midi_note_on(1, 60, 100), 1));
```

- [ ] **Step 2: Run to verify it fails** — the build of `ui_test`/`learn_test` fails or the checks FAIL.

- [ ] **Step 3: Implement** the deletions; every `pl_on()` guard becomes false and is removed; `preset_touch`/`preset_marks` calls are deleted (no `*` mark). MIDI LEARN and `smc.c` refuse `P_MODEL` as a target. Project user-preset storage (`upr_write`..`preset_user_tick`, boot/tick calls) goes; `OBJ_UPRESET0` stays in `storage.c` (frozen) and its MIDI LEARN use stays.

- [ ] **Step 4: Run** — `sh tests/run_drum_tests.sh` → `ui_test`, `learn_test`, `drum_test` pass.

- [ ] **Step 5: Commit** — `git commit -am "Presets removed; slot converters move to smp_conv.c"`

---

### Task 4: Projects and settings: new format, clean first boot

**Files:**
- Modify: `firmware/src/project.c:37-52,191,258-470,967-996,1169-1186,1797,2171,2317`, `storage.c` (`ST_MAGIC` line only)
- Test: `tests/drum_test.c` (project cases), `tests/boot_test.c`, `tests/cue_test.c`, `tests/song_test.c`

**Interfaces:**
- Produces: `#define PROJ_MAGIC 0x31504D46u /* "FMP1" */`, `#define PERSIST_MAGIC 0x31534D46u /* "FMS1" */`, `ST_MAGIC 0x43504D46u /* "FMPC" */`. FDR1..FDRF converters deleted. `ACID cap` code deleted.

- [ ] **Step 1: Write the failing test in `tests/boot_test.c`** (Review Focus #2)

```c
hflash_load("tests/fixtures/hortator_101_flash.bin");   /* a host flash image saved by upstream's boot_test with a project, presets, variations */
boot_cold();
check("Hortator flash: projects read as empty", !project_slot_used(0) && !project_slot_used(3));
check("Hortator flash: settings at defaults, theme BLUE", settings.palette == THEME_TAG | 2);
boot_cold();
check("second boot: no re-init, no loop", boot_count_inits() == 1);
check("MIDI LEARN map area untouched by init", hflash_crc(0xDC000, 0x2000) == crc_before_dc000);
```
Create `tests/fixtures/hortator_101_flash.bin` by running upstream's `boot_test` with its save path (Task 0 tree, before Task 4 changes) and copying its `hflash` image; commit it.

- [ ] **Step 2: Run to verify it fails** — FAIL on "projects read as empty" (old FDRG loads today).

- [ ] **Step 3: Implement** the magics, delete converters, default theme BLUE (`THEMES[2]`) for new settings. Show `FMPC-1 INIT` once on the boot screen when the data area was re-initialised.

- [ ] **Step 4: Run** — `sh tests/run_drum_tests.sh` → exit 0.

- [ ] **Step 5: Commit** — `git commit -am "Projects: FMPC-1 formats; Hortator data ignored and re-initialised"`

---

### Task 5: Editor protocol on the device

**Files:**
- Modify: `firmware/src/editor.c:236-237,327-339,398-401,490`, `editor_proto.h:49,96,108,113,147`, `editor_pattern.c:150-199,471-482`, `editor_backup.c:55,104,160-215,245-246,275-285,311-350`
- Test: `tests/editor_test.c`, `tests/editor_pattern_test.c`, `tests/editor_backup_test.c`, `tests/editor_xcheck.c`, `tests/editor_ids.c`

**Interfaces:**
- Produces: INFO reports `NMODELS = 1` and capability bits without `ED_CAP_PRESETS`/`ED_CAP_UPR2`; commands `ED_NAMES`, `ED_PRESET_LOAD`, `UP_LIST..UP_ERASE` answer `rc = ED_RC_UNSUPPORTED` (new value, next free rc code) and change nothing; backup/restore omits the presets object.

- [ ] **Step 1: Failing tests** (`tests/editor_test.c`, Review Focus #5)

```c
check("INFO: no preset capability", !(info.caps & (ED_CAP_PRESETS | ED_CAP_UPR2)));
check("PRESET_LOAD: unsupported, sound unchanged", ed_cmd(ED_PRESET_LOAD, 0) == ED_RC_UNSUPPORTED && sound_hash(0) == h0);
check("UP_PUT: unsupported, flash unchanged", ed_cmd(ED_UP_PUT, 3) == ED_RC_UNSUPPORTED && hflash_crc(0xDE000, 0x2000) == c0);
check("SET MODEL: only 0 accepted", ed_set_model(0, 5) != 0 && trk[0].p[P_MODEL] == DM_SMPL);
```

- [ ] **Step 2: Run, see FAIL. Step 3: Implement. Step 4: Run** `sh tests/run_drum_tests.sh` → editor tests pass; regenerate `web/editor/device_data.json` with `tools/gen_editor_data.sh` and confirm `tools/gen_editor_data.sh --check` passes.

- [ ] **Step 5: Commit** — `git commit -am "Editor protocol: no models or presets; unsupported replies"`

---

### Task 6: Web editor and simulator

**Files:**
- Delete: `web/editor/tab_presets.mjs`, `web/editor/test_tab_presets.mjs`
- Modify: `web/editor/app.mjs:14,19`, `proto.mjs:37,93`, `mock_device.mjs` (ACID and model/preset blocks), `tab_patterns.mjs:595` (SLIDE gone, TIE label "TIE"), `tab_projects.mjs:35-63,267-314,417`, `web/sim/lab_*.js`, `web/sim/index.html:45,115-122,175-179,267-292`, `tests/sim_lab.c:92,106`, `tests/sim_ids.c:51-130`, `tests/sim_demo.c:6-73`, `tests/sim_glue.mjs:612-643`, `tests/sim_site.mjs:355-428`
- Test: `web/editor/test_editor.mjs`, `test_page.mjs`, the sim tests in `run_drum_tests.sh`

**Interfaces:**
- Consumes: `device_data.json` from Task 5. `proto.mjs` reads `smpl` index from `device_data.json` instead of hard-coding `14`.
- Produces: an editor with tabs Sound, Patterns, Projects, Samples (no Presets); a sim whose demo kit uses `fx`-style generated slots (`tests/sim_demo.c` loads three generated loops into USR1..3 at boot of the demo).

- [ ] **Step 1: Failing tests** in `web/editor/test_editor.mjs`:

```js
assert.ok(!document.querySelector('[data-tab="presets"]'), 'no Presets tab');
assert.ok(!document.querySelector('#engine'), 'no engine picker');
assert.equal(sentCommands.filter(c => c.cmd === CMD.PRESET_LOAD || c.cmd >= CMD.UP_LIST && c.cmd <= CMD.UP_ERASE).length, 0, 'never sends preset commands');
```

- [ ] **Step 2: Run** `node web/test_web.mjs` → FAIL. **Step 3: Implement. Step 4: Run** `node web/test_web.mjs && sh tests/run_drum_tests.sh` → both pass (skip if Node absent; say so in the commit).

- [ ] **Step 5: Commit** — `git commit -am "Web editor and sim: sample-only"`

---

### Task 7: Name, version, docs

**Files:**
- Modify: `README.md`, `VERSION.txt` (`0.1.0`), `firmware/src` boot/ABOUT strings (`HORTATOR` → `FMPC-1`; keep the upstream credit line on ABOUT), `tools/version.py` package identity if it embeds the name, `docs/manual/07-sounds.md` (models and presets sections replaced by a short "Samples" section), `docs/manual/19-history.md` (new top entry `FMPC-1 0.1.0`), USB device name string if it says Hortator (`usb_app*.c` string descriptor only; `tools/check_usb_fork.py` must still pass — if it forbids the change, leave the USB name)
- Test: `tests/ui_test.c` ABOUT check, `python3 tools/version.py --selftest`

- [ ] **Step 1: Failing test** — `check("ABOUT: FMPC-1 and upstream credit", screen_has("FMPC-1") && screen_has("HORTATOR"));`
- [ ] **Step 2: Run, FAIL. Step 3: Implement. Step 4: Run** `sh tests/run_drum_tests.sh && python3 tools/version.py --selftest` → pass.
- [ ] **Step 5: Commit** — `git commit -am "FMPC-1 0.1.0: name, version, manual"`

---

## Verification for the whole plan

- `sh tests/run_drum_tests.sh` exits 0.
- `git grep -n -E "ACID|K808|KTRX|preset_apply|SMP_NSETS|PERC" firmware/ web/ tests/` returns nothing but comments in upstream history notes.
- Not covered here (needs the JieLi build, environment setup is separate): `./build.sh`, `tests/run_tests.sh`, target budgets, on-device check.
