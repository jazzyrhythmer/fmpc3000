# The screen
<!--blurb: The five regions of every page, the signs in the top bar, and the special screens that open while a button is held.-->

## Five regions

Every page is built the same way, top to bottom. Learn the five regions once and every page reads the same.

![A STEP page with its five regions: 1 top bar, 2 knob row, 3 graph area, 4 trig strip, 5 breadcrumb](img/00-screen-map.png)

| Region | Rows | What it shows |
| --- | --- | --- |
| **1 Top bar** | the inverted line at the top | the transport (a play sign while playing), the tempo, a mode while one is on (`KEYS F3`, `STEP REC 03`, `LOCK STEP 5`, `FILL`, `CUE A1`), the selected track **T1 to T8**, the battery |
| **2 Knob row** | four columns | the four values [[KNOB 1]] to [[KNOB 4]] edit: a label, the value and a round dial. A value locked on the held step is inverted |
| **3 Graph area** | the large middle | what the page is about: the steps, the sample's waveform, a filter curve, the scope, the LFO shapes, a list |
| **4 Trig strip** | a row of 16 boxes | the selected track's 16 steps of the bank shown, on every page: **solid** = an accented step (VELO over 96), **dithered** = a step that is on, **empty** = off; the playhead an outline around its step (yellow in BLUE); a dot under steps 1, 5, 9 and 13 (the beats); in STEPS a line under each locked step |
| **5 Breadcrumb** | the bottom line | where you are: `T1>CHORDS>STEP` (the track, its sample's name, the page) and the page count `1/5` on the right. A knob being turned shows its whole value here (`CUT 16.0 KHZ`); a held step its note or chop |

Messages (`T3 DECAY 64`, `SAVED`, `T3 REC ARMED`, `LOADED`) show for a moment in a small popup over the graph area, never in the top bar. Questions (`CLEAR TRACK 1?`) show in a box with `OCT- NO` and `OCT+ YES`.

## The top bar

| Sign | Meaning |
| --- | --- |
| play sign, `120` | playing (a stop sign when stopped); the tempo in BPM |
| `T1` to `T8` | the selected track |
| padlock (left of the battery) | ENV is in STEPS: the keys are steps on every page, a held step locks knobs |
| `KEYS F3` | KEYS is on; the lowest key's note |
| `STEP REC 03` | step record, at step 3 |
| `LOCK STEP 5` | step 5 is held in STEPS: a knob turned now is locked on it |
| `FILL` | a fill is playing (REC held) |
| `CUE A1` / `CUE>B3` | the cue map is up; a slot and variation queued |
| an inverted `FX` after the tempo | a PERFORM knob effect (FILTER, CRUSH, THROW, DEPTH) is still on |
| CPU chip for 2 s | an audio block ran over: one voice was stopped |
| Bluetooth rune | whole: linked; struck through: on but not linked; absent: off (Bluetooth version) |

An outside clock shows on the tempo controls (`CLK USB`, `CLK TRS`, `CLK BLE`, `CLK LINK`), not in the top bar.

## The knob row

- Each column is one knob: [[KNOB 1]] is the left column, [[KNOB 4]] the right one.
- The label says what the knob does on this page (`LEN`, `DIV`, `SWG`, `SHIFT`); the value is in the FM-1's own units (`1/16`, `-12`, `64 %`, `ON`).
- A dial shows where the value sits in its range. A *GO action* (LOAD, SAVE, CLRSQ) has no dial: turn right once to arm it (`AGAIN: SAVE`), again within about 1.5 s to act.
- While a step is held the row shows that step: `CHOP`, `VELO`, `NUDGE`, `PROB` on a step page, or the page's knobs with the locked ones inverted in STEPS.

## The graph area, page by page

| Page | The graph shows |
| --- | --- |
| **TRACKS** | eight columns: each track's LEVEL, LEN and PAN, the selected one marked |
| **HOME** | a strip of the four main knobs, a large scope, four bar boxes above `PROJ` (the bar of a four-bar cycle) |
| **STEP** | `BANK n/m` and the bank's 16 steps as bars: a tall solid bar = accented, a shorter dithered bar = on, hatched = PROB under 100 %, ticks above = RATCH; on a CHOP track each step's chop number under it. A held step's line: `STEP 5  75 %  RAT 3  V112` |
| **PATTERN** | LEN, DIV, SWG and SHIFT; on 3/5 the swung off-beats marked |
| **SOUND 1/5 (SAMPLE)** | the sample's name, chops and seconds; the whole waveform with a tick at each chop, the current chop inverted, a playhead |
| **SOUND 2/5 to 5/5** | SAMPL, its voices, `CHOKE n`, `+ LAYER`, and the hit's waveform |
| **CHOP EDIT** | the sample with its cuts, the chosen chop inverted, `3 DRUMS  CHOP 04/08`, `EDITED` |
| **FX pages** | the filter curve, the sends, the insert, the slicer pattern, the resonator |
| **LFO** | both LFO shapes; DEST the four slots |
| **GRIDS** | the map position and the three lanes |
| **SAVE** | the four slots: `A*` unsaved edits, `#` the copied slot, `NOW`, `USED`, `EMPTY` |

## Screens that appear while a button is held

These replace the page only while their button is down (or until you leave them). Let go and the page underneath returns.

| Hold | Screen | Keys while it is up |
| --- | --- | --- |
| [[HOME]] 0.7 s | **MENU**: COLOR, SPEAKER EQ, USB, BACKLIGHT, ACCEL, ABOUT ... | [[SELECT]] the row, [[KNOB 1]] the value, [[OCT+]] OK, [[OCT-]] back |
| [[EDIT]] | **SAMPLES**: the four samples, their chops, length, waveform and the tracks on each | top keys 1 to 4 pick the sample, white keys 1 to 16 preview its chops, the selected one's top key again opens CHOP EDIT |
| [[SEQ]] | **TOOLS**: the step tools | white keys the steps, top keys the tools |
| [[FX]] | **PERFORM**: the effects, T1 to T8, the repeat rates | top keys effects, white keys REPEAT STEP / sweeps / throws / rates, knobs the macros |
| [[GLO]] | **MUTE**: eight boxes, filled = heard, outline = muted, half = hushed by a solo, `S` = soloed | white mute, top solo |
| [[SAVE]] | **cue map**: slots A to D and variations 1 to 8 (lit used, winking playing, blinking queued) | white 1 to 4 slots, top variations |

## Colours

The default colour is **BLUE**: white on blue, with the playhead and the accent in yellow. Change it in MENU, COLOR (RED, RED INV, BLUE, BLUE INV, GREEN, GREEN INV). The font is Hortator's.
