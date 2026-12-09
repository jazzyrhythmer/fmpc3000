# Sounds
<!--blurb: Samples: the four samples, chops, SAMPL's knobs and layers.-->

## How a track's sound works

Press [[EDIT]] to open the selected track's sound. Every track plays SAMPL; the SOUND page shows its knobs, four per page, five pages (listed below). Besides **TUNE** (-24 to +24 semitones) and **DECAY** there are its own knobs (all 0 to 127 unless stated). **TUNE**, **DECAY**, **TONE** and **DRIVE** (SOUND page 2 of 5) are the four on HOME.

SOUND pages 2 to 5 show SAMPL, its voices (`2 VOICES`), `CHOKE n` when the track has a choke group and `+ LAYER` when its LAYER is on, and on the right the hit's waveform.

Per-track extras on the SOUND pages:

| Parameter | Meaning |
| --- | --- |
| **LEVEL / PAN** | the track's mix level and position (also on TRACKS). |
| **NOTE** | the MIDI note that plays this track (see ROUT NOTE). |
| **CHOKE** | choke group: a hit in a group cuts the others in it. No track starts with a choke group. |
| **PRIO** | HIGH (default) or LOW: a LOW track loses its voices first when the CPU is overloaded. |
| **VOICES** | shown, not a knob (`2 VOICES`): a track plays up to two voices. |

## Samples

FMPC3000 has **no built-in sounds**: every track plays SAMPL, your own samples. There are **four samples**, SAMPLE1 to SAMPLE4, loaded from the web editor (its Samples tab; see the Web editor section). Their room, at the 22.05 kHz the editor uses by default:

| Sample | Room | About |
| --- | --- | --- |
| SAMPLE1 | 44 KiB | 4.0 s |
| SAMPLE2 | 48 KiB | 4.4 s |
| SAMPLE3 | 16 KiB | 1.4 s |
| SAMPLE4 | 68 KiB | 6.3 s |

A lower rate in the editor fits a longer sound; a higher one a shorter. Each sample is cut into **chops** (up to 16), either where the editor's Chop tool cut it or on the device (CHOP EDIT, below). A track with an empty sample is silent. There are no models, banks or presets.

**The default kit:** T1 to T4 play SAMPLE1 to SAMPLE4, and T5 to T8 play SAMPLE4. Change a track's sample with SMPL or the PRESETS knob.

## The SAMPLE page and picking a sample

SOUND page 1 is the **SAMPLE page**: its knobs are **SMPL CHOP PLAY CUT**. The left of the graph names the sample (`1 NAME`), its chops and seconds, and the current chop; the right is the whole sample as a waveform, with a tick at each chop, the current chop inverted and a playhead while it sounds. An empty sample says `EMPTY`.

![SOUND 1/5, the SAMPLE page: SAMPLE1 CHORDS, 8 chops, 1.60 s, PLAY CHOP, CUT ON](img/07-sound-sample.png)

- **PRESETS** picks the selected track's sample, SAMPLE1 to SAMPLE4 (it stops at the ends), on any page. A popup names it (`2 BASS  8 CHOPS`, or `4 EMPTY`) and the current chop plays.
- **Hold EDIT** (0.4 s, or press a key with it), on any page, for the **SAMPLES list**: the four samples with name, chops, seconds, a small waveform and the tracks using each (`T1357`, `T1-8`). The top keys 1 to 4 (F#3, G#3, A#3, C#4) pick the sample for the selected track; the white keys 1 to 16 preview its chops 1 to 16. Let go of EDIT and the page you were on returns. A tap on EDIT still opens SOUND. While the list shows, [[GLO]], [[SAVE]], [[SEQ]] and [[FX]] do nothing until let go (no MUTE screen, cue map, TOOLS or PERFORM under it).
- Press the **selected sample's top key again** in the list for **CHOP EDIT** (`ITS TOP KEY AGAIN: CHOP EDIT`). An empty sample says `EMPTY` and stays on the list.

![PRESETS turned: the popup 2 BASS  8 CHOPS](img/07-presets-popup.png)

![EDIT held: the SAMPLES list (T1 on CHORDS, T2 on BASS, T3-8 on DRUMS, SAMPLE4 empty)](img/07-samples.png)

## SAMPL's knobs

SAMPL plays one chop of a sample. **SMPL** chooses the sample (SAMPLE1 to SAMPLE4). **CHOP** picks which of its chops a hit plays (shown `3/16`, `--` for none); it matters on PLAY KEY, where the keys then transpose that chop. **TUNE** (-24 to +24) transposes it. Turning SMPL keeps CHOP inside the new sample. **START** (0 to 127) and **END** (1 to 127) over the chop play only part of it. **DECAY**, **TONE** (a one-pole low-pass) and **DRIVE** (a soft clip) shape it. An empty sample is silent.

The SOUND pages: 1 SMPL CHOP PLAY CUT; 2 TUNE DECAY TONE DRIVE; 3 START END LVL PAN; 4 NOTE CHOKE PRIO; 5 ATK SUS REL LOOP.

![SOUND 2/5: TUNE DECAY TONE DRIVE and the hit](img/07-sound.png)

- **ATK SUS REL.** ATK fades the hit in (0 at once, up to 2 s). SUS 0 plays the sample once with DECAY; above 0, DECAY falls only to that level and the sound holds while the note is held, then REL fades it out. A step holds for one step of its track, longer through TIE steps; a KEYS key, a track's key or a MIDI note holds until you let go.
- **LOOP** plays the part between START and END again and again: **FWD** (crossfaded seam), **PING** (forward and back; loops up to about a quarter of a second at 44.1 kHz, longer ones play FWD), **LOOPI** (loops until the track's next hit, a choke or STOP; the end of the note does nothing) or **ONE** (START to END whatever the note's length). OFF is the one-shot.
- **PLAY KEY**: the keys play the CHOP knob's chop up and down. **PLAY CHOP**: the pads (the 16 white keys) play chops 1 to 16, each at its own pitch (TUNE shifts all); pads past the sample's chops play nothing. In step record any octave's white keys pick chops 1 to 16 (`CHOP 5/12`); KEYS plays the whole sample chromatically and records nothing. A step stores its chop as its note (hold a step and turn [[KNOB 1]], or see *Sequencer*); a MIDI note picks a chop too (C4 is chop 1, C#4 chop 2, again every 16 notes).
- **CUT ON** makes each hit cut the one still sounding (other chops included); OFF lets them overlap.
- ATK, SUS, REL, LOOP, PLAY, START, END and CHOP take MOTION, step locks and MIDI LEARN; START, END and CHOP (with SMPL) are also LFO destinations; CUT takes MIDI LEARN. All are saved with projects; their defaults are ATK 0, SUS 0, REL 40, LOOP OFF. The power-on kit's tracks play **PLAY CHOP** with **CUT ON**. With ATK 0, SUS 0 and LOOP OFF a hit sounds as it always did.
- **User samples.** SAMPLE1 to SAMPLE4 each hold up to 16 chops of one mono IMA ADPCM sound, at rates up to 44.1 kHz. Load them with the **web editor's Samples tab**, which also trims, normalizes, resamples and chops a sound; CHOP EDIT re-cuts them on the FM-1.

## CHOP EDIT: cutting on the device

CHOP EDIT moves a sample's cut points on the FM-1 itself. Open it from the SAMPLES list (hold [[EDIT]], then the selected sample's top key again), or as the last of the EDIT pages: turn [[SELECT]] past SOUND's last page (or before its first), or press [[EDIT]] again on the last page. A sample with no chops skips it and the pages wrap as before. The screen shows the sample as a waveform with the cuts as ticks, the chosen chop inverted and a playhead, a line such as `3 DRUMS  CHOP 04/08`, `EDITED` while there are unsaved edits, and the hint `SAVE WRITE  HOLD EDIT REVERT`.

