# The panel
<!--blurb: Every button, knob and key, and the rules that apply on every page.-->

## Overview

The FM-1 panel has a 240 by 240 screen, 14 buttons, four rotary controls (**SELECT**, **ALGORITHM**, **PRESETS**, **MASTER**), four **KNOB 1 to 4** under the screen, and 27 keys: 16 white keys and 11 top keys. The keys are the 16 steps of the selected track in most places; they play tracks, notes or effects elsewhere, as stated in each section.

Pressing a section button opens its first page. Pressing it again (it wraps to the first page), or turning [[SELECT]] (it wraps at both ends), steps through its pages; the footer shows `n/m` at the right. A family reopens at the last page used. On EDIT, turning past the last SOUND page (or [[EDIT]] again there) opens CHOP EDIT, the last EDIT page, and going on from it comes round to the first (a sample with no chops wraps straight round). [[HOME]] returns to the main screen.

## Rotary controls

| Control | What it does |
| --- | --- |
| **MASTER** | The volume: the speaker, the headphones and USB audio. |
| **SELECT** | Turns the pages of a section and moves the menu's cursor. On HOME's TRACKS mode it sets the tempo instead (`CLK USB` / `CLK TRS` when following a clock). |
| **ALGORITHM** | Picks the selected track (T1 to T8), on any page. In MIDI LEARN it picks NEXT / PREV TRACK. |
| **PRESETS** | Picks the selected track's sample, SAMPLE1 to SAMPLE4 (a popup names it with its chops and length and plays the current chop). It stops at the ends. |
| **KNOB 1 to KNOB 4** | Edit the four values on the screen, one knob per column. Knob turns can be recorded as MOTION. |

## Buttons

| Button | Opens |
| --- | --- |
| **HOME** | Two modes: **TRACKS** (KNOB 1 TRACK, 2 LEVEL, 3 LEN, 4 PAN; the selected track's steps on the keys) and **HOME** (the scope, the track's first four knobs, the white keys are the selected track's pads; SELECT goes on to the compressor's pages). A tap on HOME switches between them; from any other screen it opens the one last shown. Power-on: TRACKS. **Hold HOME** for the device menu. |
| **EDIT** | The selected track's sound and knobs (SOUND page 1 is the SAMPLE page). **Hold EDIT** (0.4 s, or press a key with it) for the SAMPLES list on any page: see *Sounds*. |
| **SEQ** | The steps on the white keys, then PATTERN, MOTION and SONG (a short tap turns pages, on its release). **Hold SEQ** (0.4 s, or press a key with it) for the step TOOLS screen. |
| **FX** | The track's FILTER, FX (the sends), INSERT (with SRR, SHIFT and SRC), SLICER and RESON: 8 pages. **Hold FX** for PERFORM. |
| **ARP** | Grids, the map of drum patterns. |
| **LFO** | The track's two LFOs side by side, then DEST. |
| **ENV** | STEPS / TRACKS mode and parameter locks (a padlock in the top bar while STEPS). ENV turns KEYS off and SCL turns STEPS off. |
| **SCL** | KEYS: the keys play the selected track chromatically. Labelled SEL in the web simulator. |
| **GLO** | A tap: GLOBAL, SYSTEM, GLOBAL, then DLY, DLY, REVERB and CHORUS (7 pages). **Hold GLO**: the MUTE screen (mutes, solo, MIDI LEARN on G4). |
| **SAVE** | A tap (on the release): PROJECT, TOOLS and COPY (3 pages). **Hold SAVE**: the cue map. |
| **PLAY** | Play and stop. On SONG, plays the song. |
| **REC** | On TRACKS a tap arms the selected track; elsewhere it is REC ALL, or, with the REC LED lit, every track off. Hold 0.4 s off the SEQ pages: a fill. Hold 0.7 s on a SEQ page: CLEAR TRACK. See *Playing and recording*. |
| **OCT- / OCT+** | The previous / next bank of 16 steps; the octave in KEYS; NO / YES, BACK / OK in dialogs. They *breathe* (fade in and out) when pressing them would do something. |

### HOME in detail

HOME has two modes. **TRACKS** is the mixer: for each track LEVEL, LEN (length), PAN, and the track's steps on the keys. **HOME** is the performance screen: a strip under the top bar, the selected track's four main knobs, a large scope, and the four boxes above `PROJ` showing the bar of a four-bar cycle (the current bar solid, moving with the playhead and back to the first on every PLAY). [[SELECT]] on HOME goes on to the compressor's pages (see Grids and compressor).

