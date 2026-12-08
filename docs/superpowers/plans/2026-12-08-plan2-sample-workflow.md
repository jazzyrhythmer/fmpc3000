# FMPC-1 Plan 2: Sample Workflow Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Turn the stripped FMPC-1 into the 4-slot sample-chop instrument: 4 slots (44/48/16/68K), easy slot selection, per-step chop editing, Skiff PERFORM FX, per-track nudge, on-device slice trim and the blue MPC skin.

**Architecture:** Smallest diffs on Hortator's existing structure (user direction 2026-12-08). Reuse existing screens, popups, lists, knobs and hold patterns. No new pages or subsystems except a PHASER effect and a font.

**Tech Stack:** C (single TU `firmware/src/felucca.c`), host tests in `tests/`, web editor `web/editor/*.mjs` (tested with macOS `jsc`, no Node).

**Spec:** `docs/superpowers/specs/2026-12-08-sample-chop-firmware-design.md` §5.2–5.6. This plan replaces the separate Plans 2–6 listed in the spec. Where the spec asks for more structure than a small diff allows, the rulings below decide.

## Global Constraints

- Licence GPL-3.0-only. New files carry `SPDX-License-Identifier: GPL-3.0-only` and `Copyright (C) 2026 FMPC-1 contributors`. Upstream copyright lines stay.
- Never touch `firmware/loader/`, `tools/frozen_base.txt`, `storage.c`, or flash `0xE0000..` / `0xFC000..`.
- Slots: USR1 44K `0xA0000`, USR2 48K `0xC8000`, USR3 16K `0xAB000`, USR4 68K `0xAF000`. Each slot sits inside one region.
- Keep structure: every change reuses an existing function, page, popup or table. If a step seems to need a new screen, stop and report.
- Testing (user direction): each task builds and runs only its own focused tests (seconds to minutes). The full `sh tests/run_drum_tests.sh` runs once, after Task 7.
- Node is not installed and must not be installed. JS checks use `/System/Library/Frameworks/JavaScriptCore.framework/Versions/Current/Helpers/jsc`, as Plan 1 Task 6 did.

## Rulings (scope cuts for "keep it small")

- R1. Old Hortator sample data is not erased. `smp_user_scan` already rejects headers that don't fit the new slot size. A leftover valid sample at `0xC8000` simply shows up in USR2.
- R2. `trk_name()` shows the slot's uploaded 8-character name (fallback `USR1..4`), not `NAME:chop`, because a CHOP track's chop varies per step. The held/current chop is shown in the footer.
- R3. The SOUND family's first page is a real SAMPLE page. It is built in the existing SOUND page structure and its graph band, so there is no new screen type. The user asked on 2026-12-08 for this to be done properly with new pages and the space freed up, not a bare name.
  - **Knobs:** `SET  SLOT  PLAY  CUT`. The other SAMPL pages keep their order.
  - **Left part of the graph band** (where MODEL name, `#n/n`, voices and choke were; the preset line there is blank since Plan 1): slot number and uploaded name (`3 DRUMLOOP`), `16 CHOPS`, length in seconds, rate, and `CHOP 05` for the track's current chop. `EMPTY` when the slot is empty.
  - **Right part of the graph band:** a real slot overview waveform in place of the offline-rendered hit. It is a min/max peak per column across the whole slot data, worked out once per slot in the main loop after scan or upload, like the SEEK states (4 × 136 B RAM). Chop boundaries are drawn as 1-px ticks, the current chop is shown inverted/highlighted, and the playhead moves inside it while the voice plays.
  - The same overview widget is reused in the SLOTS list rows (small) and in Task 6's CHOP EDIT (large, with trims dimmed).
