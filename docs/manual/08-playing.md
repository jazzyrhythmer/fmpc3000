# Playing and recording
<!--blurb: KEYS, live record, step record, REC ALL, mutes, PERFORM and parameter locks.-->

## The pads: the selected track

Wherever the white keys are not the steps (HOME, EDIT, FX, LFO and the other pages, with KEYS, STEPS and REC ALL off), the 16 white keys are **pads for the selected track**: on a PLAY CHOP track white key 1 to 16 plays chop 1 to 16; on any other track they play its sample chromatically up from C4. Turn [[ALGORITHM]] to pick the track. The black keys keep their page's job (variations on HOME). With the track armed and playing, the pads record. Pads send no MIDI out.

The one exception is **REC ALL** (below): there each white key F3 to F4 plays and records its own track, for finger drumming across the kit.

## KEYS: the keys as a keyboard

Tap [[SCL]] (printed SEL on the panel): the 27 keys play the selected track chromatically. [[OCT-]] / [[OCT+]] set the octave, -2 to +2. A track plays its sample transposed (C4 plays as tuned). A PLAY CHOP track plays its whole sample at the key's pitch, to hear it as a keyboard sound, and records nothing (its steps hold chops, not notes); use the pads or step record for its chops.

- With KEYS on, [[OCT-]] / [[OCT+]] are the octave. LAYER (from EDIT) and the LFO pages' RATE MODE need KEYS off.
- On the STEP page the bank stays on [[KNOB 1]]; on TRACKS the OCT buttons remain the bank.
- TRACKS, COMP, NAME, the menu, PERFORM (FX held), the MUTE screen (GLO held), the step TOOLS (SEQ held) and the cue map (SAVE held) keep their own key jobs.
- KEYS notes send **no MIDI out**.
- [[ENV]] turns KEYS off, and [[SCL]] turns STEPS off.

## Notes on steps

Every step holds a note. A PLAY KEY track plays its steps transposed from C4 (C4 plays as tuned); a step you turn on takes C4. On a PLAY CHOP track the note is the step's **chop**: a step you turn on takes the chop last played (a pad, a MIDI note, or a [[KNOB 1]] turn on a held step), the grid shows each step's chop number and the footer `CHOP:nn` (the last played chop's for a moment, a held step's while it is held). The last note resets on LOAD and on clearing the pattern. Hold a step and turn [[KNOB 1]] to change that step's chop ([[SELECT]] sets its RATCH); TOOLS **CHOPS** (hold [[SEQ]], F#5) lays them across the pattern. See *Sequencer*.

## Live recording

- **Arm one track.** On TRACKS, a [[REC]] tap arms or disarms the selected track (`T3 REC ARMED` / `T3 REC OFF`).
- **REC ALL.** On every other page a [[REC]] tap is REC ALL: every track armed (`REC ALL`, the REC LED lit). Each white key F3 to F4 then plays and records its own track (track 1 to 8) on every page where the keys are pads (HOME, SOUND, FX, TRACKS...), and selects it. KEYS, step record and knob motion stay the selected track's.
- **Turning REC off.** Off TRACKS, a [[REC]] tap while the REC LED is lit (REC ALL, or any track armed) disarms every track (`REC OFF`, the LED goes out). On TRACKS a tap during REC ALL ends it: the tracks armed before it, plus the selected track, stay armed.
- **REC never starts the transport.** [[PLAY]] does; an armed track records once playing.
- **What gets written.** A key writes a step as QUANT says (the nearest step by default; see Sequencer). A key held into later steps writes TIEs.
- **MIDI notes** into an armed track while playing are recorded, with their pitch on ROUT SEL and TRACK.
- **Motion.** Knob turns on an armed, playing track are recorded as MOTION (see below).
- While a song plays or is armed, REC says `STOP TO EDIT`. REC ALL is not saved in projects.

## Step record

Start in KEYS mode, on the STEP page, with the transport **stopped**, by a [[REC]] tap. The cursor starts at the bank's first step and the top bar shows `STEP REC nn`.

