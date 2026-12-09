# Troubleshooting
<!--blurb: Symptoms, causes and fixes; every message the screen can show.-->

## Common problems

| Symptom | Cause and fix |
| --- | --- |
| No sound from a track | The track is muted (MUTE screen: hold [[GLO]]), a solo is active (MUTE screen top keys, or the SMC-Mixer), LEVEL is `MUTE`/0, its pattern is empty, or its PRIO LOW voice was shed. A track on an empty sample (CHOP shows `--`), or a PLAY CHOP step or pad past the sample's last chop, is silent. |
| A mute does not land | MUTE is NEXT BAR: it blinks and lands on the next downbeat. |
| REC did not start playing | By design: [[REC]] arms only; [[PLAY]] starts the transport. |
| `STOP TO EDIT` / `STOP TO LOAD` / `STOP TO SAVE` / `STOP TO PASTE` | You are playing a song or the transport is running. Stop first. |
| A step does not toggle | It toggles on a short tap only: held 0.3 s or with a knob turned it does not toggle off. |
| Knobs do nothing but the PERFORM macros | The PERFORM screen is up (FX held, or PAGE mode). Press a page button or [[HOME]]. |
| A knob effect is stuck on | PERFORM FILTER, CRUSH, THROW and DEPTH switch off when FX is released; one set by a learned MIDI CC stays on until the CC turns it back to 0 (an inverted `FX` in the top bar). TOOLS `INIT*` switches them off. |
| LFO or lock seems to ignore a knob | FILTER TYPE, INSERT TYPE, RESON MODEL, WAVE, DEST and SRC cannot be locked or recorded (CUT cannot be locked either); of them only RESON MODEL cannot be MIDI-learned. |
| `RESON: 4 TRACKS MAX` / `CHORD: 2 TRACKS MAX` / `MODAL: 2 TRACKS MAX` | The resonator limits. |
| Red CPU icon | An audio block took over 85 %; a voice was stopped. Set less important tracks to PRIO LOW, reduce RESON or SLICER. |
| Sound stutters with Bluetooth on | A saved device that is not connected is searched for again and again: FORGET it or switch BLUETOOTH OFF. |
| No `FMPC3000` in the DAW | macOS may keep an older cached name (Hortator, Felucca or FM-1) for an FM-1 it has seen: look for that. A computer may list FMPC3000 and FMPC3000 8ch as two devices after switching 2 CH / 10 CH: choose the one shown. Windows may not accept 10 CH: use 2 CH. |
| MIDI notes play nothing | Check GLO CH (10 by default) and ROUT (NOTE needs the track's NOTE to match; SEL plays the selected track; TRACK uses channels 1 to 8). |
| The FM-1 follows no tempo | GLO CLK is INT; set USB, TRS or BLE to follow a clock. |
| A project says `LOAD FAILED` at power-on | The last-saved slot is empty or unreadable: YES forgets it. FMPC3000 does not load Hortator's projects. |
| FMPC3000 is unstable or crashes | Use a safe start (hold [[SEQ]] while powering on), then install the plain version or go back to stock. |
| The FM-1 will not answer the installer | Try a safe start. If both the installer and M-UPGRADE fail, see *Install, update and recovery*. |

## Screen messages

| Message | Meaning |
| --- | --- |
| `T3 REC ARMED` / `T3 REC OFF` | recording state (the selected track armed / disarmed) |
| `STEP REC nn` | step record at step nn |
| `LOCK STEP n`, `STEP n LOCKS CLEARED`, `STEP n ALL CLEARED`, `LOCKS FULL`, `MOTION FULL`, `LOCKS LOST`, `VARIATIONS LOST` | parameter locks and motion |
| `MIDI LEARN ON`, `LEARN: TURN OR PRESS`, `LEARN DONE`, `LEARN FULL`, `CC NOT LEARNABLE`, `NOT LEARNABLE`, `CLEAR ALL LEARNED?` | MIDI LEARN |
| `CUE>B3`, `VARIATIONS FULL`, `STOP SONG TO CUE`, `SAVE C FIRST` | live cue |
| `DISCARD EDITS?`, `OVERWRITE B*?`, `RENAMED (SAVE TO KEEP)`, `AGAIN: <action>` | projects and tools |
| `USB RECONNECT: 10 CH`, `CLK USB PAUSED` | USB audio mode switch |
| `10 CH OFF WHILE BT ON`, `POWER OFF FOR 10 CH` | the Bluetooth version: USB audio is 2 CH once Bluetooth is on, until power-off |
| `BT CONNECTED`, `BT LOST`, `BT AUTOSTART SKIPPED`, `WAITING FOR A HOST`, `NOTHING FOUND` | Bluetooth |
| `FM-LINK: LEADING` / `FM-LINK: FOLLOWING`, `FOLLOWING LINK` | FM-Link |
| `NO RF TRIM IN FLASH`, `BT START TIMEOUT` | Bluetooth cannot start: this FM-1 lacks RF data, or switch off and on |
| `SAMPLE4 SHORTENED TO 68K`, `SAMPLE2 SHORTENED TO 48K`, `SAMPLE4 CLAMP FAILED`, `SAMPLE2 CLAMP FAILED`, `SAMPLE4 ERROR: NO SAVE` | a sample that ran into the projects' space was trimmed or refused at power-on |
| `RESTORING`, `UPLOAD SAMPLE1` (SAMPLE2 to SAMPLE4), `UPDATE THE FM-1 FIRST`, `NO FLASH` | web editor transfers and refusals (see Web editor) |
| `CHOP 5/12`, `SOLO: TOGGLE`, `SOLO: MOMENTARY`, `COPIED A`, `PASTE UNDONE` | SAMPL chop, solo mode, project copy |
| `CHOPS WRITTEN`, `WRITE FAILED`, `STOP FIRST`, `REVERTED`, `TOO SHORT`, `NOT IN ORDER: USE EQUAL`, `EMPTY` | CHOP EDIT and the SAMPLES list (see Sounds) |
| `SAFE START`, `NO AUDIO - USB UPDATE READY` | safe start screen |
| `FELUCCA CRASH` | the firmware crashed; power off and use a safe start |

## Known issues

- The Bluetooth version is experimental; while Bluetooth is on the audio has less headroom, and a saved but absent device can make the sound stutter.
- 10 CH USB audio may not work on Windows.