- R4. The SLOTS overview (EDIT hold) is a new page of the existing list view. It reuses `graph_slots` / `GR_SLOTS`, the 4-row PROJECTS list. Each row shows the slot number, name, chops, seconds, a small overview waveform, and the tracks using the slot (`T1 T5`). The PRESETS popup (`draw_msg`) shows the same row for one slot.
- R5. PERFORM ids grow. `midi_learn.c`'s `PF_T1`/`PF_N` static asserts are updated, which is fine because MIDI LEARN maps were already reset by Plan 1.
- R7. Track nudge (user request 2026-12-08) = one per-track parameter `SHIFT` in the same units as the step NUDGE (MICRO, % of a step). It is added to every step's own nudge when the step fires, and the sum is clamped to the existing nudge range. It lives on an existing TRACK/SEQ settings page next to LEN or swing, so no new page is needed.
- R8. On-device slice adjust (user requests 2026-12-08: "the chop points per slice matter; the whole sample's start/end hardly"). The model is MPC-style **cut points**: moving the cut between chop i-1 and chop i moves chop i-1's end and chop i's start together. The whole sample's first start and last end are not adjustable.
  - **How the Chop data is stored:** the web editor's Chop stores each slice as its own ADPCM stream, starting from predictor 0 / index 0, in source order, possibly with a gap byte. Each slice has a 127-entry SEEK decoder-state table.
  - **Moving a cut earlier** (into chop i-1): chop i starts at a 1/128 position of zone i-1, using zone i-1's SEEK state. It plays to the end of zone i-1, then continues at zone i's `off` with the decoder state reset to 0/0, exactly as the encoder started that stream. So the join is seamless.
  - **Moving a cut later** (into chop i): chop i starts at a 1/128 position of zone i, using its SEEK state. Chop i-1 continues past its end into zone i, with the same reset at the join, and stops at the new cut.
  - **Range:** at most one neighbouring chop's length either way, at 1/128 of that chop (about 2 ms for a 4 s loop cut in 16).
  - **Storage:** 15 cut shifts (int8, -127..127, in 1/128 of the zone the cut moves into), plus a flag byte "sliced from one sound", which the web editor's Chop sets. They go in the slot header's 32 spare bytes (header 480 B, data at +512). 0xFF bytes (older or other headers) read as no shift. Cut moves are offered only when the flag is set (a set of unrelated samples has no cuts to move). The firmware never re-encodes.
  - **Writing:** edits are live in RAM and are written to flash only on an explicit WRITE, while stopped, through `eds_rename`'s sector read-modify-write.
  - **Web editor:** reads the shifts (shows the moved cuts) and keeps them at 0 on re-upload. Adding or deleting chops stays in the web editor.
- R6. Skin = colours + an accent colour + a new thin font drawn inside the old 6×10 cell with the same advance, so no layout moves. Boxed fields and soft-key tab restyling are dropped.

## Review Focus

1. Upload to each of the 4 slots writes only inside that slot. The editor's `var_blocked` / `lk_blocked` guards must follow the regions: the slot ending at `0xBFFFF` (USR4) is next to the variations, and the slot at `0xC8000` (USR2) is next to the lock banks.
2. An empty slot selected on a track: SLOTS, the popup, the graph and TOOLS CHOPS must not divide by zero or read zones.
3. Step-hold + SELECT on a non-CHOP (KEY) track changes the note, not a chop index past `nz`.
4. PERFORM buffer effects share `sl_buf` with REPEAT/REVERSE/TAPE/FREEZE. Switching keys rapidly must not click or read stale state.
5. MIDI LEARN for PERFORM keys still maps after the id change.

---

### Task 1: Four slots

**Files:** `firmware/src/eng_sample.c` (constants ~38-67, `smp_zone*`), `editor_sample.c` (`eds_base`, slot checks, `eds_can_write`), `project.c` (USR clamp ~1490-1545), `dm_sample.c:177-182`, `params.c:83`, `ui.c:613`, `ui_draw.c:422`, host test `SMP_USER_XIP` overrides (`tests/boot_test.c`, `bt_devs_test.c`, `bench_host.c`, `tests/fixture_slots.h`), `web/editor/sample.mjs:19-22`, `tab_samples.mjs`, `mock_device.mjs`, `app.mjs:177`, `tools/gen_editor_data.sh` output.

**Interfaces:** Produces `SMP_USER_SLOTS 4`, `static const struct { uint32_t base, size; } SMP_SLOT[4]` in eng_sample.c with the values from Global Constraints, `smp_user_base(k)` and `smp_user_size(k)` read from it, and `SMP_ALL_NAMES` = USR1..USR4. Every former `BASE + k*SIZE` uses `smp_user_base(k)`.