| Knob | Sets |
| --- | --- |
| **KNOB 1** | STEP (cursor) |
| **KNOB 2** | NOTE |
| **KNOB 3** | TIME: NOTE / TIE / REST |
| **KNOB 4** | VELO: the 16 levels, 8 to 127 |

[[EDIT]] writes a rest. A [[REC]] tap, [[PLAY]] or leaving the page ends step record.

![Step record: STEP REC 02 on top, STEP NOTE TIME VELO](img/05-step-rec.png)

## Clearing with REC

Hold [[REC]] on a SEQ page: **CLEAR TRACK**. On SONG: DELETE ROW / CLEAR SONG. Hold [[REC]] (0.4 s) on any other page to play a **fill** while you hold it (`FILL` on top).

## Mutes and solo

Hold [[GLO]]: the **MUTE screen**, up while GLO is held (a quick tap opens GLOBAL instead; a key pressed while GLO is down opens the screen at once).

| Key | Does |
| --- | --- |
| white F3 to F4 | toggle the mute of tracks 1 to 8 |
| black F#3 to A#4 | **solo** tracks 1 to 8 (several at once; their LEDs lit while soloed) |
| C#5 (top C#) | `MUTE: NOW` |
| D#5 (top D#) | `MUTE: NEXT BAR` |
| F#5 | solo mode: **TGL** (a tap solos / unsolos) or **MOM** (soloed only while the key is held, also after GLO is let go); kept over power-off (`SOLO: TOGGLE` / `SOLO: MOMENTARY`) |
| G4 | MIDI LEARN on / off |

![GLO held: the MUTE screen, track 2 muted, track 3 soloed (S)](img/05-mute.png)

- The eight tracks are boxes: **filled = heard, outline = muted, half filled = hushed by a solo elsewhere**, an **S** in the corner of a soloed box; each with its number and its sample's name, and under it the key (an unnamed sample reads `SMPL1` to `SMPL4` in the narrow boxes).
- `MUTE: NEXT BAR` (the same setting as GLOBAL 3/7 MUTE): a mute made while playing blinks, then lands on the next downbeat. It also works while following an external clock. A muted COMP source fades out just before the bar's first hit.
- Solo itself is not saved (INIT and power-on clear it); mutes stay as they are under a solo. It is the same solo state the SMC-Mixer uses.
- While the screen is up the keys play nothing and the knobs and other buttons rest, [[PLAY]] aside. Let go of GLO to return.

## PERFORM

Hold [[FX]] for the PERFORM screen (it shows the effects, T1 to T8 and the four repeat rates).

| Keys | While held |
| --- | --- |
| **F#3, G#3, A#3** | REPEAT 1/8, 1/16, 1/32 of the whole mix (`R1/8`, `R1/16`, `R1/32`) |
| **C#4, D#4** | REV (reverse), TAPE (tape stop) |
| **F#4, G#4, A#4, C#5** | VINYL, GATE, DUB, FLANGER |
| **D#5** | PHASER |
| **F#5** | FREEZE |
| **white F3 to F4** | **REPEAT STEP** of tracks 1 to 8 (below) |
| **G4, A4** | LPF, HPF sweep |
| **B4, C5** | THROW REVERB, THROW DELAY: while held, the dry mix goes into the reverb or the delay |
| **D5, E5, F5, G5** | the REPEAT STEP rate: 1/4, 1/8, 1/16 (power-on default), 1/32 (a tap picks it; the chosen one is lit; not saved) |

![FX held: the PERFORM screen while playing](img/05-perform.png)

