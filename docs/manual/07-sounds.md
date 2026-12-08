# Sounds
<!--blurb: Samples: the user slots, chops, SAMPL's knobs and layers.-->

## How a track's sound works

Press [[EDIT]] to open the selected track's sound. [[KNOB 1]] picks the **MODEL**; the SOUND page then shows the model's knobs, four per page, followed by LEVEL, PAN, NOTE, CHOKE and PRIO (SAMPL adds PLAY and CUT, and a fifth page with ATK SUS REL LOOP). Every model has **TUNE** (-24 to +24 semitones), **DECAY**, and then its own knobs (all 0 to 127 unless stated). The first four knobs are the ones on HOME.

The SOUND page shows the model's name, its place in the list (`#NN/45`), VOICES, CHOKE and `+ LAYER`, and on the right a graph. Models without a graph of their own show *the hit*: the voice's real sound (one hit at velocity 100, played silently in the background) as a waveform, labelled e.g. `HIT / 300 MS`; it redraws a few frames after MODEL or a knob changes. SAMPL shows its sample. The page also shows the track's preset, with `*` once a SOUND knob has moved.

Per-track extras on the SOUND pages:

| Parameter | Meaning |
| --- | --- |
| **LEVEL / PAN** | the track's mix level and position (also on TRACKS). |
| **NOTE** | the MIDI note that plays this track (see ROUT NOTE). |
| **CHOKE** | choke group: a hit in a group cuts the others in it (closed hat cuts open hat). Never changed by a MODEL change or a preset; no model starts with a choke group. |
| **PRIO** | HIGH (default) or LOW: a LOW track loses its voices first when the CPU is overloaded. |
| **VOICES** | the model's own polyphony (1 or 2). |

## Samples

FMPC-1 has **no built-in sounds**: every track plays SAMPL, your own samples. There are **4 user sample slots**, loaded from the web editor (its Samples tab; see the Web editor section); sizes are set in a later version. Each slot holds a set of samples that you chop: with **PLAY CHOP** the 16 white keys play the set's chops 1 to 16. A track with an empty slot is silent. There are no models, banks or presets, and no power-on kit.

## SAMPL's knobs

SAMPL plays one sample of a **set**. **SET** chooses the set: **PERC** (built in) or **USR1**, **USR2**, **USR3** (yours). **SLOT** steps through the set's samples, shown `3/16` (`--` for an empty set); each plays at its own pitch, and **TUNE** (-24 to +24) transposes it. Turning SET keeps SLOT inside the new set. **START** and **END** (0 to 127 over the sample) play only part of it. **DECAY**, **TONE** (a one-pole low-pass) and **DRIVE** (a soft clip) shape it. An empty set is silent.

The SAMPLE model has five SOUND pages: 1 MODEL TUNE DECAY TONE; 2 DRIVE SET SLOT START; 3 END LVL PAN NOTE; 4 CHOKE PRIO PLAY CUT; 5 ATK SUS REL LOOP.

- **ATK SUS REL.** ATK fades the hit in (0 at once, up to 2 s). SUS 0 plays the sample once with DECAY; above 0, DECAY falls only to that level and the sound holds while the note is held, then REL fades it out. A step holds for one step of its track, longer through TIE steps; a KEYS key, a track's key or a MIDI note holds until you let go.
- **LOOP** plays the part between START and END again and again: **FWD** (crossfaded seam), **PING** (forward and back; loops up to about a quarter of a second at 44.1 kHz, longer ones play FWD), **LOOPI** (loops until the track's next hit, a choke or STOP; the end of the note does nothing) or **ONE** (START to END whatever the note's length). OFF is the one-shot.
- **PLAY KEY** is the default: the keys play the SLOT's sample up and down. **PLAY CHOP**: the 16 white keys play samples 1 to 16 on any octave, each at its own pitch (TUNE shifts all); the black keys and keys past the set play nothing; the screen shows `CHOP 5/12`. A step stores its sample as its note; a MIDI note picks a sample too (C4 is sample 1, C#4 sample 2, again every 16 notes).
- **CUT ON** makes each hit cut the one still sounding (chops included); OFF lets them overlap.
- ATK, SUS, REL, LOOP, PLAY, START, END and SLOT take MOTION, step locks, MIDI LEARN and LFO DEST; CUT takes MIDI LEARN. All are saved with projects and in USER presets; a factory SAMPLE preset sets ATK 0, SUS 0, REL 40, LOOP OFF, PLAY KEY. With ATK 0, SUS 0 and LOOP OFF a hit sounds as it always did.
- **PERC** has 16 samples, in this order: 1 kick, 2 rim, 3 snare, 4 clap, 5 low tom, 6 closed hat, 7 open hat, 8 high tom, 9 crash, 10 ride, 11 tambourine, 12 cowbell, 13 conga, 14 shaker, 15 claves, 16 wood block. They are Hortator's generated drum samples (Hügelton Sample Pack) and CC0 hand percussion (Versilian Studios VSCO-2 CE and VCSL), stored as 22,050 Hz IMA ADPCM.
- **User slots.** USR1 holds 80 KiB, USR2 and USR3 48 KiB each (the rest of their flash holds the projects' variations and lock banks). Each holds a set of up to 16 samples, mono IMA ADPCM at rates up to 44.1 kHz. USR1 holds about 3.7 s at 44.1 kHz, 7.4 s at 22.05 kHz or 14.8 s at 11.025 kHz; USR2 and USR3 about 2.2, 4.4 and 8.8 s. Load them with the **web editor's Samples tab**, which also trims, normalizes, resamples and chops a sound.
- A longer USR2 or USR3 written under upstream Felucca is shortened once at the next power-on (`USR2 SHORTENED TO 48K`, `USR3 SHORTENED TO 48K`); if that fails (`USR2 CLAMP FAILED`, `USR3 CLAMP FAILED`), SAVE says `USR2 ERROR: NO SAVE` until the next power-on. Do not upload to USR2 or USR3 with upstream Felucca's tools: an 80 KiB upload overwrites Hortator's variations and lock banks.

## LAYER: a sample under any model

Press [[EDIT]], then [[OCT+]] (with KEYS off) for the **LAYER** pages: a sample layer under any model. Page 1/2: **SET**, **SLOT**, **LEVEL** (0 = off, the default) and **TUNE** (-24 to +24); page 2/2: **DECAY**. SET and SLOT work as on the SAMPLE model. [[OCT-]] returns to SOUND. MIDI LEARN names them `T3 L.SET`, `L.SLOT`, `L.LEVEL`, `L.TUNE`, `L.DECAY`.
