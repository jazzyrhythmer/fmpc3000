# Workflows
<!--blurb: Step-by-step recipes: load and chop samples, build a beat from chops, shape each step, record, swing, lock, arrange, perform, save.-->

## Before you start

These recipes take you from an empty FM-1 to a finished, saved project. Each one lists what you need, the steps in order, and ends with **On the panel**, the whole recipe on one line. They follow the order you would work in; skip the ones you already know.

| # | Workflow | You will use |
| --- | --- | --- |
| 1 | Load your samples | the web editor |
| 2 | Chop a sample on the FM-1 | CHOP EDIT |
| 3 | Play your chops on the pads | EDIT, PRESETS, the white keys |
| 4 | Build a beat from chops | SEQ, the steps |
| 5 | Replay a chopped loop in order | SEQ held, TOOLS CHOPS |
| 6 | Shape each step: chop, velocity, timing, chance, ratchet | a held step and the four knobs |
| 7 | Record live from the pads | REC, PLAY |
| 8 | Swing it | PATTERN, SWG, SWRES |
| 9 | Shape a track's sound | EDIT's pages |
| 10 | Lock a knob on one step | ENV |
| 11 | Variations, fills and a song | the cue keys, SONG |
| 12 | Mix and perform | TRACKS, GLO held, FX held |
| 13 | Save, name and back up | SAVE, the web editor |

> **The tracks are silent until a sample is loaded.** FMPC3000 has no built-in sounds. Start with workflow 1, or try the web simulator, which starts with demo projects.

## 1. Load your samples

The four samples, SAMPLE1 to SAMPLE4, are loaded from a computer with the web editor. Each holds one sound or up to 16 chops. Plan by length: at the default 22 kHz, SAMPLE1 holds about 4.0 s, SAMPLE2 4.4 s, SAMPLE3 1.4 s and SAMPLE4 6.3 s. Put a long loop in SAMPLE4, one-shots in SAMPLE3.

1. Connect the FM-1 by USB, open the web editor in Chrome or Edge and click **Connect**. Allow MIDI **with SysEx**.
2. Stop the FM-1 ([[PLAY]]): samples are only written while it is stopped.
3. Open the **Samples** tab. Each SAMPLE has a card.
4. **One sound per chop:** on a card click **Add a sound...**, choose a WAV, drag **Start** and **End** to trim, tick **Normalize** if you like, leave **Quality** on *Best that fits*, **Preview**, then **Add**. Repeat to add the next chop (up to 16).
5. **A loop cut into chops:** click **Chop a sound...** instead and choose how to cut: **Auto** (finds the hits; *Sensitivity* sets how many), **Beats** (every 1/4, 1/8 or 1/16 at a tempo you type or *Detect*) or **Equal** (a number of equal slices). Click to add a cut, drag to move, double-click to remove. Each slice becomes a chop.
6. The FM-1 shows `UPLOAD SAMPLE1` while it writes. When the card shows the chops, the sample is on the FM-1.

On the FM-1, hold [[EDIT]]: the **SAMPLES** list shows the four samples with their chops and length.

**On the panel:** editor, Connect, Samples, *Add a sound...* or *Chop a sound...*, stopped.

## 2. Chop a sample on the FM-1

CHOP EDIT moves a sample's cuts on the device, without a computer.

1. Turn [[ALGORITHM]] to a track that plays the sample (or turn [[PRESETS]] to give the track that sample).
2. Hold [[EDIT]] for the SAMPLES list. Keep holding and press the white key (1 to 4) of the sample the track plays: CHOP EDIT opens (`3 DRUMS  CHOP 01/08`). (A key of another sample first gives the track that sample; press it again to open CHOP EDIT.) You can let go of EDIT.
3. **Equal chops:** turn [[KNOB 3]] (EQUAL) to cut the whole sample into 1 to 16 equal chops.
4. **Pick a chop:** press a black key (chops 1 to 11) or turn [[SELECT]]; the chop plays on the selected track. [[KNOB 4]] LOOP ON repeats it while you adjust.
5. **Move its cuts:** [[KNOB 1]] (START) moves the cut before the chop, [[KNOB 2]] (END) the cut after it. The next chop's start moves with it.
6. **Keep it:** stop the transport, then tap [[SAVE]]: `CHOPS WRITTEN`. To undo everything since the last save, hold [[EDIT]] 0.6 s (`REVERTED`).
7. Tap [[EDIT]] to leave.

CHOP EDIT is also the last EDIT page: from SOUND 5/5, press [[EDIT]] again or turn [[SELECT]] on.

