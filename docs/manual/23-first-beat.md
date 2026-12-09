# Appendix: Making your first boom bap beat on FM-1
<!--blurb: A boom bap beat built from an empty kit, key by key, with the video: chops, ghost notes, swing, horns, a variation and the FX.-->

This appendix builds a whole beat on the FM-1, from an empty kit to a finished 94 BPM boom bap pattern with a second variation. The video shows every key press on the real firmware; the steps below are the same, in the same order.

!video[Making your first boom bap beat on FM-1 with FMPC3000: the whole build, 4:55](../assets/video/fmpc3000-first-beat.mp4)

## What you need

Four samples in SAMPLE1 to SAMPLE4 (see *Web editor*, Samples). The video uses:

| Sample | Name | What it is |
| --- | --- | --- |
| SAMPLE1 | BREAK | a drum break cut into 16 chops: chop 1 kick, 3 and 7 snares, 4 and 10 hats |
| SAMPLE2 | HORNS | one horn stab |
| SAMPLE3 | SFX | one sound effect |
| SAMPLE4 | SAMPLECH | a melodic loop cut into 16 chops |

With your own samples the chop numbers will differ: play the white keys on a PLAY CHOP track to hear which chop is which, and use those.

> A turn written as "KNOB 2 left 4" means four detents. Turn slowly: a fast turn accelerates and moves further.

## 1. A clean start

1. Press [[SAVE]], then turn [[SELECT]] right once: **TOOLS 2/3**.
2. Turn [[KNOB 4]] right twice (INIT*): `ALL INIT`. The kit is back to power-on: T1 to T4 play SAMPLE1 to SAMPLE4, T5 to T8 SAMPLE4. Saved projects are not touched.
3. Turn [[KNOB 3]] right twice (CLR*): `ALL PATTERNS CLEARED`.
4. Press [[HOME]] for TRACKS and turn [[SELECT]] left to **94** BPM.

![TRACKS after INIT* and CLR*: eight empty tracks](img/23-clean.png)

## 2. The chops come first (T8)

Boom bap starts from the sample. T8 plays SAMPLE4's chops as a four-bar phrase: bars 1 to 3 play the same chops, bar 4 is a variation on other chops that turns the loop around. So bar 1 is entered by hand, copied into all four bars, and then only bar 4 is changed.

1. Press [[SEQ]] for STEP 1/5 and turn [[ALGORITHM]] to **T8**.
2. Press [[SEQ]] again for PATTERN 2/5 and turn [[KNOB 1]] right to **LEN 64**. Press [[SEQ]] three more times to come round to STEP 1/5.
3. Enter bar 1. A new step takes the chop played last; holding a step and turning [[KNOB 1]] changes its chop (and plays it):

| Step | Do | Chop |
| --- | --- | --- |
| 1 | tap | 1 |
| 4 | hold, [[KNOB 1]] right 5 | 6 |
| 7 | hold, [[KNOB 1]] left 1 | 5 |
| 11 | hold, [[KNOB 1]] left 1 | 4 |
| 13 | tap | 4 |

![Bar 1 of T8: chops 1, 6, 5, 4, 4](img/23-t8-chops.png)

4. Hold [[SEQ]] for TOOLS. Still holding it, press the black key **A#3** (COPY PAGE), then **F#4** (FILL): bar 1 now fills all four bars. Let go of SEQ.

![STEP TOOLS: COPY PAGE, then FILL over LEN 64](img/23-t8-tools.png)

5. The variation: press [[OCT+]] three times. The step keys now show page 4 of 4, bar 4 (steps 49 to 64; `BANK 4/4`). Hold steps 1, 4, 7, 11 and 13 in turn and turn [[KNOB 1]] to chop **3** on each; hold step 16 and turn it to chop **1**. Press [[OCT-]] three times to go back to bank 1.
6. Press [[PLAY]]. Everything from here on can be done while it plays.

![Bank 4 of T8: chop 3 five times, then chop 1](img/23-t8-bar4.png)

## 3. Kick with ghost notes (T1)

1. Turn [[ALGORITHM]] to **T1** (it plays the BREAK, chop 1 is the kick). Tap steps **1, 4, 8, 11, 14, 16**.
2. Make three of them ghost notes, soft hits that only play sometimes. Hold the step, then turn:

| Step | VELO ([[KNOB 2]]) | NUDGE ([[KNOB 3]]) | PROB ([[KNOB 4]]) |
| --- | --- | --- | --- |
| 4 | left 4: **64** | | left 8: **60 %** |
| 11 | left 6: **48** | | left 6: **70 %** |
| 16 | left 5: **56** | right 1: **+1** | right 10: **4/4** (the 4th loop of every 4) |

![Step 4 held: VELO 64, PROB 60 %](img/23-kick-ghost.png)

## 4. Snare on 2 and 4 (T2)

1. Turn [[ALGORITHM]] to **T2**. Press [[EDIT]] (SOUND 1/5) and turn [[KNOB 1]] left once: **SAMPLE1**. Press [[SEQ]] to come back to STEP.
2. Hold step **5** and turn [[KNOB 1]] right 2: chop **3**. Tap step **13**.
3. Hold step **16**: [[KNOB 1]] right 4 (chop **7**), [[KNOB 2]] left 5 (VELO **56**), [[KNOB 3]] right 1 (NUDGE **+1**), [[KNOB 4]] left 14 (PROB **30 %**).

