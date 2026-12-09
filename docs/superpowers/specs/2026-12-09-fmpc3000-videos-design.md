# FMPC3000 videos: design

Agreed with the user on 2026-12-09.

## Intent

Two videos that introduce FMPC3000 and teach it:

1. **Firmware intro.** Follows the landing page's story (*Load four / Four samples / Cut on the device / Only the off-beat moves / Grit is a setting / A groovebox around it / Start with the editor*) and stresses what only FMPC3000 has: four samples cut into chops, the MPC3000 swing, the web editor and FX performance. Music: the user's `Vinyl Wobble [0m00s-2m02s].wav`, edited.
2. **Tutorial**, working title *My First Boom Bap Beat on the FMPC3000 (M-VAVE FM-1)*. Builds the beat in the user's project **C** part by part, showing each part's sequencing screens. It ends with a bonus: project **A** as a 120 BPM house variation.

Each video comes in two formats. The **YouTube** 16:9 1080p version is made first; the **Shorts** 9:16 1080x1920 version is derived from it.

References: the Skiff demo videos, which render the firmware on a computer and add chapters, an install link and credits. The *Hortator 1.0* Short (42.7 s, 9:16) gives the card grammar:

- a pixel-font title;
- a small version badge;
- one or two live screens;
- a one-line caption;
- numbered steps (1, 2);
- keyword chips;
- an end card with the device, the tagline, the URL, the credit and the version.

## Rules

- **Fully rendered.** No camera footage.
- **No static screens.** Every device or screen shot shows the firmware running: the playhead, knob turns, page changes. The real FM-1 photo (`tools/fig/fm1-photo.png`) is only a frame: its screen shows the live render, and its keys and buttons light from the firmware's own LED state.
- **Look.** Follows the website and the firmware:
  - background #101010; beige #ededdf; ink #141414;
  - the firmware's yellow accent and its blue screen;
  - titles in the firmware's pixel font, or heavy, tightly tracked sans as in the site's masthead;
  - labels in Mono.
- **Sound.**
  - The intro uses the Vinyl Wobble edit.
  - The tutorial uses the firmware's own render of the projects.
  - Levels are only normalised for YouTube.
- **Credits.** Keep the GPL credits: Hortator by DEADACTIVE, Felucca by Leo Kuroshita / Hügelton Instruments, and the others listed in ABOUT.
- **Product photo.** The M-VAVE product photo is approved by the user.

## Approach (chosen)

The pipeline is a native, offline, frame-exact render.

1. **Render.** `tests/sim_core.c` (the web simulator's core: the real firmware) is driven by a timed action script, extending `tests/sim_feature_reel.c`. At 30 fps it writes:
   - every LCD frame;
   - the LED states;
   - an exact stereo WAV of the audio.
2. **Load.** The projects and samples come from the user's FM-1. The web editor backs them up, and the backup is loaded into the simulator's flash image.
3. **Compose.** Python (PIL) builds each video frame from the live screen, the photo with lit LEDs, and the cards and captions.
4. **Encode.** A small Swift tool (AVFoundation, which Xcode provides) encodes H.264 + AAC MP4. No software is installed.

Rejected: recording the web simulator in a browser. Real-time capture drops frames, produces WebM, and makes the overlays hard.

## The videos

**Intro (YouTube, about 60-75 s):**

1. Title.
2. Hook: *An MPC3000 groove box inside the M-VAVE FM-1*.
3. Four samples (SAMPLES list).
4. Cut on the device (CHOP EDIT).
5. MPC3000 swing (the site's swing diagram with the live STEP screen).
6. Grit (SRR, DRIVE, FILTER turning).
7. Perform (FX held).
8. Web editor (Samples tab, chop editor).
9. End card.

The Short (about 45 s) uses the same scenes, recut and restacked vertically.

**Tutorial (YouTube, about 4-6 min):**

1. Hook: 8 bars of project C.
2. The parts in the project's own order, each with:
   - its live STEP screen;
   - the keys pressed lit;
   - one-line steps and chapter titles.
3. Swing.
4. FX.
5. The full beat.
6. Project A at 120 BPM house.

The section list is fixed after reading project C. The Short is a 45-60 s cut: hook, three build steps, then the drop.

## Left to the builder

- Exact timings, and where cuts fall on the music's bars.
- Caption wording.
- The order of the scenes inside each section.
