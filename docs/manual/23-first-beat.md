# Appendix: Making your first boom bap beat on FM-1 with FMPC3000
<!--blurb: A boom bap beat built on project C's sounds, its patterns cleared, key by key, with the video: chops played in, ghost notes, swing, horns, effects, the mix and the duck, then a house project.-->

This appendix builds a whole beat on the FM-1, from the demo's project C with its patterns cleared to a finished 94 BPM boom bap pattern: the parts played in live, then a look at where C's effects, mix and duck are set, then played with the PERFORM effects, then on to a house project. The sounds are C's own throughout, so the finished beat is project C, note for note. The video shows every key press on the real firmware; the steps below are the same, in the same order.

!video[Making your first boom bap beat on FM-1 with FMPC3000: the whole build, 5:00](../assets/video/fmpc3000-first-beat.mp4)

## What you need

Four samples in SAMPLE1 to SAMPLE4 (see *Web editor*, Samples). The video uses:

| Sample | Name | What it is |
| --- | --- | --- |
| SAMPLE1 | BREAK | a drum break cut into 16 chops: chop 1 kick, 3 and 7 snares, 4 and 10 hats |
| SAMPLE2 | HORNS | one horn stab |
| SAMPLE3 | SFX | one sound effect, a bed under the beat |
| SAMPLE4 | SAMPLECH | a melodic loop cut into 16 chops |

With your own samples the chop numbers will differ: play the white keys on a PLAY CHOP track to hear which chop is which, and use those.

> A turn written as "KNOB 2 left 4" means four detents. Turn slowly: a fast turn accelerates and moves further.

## Before you start: project C, its patterns cleared

The video starts from project C of the demo with no notes in it: its sounds, effects, levels and duck stay as they are. Load C ([[SAVE]], [[KNOB 1]] SLOT **C**, [[KNOB 3]] LOAD right twice; see *Projects*), then turn [[SELECT]] right once for **TOOLS 2/3** and [[KNOB 3]] right twice (CLR*: `ALL PATTERNS CLEARED`). CLR* clears every track's steps and its LEN, SWG, SHIFT and SWRES; the beat below sets them again. The saved project C is not touched until you save over it.