![Step 16 held: chop 7, VELO 56, NUDGE +1, PROB 30 %](img/23-snare.png)

## 5. Hats, laid back (T4)

1. Turn [[ALGORITHM]] to **T4**. [[EDIT]], [[KNOB 1]] left 3: **SAMPLE1**. [[SEQ]] back to STEP.
2. Put chop **4** on steps 1, 3, 5, 9 and 13, and chop **10** on steps 7, 11 and 15: hold step 1 and turn [[KNOB 1]] to 4, tap 3 and 5, hold 7 and turn to 10, and so on, turning only where the chop changes.
3. Press [[SEQ]] for PATTERN 2/5 and turn [[KNOB 4]] right 2: **SHIFT +2**. The whole track plays a little late.

![PATTERN 2/5 on T4: SHIFT 2](img/23-hats-shift.png)

## 6. The MPC swing

Still on PATTERN 2/5, [[KNOB 3]] is the track's **SWG**. One detent is 1 %. In each pair of steps the second moves late, as on the MPC3000 (see *Sequencer*).

| Track | SWG ([[KNOB 3]]) | Also |
| --- | --- | --- |
| T4 | right 8: **58 %** | |
| T1 | right 8: **58 %** | |
| T2 | right 12: **62 %** | [[KNOB 4]] left 1: SHIFT **-1** |
| T3 | right 8: **58 %** | |

Turn [[ALGORITHM]] for each track. Then press [[SEQ]] four times to come round to STEP.

![PATTERN 2/5 on T2: SWG 62 %, SHIFT -1](img/23-swing.png)

## 7. A horn stab and its echo (T6)

1. Turn [[ALGORITHM]] to **T6**. [[EDIT]]: [[KNOB 1]] left 2 (**SAMPLE2**) and [[KNOB 3]] left 1 (PLAY **KEY**: the white keys and the steps play the sample's pitch, not chops).
2. [[SEQ]] twice for PATTERN 2/5: [[KNOB 1]] right 16, **LEN 32**. Back to STEP.
3. Tap step **1**. Press [[OCT+]] for bank 2 (steps 17 to 32) and give steps 27, 29 and 31 (keys 11, 13, 15) a fading VELO: hold each and turn [[KNOB 2]] left 2 (**80**), left 6 (**48**) and left 9 (**24**). [[OCT-]] back to bank 1.

![SOUND 1/5 on T6: SAMPLE2, PLAY KEY](img/23-horns.png)

## 8. Effects every two bars, and the mix (T3)

1. Turn [[ALGORITHM]] to **T3** (SAMPLE3 already). PATTERN 2/5: **LEN 32**. Back to STEP and tap step **1**.
2. Press [[HOME]] for TRACKS. [[KNOB 1]] picks the track, [[KNOB 2]] its LEVEL:

| Track | [[KNOB 2]] |
| --- | --- |
| T1 kick | right 4 |
| T2 snare | right 2 |
| T3 effect | right 20 |
| T4 hats | right 4 |
| T6 horns | left 8 |
| T8 chops | right 4 |

![TRACKS: the whole beat and the levels](img/23-mix.png)

That is variation 1, the main beat.

## 9. Variation 4 and the FX

1. On TRACKS press black key **4** (C#4): variation 4 is queued (its key blinks) and comes in, as a copy of the one playing, when the 4-bar loop comes round. Wait for its key to stay lit: edits made before that still change variation 1.
2. [[SEQ]], [[ALGORITHM]] to **T1**. Tap steps 4, 8, 11, 14 and 16 (off) and 5, 9 and 13 (on): four on the floor.
3. [[ALGORITHM]] to **T5**, [[EDIT]], [[KNOB 1]] left 3 (**SAMPLE1**), [[SEQ]]. Enter a percussion line: chop 1 on steps 1, 9 and 11, chop 16 on step 2, chop 12 on steps 4, 6, 8, 10, 12, 14 and 16.
4. Hold [[FX]] for PERFORM and play the effects in time (see *Playing and recording*, PERFORM): black key **G#4** (`GATE`) on beat 3, let go on the next downbeat; **C#5** (`FLNGR`) the same in the next bar; then the throws on beat 4, their tails ringing over the downbeat: white key **B4** (`T.RVB`, the reverb throw) and **C5** (`T.DLY`, the delay throw).

![Variation 4, T5's percussion](img/23-var4.png)

![FX held: the PERFORM keys](img/23-perform.png)

## 10. Play it, save it

- On HOME, TRACKS or a SEQ page, black key **1** queues variation 1 and black key **4** variation 4; each starts when the playing one comes round.
- Save: [[SAVE]], [[KNOB 1]] to a free SLOT, [[KNOB 4]] right twice (SAVE). See *Projects*.

## Bonus: the same kit as house

The video ends on project A, which uses the same four samples as a four-on-the-floor house beat. Save your beat first, then hold [[SAVE]] and press white key **1**: slot A comes in where the 4 bars end, at your tempo (a slot switch keeps it). On TRACKS turn [[SELECT]] up to **120** BPM.
