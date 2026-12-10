# Appendix: Making your first boom bap beat on FM-1 with FMPC3000
<!--blurb: A boom bap beat built from an empty kit, key by key, with the video: chops, ghost notes, swing, horns and the FX, then a house project.-->

This appendix builds a whole beat on the FM-1, from an empty kit to a finished 94 BPM boom bap pattern, played with the PERFORM effects, then on to a house project. The video shows every key press on the real firmware; the steps below are the same, in the same order.

!video[Making your first boom bap beat on FM-1 with FMPC3000: the whole build, 3:54](../assets/video/fmpc3000-first-beat.mp4)

## What you need

Four samples in SAMPLE1 to SAMPLE4 (see *Web editor*, Samples). The video uses:

| Sample | Name | What it is |
| --- | --- | --- |
| SAMPLE1 | BREAK | a drum break cut into 16 chops: chop 1 kick, 3 and 7 snares, 4 and 10 hats |
| SAMPLE2 | HORNS | one horn stab |
| SAMPLE3 | SFX | one sound effect (not used in this beat) |
| SAMPLE4 | SAMPLECH | a melodic loop cut into 16 chops |

With your own samples the chop numbers will differ: play the white keys on a PLAY CHOP track to hear which chop is which, and use those.

> A turn written as "KNOB 2 left 4" means four detents. Turn slowly: a fast turn accelerates and moves further.

## Before you start: an empty slot

The video starts from an empty kit. To get one, press [[SAVE]], turn [[SELECT]] right once for **TOOLS 2/3**, turn [[KNOB 4]] right twice (INIT*: `ALL INIT`; T1 to T4 play SAMPLE1 to SAMPLE4, T5 to T8 SAMPLE4; saved projects are not touched), then [[KNOB 3]] right twice (CLR*: `ALL PATTERNS CLEARED`).

![TRACKS after INIT* and CLR*: eight empty tracks](img/23-clean.png)

## 1. Tempo and a sample