![TRACKS after CLR*: project C's tracks, no notes](img/23-clean.png)

## 1. Tempo and a sample

1. Press [[HOME]] for TRACKS and turn [[SELECT]] to **94** BPM (C is there already; the video starts from 120).
2. Turn [[KNOB 1]] (TRACK) right to **T8**.
3. Hold [[EDIT]]: the SAMPLES list. The top keys **1** to **4** (F#3 G#3 A#3 C#4) put SAMPLE1 to SAMPLE4 on the track. Press top key **1**: T8 is on BREAK.
4. Press top key **1** again: CHOP EDIT shows the break as a waveform with its chops. Let go of EDIT; the page stays. The white keys **1** to **16** play the chops, each lit on the waveform: play **1**, **3** and **4**, its kick, snare and hat. Tap [[EDIT]] to leave.
5. Hold [[EDIT]] again, press top key **4** (T8 is back on SAMPLECH) and top key **4** again for its waveform. Let go of EDIT and play white keys **1**, **6**, **5** and **4**: the chops this beat is made of. Stay on this page.

## 2. Cut on the device (CHOP EDIT)

1. A white key picks a chop and plays it: press white key **2**.
2. [[KNOB 1]] START moves the chop's start, [[KNOB 2]] END its end. Turn KNOB 1 right 12 and KNOB 2 left 12, playing white key **2** after each: a shorter hit.
3. [[KNOB 3]] EQUAL cuts the whole sample into 1 to 16 even chops. Turn it left 8: **8**, and play white keys **1** to **4**.
4. [[SAVE]] would write the cuts. This beat keeps the cuts as they were: hold [[EDIT]] for a moment (`REVERTED`), play white key **1** (the chop played last is the track's current chop), then tap EDIT to leave CHOP EDIT.

## Recording live

From here on the parts are played in. On HOME (TRACKS or HOME 1/3) [[REC]] arms the selected track (`T8 REC ARMED`): the white keys **1** to **16** are its pads, the chops of a PLAY CHOP track, the pitches of a PLAY KEY track (up from C4). Press [[PLAY]] and play in time: each hit lands on the nearest 16th (QUANT, GLOBAL 3/7 [[KNOB 4]], 1/16 by default). Press [[REC]] again to stop recording; the take is kept and the beat plays on.

Once a part is in, its steps are edited on STEP 1/5 ([[SEQ]]): hold a step and turn the knobs (see *Sequencer*). In step entry and step edit [[KNOB 1]] changes the held step's chop (and plays it), so a chop played wrong can be put right there.

## 3. The chops, played in (T8)

Boom bap starts from the sample. T8 plays SAMPLE4's chops as a four-bar phrase: bars 1 to 3 play the same chops, bar 4 is a variation on other chops that turns the loop around.

1. T8 is selected (turn [[KNOB 1]] on TRACKS to **T8** if not). Press [[SEQ]] twice for PATTERN 2/5 and turn [[KNOB 1]] right to **LEN 64**: four bars.
2. Press [[HOME]] for TRACKS and [[REC]]: T8 is armed.
3. Press [[PLAY]] and play the four bars on the white keys from its first beat, bar 4 last (`.` is a 16th without a hit):

| Bar | Steps 1 to 16 |
| --- | --- |
| 1 to 3 | `1..6..5...4.4...` |
| 4 | `3..3..3...3.3..1` |

4. Press [[REC]]: the take is kept.

![TRACKS after the take: T8's four bars of chops](img/23-t8-take.png)

## 4. Kick with ghost notes (T1)

1. Turn [[ALGORITHM]] to **T1** (it plays the BREAK, chop 1 is the kick). Press [[REC]] and play white key **1** on steps **1, 4, 8, 11, 14, 16** (`1..1...1..1..1.1`). [[REC]] again.
2. Make three of them ghost notes, soft hits that only play sometimes. Press [[SEQ]] for STEP 1/5, hold the step, then turn:

| Step | VELO ([[KNOB 2]]) | NUDGE ([[KNOB 3]]) | PROB ([[KNOB 4]]) |
| --- | --- | --- | --- |
| 4 | left 4: **64** | | left 8: **60 %** |
| 11 | left 6: **48** | | left 6: **70 %** |
| 16 | left 5: **56** | right 1: **+1** | right 10: **4/4** (the 4th loop of every 4) |

![Step 4 held: VELO 64, PROB 60 %](img/23-kick-ghost.png)

## 5. Snare on 2 and 4 (T2)

1. Turn [[ALGORITHM]] to **T2**: it plays the BREAK.
2. [[HOME]], [[REC]], and play white key **3** (the snare) on steps **5** and **13**, and once more on step **16** (`....3.......3..3`). [[REC]] again.
3. Step 16 becomes a different snare, soft and late. [[SEQ]] for STEP 1/5, hold step **16**: [[KNOB 1]] right 4 (chop **7**), [[KNOB 2]] left 5 (VELO **56**), [[KNOB 3]] right 1 (NUDGE **+1**), [[KNOB 4]] left 14 (PROB **30 %**).

![Step 16 held: chop 7, VELO 56, NUDGE +1, PROB 30 %](img/23-snare.png)

## 6. Hats, laid back (T4)

1. Turn [[ALGORITHM]] to **T4**, on the BREAK as well.
2. [[HOME]], [[REC]]: play chop **4** and chop **10** on the 8ths, `4.4.4.A.4.A.4.A.` (A is white key 10). [[REC]] again.
3. Press [[SEQ]] for PATTERN 2/5 (turn [[SELECT]] if it opens on another page) and turn [[KNOB 4]] right 2: **SHIFT +2**. The whole track plays a little late.

![PATTERN 2/5 on T4: SHIFT 2](img/23-hats-shift.png)

## 7. The MPC swing

Still on PATTERN 2/5, [[KNOB 3]] is the track's **SWG**. One detent is 1 %. In each pair of steps the second moves late, as on the MPC3000 (see *Sequencer*).

| Track | SWG ([[KNOB 3]]) | Also |
| --- | --- | --- |
| T4 | right 8: **58 %** | |
| T1 | right 8: **58 %** | |
| T3 | right 8: **58 %** | (played in at 9) |
| T2 | right 12: **62 %** | [[KNOB 4]] left 1: SHIFT **-1** |

Turn [[ALGORITHM]] for each track. Then turn [[SELECT]] right once for PATTERN 3/5: on T4 [[KNOB 1]] SWRES right 1, **1/8**, so the hats swing on the 8ths.

Then press [[PLAY]] twice, STOP and PLAY: every track starts again from step 1 with its swing. A SWG or SWRES change while the beat plays can leave that track a little off the others' grid until the next PLAY.

![PATTERN 2/5 on T2: SWG 62 %, SHIFT -1](img/23-swing.png)

## 8. A horn stab and its echo (T6)

1. Turn [[ALGORITHM]] to **T6** and press [[EDIT]]: SOUND 1/5 shows **HORNS** on PLAY **KEY** (the white keys play the sample's pitch, not chops; [[KNOB 3]] sets it).
2. Turn [[SELECT]] right 4 for SOUND 5/5: ATK **10**, SUS **100**, REL **0**, so the stab is held and cut clean.
3. [[SEQ]], PATTERN 2/5: [[KNOB 1]] right 16, **LEN 32**.
4. [[HOME]], [[REC]]: white key **1** on step 1, then on steps 27, 29 and 31 (the 11th, 13th and 15th 16th of bar 2). [[REC]] again.
5. [[SEQ]], STEP 1/5, [[OCT+]] for bank 2 (steps 17 to 32): give steps 27, 29 and 31 (keys 11, 13, 15) a fading VELO: hold each and turn [[KNOB 2]] left 2 (**80**), left 6 (**48**) and left 9 (**24**). [[OCT-]] back to bank 1.

![SOUND 1/5 on T6: SAMPLE2, PLAY KEY](img/23-horns.png)

## 9. A bed of noise (T3)

T3 plays SFX, with a little reverb.

1. Turn [[ALGORITHM]] to **T3**. On PATTERN 2/5: [[KNOB 1]] right 16, **LEN 32** (its SWG is set already).
2. [[HOME]], [[REC]]: white key **1** once, on the first beat of the two bars. [[REC]] again.

## 10. Effects, track by track

Project C has its effects set. Press [[FX]] for FILTER 1/8 (see *Effects*) and turn [[ALGORITHM]] to each track to see them; turn a knob to change one.

| Track | Page | Set |
| --- | --- | --- |
| T1 | FILTER 1/8 | TYPE **LP**, CUT **1.9 kHz**, RESO **14** |
| T4 | FILTER 1/8 | TYPE **HP**, CUT **251 Hz**, RESO **9**, ENV **6** |
| T6 | FILTER 1/8 | TYPE **LP**, CUT **1.8 kHz**, RESO **50** |
| T6 | FX 3/8 ([[SELECT]] right 2) | DST **5**, DLY **35**, REV **60** |
| T6 | INSERT 4/8 | TYPE **SOFT** |
| T3 | FX 3/8 | REV **15** |

## 11. The mix and the duck

1. Press [[HOME]] for TRACKS: [[KNOB 1]] picks the track, [[KNOB 2]] is its LEVEL. C has T1, T4 and T8 at **-2.0** dB, T2 at **-3.0**, T3 at **+6.0**, T6 at **-8.0**.
2. Press [[HOME]] again for HOME 1/3 and turn [[SELECT]] right once: COMP 2/3, the compressor on the whole beat. SRC is **T1**: the kick drives it. THRSH **-22**, REL **122**.
3. The white keys mark the tracks it ducks: **4** to **8** are on. Under each kick T4 to T8 dip, and the beat breathes. A white key here turns a track's duck on or off.

![COMP 2/3: SRC T1, T4 to T8 ducked](img/23-duck.png)

4. [[SELECT]] right once for COMP 3/3: ATK **1.1**.
5. T8's chops start a little softer: on T8, [[EDIT]] SOUND 5/5 has ATK **5**.

That is the whole beat: project C, note for note.

## 12. The FX, in time

Hold [[FX]] for PERFORM (see *Playing and recording*, PERFORM). Each key plays its effect while it is held; play them on the beat and let go on the next downbeat:

1. Top key **G#4** (`GATE`) on beat 3.
2. Top key **C#5** (`FLNGR`) on beat 3 of the next bar.
3. White key **B4** (`T.RVB`, the reverb throw) on beat 4: its tail rings over the downbeat.
4. Top key **G#3** (`R1/16`, a 1/16 repeat) on beats 3 and 4.

![FX held: the PERFORM keys](img/23-perform.png)

Save your beat: [[SAVE]], [[KNOB 1]] to a free SLOT, [[KNOB 4]] right twice (SAVE). See *Projects*.

## 13. Next project: house

The video ends on project A, which uses the same four samples as a four-on-the-floor house beat. Hold [[SAVE]] and press white key **1**: slot A comes in where the 4 bars end, at your tempo (a slot switch keeps it). On TRACKS turn [[SELECT]] up to **114** BPM.

## 14. Parameter locks on this beat (0.1.1)

On your beat (project C, note for note; or hold [[SAVE]] and press white key **3** for the saved C), give single steps their own sound. Press [[SEQ]] for STEP 1/5, pick the track with [[ALGORITHM]], hold a step and press [[OCT+]] for its page 2; press [[OCT+]] again for page 3 and once more for page 1 (see *Sequencer*, STEP). A locked value is shown inverted, and the other steps keep the knob's own value. Lock while the beat plays and listen as each step comes round.

| Track, step | Page | Knob | Value | What you hear |
| --- | --- | --- | --- | --- |
| T2, step 13 | 2 | [[KNOB 2]] TUNE | **+7** | the snare on 4 tuned up |
| T2, step 5 | 2 | [[KNOB 3]] DECAY | about **34** | the snare on 2 cut short |
| T4, step 15 | 3 | [[KNOB 1]] RATC | **3** | the hat rolls three times |
| T4, step 15 | 3 | [[KNOB 2]] PAN | about **+90 %** | .. moves right |
| T4, step 15 | 3 | [[KNOB 4]] REV | about **69 %** | .. and rolls into the reverb |
| T2, step 13 | 3 | [[KNOB 4]] REV | about **60 %** | one snare throws its reverb |
| T6, step 4 | 2 | [[KNOB 2]] TUNE, [[KNOB 1]] CUT | **+3**, **1.4** kHz | a new horn stab, up 3, a little darker |
| T6, step 11 | 2 | [[KNOB 2]] TUNE, [[KNOB 1]] CUT | **-2**, **2.6** kHz | another, down 2, brighter |
| T6, step 1 | 2 | [[KNOB 4]] DRIV | about **61 %** | the first stab driven, to the end of its note |

The horn steps 4 and 11 are off: holding an off step and turning a lock turns it on, so the one stab becomes a riff. DRIV is the track's distortion (DST); a locked CUT or DRIV lasts the whole note, so the driven stab rings out driven. To take a step's locks away, hold it and tap [[OCT-]] (the page's locks) or hold [[OCT-]] 0.6 s (all of them).
