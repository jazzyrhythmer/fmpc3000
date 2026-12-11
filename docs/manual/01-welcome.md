# Welcome
<!--blurb: What FMPC3000 is, what you need, and how this manual is organised.-->

## What FMPC3000 is

FMPC3000 is sample-chop firmware for the **M-VAVE FM-1**. It turns the FM-1 into a small MPC-style sampler: **four samples** of your own, each cut into up to **16 chops**, played by **eight tracks** with a 64-step sequencer, MPC3000-style swing on a 96 PPQN grid, per-step chop, velocity, nudge and chance, parameter locks on three pages of a held step (and on any page with ENV), variations and a song mode, a Grids pattern generator, a ducking compressor, two LFOs per track, per-track effects, live performance effects, USB audio and MIDI. Everything is played on the FM-1's own keys, knobs and screen. A **web editor** loads your samples and backs up your projects over USB. This manual is for FMPC3000 version **0.1.2**.

FMPC3000 is built on **Hortator** by DEADACTIVE, itself built on [Felucca](https://github.com/hugelton/Felucca) by Leo Kuroshita / Hügelton Instruments. It keeps Hortator's panel, pages and font, and replaces the drum engines with a sampler.

> **Install at your own risk.** FMPC3000 is independent firmware; the author accepts no responsibility if your FM-1 is damaged or misbehaves. M-VAVE's own updater takes you back to the official firmware (see Install, update and recovery).

## What you need

- An M-VAVE FM-1 and a USB **data** cable.
- A computer with **Chrome or Edge** to install (the web installer uses WebUSB). The web editor works in Chrome, Edge or Opera (computer or Android), and in Firefox after a permission prompt; not in Safari (no Web MIDI).
- Some sounds: WAV files (a drum loop, one-shots, a chord, a phrase). FMPC3000 has **no built-in sounds**; until you load samples, the tracks are silent.
- Nothing else to play: the FM-1 makes sound on its own speaker or headphone output. MIDI, USB audio and Bluetooth are optional.
- No hardware at all to try it: the **web simulator** at [jazzyrhythmer.github.io/fmpc3000/simulator](https://jazzyrhythmer.github.io/fmpc3000/simulator/) runs the real firmware in your browser.

## How this manual is organised

Read the first five sections in order; use the rest as reference. Use the sidebar, the Previous / Next links at the bottom of each section, or the search box at the top (press [[/]] anywhere to jump to it).

1. **The FM-1 at a glance** maps the panel: every knob, button and key, what a tap does and what a hold does.
2. **The screen** maps the display: the top bar, the knob row, the graph, the trig strip and the breadcrumb, and the special screens that open while a button is held.
3. **Quick start** gets a beat playing in a few minutes.
4. **Workflows** are step-by-step recipes for real work: load and chop samples, build a beat from chops, shape each step, record live, swing it, lock steps, arrange variations and a song, perform, save and back up.
5. **The panel**, **Sequencer**, **Playing and recording** and **Projects and tools** are the full reference for making music.
6. **Sounds**, **Effects** and **Modulation, Grids and compressor** are the reference for the sampler and the processing.
7. **MIDI**, **USB audio**, **Bluetooth**, **Settings and menu** and the **Web editor** cover connections, the device menu and editing from the browser.
8. **Web simulator**, **Install, update and recovery**, **Troubleshooting**, **Glossary** and **Version history** finish the book.

## Conventions

- Panel controls are written as keys: [[HOME]] [[EDIT]] [[SEQ]] [[PLAY]] [[OCT+]] [[KNOB 1]].
- *Tap* means press and release. *Hold* means press and keep down (about 0.3 to 0.7 s, as stated); most held buttons also count as held the moment you press a key with them.
- *Turn right* / *turn left* means clockwise / anticlockwise.
- Text in `monospace` is something the screen shows, such as `T3 REC ARMED`.
- A *track* is one of the eight voices, T1 to T8. The *selected track* (in the top bar) is the one the pages, the knobs and the pads play and edit. [[ALGORITHM]] selects it.
- A *page* is one screen of four knobs; a *section* (HOME, EDIT, SEQ, FX, ARP, LFO, GLO, SAVE) is the set of pages one button opens. `2/5` means page 2 of 5.
- Settings marked **device setting** are saved in the FM-1 and are not part of a project; **project** settings are saved with the project.
- **On the panel** at the end of a workflow is the whole recipe on one line, for when you know it.