1. Press [[HOME]] for TRACKS and turn [[SELECT]] left to **94** BPM.
2. Turn [[KNOB 1]] (TRACK) right to **T8**.
3. Hold [[EDIT]]: the SAMPLES list. Keep holding it.
4. The top keys **1** to **4** (F#3 G#3 A#3 C#4) put SAMPLE1 to SAMPLE4 on the track; the white keys **1** to **16** play its chops. Press top key **1**: T8 is on BREAK. Play white keys **1**, **3** and **4**: its kick, snare and hat.
5. Press top key **4**: T8 is back on SAMPLECH. Play white keys **6**, **5**, **4** and **1**: the chops this beat is made of. The chop played last is the track's current chop.

## 2. Cut on the device (CHOP EDIT)

1. Still holding [[EDIT]], press top key **4** again: CHOP EDIT for SAMPLECH. Let go of EDIT; the page stays.
2. A white key picks a chop and plays it. Press white keys **2**, **3**, **2**.
3. [[KNOB 1]] START moves the chop's start, [[KNOB 2]] END its end. Turn KNOB 1 right 12 and KNOB 2 left 12, playing white key **2** after each: a shorter hit.
4. [[KNOB 3]] EQUAL cuts the whole sample into 1 to 16 even chops. Turn it left 8: **8**, and play white keys **1** to **4**.
5. [[SAVE]] would write the cuts. This beat keeps the cuts as they were: hold [[EDIT]] for a moment (`REVERTED`), play white key **1** (chop 1 is now the current chop), then tap EDIT to leave CHOP EDIT.

## 3. The chops come first (T8)

Boom bap starts from the sample. T8 plays SAMPLE4's chops as a four-bar phrase: bars 1 to 3 play the same chops, bar 4 is a variation on other chops that turns the loop around. So bar 1 is entered by hand, copied into all four bars, and then only bar 4 is changed.

1. Press [[SEQ]] for STEP 1/5. T8 is selected (turn [[ALGORITHM]] to **T8** if not).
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

4. Hold [[SEQ]] for TOOLS. Still holding it, press the top key **A#3** (COPY PAGE), then **F#4** (FILL): bar 1 now fills all four bars. Let go of SEQ.

![STEP TOOLS: COPY PAGE, then FILL over LEN 64](img/23-t8-tools.png)

5. The variation: press [[OCT+]] three times. The step keys now show page 4 of 4, bar 4 (steps 49 to 64; `BANK 4/4`). Hold steps 1, 4, 7, 11 and 13 in turn and turn [[KNOB 1]] to chop **3** on each; hold step 16 and turn it to chop **1**. Press [[OCT-]] three times to go back to bank 1.
6. Press [[PLAY]]. Everything from here on can be done while it plays.

![Bank 4 of T8: chop 3 five times, then chop 1](img/23-t8-bar4.png)

## 4. Kick with ghost notes (T1)

1. Turn [[ALGORITHM]] to **T1** (it plays the BREAK, chop 1 is the kick). Tap steps **1, 4, 8, 11, 14, 16**.
2. Make three of them ghost notes, soft hits that only play sometimes. Hold the step, then turn:

| Step | VELO ([[KNOB 2]]) | NUDGE ([[KNOB 3]]) | PROB ([[KNOB 4]]) |
| --- | --- | --- | --- |
| 4 | left 4: **64** | | left 8: **60 %** |
| 11 | left 6: **48** | | left 6: **70 %** |
| 16 | left 5: **56** | right 1: **+1** | right 10: **4/4** (the 4th loop of every 4) |

![Step 4 held: VELO 64, PROB 60 %](img/23-kick-ghost.png)

## 5. Snare on 2 and 4 (T2)

1. Turn [[ALGORITHM]] to **T2**. Press [[EDIT]] (SOUND 1/5) and turn [[KNOB 1]] left once: **SAMPLE1**. Press [[SEQ]] to come back to STEP.
2. Hold step **5** and turn [[KNOB 1]] right 2: chop **3**. Tap step **13**.
3. Hold step **16**: [[KNOB 1]] right 4 (chop **7**), [[KNOB 2]] left 5 (VELO **56**), [[KNOB 3]] right 1 (NUDGE **+1**), [[KNOB 4]] left 14 (PROB **30 %**).

![Step 16 held: chop 7, VELO 56, NUDGE +1, PROB 30 %](img/23-snare.png)

## 6. Hats, laid back (T4)

1. Turn [[ALGORITHM]] to **T4**. [[EDIT]], [[KNOB 1]] left 3: **SAMPLE1**. [[SEQ]] back to STEP.
2. Put chop **4** on steps 1, 3, 5, 9 and 13, and chop **10** on steps 7, 11 and 15: hold step 1 and turn [[KNOB 1]] to 4, tap 3 and 5, hold 7 and turn to 10, and so on, turning only where the chop changes.
3. Press [[SEQ]] for PATTERN 2/5 and turn [[KNOB 4]] right 2: **SHIFT +2**. The whole track plays a little late.

![PATTERN 2/5 on T4: SHIFT 2](img/23-hats-shift.png)

## 7. The MPC swing

Still on PATTERN 2/5, [[KNOB 3]] is the track's **SWG**. One detent is 1 %. In each pair of steps the second moves late, as on the MPC3000 (see *Sequencer*).

| Track | SWG ([[KNOB 3]]) | Also |
| --- | --- | --- |
| T4 | right 8: **58 %** | |
| T1 | right 8: **58 %** | |
| T2 | right 12: **62 %** | [[KNOB 4]] left 1: SHIFT **-1** |

Turn [[ALGORITHM]] for each track. Then press [[SEQ]] four times to come round to STEP.

![PATTERN 2/5 on T2: SWG 62 %, SHIFT -1](img/23-swing.png)

## 8. A horn stab and its echo (T6)

1. Turn [[ALGORITHM]] to **T6**. [[EDIT]]: [[KNOB 1]] left 2 (**SAMPLE2**) and [[KNOB 3]] left 1 (PLAY **KEY**: the white keys and the steps play the sample's pitch, not chops).
2. [[SEQ]] twice for PATTERN 2/5: [[KNOB 1]] right 16, **LEN 32**. Back to STEP.
3. Tap step **1**. Press [[OCT+]] for bank 2 (steps 17 to 32) and give steps 27, 29 and 31 (keys 11, 13, 15) a fading VELO: hold each and turn [[KNOB 2]] left 2 (**80**), left 6 (**48**) and left 9 (**24**). [[OCT-]] back to bank 1.

![SOUND 1/5 on T6: SAMPLE2, PLAY KEY](img/23-horns.png)

That is the whole beat.

## 9. The FX, in time

Hold [[FX]] for PERFORM (see *Playing and recording*, PERFORM). Each key plays its effect while it is held; play them on the beat and let go on the next downbeat:

1. Top key **G#4** (`GATE`) on beat 3.
2. Top key **C#5** (`FLNGR`) on beat 3 of the next bar.
3. White key **B4** (`T.RVB`, the reverb throw) on beat 4: its tail rings over the downbeat.
4. Top key **G#3** (`R1/16`, a 1/16 repeat) on beats 3 and 4.

![FX held: the PERFORM keys](img/23-perform.png)

Save your beat: [[SAVE]], [[KNOB 1]] to a free SLOT, [[KNOB 4]] right twice (SAVE). See *Projects*.

## 10. Next project: house

The video ends on project A, which uses the same four samples as a four-on-the-floor house beat. Hold [[SAVE]] and press white key **1**: slot A comes in where the 4 bars end, at your tempo (a slot switch keeps it). On TRACKS turn [[SELECT]] up to **114** BPM.
