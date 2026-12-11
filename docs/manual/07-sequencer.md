# Sequencer
<!--blurb: Steps, accents, probability, ratchets, pattern length and division, swing, MOTION and fills.-->

## The model

Each of the eight tracks has its own pattern of up to **64 steps**, played on the 16 white keys in banks of 16 (bank 1 to 4). Each track also has its own **length**, **division** and **swing**, so tracks can run polyrhythms. The transport (PLAY) starts every track from its first step.

Press [[SEQ]] for the sequencer. It has five pages, reached by pressing [[SEQ]] again or turning [[SELECT]]: **STEP 1/5**, **PATTERN 2/5**, **PATTERN 3/5** (SWRES), **MOTION 4/5** and **SONG 5/5**. On every SEQ page (and on TRACKS when no track is armed, and anywhere in STEPS mode) the white keys are the selected track's steps. [[ALGORITHM]] picks the track.

## STEP: tapping in a pattern

- **Tap** a white key: the step toggles on or off, on the release.
- **Hold** a step (0.3 s): an off step turns on at once and the step can be edited; an on step stays on. While held:

![STEP on the demo: T1's steps, the playhead and the bank](img/04-step.png)

| Knob | Sets | Values |
| --- | --- | --- |
| **KNOB 1** | CHOP on a CHOP track (the chop number, 1 to 16), NOTE on any other (the note name) | the step's chop or note, played as you turn |
| **KNOB 2** | VELO, how loud the step plays | 16 levels: 8, 16 ... 88, 96, 104, 112, 120, 127 (96 is the default) |
| **KNOB 3** | NUDGE | -50 to +50 hundredths of a step |
| **KNOB 4** | PROB, the chance the step plays | 0 %, 5 % to 100 % in 5 % steps; **1-SHOT** (plays once after PLAY); **1/2 ... 8/8** (plays on loop A of every B: 1/2 is every other loop, 3/4 three loops of four, and so on); **FILL** (only during a fill); **!FILL** (only outside a fill) |

[[SELECT]] with a step held sets its **RATCH**, the ratchet repeats inside the step (1 to 4, `RAT n` on the held line). It does not turn the page.

![Step 5 held: PROB 75 %, RATCH 3, NUDGE +25](img/04-step-held.png)

**Page 2, the step's locks.** With a step held, press [[OCT+]]: the knobs turn to the step's parameter locks and the top bar says `LOCK STEP 5`. Turn a knob and that step plays its own value; the other steps keep the knob's own value. TUNE and DECAY are taken when the note starts. A locked CUT or DRIV (the track's DST) holds for the whole note: through the empty steps after it, until the track's next hit (or the first step after the note has ended), then the knob's own value comes back. VELO and CHOP (page 1) are the step's own and belong to its note alone.

| Knob | Locks | |
| --- | --- | --- |
| **KNOB 1** | CUT | the FILTER's cutoff (FX FILTER; heard when its TYPE is not OFF) |
| **KNOB 2** | TUNE | the chop's pitch, -24 to +24 semitones |
| **KNOB 3** | DECAY | the sound's decay |
| **KNOB 4** | DRIV | the track's distortion, DST (FX 3/8) |

![Page 2: step 5's TUNE locked at +7, shown inverted; LOCK STEP 5 on top](img/04-step-locks.png)

**Page 3, ratchet and more locks.** Press [[OCT+]] once more: [[KNOB 1]] is the step's RATC, 1 to 4 hits (as [[SELECT]] with a step held; the step's own, not a lock), and [[KNOB 2]] to [[KNOB 4]] lock its PAN, ATK (the sample's attack) and REV (the track's reverb send). With a step held on page 3, tap [[OCT-]] to clear its PAN, ATK and REV locks.

| Knob | Page 3 | |
| --- | --- | --- |
| **KNOB 1** | RATC | the step's ratchet, 1 to 4 hits inside the step (step data, as [[SELECT]]) |
| **KNOB 2** | PAN | a lock: the track's PAN for this step |
| **KNOB 3** | ATK | a lock: the sample's attack (SOUND 5/5) |
| **KNOB 4** | REV | a lock: the track's reverb send (FX 3/8) |