**On the panel:** hold EDIT, sample key, same key again, KNOB 3 EQUAL or black key + KNOB 1 / 2, SAVE.

## 3. Play your chops on the pads

On every page that is not a step page, the 16 white keys are the selected track's **pads**.

1. Turn [[ALGORITHM]] to choose the track; turn [[PRESETS]] to choose its sample (a popup: `2 BASS  8 CHOPS`).
2. Press [[EDIT]] (or [[HOME]]). Play the white keys: key 1 plays chop 1, key 2 chop 2, up to 16. Keys past the sample's chops are silent.
3. On SOUND 1/5 (the SAMPLE page), check that [[KNOB 3]] PLAY says **CHOP**. On PLAY KEY the pads play the CHOP knob's chop chromatically instead (up from C4), like a keyboard.
4. [[KNOB 4]] CUT **ON** makes each hit stop the one still sounding (MPC-style mono chops); OFF lets them overlap.

The chop you play last becomes the track's *current chop*: the next step you turn on uses it (workflow 4). For a melody over the whole keybed, tap [[SCL]] for KEYS instead (see *Playing and recording*).

**On the panel:** ALGORITHM, PRESETS, EDIT, white keys.

## 4. Build a beat from chops

1. Turn [[ALGORITHM]] to T1. On EDIT, play the pad of the chop you want (say the kick, chop 1).
2. Press [[SEQ]]: STEP 1/5. The white keys are now T1's 16 steps.
3. Tap steps 1, 5, 9, 13 (they light). Each new step takes the current chop: the chop number shows under its bar.
4. Press [[PLAY]]. The playhead runs along the trig strip and the keys.
5. To paint a different chop: hold a step and turn [[KNOB 1]] (CHOP); it plays as you turn, and the footer says `CHOP:05`. Steps you tap after that take the new chop.
6. Turn [[ALGORITHM]] to T2 and repeat with other chops (snare on 5 and 13, hats on every other step). Each track has its own steps, sample and chops.
7. **Longer patterns:** [[OCT+]] shows the next bank (steps 17 to 32). Set the length on PATTERN 2/5 [[KNOB 1]] LEN (1 to 64).
8. Made a mess? Hold [[REC]] 0.7 s on a SEQ page: `CLEAR TRACK 1?`, [[OCT+]] YES.

**On the panel:** pad a chop, SEQ, tap steps, PLAY; hold a step + KNOB 1 to change its chop.

## 5. Replay a chopped loop in order

The classic MPC move: chop a loop, play it back as it was, then rearrange it.

