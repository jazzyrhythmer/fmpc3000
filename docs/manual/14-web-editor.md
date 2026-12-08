# Web editor
<!--blurb: Edit the FM-1 from your browser over USB: sound, projects, patterns and your own samples.-->

## What it is

The FMPC3000 editor is a web page that talks to the FM-1 over USB MIDI. It shows the FM-1's pages as sliders, backs up and restores projects, edits patterns step by step, and loads your own sounds into the four samples. It needs a **Hortator FM-1 with firmware 1.0.0 or later** (not the stock firmware, not Felucca, not an older Hortator).

Open it at <https://jazzyrhythmer.github.io/fmpc3000/webapp/editor/> (the site's "Editor" link). Nothing is installed.

## Open it and connect

1. Connect the FM-1 to the computer with its USB cable. USB only: Bluetooth is not an editor link. The Bluetooth version of FMPC3000 has the editor over USB like the plain one.
2. Use **Chrome, Edge or Opera** (computer or Android). **Firefox** asks for a site permission first. **Safari** has no Web MIDI and cannot run the editor.
3. Click **Connect**. The browser asks for MIDI access **with SysEx**: allow it.
4. The page asks each port named FMPC3000, Hortator, Felucca or FM-1 who it is, and connects to the first that answers as an FMPC3000. This works even when the computer still shows the FM-1 under an older cached name such as "Hortator", "Felucca" or "FM-1". Nothing is sent before you click Connect, and other MIDI gear receives nothing unless you click Search other MIDI ports.
5. If nothing answered, the page says so and offers **Search other MIDI ports**, which asks every other port the same question. An FM-1 that does not answer (stock firmware, Felucca or a Hortator before 1.0.0) gets a link to the installer.

While connected, the **header bar** stays on top: the FM-1 and its firmware and port, PLAY or STOP, the four project slots A to D (`*` unsaved changes, a dashed box a queued slot, a dim one an empty slot), the variation (`VAR 3`, with an arrow to the queued slot or variation), a status (RESTORING, SONG, or busy), and the eight track buttons 1 to 8. A track button selects that track on the page and on the FM-1; selecting on the FM-1 moves it in the page too.

The tabs are **Sound**, **Projects**, **Patterns** and **Samples**. The tab you used last opens next time. A tab appears only if the FM-1's firmware has what it needs.

### Disconnect, reconnect, one tab

- **Reconnect** appears in the header when the FM-1 stops answering (typically during a firmware update). The editor waits, asks again by itself with growing pauses, and gives up after about two minutes busy ("FM-1 busy: Reconnect when the update is done"). Click Reconnect when the update has finished.
- A firmware update always comes first. While the web installer runs, the editor goes quiet; it connects again afterwards. Other SysEx that a DAW sends does not interrupt the editor.
- Unplugging the FM-1 says "The FM-1 was unplugged." and returns you to the start page.
- **One browser tab at a time** runs the editor. A second tab says "The editor is open in another tab" and offers **Use here**, which disconnects the other tab and takes over.
- Adding `?mock` to the address runs the page against a simulated FM-1 (no hardware needed).

## Sound

The Sound tab shows **the selected track's pages** (SOUND, LAYER, FILTER, FX, INSERT, SRR, RESON, SLICER, LFO 1 and 2, DEST) under "Track", and **the globals** (among them GLOBAL, SYSTEM, DLY, REVERB (ROOM, SPRNG, HALL) and CHORUS) under "Global". Every knob has the FM-1's own text beside it (`-12`, `1/8`, `64 %`) and a slider or a menu.

- It works **both ways**. Turn a knob on the FM-1 and it moves in the page (the value flashes). Move it in the page and the FM-1 plays it at once.
- Choosing a track in the page selects it on the FM-1, and the other way round.
- The heading shows the track.
- Changing the resonator model or the INSERT type re-reads the track, because the knobs underneath change.
- The pages are read from the FM-1, so a knob a newer firmware adds appears by itself.

## Projects

Four cards, **A to D**, show what is **saved in the FM-1's flash**: the name, the variations in use, the number of locks, the size, and a status (saved, unsaved changes or empty). The loaded slot says "loaded".

- **Back up** (on a card) saves one project, with its locks and variations, to a `fmpc3000-project-A-<date>.json` file.
- **Restore here...** reads a project file into that slot (it asks first and says what it replaces). A project file can come from another FM-1.
- **Copy to...** copies a saved project to another slot.
- **Back up all** saves everything the FM-1 loads after a power cycle: the four projects, in a `fmpc3000-backup-<date>.json` file. **Restore all...** puts it back, replacing the projects (it says which and asks first).
- **Read again** reads the cards from the FM-1. **Abort** stops a running restore until it commits.