- [ ] Test (`tests/drum_test.c` or the sample test that owns slots): for k = 0..3, base and size match the table, slots don't overlap, each lies inside `[0xA0000,0xC0000)` or `[0xC8000,0xD4000)`, and every base is 4K-aligned. Load `fx_slot_load` into slot 3 (68K) and slot 2 (16K), then render one chop from each (non-silent).
- [ ] Test (`tests/editor_sample_test.c` or wherever `eds_*` is tested): an upload to each slot touches only that slot's range in the host flash log. USR4 is refused while variations are busy and USR2 while lock banks are busy (the old k==1 / k==2 guards now follow the regions).
- [ ] Implement. `smp_zone`'s 2-bit slot field already covers 4.
- [ ] Web: replace `SLOT_SIZE` with `[0xB000, 0xC000, 0x4000, 0x11000]`, 4 names, `k<4` loops, and the size text built from the table. Regenerate `device_data.json` and confirm `--check` passes. Run the editor tests under jsc.
- [ ] Run the focused tests. Commit: `Samples: four slots 44/48/16/68K`.

### Task 2: Slot selection

**Files:** `ui_input.c` (PRESETS encoder ~1453, B_EDIT hold), `ui_draw.c` (`trk_name`, `graph_slots`/`GR_SLOTS`, `graph_model`, `draw_msg`), `pages.c` (`snd_list`), `dm_sample.c` (`DM_SMPL_DEF` order if needed).

**Interfaces:** Produces `slot_step(int d)`, which moves the selected track's `P_E4` through 0..3 (no wrap, empty slots included) and previews the track's current chop. `trk_name(t)` returns the slot's uploaded name or `USR<n>`.

- [ ] Tests (`tests/ui_test.c`):
  - PRESETS +1 moves T1 from USR1 to USR2, and a popup shows the slot name and chop count.
  - PRESETS on USR4 +1 stays at USR4.
  - EDIT held for 600 ms opens a 4-row SLOTS list. White key 3 sets the selected track to USR3; a black key previews a chop (voice started). EDIT tap still opens the edit family as before.
  - The first SOUND page labels read SET SLOT PLAY CUT.
  - The mixer row shows the uploaded slot name (`CHORDS` from `fx_slots_default`).
  - An empty slot shows `EMPTY` in the popup and nothing crashes (ASan/UBSan build as the suite uses).
- [ ] Implement:
  - The popup is `draw_msg`.
  - The hold reuses the SEQ hold timing (`TL_HOLD_MS` pattern).
  - The list reuses `graph_slots` rows: name, chops, seconds, and the tracks using the slot (`T1 T5`).
  - `graph_model`'s left part shows the slot info and its right part shows the slot overview waveform, both per R3 (`slot_peaks(k)` is computed in the main loop and invalidated on upload, clear or trim write).
  - Tests: the peaks of a fixture slot are non-flat and match a reference decode, max/min within ±1. The highlighted span for chop 5 starts at the tick for zone 5. An empty slot draws `EMPTY` and no wave.
- [ ] Run focused tests. Commit: `UI: PRESETS picks the slot; EDIT hold shows SLOTS`.

### Task 3: Per-step chop

