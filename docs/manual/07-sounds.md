# Sounds
<!--blurb: Samples: the user slots, chops, SAMPL's knobs and layers.-->

## How a track's sound works

Press [[EDIT]] to open the selected track's sound. Every track plays SAMPL; the SOUND page shows its knobs, four per page, followed by LEVEL, PAN, NOTE, CHOKE and PRIO (SAMPL adds PLAY and CUT, and a fifth page with ATK SUS REL LOOP). Besides **TUNE** (-24 to +24 semitones) and **DECAY** there are its own knobs (all 0 to 127 unless stated). The first four knobs are the ones on HOME.

The SOUND page shows VOICES, CHOKE and `+ LAYER`, and on the right a graph: SAMPL shows its sample.

Per-track extras on the SOUND pages:

| Parameter | Meaning |
| --- | --- |
| **LEVEL / PAN** | the track's mix level and position (also on TRACKS). |
| **NOTE** | the MIDI note that plays this track (see ROUT NOTE). |
| **CHOKE** | choke group: a hit in a group cuts the others in it. No track starts with a choke group. |
| **PRIO** | HIGH (default) or LOW: a LOW track loses its voices first when the CPU is overloaded. |
| **VOICES** | the track's own polyphony (1 or 2). |

## Samples

FMPC-1 has **no built-in sounds**: every track plays SAMPL, your own samples. There are **4 user sample slots**, loaded from the web editor (its Samples tab; see the Web editor section); sizes are set in a later version. Each slot holds a set of samples that you chop: with **PLAY CHOP** the 16 white keys play the set's chops 1 to 16. A track with an empty slot is silent. There are no models, banks or presets, and no power-on kit.

## SAMPL's knobs

SAMPL plays one sample of a **set**. **SMPL** chooses the set: one of the four user samples, SAMPLE1 to SAMPLE4 (yours). **CHOP** steps through the set's samples, shown `3/16` (`--` for an empty set); each plays at its own pitch, and **TUNE** (-24 to +24) transposes it. Turning SMPL keeps CHOP inside the new set. **START** and **END** (0 to 127 over the sample) play only part of it. **DECAY**, **TONE** (a one-pole low-pass) and **DRIVE** (a soft clip) shape it. An empty set is silent.

The SAMPLE model has five SOUND pages: 1 MODEL TUNE DECAY TONE; 2 DRIVE SMPL CHOP START; 3 END LVL PAN NOTE; 4 CHOKE PRIO PLAY CUT; 5 ATK SUS REL LOOP.

- **ATK SUS REL.** ATK fades the hit in (0 at once, up to 2 s). SUS 0 plays the sample once with DECAY; above 0, DECAY falls only to that level and the sound holds while the note is held, then REL fades it out. A step holds for one step of its track, longer through TIE steps; a KEYS key, a track's key or a MIDI note holds until you let go.
- **LOOP** plays the part between START and END again and again: **FWD** (crossfaded seam), **PING** (forward and back; loops up to about a quarter of a second at 44.1 kHz, longer ones play FWD), **LOOPI** (loops until the track's next hit, a choke or STOP; the end of the note does nothing) or **ONE** (START to END whatever the note's length). OFF is the one-shot.
- **PLAY KEY** is the default: the keys play the CHOP knob's sample up and down. **PLAY CHOP**: the 16 white keys play samples 1 to 16 on any octave, each at its own pitch (TUNE shifts all); the black keys and keys past the set play nothing; the screen shows `CHOP 5/12`. A step stores its sample as its note; a MIDI note picks a sample too (C4 is sample 1, C#4 sample 2, again every 16 notes).
- **CUT ON** makes each hit cut the one still sounding (chops included); OFF lets them overlap.
- ATK, SUS, REL, LOOP, PLAY, START, END and SLOT take MOTION, step locks, MIDI LEARN and LFO DEST; CUT takes MIDI LEARN. All are saved with projects; their defaults are ATK 0, SUS 0, REL 40, LOOP OFF, PLAY KEY. With ATK 0, SUS 0 and LOOP OFF a hit sounds as it always did.
- **User samples.** Each of the four samples SAMPLE1 to SAMPLE4 holds a set of up to 16 samples, mono IMA ADPCM at rates up to 44.1 kHz. Load them with the **web editor's Samples tab**, which also trims, normalizes, resamples and chops a sound. Sizes are set in a later version.

## LAYER: a sample under any model

Press [[EDIT]], then [[OCT+]] (with KEYS off) for the **LAYER** pages: a sample layer under any model. Page 1/2: **SMPL**, **CHOP**, **LEVEL** (0 = off, the default) and **TUNE** (-24 to +24); page 2/2: **DECAY**. SMPL and CHOP work as on the SAMPLE model. [[OCT-]] returns to SOUND. MIDI LEARN names them `T3 L.SMPL`, `L.CHOP`, `L.LEVEL`, `L.TUNE`, `L.DECAY`.