A backup holds **what is saved**, not what is only in the FM-1's memory. A card marked "unsaved changes" tells you to **SAVE on the FM-1 first** (or use Save on FM-1 in the Patterns tab).

Restores and copies run only while the FM-1 is **stopped**. During a restore the FM-1 shows `RESTORING`; its PLAY, cue keys, LOAD, SAVE, the TOOLS pastes, DUPLICATE and CLEAR, and a held step's knobs wait, and nothing is recorded. A power cut in the middle leaves the old or the new project whole. A file made by a newer editor than the FM-1 understands is refused with `UPDATE THE FM-1 FIRST`, and the FM-1 keeps what it has. Backups made by earlier test builds (before NUDGE) still restore, every step at NUDGE 0.

## Patterns

The Patterns tab edits the sequence of the **loaded slot**.

- **CUE.** The keys A to D and VAR 1 to 8 queue a slot or variation exactly as the FM-1's cue keys do, with the same refusals (`VARIATIONS FULL`, `STOP SONG TO CUE` ...). The playing one is lit, a queued one blinks, `*` is unsaved.
- **SHOW** picks which slot and variation the grid displays (not what plays). Only the loaded slot is editable; another slot is read-only ("cue it to edit"). **Follow the FM-1** puts the grid back on what plays.
- **The grid** has 8 tracks by 64 steps. A cell shows the step: on, accent, a ratchet count, `%` for a PROB below 100 %, `F` / `!` for FILL / !FILL, and marks for NUDGE (left early, right late) and locks. Click a step to turn it on or off; shift-click selects it without changing it. Steps past the track's LEN are dimmed.
- **The step panel** edits the selected step: ON, ACC, TIE, NOTE (0 to 127, shown as a note name), PROB (0 % to 95 %, 100 %, 1-SHOT, the fractions 1/2 to 8/8, FILL, !FILL), RATCH (1 to 4) and NUDGE (a slider, -50 to +50 hundredths of a step, in the FM-1's own reading).
- **Locks** lists the selected track's locks (knob, step, value; MOTION events read-only). Edit a lock's slider, clear one with x, use **Add a lock...** on the selected step, **Clear step** or **Clear track**. Locks belong to the slot: they apply in every variation of it.
- **Editing a variation that is not playing makes the FM-1 switch to it,** as pressing its key would. While playing, that switch is queued and the edit is made when it arrives.
- **Save on FM-1** is the FM-1's SAVE for the loaded slot (stopped only).
- **Copy variation...** copies a variation into a variation of the **loaded** slot, from the FM-1 (another slot and variation) or from a project or backup file. Tick the box to replace the loaded slot's locks with the source's too. Every step's NUDGE comes along. From a file, MOTION events are not copied (the editor writes locks only). Locks the FM-1 cannot hold are refused before anything changes. To copy into another slot, cue that slot first.

## Samples

The FM-1 has **four samples, SAMPLE1 to SAMPLE4**. Each one is **one sound cut into up to 16 chops**. On the FM-1 these are CHOP 1 to 16: a track's CHOP, the PLAY CHOP keys and a step's chop all pick one of them, and the SAMPLE page's and the LAYER's SMPL knob picks the sample. Load a sound and chop it here, or re-cut a sample on the FM-1 with CHOP EDIT (see Sounds).

Each sample has a card:

- **The heading**: `SAMPLE1 · NAME` on the left, `8 chops · 1.60 s · 22 kHz` (or `empty`) on the right.
- **The strip** shows the whole sample as the FM-1 joins it, with a tick at each cut and the chop numbers. Click a chop to hear it as the FM-1 plays it. If the sample was cut on the FM-1, the strip shows those cuts in yellow and the card says **Cut on the FM-1**.
- **The chop list** shows each chop's number and length, with **Play**, **Replace...** (a sound file in its place), the arrows (move) and **Delete**. Chops can have names (8 characters, shown dimmed; click one to rename it), but the FM-1 shows only the sample's name.
- **The room** shows the bytes used, the room left and how many of the 16 chops are taken.
- **Load a sound...** is the main button. A quieter row underneath holds **Add a chop...**, **Write SAMPLE1**, **Back up**, **Restore...**, **Rename...** and **Clear**.

### Load a sound

**Load a sound...** makes the whole sample from one sound file. It replaces the sample's chops, after asking.

1. Choose a WAV (or an AIFF your browser can open). It is mixed to mono.
2. **Trim**: drag **Start** and **End** on the waveform. Tick **Normalize** if you like, and choose the **Rate**: the file's own up to 44.1 kHz, or a lower one (32, 22.05, 16 or 11.025 kHz) when the sound is too long for the room. The page shows the length you get.
3. **Chop** it:
   - **One chop** keeps it whole.
   - **Transients** finds the hits; a **Sensitivity** slider decides how many.
   - **Beats** cuts every 1/4, 1/8 or 1/16 at a **Tempo** you type (30 to 300) or **Detect**; **÷2** and **×2** fix a half or double guess.
   - **Equal** makes as many chops as you ask (2 to 64).

   The cuts show on the waveform: click to add one, drag to move it, double-click to remove it. Click a chop's number to hear it.
4. **Preview** plays exactly what the FM-1 will play (the page encodes it as the FM-1 stores it). Then click **Write 8 chops to SAMPLE1** (or **Write to SAMPLE1 (one chop)**).

The chops are named after the file (`LOOP 1`, `LOOP 2` ...). The page says how many did not fit: no room left, or more than 16 chops.

### Add a chop, replace a chop

- **Add a chop...** adds a sound file as the sample's next chop, for a kit made of separate hits. You can chop that file too: each piece is added as the next chop.
- **Replace...** on a chop puts a sound file in its place. The other chops stay exactly as they were.

### Writing and limits

- **Load a sound**, **Add a chop** and **Replace** write at once. **Moving**, **renaming** and **deleting** chops wait for **Write SAMPLE1**: the card says it has changes, **Undo changes** reads the sample back, and **Save as file** keeps it.
- Every write sends **the whole sample** with a progress bar and **Cancel**. The FM-1 shows `UPLOAD SAMPLE1` and must be **stopped**.
- Until an upload is complete, the sample reads as empty. A cancelled upload, a pulled cable or a power cut leaves the sample empty, never half written. The page keeps the sample so you can write it again or save it as a file.
- **Back up** saves a sample to a `.fsmp` file, and **Restore...** puts one into any of the four. **Rename...** names the sample (8 characters, the name the FM-1 shows). **Clear** empties it.
- A sample never spills past its own room. The projects' variations and lock banks next to SAMPLE2 and SAMPLE4 stay safe, and a firmware update leaves the samples alone.
- Room: SAMPLE1 holds 44 KiB, SAMPLE2 48 KiB, SAMPLE3 16 KiB and SAMPLE4 68 KiB (seconds per rate are in Sounds, Samples). Each chop past the first uses a little room for its name and start table.
- A sample made elsewhere is listed by its sounds, for example a multi-zone sample from upstream Felucca. Changing it lays it out again as plain chops, after asking. Samples from before 1.0.0 load and play as they did.
- START, END and LOOP work within whichever chop CHOP plays, over that chop's own length.
- **Cuts made on the FM-1** (CHOP EDIT) are kept in the sample's flash. The strip and the chop list show them, and **Play** plays each chop. **Back up** keeps them and **Restore...** brings them back. Writing that sample from the page clears them, and the chops become the ones you wrote. Restoring a backup that has cuts to older firmware fails (`BAD LENGTH`).

## Limits and messages

- **Stopped only:** project restores and copies, and sample writes need the FM-1 stopped. Otherwise the FM-1 answers "Stop the FM-1 (PLAY), then try again. Nothing was written."
- **Clock out:** while the FM-1 plays with SYNC (MIDI clock out) on, a big transfer could make the clock jitter. The page asks "Clock out may jitter during the transfer - stop first?" with **Stop**, **Continue** and **Cancel**. Stop asks you to press STOP on the FM-1 and starts the transfer when it stops.
- **Another restore running:** "Writing <what> to the FM-1 (<owner> tab)": wait for it.
- **FM-1 busy (update?):** the FM-1 answered nothing (an update, or the cable). The editor waits and asks again by itself; after about two minutes it stops, and you click **Reconnect**.
- **No flash this boot** (`NO FLASH`): power-cycle the FM-1.
- **Restores and writes are all-or-nothing:** a cancel, an error or a power cut keeps the old data.

## Troubleshooting the editor

| Symptom | Fix |
| --- | --- |
| "This browser has no Web MIDI" | Use Chrome, Edge or Opera (desktop or Android) or Firefox. Safari cannot. |
| "MIDI access was refused" | Allow MIDI **with SysEx** for the page in the browser's site settings, then Connect again. |
| "No FMPC3000 found" | Plug in the FM-1 by USB (Bluetooth is not an editor link), close other programs that hold its MIDI port, Connect again. If it shows under another name, click **Search other MIDI ports**. |
| "This FM-1 does not answer the editor" | It runs the stock firmware, Felucca or a Hortator, or it is updating. Install FMPC3000 from the installer link. |
| "The FM-1 is in update mode" | Finish the update in the installer, then connect again. |
| "...runs a newer FMPC3000" | Use the editor from that firmware's release. |
| "The editor is open in another tab" | Use it there, or click **Use here**. |
| A tab is missing | The firmware lacks that feature; update the FM-1. |
| A write is refused | Stop the FM-1 first; read the message under the buttons. |