1. Load a loop into a sample with **Chop a sound...** (workflow 1), or cut it with EQUAL (workflow 2).
2. Select a track on that sample. On SEQ, set PATTERN 2/5 [[KNOB 1]] LEN to the loop's length in steps (16 for one bar of 16ths).
3. Set the tempo so the loop fits: on TRACKS (tap [[HOME]] until TRACKS shows) turn [[SELECT]]; or GLOBAL 1/7 [[KNOB 1]] BPM.
4. Hold [[SEQ]] for TOOLS and press **F#5 (CHOPS)**: the chops are laid across the pattern, chop 1 first, each on the step nearest its place in the sample. (It clears the steps and locks inside LEN first; there is no undo.)
5. Press [[PLAY]]: the loop plays as cut. Now rearrange: hold any step and turn [[KNOB 1]] to swap its chop, tap steps off for space, copy a beat with the TOOLS (COPY STEP F#3, PASTE STEP G#3).

**On the panel:** LEN, tempo, hold SEQ + F#5, PLAY, then KNOB 1 on held steps.

## 6. Shape each step

Hold a step (0.3 s) on any step page. While it is held the four knobs edit **that step**, and the screen shows its values:

| Control | Sets | Use it for |
| --- | --- | --- |
| [[KNOB 1]] CHOP | the chop (NOTE on a PLAY KEY track) | which slice plays |
| [[KNOB 2]] VELO | 16 levels, 8 to 127 (96 is the default) | ghost notes (low), accents (over 96) |
| [[KNOB 3]] NUDGE | -50 to +50 hundredths of a step | push a hit early or late, off the grid |
| [[KNOB 4]] PROB | 0 to 100 %, 1-SHOT, 1/2 to 8/8, FILL, !FILL | variation: a hat that plays 50 % of the time, a crash every 4th loop (1/4) |
| [[SELECT]] RATCH | 1 to 4 hits inside the step | rolls and flams |

- **Quick accent:** hold [[OCT+]] and tap steps: accented (VELO 127) or plain (96) again.
- **Quick test:** release the step and listen; the hold line on the screen (`STEP 5  75%  RAT 3  V112`) shows what you set.
- A step's settings are copied with it (TOOLS COPY STEP / PASTE STEP), and saved with the project.

**On the panel:** hold a step: KNOB 1 chop, KNOB 2 velo, KNOB 3 nudge, KNOB 4 prob, SELECT ratch.

## 7. Record live from the pads

1. **One track:** tap [[HOME]] until TRACKS shows, turn [[ALGORITHM]] to the track and tap [[REC]]: `T1 REC ARMED`.
2. Go to a pads page ([[HOME]] again for HOME, or [[EDIT]]).
3. Press [[PLAY]]. (REC never starts the transport.) A click helps: GLOBAL 3/7 [[KNOB 2]] METRO.
4. Play the pads: each hit is written on the nearest step, with the chop you played. Keep a key down into later steps for TIEs.
5. Tap [[REC]] again to stop recording (`REC OFF`); the pattern keeps playing.

**Finger drumming across the kit (REC ALL):** on any page except TRACKS, tap [[REC]]: `REC ALL`, the REC LED lit. Now white keys 1 to 8 play, record and select **tracks 1 to 8**: lay out the kick on T1, the snare on T2 and so on, and drum them all. Tap [[REC]] again to end it.

**Where the hits land:** GLOBAL 3/7 [[KNOB 4]] QUANT: 1/16 (the nearest step), 1/8, 1/32, or OFF (keeps how early or late you played as each step's NUDGE).

**On the panel:** TRACKS, REC, pads page, PLAY, play; or REC ALL on any other page.

## 8. Swing it

Swing works as on the MPC3000, on a 96 PPQN grid: the first note of each pair stays, the second moves late.

1. Select the track. Press [[SEQ]] twice: PATTERN 2/5.
2. Turn [[KNOB 3]] SWG: 50 % is straight, about 54 to 58 % a light push, 66 % close to a triplet shuffle, 75 % a dotted bounce.
3. Press [[SEQ]] again: PATTERN 3/5, [[KNOB 1]] SWRES. **1/16** swings the 16ths (every 2nd 16th moves); **1/8** swings the 8ths (every off-beat 8th moves): use it with a 1/8 DIV, or for a lazier hat on a 1/16 track.
4. To swing every track at once, GLOBAL 1/7 [[KNOB 2]] SWG swings all the 16th off-beats (a track's own SWG adds to it, up to 75 %).
5. For feel beyond the grid, NUDGE single steps (workflow 6) or the whole track with PATTERN 2/5 [[KNOB 4]] SHIFT.

**On the panel:** SEQ, SEQ (PATTERN 2/5), KNOB 3 SWG; SEQ (3/5) KNOB 1 SWRES.

## 9. Shape a track's sound

Press [[EDIT]] and turn [[SELECT]] through the SOUND pages (they wrap round to CHOP EDIT and back to the start):

| Page | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| SOUND 1/5 (SAMPLE) | SMPL (the sample) | CHOP | PLAY (KEY / CHOP) | CUT |
| SOUND 2/5 | TUNE (-24 to +24) | DECAY | TONE (low-pass) | DRIVE |
| SOUND 3/5 | START | END | LVL | PAN |
| SOUND 4/5 | NOTE (MIDI) | CHOKE | PRIO | |
| SOUND 5/5 | ATK | SUS | REL | LOOP |

- **Pitch a break down:** SOUND 2/5 TUNE -2 to -5, then TONE down a little for a dusty top.
- **Tighten a chop:** SOUND 3/5 END shortens it; SOUND 2/5 DECAY fades it.
- **Open and closed hats:** put both tracks in the same CHOKE group (SOUND 4/5): the closed hat cuts the open one.
- **Pads and textures:** SOUND 5/5 ATK fades in, SUS holds while a key is held, LOOP repeats START to END.
- **Thicken:** [[OCT+]] on an EDIT page opens LAYER: a second sample and chop under the track (LEVEL above 0 turns it on).
- **Effects:** [[FX]] for the track's FILTER, sends to the delay and reverb, INSERT (with SRR bit-crush), SLICER and RESON. [[LFO]] modulates any of them.

**On the panel:** EDIT, SELECT through the pages, the four knobs; FX for the effects.

## 10. Lock a knob on one step

A parameter lock gives one step its own value for a knob: a pitched-up chop on the last hit, a filter opening on one note.

1. Tap [[ENV]]: the padlock shows in the top bar (STEPS). The white keys are now the track's steps on **every** page.
2. Open the page with the knob you want (for example [[EDIT]], SOUND 2/5 for TUNE, or [[FX]] for the filter).
3. Hold a step: the top bar says `LOCK STEP 5`. Turn the knob: that step now plays its own value (shown inverted); the others keep the knob's value.
4. Release, press [[PLAY]], listen. A line under the step in the trig strip marks a lock.
5. To clear: hold the step and tap [[OCT-]] (this page's knobs), or hold [[OCT-]] 0.6 s (all its locks).
6. Tap [[ENV]] again to leave STEPS (the pads come back).

**Motion instead of locks:** arm the track ([[REC]] on TRACKS), press [[PLAY]] and turn knobs: the moves are recorded per step and replay with the pattern. SEQ MOTION 4/5 turns them on / off and clears them.

**On the panel:** ENV, a page, hold a step, turn a knob.

## 11. Variations, fills and a song

**Variations** (8 per project slot) are alternate patterns with the same sounds.

1. On HOME or a SEQ page, press black key 2 (G#3): variation 2 is queued and starts where the pattern ends (stopped: at once). A new variation starts as a copy of the one playing.
2. Change its steps: an extra kick, a dropped snare. Black key 1 (F#3) queues the original back.
3. Use them for verse, chorus and break, or a busier ending.

**Fills:** set PROB to **FILL** on the steps of a roll (workflow 6). They play only while you hold [[REC]] (0.4 s, off the SEQ pages; `FILL` in the top bar). PROB **!FILL** steps rest during the fill.

**Other projects live:** hold [[SAVE]] for the cue map: white keys 1 to 4 queue slots A to D, the black keys variations; they switch in time at the end of the pattern.

**A song:** press [[SEQ]] until SONG 5/5. On the `+` row turn [[KNOB 2]] SLOT to add a row; set [[KNOB 3]] REPS (x1 to x16); add more rows; [[KNOB 4]] LOOP ON repeats the song. Press [[PLAY]] on SONG to play it. Hold [[REC]] on a row to delete it.

**On the panel:** HOME, black key n; PROB FILL + hold REC; SEQ to SONG, KNOB 2 / 3, PLAY.

## 12. Mix and perform

- **Levels and pans:** tap [[HOME]] for TRACKS: [[KNOB 2]] LEVEL, [[KNOB 4]] PAN for the selected track ([[KNOB 1]] TRACK or [[ALGORITHM]] picks it); [[KNOB 3]] LEN its length.
- **Mute and solo:** hold [[GLO]]: white keys 1 to 8 mute tracks 1 to 8, black keys solo them. GLOBAL 3/7 MUTE NEXT BAR makes mutes land on the downbeat.
- **Duck the beat:** on the HOME screen turn [[SELECT]] on to COMP 2/3: [[KNOB 1]] SRC picks the track that ducks (say the kick's), and the white keys mark the tracks that are ducked.
- **Perform:** hold [[FX]]. The black keys are live effects on the whole mix while held: F#3 to A#3 repeat 1/8, 1/16, 1/32; C#4 reverse, D#4 tape stop; F#4 vinyl, G#4 gate, A#4 dub, C#5 flanger, D#5 phaser, F#5 freeze. White keys 1 to 8 repeat a track's step (REPEAT STEP), G4 / A4 sweep the LPF / HPF, B4 / C5 throw to the reverb / delay. The knobs are FILTER, CRUSH, THROW and DEPTH; they reset when FX is let go.

**On the panel:** HOME (TRACKS) knobs; hold GLO + keys; hold FX + keys and knobs.

## 13. Save, name and back up

1. Stop the FM-1. Tap [[SAVE]]: PROJECT 1/3.
2. [[KNOB 1]] SLOT: choose A to D.
3. [[KNOB 2]] NAME, turn right: type with the white keys (multi-tap, up to 12 characters), [[OCT+]] to keep it.
4. [[KNOB 4]] SAVE: turn right once (`AGAIN: SAVE`), and again within 1.5 s: `SAVED`. The last project saved loads at power-on.
5. **Back up to the computer:** in the web editor, **Projects**, **Back up all** (the four projects), and on the **Samples** tab each card's **Back up** (a `.fsmp` file with its chops and on-device cuts).

Edits stay in memory until SAVE: an unsaved slot shows `A*`. Loading another slot with unsaved edits asks `DISCARD EDITS?` first.

**On the panel:** SAVE, KNOB 1 slot, KNOB 4 right twice.