![Page 3: step 5's RATC 3 and its REV send locked](img/04-step-page3.png)

A locked value is shown inverted; an unlocked one shows the knob's own value. [[OCT+]] (with a step held) goes page 1, 2, 3 and back to page 1. Page 2 stays while you hold other steps, so you can lock one step after another, and goes back to page 1 when you leave the page. With a step held on page 2, tap [[OCT-]] to clear its CUT, TUNE, DECAY and DRIV locks (`STEP 5 LOCKS CLEARED`), or hold [[OCT-]] 0.6 s to clear all its locks (`STEP 5 ALL CLEARED`). These are the same locks as in ENV STEPS (see *Playing*): they share the 1024 events, are copied with the step and cleared with the track.

- **Chop per step:** on a track that plays CHOP (see *Sounds*), hold a step and turn [[KNOB 1]]: the step's chop changes (and plays), `CHOP:05` in the footer. A new step takes the chop last played (a pad, a MIDI note or a [[KNOB 1]] turn), so you can paint chops: play one, tap steps. Each on step shows its chop number in the grid. On a PLAY KEY track the same knob (NOTE) changes the step's note in semitones.
- **Accent with a tap:** hold [[OCT+]] and tap a step: the step is accented (VELO 127; an off step turns on accented), or plain again (VELO 96). A step louder than 96 counts as accented. The footer adds ` V<level>` when a step's VELO is not the default. While [[OCT+]] is held the keys show the bank's accents.
- **Banks:** [[KNOB 1]] on STEP is the bank (the graph shows `BANK n/m`). [[OCT+]] alone (on its release) goes to the next bank, [[OCT-]] to the previous.
- **Grids tracks:** a track whose SRC (INSERT 5/8, KNOB 4) is a Grids lane (`G-KCK`, `G-SNR`, `G-HAT`) shows that pattern read-only.
- **Clear:** hold [[REC]] 0.7 s on a SEQ page to be asked `CLEAR TRACK n?` ([[OCT+]] yes). It and TOOLS **CLRSQ** clear the track's steps, its MOTION events and its parameter locks. An off step's first edit turns it on; a held key beyond LEN, or on a Grids track, takes the turn and does nothing.
- **Where the held-step knobs work:** STEP, PATTERN, MOTION, SONG and TRACKS (with no track armed). Under ENV STEPS on other pages the same hold plus a knob is a parameter lock.

![A held step's chop: CHOP:05 in the footer, each step's chop number in the grid](img/04-step-chop.png)

![REC held on STEP: CLEAR TRACK 1? (OCT- no, OCT+ yes)](img/04-clear-track.png)

## Fills

A step with PROB **FILL** plays only while a fill is active; **!FILL** plays only outside one. Hold [[REC]] (0.4 s) on any page other than SEQ's to play a fill while you hold it (`FILL` in the top bar). A shorter [[REC]] press arms as before. A learned REC and the SMC-Mixer's REC are always taps.

## PATTERN: length, division, swing, shift

| Knob | Label | Values |
| --- | --- | --- |
| **KNOB 1** | LEN | 1 to 64 steps (default 16) |
| **KNOB 2** | DIV | 4BAR, 2BAR, 1/1, 1/2, 1/4, 1/8, 8T, 1/16 (default), 16T, 1/32 |
| **KNOB 3** | SWG | 50 to 75 % (50, straight), MPC 3000 style: see *Swing* below |
| **KNOB 4** | SHIFT | -50 to +50 (0): the whole track early or late (see *SHIFT* below). The same value is on INSERT 5/8 |

![PATTERN 2/5: LEN, DIV, SWG and SHIFT](img/04-pattern.png)

PATTERN's second page (PATTERN 3/5: press [[SEQ]] again) has **SWRES** on KNOB 1: the track's swing resolution, **1/16** (default) or **1/8**.

![PATTERN 3/5: SWRES 1/8, the swung off-beats marked](img/04-pattern-swres.png)

### Swing

SWG works as on the MPC 3000: it delays only the off-beat note of each pair, to SWG % of the pair, on the MPC's 96 PPQN tick grid (the off-beat lands on the tick nearest SWG % of the pair). 50 % is straight, 66 % is close to a triplet feel and 75 % a dotted feel. Every other note stays on its straight time.

- **SWRES 1/16** (default): only the 2nd 16th of each pair of 16ths moves (on a 1/16 track, every odd step).
- **SWRES 1/8**: as on the MPC3000, the swing is on the 8th grid: every even 8th (the off-beat 8th) moves, the 8th on the beat stays. Use it with a 1/8 DIV. On a 1/16 track only the 3rd 16th of each beat sits on that grid and moves; the 2nd and 4th 16ths stay straight (at 75 % the 3rd lands on the 4th, and both play).
- Only a step that sits exactly on one of those off-beats moves. A 1/4 or slower DIV never swings, a 1/8 DIV swings only with SWRES 1/8, and triplet DIVs (8T, 16T) do not swing at SWRES 1/16 (16T's middle step moves at SWRES 1/8). 8T (eighth-note triplets) never swings, even at SWRES 1/8: none of its steps sits on an off-beat 8th. On a 1/32 track only the steps on the off-beats move. A swung step never passes the next step: at most they meet, and both play.
- **GLOBAL SWG** (GLOBAL 1/7) swings the 16th off-beats of every track. On a step the track's SWG also moves, the two add (capped at 75 %).

SWRES is a track parameter (like SHIFT): it stays across variations and song rows, is saved in the project, and TOOLS CLR ALL resets it.

The track's **SRC** (STEP: its own steps, or **G-KCK**, **G-SNR**, **G-HAT** to follow a Grids channel, so its own steps are not played) is on INSERT 5/8, KNOB 4 (the FX button).

PATTERN edits are blocked while a song plays (`STOP TO EDIT`). TRACKS' LEN knob is the same length.

## MOTION: recorded knob turns

MOTION records knob turns per step while a track is armed and playing, and plays them back with the pattern.

| Knob | Label | Behaviour |
| --- | --- | --- |
| **KNOB 1** | PLAY | right: ON, left: OFF |
| **KNOB 2** | MOTION | the recorded event count (read-only) |
| **KNOB 3** | LOCKS | the parameter-lock count (read-only) |
| **KNOB 4** | CLEAR | a right turn asks `CLEAR MOTION T<n>?`; [[OCT+]] confirms. Clears motion only, not locks |

Up to **1024 events** per project are shared by all tracks and by parameter locks (`MOTION FULL`, `LOCKS FULL`). The graph shows the track's steps with event marks: solid when PLAY is on, dithered when off. Fader and knob moves from the SMC-Mixer and MIDI LEARN are recorded as motion only where stated in their sections. LFO RATE, MORPH and DEPTH knobs are recordable; SRC and DEST are not.

![MOTION 4/5: PLAY ON, two recorded events, no locks](img/04-motion.png)

## SONG: chaining projects

SONG chains up to **16 rows**. Each row plays one project slot a number of times.

| Knob | Label | Values |
| --- | --- | --- |
| **KNOB 1** | ROW | the row `n` (`n/count` in the breadcrumb), or `+` for the add-row position |
| **KNOB 2** | SLOT | A to D |
| **KNOB 3** | REPS | x1 to x16 |
| **KNOB 4** | LOOP | OFF, ON |

- Turn [[KNOB 2]] or [[KNOB 3]] on the `+` row to add a row.
- Hold [[REC]] on a row: `DELETE ROW n?`; on the `+` row: `CLEAR SONG?` ([[OCT+]] yes).
- [[PLAY]] on SONG plays the song. A row ends when its longest track has played its repeats. Each row plays its slot's variation 1 and its own project's locks.
- Messages: `ADD A SONG ROW`, `PATTERN A EMPTY`, `STOP FIRST`, `STOP TO EDIT` (an edit during a song), `STOP SONG TO CUE`.

![SONG 5/5: two rows, the second selected, and the + row](img/04-song.png)

## SHIFT: the whole track early or late

SHIFT (-50 to +50, default 0) moves every step of the selected track by that many hundredths of a step, on top of each step's own NUDGE (the sum is clamped to -50..+50). It is a track parameter, not part of a pattern: it stays across variations and song rows and is saved in the project. Two pages edit the same value, so they move together: PATTERN (LEN DIV SWG SHIFT, KNOB 4) and INSERT 5/8 (MIX SRR SHIFT SRC, KNOB 3).

- Live recording with QUANT OFF takes SHIFT off the recorded NUDGE: a hit you play lands as a step whose NUDGE plus SHIFT plays back where you played it. With QUANT on, the hit snaps to the track's shifted grid (NUDGE 0, so it plays at the grid plus SHIFT).
- It has no effect on a track whose SRC is a Grids lane. INIT SOUND leaves it; TOOLS CLR ALL resets it with LEN, DIV, SWG and SRC.

## Tempo, swing, clock

- **BPM** 40 to 240 (default 120): on TRACKS [[SELECT]] sets it (a `TEMPO` popup shows); on GLOBAL 1/7 [[KNOB 1]] sets it on any page.
- **SWG** (GLOBAL 1/7) is global swing, 50 to 75 % (50, straight) on the 16ths; see *Swing* above.
- When the clock is external, the tempo controls say `CLK USB`, `CLK TRS`, `CLK BLE` or `CLK LINK` instead.
- The four boxes on HOME above `PROJ` show the bar of a four-bar cycle.

## Live cue and variations

While a pattern plays you can queue the next project slot (A to D) or another variation, and it comes in exactly where the pattern ends (its longest track's), every track from its first step, in time.

- On HOME, TRACKS and the SEQ pages the first 8 top keys (F#3 to A#4) queue variations 1 to 8 of the playing slot: the playing one's key lit, a queued one blinking (not with KEYS on).
- **Hold SAVE** (0.4 s, or press a key with it) for the **cue map**: white keys 1 to 4 queue slots A to D; top keys queue variations 1 to 8 (lit: used, winking: playing, blinking: queued, breathing: unsaved edits). A slot key then a variation key queues both (`CUE>B3` on top). The same key again switches at the next step; the playing slot's key cancels; stopped, a cue switches at once; STOP drops a queued cue. Keys pressed with SAVE play no note, send no MIDI and record nothing.
- A **slot** switch brings the slot's sounds, steps, timing and locks; the tempo, swing, clock, MIDI, master effects, Grids, mutes and selected track stay. The old sounds fade out over the last 5 ms. A **variation** switch changes the steps and timing only; the sounds ring on.
- Each slot has **8 variations** (both versions): variation 1 is its own steps; 2 to 8 hold their own steps and timing and share the slot's sounds and locks. A variation never used before starts as a copy of the one playing. A slot comes back on the variation it played last. When a slot's variations are full: `VARIATIONS FULL`.
- Following an external clock (USB or TRS) the switch comes on the pulse that ends the pattern.

![SAVE held: the cue map, slot B queued (CUE B1 on top)](img/04-cue-map.png)

## NUDGE: a step early or late

On a step page hold a step and turn [[KNOB 3]] (NUDGE): -50 to +50, the hit moved by that many hundredths of a step (+50 is halfway to the next step, -50 halfway to the previous one, 0 on the step). It follows the track's division and swing (+25 is a quarter of the step as it plays).

- A late hit keeps its PROB, RATCH, VELO and locks (its ratchet hits spread over what is left of the step). An early hit plays in the step before, its locks from the hit to the end of its own step.
- A nudged step has a mark beside its box in the grid: on the left if early, on the right if late. A tap that turns a step off makes it plain again.
- NUDGE is part of the step: copied, saved and played everywhere (variations, live cue, song rows, slot COPY / PASTE). In a song an early first step does not reach into the row before. Step record writes NUDGE 0. All steps start at 0 and play exactly as before.

## QUANT: where live recording lands

GLOBAL 3/7 [[KNOB 4]] **QUANT** decides where a live-recorded hit goes (keys, MIDI notes and the SMC-Mixer; step record is not affected). It is a device setting, kept over power-off.

| QUANT | The hit goes to |
| --- | --- |
| **1/16** (default) | the nearest step |
| **1/8** | the nearest even step |
| **1/32** | the nearest half step (NUDGE 0 or +-50) |
| **OFF** | the nearest step, keeping how early or late you played as its NUDGE (up to +-50) |

## Step tools: hold SEQ

Hold [[SEQ]] (0.4 s, or press a key with it) for the **TOOLS** screen for the selected track. A quick SEQ tap still turns the SEQ pages, now on its release. The white keys are the bank's 16 steps, [[OCT-]] / [[OCT+]] the bank, and the top keys are the tools:

| Key | Tool |
| --- | --- |
| **F#3** COPY STEP | hold it and tap a step: it goes into the step buffer |
| **G#3** PASTE STEP | hold it and tap steps: the buffered step goes into each (`NO STEP COPIED` if empty) |
| **A#3** COPY PAGE | the bank's 16 steps into the clipboard |
| **C#4** REPLACE | the clipboard over the bank shown |
| **D#4** MERGE | only the clipboard's steps that are on |
| **F#4** FILL | the clipboard repeated over the whole pattern up to LEN |
| **G#4** COPY SEL | [[KNOB 1]] START, [[KNOB 2]] END (1 to 64); G#4 again copies |
| **A#4** PASTE SEL | then tap a step (`PICK A STEP`); hold A#4 to paste at several steps |
| **C#5** DUPLICATE | every track's pattern twice as long, up to 64 steps, the new half a copy (`DUPLICATED`) |
| **D#5** CLEAR | `CLEAR TRACK n?` ([[OCT+]] yes, [[OCT-]] no) |
| **F#5** CHOPS | on a track with a sample: lays the sample's chops across the pattern up to LEN, chop 1 first, each on the step nearest its place in the sample. It clears the steps and locks inside LEN first and has no undo (`EMPTY` if the track has no sample) |

![SEQ held: the step TOOLS screen](img/04-tools.png)

![TOOLS CHOPS on T3: the sample's 16 chops laid across the pattern](img/04-tools-chops.png)

A copied step keeps everything: its VELO, PROB, RATCH, note (or chop) and TIE, its NUDGE and its parameter locks. With the locks full a paste brings what fits and says `LOCKS FULL`. Other messages: `COPIED a-b`, `COPIED, LOCKS CUT`, `CLIPBOARD EMPTY`. Keys pressed with SEQ play nothing, send nothing and record nothing; [[PLAY]] works. While a song plays, pastes are refused (`STOP TO EDIT`), copies are fine. The clipboard is kept until power-off, across projects. Holding SEQ while switching on is still the safe start.