![TRACKS: TRACK, LEVEL, LEN and PAN over the eight tracks](img/03-tracks.png)

![HOME while playing: the project box, the four main knobs (TUNE DEC TONE DRIV) and the scope](img/03-home.png)

### EDIT, FX, LFO and the selected track

On HOME, EDIT, FX and LFO the white keys are the selected track's **pads**: its chops 1 to 16 on a PLAY CHOP track, else its sample chromatically (see *Playing and recording*). [[ALGORITHM]] selects the track on every page. Only under REC ALL do the white keys F3 to F4 select and play tracks 1 to 8 (the selected one lit). KEYS, COMP, the step pages (SEQ, and TRACKS with no track armed), NAME and the held-button screens keep their own key jobs; everywhere else, GLOBAL, SAVE, GRIDS and the menu included, the white keys are the pads.

## The keys

- **16 white keys**: the steps 1 to 16 of the current bank (up to four banks, 64 steps); elsewhere the selected track's pads (chops 1 to 16); under REC ALL the white keys F3 to F4 play tracks 1 to 8; with [[GLO]] held they mute them.
- **11 top keys**: with [[FX]] held, live effects on the whole mix (see *Playing and recording*, PERFORM). In KEYS, the sharps. On HOME, TRACKS and the SEQ pages the first 8 top keys queue variations (see Sequencer).
- **Held buttons** change what the keys do: [[GLO]] held: white keys mute, top keys solo; [[FX]] held: top keys are effects, white keys F3 to F4 repeat a track's step (REPEAT STEP), D5 to G5 pick its rate, G4 to C5 are the LPF / HPF sweeps and the reverb / delay throws; [[SEQ]] held: step copy and paste tools; [[SAVE]] held: the cue map; [[OCT+]] held: a step tap sets its accent.

## Screens and the top bar

The default colour is **BLUE**: white text on a blue ground, with the playhead (the step strip, the STEP, PATTERN and TRACKS grids) in yellow. The font is Hortator's (FMPC3000 keeps it). Other colours are in MENU, COLOR.

The screen has an inverted **top bar** (the transport sign, the tempo, a mode such as `LOCK STEP 5`, `STEP REC 03` or `KEYS F3`, the track T1 to T8, the battery), a compact **knob row** with round dials and their values, the **graph area** (scope, sound graph, piano roll...), a **trig strip** of steps and a **breadcrumb** such as `T1>CHORDS>SOUND` (the track, its sample's name, the page). Messages such as `T3 DECAY 64`, `REC ALL`, `LOADED` or `BT CONNECTED` show in a small popup over the graph area, not in the top bar.

| Top-bar sign | Meaning |
| --- | --- |
| padlock (left of the battery) | ENV is in STEPS mode |
| an inverted `FX` after the tempo | a PERFORM knob effect (FILTER, CRUSH, THROW, DEPTH) is on |
| CPU chip icon for 2 s | an audio block took over 85 %: one voice was stopped |
| Bluetooth rune | whole: linked; struck through: on but not linked; absent: off (Bluetooth version) |
| `STEP REC nn` | step record, at step nn |
| `FILL`, `STEP TOOLS`, `CUE A1` | a fill is held; the step tools (SEQ held); the cue map (SAVE held) |

MIDI LEARN shows `MIDI LEARN ON` in a popup and a line across the breadcrumb. An outside clock shows on the tempo controls (`CLK USB`, `CLK TRS`, `CLK BLE`, `CLK LINK`), not in the top bar.

## Common rules

- **Step keys.** A step toggles only on a short tap (released within 0.3 s with no knob turned), on the release. Held 0.3 s, an off step turns on at once, ready to edit; an on step stays on.
- **Held step.** While a step is held, [[KNOB 1]] / [[KNOB 2]] / [[KNOB 3]] / [[KNOB 4]] set its CHOP (NOTE on a track that is not CHOP) / VELO / NUDGE (-50 to +50) / PROB, and [[SELECT]] sets its RATCH. This works on STEP, PATTERN, MOTION, SONG and TRACKS; the page's own knobs rest while a step is held. [[OCT+]] held plus a step toggles that step's accent (VELO 127, or back to 96).
- **Bank.** With KEYS off, [[OCT+]] alone (on its release) and [[OCT-]] move to the next / previous bank of 16. While [[OCT+]] is held the keys show the bank's accents.
- **Knob acceleration.** With MENU ACCEL ON, turning a knob fast over a wide value speeds it up (see Settings).
- **Safe start.** Hold [[SEQ]] while powering on: nothing is loaded, every LED is dark, USB audio is 2 CH, Bluetooth does not autostart.