**Files:** `ui_input.c` (SELECT ~1464, held steps ~1417), `ui.c` (`new_step_nt` ~405, `held_step`), `seq.c` (`midi_block` ~501: set `key_nt`), `ui_draw.c` (`graph_grid` ~674, `foot_note` ~2117), `ui_tools.c` (TOOLS key F#5 = `CHOPS`, `TOOL[]` label, `tl_keys`).

**Interfaces:** Produces `step_chop_turn(int d)`. With one or more steps held, it adds `d` to each held step's `nt`, clamped to `0..nz-1` on PLAY CHOP tracks or the normal note range on KEY tracks. It sets the track's `key_nt` and previews. `new_step_nt()` returns the track's `key_nt`, the current chop. `tools_chops()` lays the slot's chops out across LEN.

- [ ] Tests (`tests/ui_test.c` / `drum_test.c`):
  - Hold step 5 and turn SELECT +4: step 5 `nt` == 4 and a voice starts. Two held steps both change.
  - SELECT with no step held still turns pages (behaviour unchanged).
  - After KEYS chop 6 is played, tapping an off step creates it with `nt` == 5. Tapping an on step turns it off.
  - On a CHOP track, `nt` stops at `nz-1`. On a KEY track a held step's note moves by semitones.
  - The grid draws the chop number under each on step (pixel probe).
  - TOOLS CHOPS on a 16-chop slot with LEN 16 and in-order offsets fills steps 1..16 with chops 1..16. With offsets out of order it falls back to one step per chop. On an empty slot it changes nothing.
  - MIDI note-in sets `key_nt`.
- [ ] Implement. The footer shows `CHOP:05` while a step is held or after a chop is played.
- [ ] Run focused tests. Commit: `Sequencer: per-step chop on SELECT, paint with current chop, TOOLS CHOPS`.

### Task 4: PERFORM FX from Skiff

**Files:** `firmware/src/perform.c` (enum ~50, `PF_BLACK` 143, `perf_key*`, `perf_buf_start`/`perf_buf_select`, `perf_block` 547), `fx.c` (`perf_pre`, delay hook for DUB), `midi_learn.c:31-32`, `ui_draw.c` (`PF_NAME`, `perf_cell`), `ui_learn.c:181-186`, `seq.c` (`perf_held >> PF_T1`). Reference: Skiff `scratchpad/skiff/firmware/src/perform.c` (`perf_mdl` ~519-557 VINYL/FLANGE, `perf_gate` 560-573, `perf_dub`/`perf_dub_dly` 338-349) and `fx.c:659-675` (phaser allpass).

**Interfaces:**
- Black keys from F#3: R1/8, R1/16, R1/32, REV, TAPE, VINYL, GATE, DUB, FLANGER, PHASER, FREEZE (F#5).
- White keys: G4 LPF sweep, A4 HPF sweep, B4 THROW REVERB, C5 THROW DELAY. F3..F4 REPEAT STEP and D5..G5 rates are unchanged.
- VINYL, FLANGER and PHASER are buffer effects under the existing last-pressed rule.
- GATE and DUB are non-buffer effects held while pressed.
- OCT UP/DN are removed.

- [ ] Tests (`tests/perform_test.c` or the suite's perform test):
  - Each new key produces a render different from dry and bounded with no NaN or overflow.
  - VINYL then FLANGER held → only FLANGER is heard. Releasing FLANGER returns VINYL. The first 64 samples after each switch stay below a click threshold, using the existing fade test pattern.
  - Holding THROW B4 raises the reverb send; after release it glides back within N blocks.
  - The MIDI LEARN round-trip on a new PERFORM key works.
  - The cost of the worst new effect is at most the existing `extreme_*` cost ref (no COST_UPDATE).
- [ ] Implement:
  - Port Skiff's code as-is (VINYL is Skiff's original: wow, flutter-free sine and crackle, user decision).
  - PHASER is Skiff's 4-allpass running on the perform path.
  - Add a `pb_dtap`-style interpolated tap only if `hb_tap` can't serve.
  - Update the static asserts, names and LEDs.
- [ ] Run focused tests. Commit: `PERFORM: Skiff VINYL GATE DUB FLANGER, new PHASER, throws on white keys`.

### Task 5: Track nudge

**Files:** `firmware/src/seq.c` (MICRO step nudge ~650, `step_fire`), `params.c` / `core.h` (track params), `pages.c` (the track/sequence settings page that holds LEN or swing), project save/load (`project.c`), `web/editor` Patterns tab if it lists track settings.

**Interfaces:** Produces the per-track parameter `SHIFT`, range = the step NUDGE range, default 0. Effective nudge = clamp(step nudge + SHIFT).

- [ ] Tests (`tests/drum_test.c` / seq test): with SHIFT +25 on T2 and step nudge 0, T2's hit lands 25% of a step late while T1 is unchanged. SHIFT +40 plus step nudge +30 clamps to the maximum. SHIFT −50 on step 1 of the pattern plays correctly at loop wrap (an early hit of the first step comes from the previous bar, the same as an existing negative step nudge). SHIFT survives project save/load. The default is 0, and the renders of projects without SHIFT are unchanged.
- [ ] Implement. The knob sits on the existing page. LFO/lock/MIDI LEARN reach it only if that comes free with the param table.
- [ ] Run focused tests. Commit: `Sequencer: per-track SHIFT nudge`.

### Task 6: Slice cut points on the device

**Files:**
- `firmware/src/eng_sample.c`: header spare bytes after the zones, `smp_user_scan`, the RAM `usr_cut[4][16]` and flag next to `usr_zone`.
- `dm_sample.c`: voice start/end from the effective span, the zone-crossing continue with state reset, START/END and SEEK lookup over the effective span (~150-200), and the decode loop's end-of-zone.
- `editor_sample.c`: factor `eds_rename`'s read-modify-write into `eds_hdr_write`.
- `ui_input.c` / `ui_draw.c`: the CHOP EDIT sub-mode of Task 2's SLOTS view, reusing Task 2's overview waveform widget.
- `web/editor/sampset.mjs` / `chop.mjs` / `tab_samples.mjs`: set the flag on Chop sets, read the shifts and show them, write zeros on upload.

**Interfaces:**
- Produces `int8_t usr_cut[4][16]` (index i = the cut before chop i, i ≥ 1) and `uint8_t usr_sliced[4]`.
- `chop_span(k, i, &z0, &s0, &z1, &e1)` gives the effective start (zone, 1/128 step) and end (zone, sample).
- `slot_cuts_write(k)`.

**UI:**
- In SLOTS, pick a slot, then press EDIT again to enter CHOP EDIT.
- Black keys or SELECT pick a chop, which auditions.
- K1 = START (the cut before this chop), K2 = END (the cut after), K3 = AUDITION LOOP.
- The large overview waveform shows all cuts, with the selected chop highlighted and moved cuts marked.
- SAVE = WRITE (stopped only; otherwise `STOP FIRST`). EDIT backs out, and the edits stay in RAM until a power cycle or REVERT.
- On a slot without the flag, START/END show `NOT A CHOP SET`.

- [ ] Tests (host renders on a fixture set built the web editor's way, with each slice its own stream and SEEK tables; extend `tests/fixture_slots.h` if needed):
  - With no shifts, renders are identical to before.
  - Cut 5 moved -32: chop 5 starts 32/128 into zone 4 and plays seamlessly into zone 5. Its samples equal a reference decode of the original contiguous source within the ADPCM error of the encoder, and there is no step larger than the source's own at the join. Chop 4 ends at the new cut.
  - Cut 5 moved +32: chop 4 crosses into zone 5 seamlessly and stops at the cut. Chop 5 starts 32/128 in.
  - Track START/END apply inside the effective span.
  - A shift of ±127 at the ends (chop 1 start, last chop end) is refused, since those are not cuts.
  - A slot without the flag ignores shifts.
  - WRITE while playing is refused with flash unchanged. WRITE while stopped changes only the header sector, the data CRC still checks, and the shifts come back after rescan.
  - A Hortator/0xFF header reads as no shifts.
- [ ] Web (jsc tests): a Chop set has the flag. An upload writes zeros. Reading a slot with shifts reports the moved cut positions.
- [ ] Implement.
- [ ] Run focused tests. Commit: `Samples: chop cut points movable on the device`.

### Task 7: Blue skin and font

**Files:** `firmware/src/gfx.c:31-71` (`THEMES`, `theme_set`, add `C_ACC`), playhead sites (`ui_draw.c` `graph_grid` ~691, mixer ~998, `gfx.c` `cv_trigs` 396), `assets/fonts/md_font.txt`, `tools/gen_font.py` (only if a new glyph height needs it), `ui_draw.c:619` stale comment.

**Interfaces:**
- BLUE = bg `#1d3fb8`, ink `#ffffff`, accent `#ffd84a`.
- The other themes set accent = ink.
- `C_ACC` is used only for the playhead.
- F3 glyphs are redrawn as a thin 1-px font that fits the old cell, so `md_text_w` and the advance are unchanged. It distinguishes 0/O, 5/S and 1/I. `BIG` digits are re-drawn bold.

- [ ] Tests (`tests/ui_test.c`): with BLUE, a background pixel = `#1d3fb8` (RGB565) and the playhead cell outline = the accent colour. `md_text_w("TEMPO 120")` is unchanged from before. The glyph bitmaps for `0` and `O`, `5` and `S`, `1` and `I` differ. Re-take `build/ui_shots` and look at two screens.
- [ ] Implement.
- [ ] **Full run:** `sh tests/run_drum_tests.sh` → `ALL DRUM HOST TESTS PASSED`. Re-pin any screenshot or hash that changes only because of colour/font, and say which ones in the report. Run the editor JS tests under jsc.
- [ ] Commit: `Skin: MPC blue, playhead accent, thin font`.
