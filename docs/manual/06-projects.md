# Projects and tools
<!--blurb: Saving, loading, naming, copying slots, TOOLS, and what survives power-off.-->

## Projects

A project holds the eight tracks' sounds, patterns (with each step's NUDGE), timing, locks, motion, variations, effects settings (INSERT, SRR, delay MODE, REVERB TYPE), SAMPLE settings, Grids, compressor and song. SYNC and ROUT are saved with it. There are **four slots, A to D**, saved in the FM-1's flash. Tap [[SAVE]] (on the release) for **PROJECT 1/3**; **TOOLS 2/3** and **COPY 3/3** follow.

| Knob | Label | Behaviour |
| --- | --- | --- |
| **KNOB 1** | SLOT | A to D |
| **KNOB 2** | NAME | a right turn opens the NAME screen |
| **KNOB 3** | LOAD | GO action: turn right once to arm (`AGAIN: LOAD`), again within about 1.5 s to act |
| **KNOB 4** | SAVE | GO action, armed the same way |

![PROJECT 1/3: slot A saved (A USED), the list of slots](img/06-project.png)

- The list rows show `A*` when a slot has unsaved edits and `#` when it is the copied slot; an unnamed saved slot reads `USED`; `NOW` shows the current project's name; `EMPTY` marks an unused slot.
- **The last project saved loads at power-on** (`LOADED` in a popup, stopped). If it cannot be loaded, the FM-1 asks `LOAD FAILED: SLOT B` / `START NEW PROJECT?`: [[OCT+]] (YES) forgets it, [[OCT-]] (NO) tries again at the next power-on; both carry on with the power-on kit. A safe start loads nothing.
- **Edits stay in RAM until SAVE.** A reset or power cut brings every slot back as last saved. Leaving a slot by LOAD or a cue keeps its edits in RAM, so going back finds them. LOAD of a slot with unsaved edits asks `DISCARD EDITS?` (a tempo change counts). SAVE onto another slot with unsaved edits asks `OVERWRITE B*?`. SAVE to another slot moves the edits there. RENAME of a slot with unsaved edits renames it in RAM only (`RENAMED (SAVE TO KEEP)`). Messages include `SAVED`, `SAVED (RAM)`, `SAVE A FIRST`, `STOP TO LOAD`, `STOP TO SAVE`. Unsaved variations of one slot can wait while another plays; a cue of a third slot then says `SAVE C FIRST`. A power cut during SAVE keeps the previous save whole.
- **Device settings are not in projects:** the colour theme, ACCEL, BACKLIGHT, SPEAKER EQ, USB LEVEL, USB AUDIO, PERFORM mode, ZOOM, METRO, THRU, MUTE timing, QUANT, the solo mode (TGL / MOM), MIDI LEARN bindings and Bluetooth settings.

## NAME

Rename a project on the device (up to 12 upper-case characters, transport stopped).

- White keys type with multi-tap (0.8 s): AB CD EF GH IJK LM NO PQ RS TU VW XYZ and 123 456 789 0-. . A mode toggles ABC and 123.
- Black keys: F# cursor left, G# space, A# cursor right, C# delete (held repeats), D# toggles ABC / 123.
- [[KNOB 1]] moves the cursor, [[KNOB 2]] changes the character. [[OCT+]] writes the name; [[OCT-]] or [[HOME]] cancels.

![NAME: PROJECT A, the multi-tap keys and the cursor](img/06-name.png)

## TOOLS

TOOLS 2/3. All four are GO actions: the first right-turn detent arms (`AGAIN: <label>`), a second within about 1.5 s acts. A left turn does nothing.

| Knob | Label | What it does |
| --- | --- | --- |
| **KNOB 1** | CLRSQ | clears the selected track's steps, MOTION and locks (`PATTERN CLEARED`) |
| **KNOB 2** | INIT | resets the selected track's sound to its default, including FILTER (`SOUND INIT`); its SHIFT and INSERT are kept |
| **KNOB 3** | CLR* | clears every track the same way (steps, MOTION and locks), resets LEN, DIV, SWG, SHIFT, SWRES and SRC to defaults, and clears the song (`ALL PATTERNS CLEARED`); blocked during a song |
| **KNOB 4** | INIT* | everything back to power-on: the default kit (T1 to T4 on SAMPLE1 to SAMPLE4, T5 to T8 on SAMPLE4), sounds, patterns, FX, Grids, COMP, BPM, motion, song, PERFORM knobs; saved projects and device settings are untouched (`ALL INIT`) |

![TOOLS 2/3: CLRSQ INIT CLR* INIT*](img/06-tools.png)

## COPY and PASTE

COPY 3/3 copies a whole slot.

| Knob | Label | Behaviour |
| --- | --- | --- |
| **KNOB 1** | SLOT | A to D |
| **KNOB 2** | COPY | remembers SLOT's slot (`COPIED A`; `EMPTY SLOT` if unused) |
| **KNOB 3** | PASTE | turn twice: makes SLOT's slot a copy (kit, steps, locks, variations and song), named `... COPY`, unsaved until SAVE |

![COPY 3/3: A copied (#), pasted onto B (B* COPY)](img/06-copy.png)

PASTE again on the same slot before saving undoes it (`PASTE UNDONE`). Not while playing (`STOP TO PASTE`); `COPY A SLOT FIRST`, `SAME SLOT`. The tempo and other globals are kept when pasting onto the loaded slot.

## Compatibility

- Projects saved by 1.0.0 or later (they carry NUDGE) show an empty slot (`LOAD FAILED` at power-on) on 0.26.0 and older; going back is safe but not supported. Every older project loads, its steps at NUDGE 0. Projects saved before INSERT and SRR load them OFF; before the delay's MODE, NORM; before HALL they keep ROOM or SPRNG.
- If a project's lock bank cannot be read, it loads without its locks and says `LOCKS LOST` once; unreadable variations say `VARIATIONS LOST`.
- **1.0.1:** FM-1s sold recently with a different flash chip of the same size (a UC25HQ80) now save projects and settings; before, they stayed in RAM (`SAVED (RAM)`).
- **User samples** SAMPLE1 to SAMPLE4 hold 44, 48, 16 and 68 KiB; SAMPLE4 and SAMPLE2 end beside the projects' variations and lock banks, which a sample never spills into (see Sounds).
- Backups made with the web editor hold what is saved on the FM-1 (see Web editor).