The buffer effects (repeat, reverse, tape, vinyl, flanger, phaser, freeze) are the last pressed one playing; letting it go returns to the one held before. Repeat and reverse start on the next 1/16. A repeat or reverse longer than the loop at the tempo does nothing (shown dimmed). **VINYL** makes the mix sound like a record: a gentle wow, a soft top end, narrower stereo and quiet, occasional crackle, **GATE** chops the mix on the 1/16s, **DUB** sends the dry mix into the delay with its feedback raised, **FLANGER** and **PHASER** sweep the whole mix (the PHASER's settings are fixed, with a two-bar sweep). VINYL, GATE, DUB and FLANGER come from Skiff (GPL), a sibling Felucca fork.

![D#5 held: PHASR lit](img/05-perform-phaser.png)

The four knobs become the macros:

| Knob | Macro |
| --- | --- |
| **KNOB 1** | FILTER (left LPF, right HPF; 0 at centre) |
| **KNOB 2** | CRUSH |
| **KNOB 3** | THROW (sends the dry mix into the delay and reverb) |
| **KNOB 4** | DEPTH (buffer-effect level) |

While the PERFORM screen is up the knobs are only these, and [[SELECT]] turns no page under it. **The knob effects switch off when FX is released**: FILTER, CRUSH, THROW and DEPTH go back to their off values (with PAGE, when its screen closes; also when the menu or a dialog takes over). A knob effect set by a learned MIDI CC stays on until the CC turns it back; the top bar shows an inverted `FX` after the tempo while any is on. They are never saved. The buffer effects stop when their key is released. MENU PERFORM HOLD / PAGE: PAGE keeps the screen up after FX is released.

### REPEAT STEP

Hold [[FX]], then hold a track key (F3 = track 1 ... F4 = track 8): the track plays the step it was on, again and again at the rate, while its own steps pause. The repeat plays the step's note at its VELO; a step that is off, a TIE or a Grids track repeats the track's last note at 96 (no PROB, no RATCH). Let go and its pattern carries on in time as if it had played all along.

While playing, the repeats land on the grid of the rate (following swing, the tempo and an incoming MIDI clock), the first on the next grid point; while stopped they start at once at the tempo. Several tracks can repeat together. A change of rate while repeating takes over at the next grid point. The repeats are drum hits from the sequencer, so the master effects work on top of them. *If you used FX plus a white key to mute a track in an older version, use the MUTE screen instead.* A controller button learned to a PERFORM mute now holds that track's REPEAT STEP.

## ENV and parameter locks

[[ENV]] toggles **STEPS / TRACKS** (on its release). In STEPS the LED is lit and a padlock shows in the top bar; the white keys are the selected track's steps on **every page** (HOME, EDIT, FX, LFO, COMP, TRACKS armed...), tapped and held as on SEQ. Hold [[ENV]] and press [[OCT+]] / [[OCT-]] for the next / previous bank. [[OCT+]] held plus a step toggles its accent. Finger drumming needs TRACKS. Off at power-on.

### Locking a step

In STEPS, on any page whose knobs MOTION can record (HOME's macros, TRACKS' LEVEL and PAN, SOUND, LAYER, FX, INSERT and SRR, SLICER, RESON, FILTER, a SAMPLE's ATK SUS REL LOOP PLAY, the LFOs' RATE MORPH DEPTH, the DEST slots' DEPTH), **hold a step and turn a knob**: that step plays its own value for that knob, and the next step plays the knob's value again. An LFO on the knob modulates round the locked value.

- The top bar says `LOCK STEP 5` while a step is held; the knob cells show that step's values (a locked one inverted).
- Knobs MOTION cannot record (FILTER TYPE, INSERT TYPE, RESON MODEL, an LFO's WAVE, DEST, SRC) do nothing while a step is held.
- Hold the step and tap [[OCT-]] to clear its locks on this page's knobs (`STEP 5 LOCKS CLEARED`); hold [[OCT-]] 0.6 s to clear all its locks (`STEP 5 ALL CLEARED`).
- A step turned off keeps its locks for when it is on again. In STEPS the footer underlines each locked step.
- Locks and MOTION share **1024 events per project** (`LOCKS FULL`). Locks always play; MOTION's PLAY and CLEAR apply to recorded motion only.
- STOP, a MIDI LEARN CC and a project LOAD use the knob's own value, never a lock's. Each SONG row plays its own project's locks.

![ENV STEPS, step 5 held, DECAY turned: LOCK STEP 5 on top, the locked value inverted](img/05-lock.png)

## MOTION

Knob turns are recorded per step while a track plays, and played back with the pattern: up to 1024 events per project (shared by the 8 tracks and the locks). SEQ's MOTION page shows the selected track's MOTION (recorded events) and LOCKS counts, with PLAY and CLEAR.