![CHOP EDIT on CHORDS: chop 3 of 8 picked (white key 3)](img/07-chop-edit.png)

| Control | What it does |
| --- | --- |
| **KNOB 1 START** | moves the cut before the chosen chop |
| **KNOB 2 END** | moves the cut after it. A chop's end is always the next chop's start, so moving one moves the other |
| **KNOB 3 EQUAL** | cuts the whole sample into 1 to 16 equal chops; below 1 it reads OFF |
| **KNOB 4 LOOP** | ON: the chop auditions again each time it ends |
| **white keys, SELECT** | pick the chop (white keys 1 to 16) and play it on the selected track. Opened as an EDIT page, SELECT right past the last chop closes it, to SOUND's first page, and SELECT left at chop 1 closes it, to SOUND's last page. From the SAMPLES list SELECT stops at the ends |
| **SAVE** | writes the cuts to the FM-1's flash (the transport must be stopped: `STOP FIRST`). `CHOPS WRITTEN` |
| **hold EDIT** (0.6 s) | goes back to the cuts last saved (`REVERTED`) |
| **EDIT tap** | leaves CHOP EDIT: back to the page you were on (from the SAMPLES list), or on to SOUND's first page (opened as an EDIT page) |

![EQUAL 4: the sample cut into four equal chops (EDITED)](img/07-chop-edit-equal.png)

![LOOP ON: the chop auditions again each time it ends](img/07-chop-edit-loop.png)

- The audition plays on the selected track, so its TUNE, START / END, DECAY and LEVEL apply; a track that is not on this sample is silent.
- **EQUAL OFF, then SAVE** puts back the chops of the uploaded sound (the ones the editor made). A cut cannot come closer than 64 samples to its neighbour. If the sample's chops are not stored in order, START and END say `NOT IN ORDER: USE EQUAL`.
- Unsaved edits stay in memory when you leave CHOP EDIT, until power-off. A new upload of that sample clears the device cuts (it writes the uploaded chops again); a RENAME keeps them. The editor's backup keeps the cuts and restores them. A cuts-bearing backup restored to older firmware fails (`BAD LENGTH`).
- **START on device cuts.** With cuts made on the device, the SAMPLE page's START knob works fully for one chop of a sample at a time: two tracks on different chops of the same sample with START above 0 take turns, and a hit can wait. A device chop that crosses a join between two uploaded pieces plays one-shot, without LOOP.
- If power fails during the write of SAVE, the whole sample can be lost (the sample then reads EMPTY), as with a RENAME in the editor: upload it again.
- While CHOP EDIT is up, [[PLAY]], MIDI notes and a queued project cue keep working; the other buttons, ALGORITHM and PRESETS do nothing until you leave ([[SELECT]] picks chops instead of turning pages, except past the first or last chop when it was opened as an EDIT page), and the LEDs stay as the page underneath had them.

## LAYER: a second sample under the track

Press [[EDIT]], then [[OCT+]] (with KEYS off) for the **LAYER** pages: a second sample layered under the track's own. Page 1/2: **SMPL**, **CHOP**, **LEVEL** (0 = off, the default) and **TUNE** (-24 to +24); page 2/2: **DECAY**. SMPL and CHOP work as on the SAMPLE model. [[OCT-]] returns to SOUND. MIDI LEARN names them `T3 L.SMPL`, `L.CHOP`, `L.LEVEL`, `L.TUNE`, `L.DECAY`.

![LAYER 1/2: SMPL CHOP LEVEL TUNE, LEVEL turned up](img/07-layer.png)
