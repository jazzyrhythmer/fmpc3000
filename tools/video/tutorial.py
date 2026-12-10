#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The tutorial "Making your first boom bap beat" on the FM-1 with FMPC3000 (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md
Task 7; the manual's appendix docs/manual/23-first-beat.md walks the same steps). Project C (the user's backup), its
patterns cleared (its sounds, effects, mix and duck kept), is played in again key by key on the real firmware
(tests/video_render.c); its variation 1 and every parameter must come out as C's
(check: tools/video/tutorial.py check). Then the PERFORM keys in time and project A, house, to end.
  tools/video/tutorial.py script            writes tools/video/scripts/tutorial.txt (the FM-1's hand) and its chapters
  tools/video/tutorial.py render            the renderer on it -> build/video/tutorial
  tools/video/tutorial.py check             the built variation 1 against project C (video_dump)
  tools/video/tutorial.py yt|short          the MP4s
  tools/video/tutorial.py shots             the manual's screens (docs/manual/img/23-*.png)
  tools/video/tutorial.py thumbs            the YouTube and Instagram thumbnails"""
import json
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools/video/scripts/tutorial.txt"
RENDER = ROOT / "build/video/tutorial"
OUT = ROOT / "build/video/out"
BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25]        # the black keys (F#3 G#3 A#3 C#4 D#4 F#4 G#4 A#4 C#5 D#5 F#5)
VEL = [8, 16, 24, 32, 40, 48, 56, 64, 72, 80, 88, 96, 104, 112, 120, 127]
BAR = 240.0 / 94                                         # a bar at 94 BPM (16 steps); T8's 64 steps: a phrase, 4 bars
FRAME = 1 / 30
def _ids(start):
    """the enum's names and values in firmware/src/core.h (the per-track or global parameters)"""
    src = (ROOT / "firmware/src/core.h").read_text()
    body = re.sub(r"/\*.*?\*/", "", src[src.index(start):].split("};")[0], flags=re.S).split("{", 1)[1]
    out, i = {}, 0
    for tok in (x.strip() for x in body.split(",")):
        if not tok:
            continue
        if "=" in tok:
            tok, e = (x.strip() for x in tok.split("="))
            m = re.match(r"(\w+) \+ (\w+)", e)
            i = out[m.group(1)] + (8 if m.group(2) == "LF_N" else int(m.group(2))) if m else int(e)
        out[tok] = i
        i += 1
    return out


PID = _ids("enum {                          /* per-track parameters */")
GID = _ids("enum {                          /* global parameters */")
# a knob swept one click a frame for F frames moves SWEEP[F] (ui_input.c accel; measured on the renderer)
SWEEP = {1: 1, 2: 2, 3: 4, 4: 7, 5: 10, 6: 12, 7: 14, 8: 18, 9: 21, 10: 23, 11: 26, 12: 28, 13: 30, 14: 33, 15: 36,
         16: 39, 17: 41, 18: 44, 19: 47, 20: 50, 21: 52, 22: 55, 23: 59, 24: 61, 25: 63, 26: 66, 27: 70, 28: 73,
         29: 75, 30: 78, 31: 80, 32: 84, 33: 86, 34: 88, 35: 91, 36: 95, 37: 97, 38: 99, 39: 103, 40: 106}


class Hand:
    """the FM-1 played on a clock: each action writes its script lines and moves the time on"""

    def __init__(self):
        self.t, self.lines, self.marks, self.chapters = 0.5, [], {}, []
        self.key = {}                                    # each track's last played chop (track_t key_nt), 0-based
        self.trk, self.bank = 0, 0
        self.fam, self.seq, self.fx = "HOME", 0, 0       # the page family shown; the SEQ and FX pages last used
        self.tp = None                                   # when PLAY started the sequencer: the bar grid from it
        self.trims = []                                  # the Short's cuts inside a chapter (hold): whole beats

    def play(self, gap=0.0):
        """PLAY on a frame: the bars count from here"""
        self.t = round(self.t * 30) / 30
        self.tp = self.t
        self.btn("PLAY", gap)

    def bar(self, every=1, beat=0):
        """on to the next bar line (every 4: the next phrase, where a queued variation or slot comes in), plus beats"""
        if self.tp is not None:
            L = BAR * every
            n = -(-(self.t - self.tp - beat * BAR / 4 - 1e-6) // L)
            self.t = self.tp + n * L + beat * BAR / 4

    def step(self, i):
        """the chapter's i-th step (from 1) is shown as the one being done from now"""
        self.chapters[-1].setdefault("step_t", []).append(round(self.t - self.chapters[-1]["t"], 2))

    def at(self, verb, gap=0.0):
        self.lines.append(f"{self.t:.2f} {verb}")
        self.t += gap

    def wait(self, s):
        self.t += s

    def hold(self, s, keep=0.6):
        """a wait the Short shows only keep of: the rest, whole beats (the groove runs on over the cut), is cut"""
        n = int((s - keep) // (BAR / 4))
        if n > 0:
            self.trims.append((round(self.t + keep, 3), round(self.t + keep + n * BAR / 4, 3)))
        self.t += s

    def mark(self, name):
        self.marks[name] = round(self.t, 2)

    def chapter(self, cid, title, pause=2.0, every=1, **kw):
        """a chapter starts on a bar line (once the beat plays), after two whole bars of what the last one made:
        its title shows, the hand waits for it to be read"""
        if self.chapters:
            self.chapters[-1]["done"] = round(self.t, 4)  # where the last one's work ended (the Short cuts there)
        if self.tp is not None:
            self.bar()
            self.t += 2 * BAR
        self.bar(every)
        self.chapters.append(dict(id=cid, title=title, t=round(self.t, 4), **kw))
        self.t += pause

    def btn(self, b, gap=0.45):
        self.at(f"btn {b}", gap)
        if b in ("HOME", "EDIT", "FX", "SEQ", "SAVE", "GLO", "LFO"):
            self.fam = b

    def seq_to(self, p):
        """SEQ page p (0 STEP 1/5, 1 PATTERN 2/5, 2 PATTERN 3/5): SEQ opens the family where it was left, SELECT
        turns its pages"""
        if self.fam != "SEQ":
            self.btn("SEQ", 0.4)
        self.turn("SELECT", p - self.seq, 0.4)
        self.seq = p

    def fx_to(self, p):
        """FX page p (0 FILTER 1/8, 2 FX 3/8, 3 INSERT 4/8), as seq_to"""
        if self.fam != "FX":
            self.btn("FX", 0.4)
        self.turn("SELECT", p - self.fx, 0.4)
        self.fx = p

    def turn(self, role, n, gap=0.3):
        if n:
            self.at(f"turn {role} {n}", abs(n) * 0.1 + gap)

    def track(self, k):                                  # ALGORITHM picks the track on the SEQ pages
        self.turn("ALGO", k - self.trk, 0.35)
        self.trk = k

    def tap(self, n, gap=0.45):                           # a step on, its chop the one played last
        self.at(f"step {n}", gap)

    def edit(self, n, chop=None, velo=None, nudge=0, prob=None, cur=None, probd=0):
        """hold step n and set it: chop (1..16, from cur, else the last played), VELO, NUDGE, PROB (%, or probd
        detents from 100 %: past it come 1-SHOT and the A/B codes)"""
        k = self.trk
        self.at(f"stepdown {n}", 0.25)
        if chop is not None:
            base = cur if cur is not None else self.key.get(k, 0) + 1
            self.turn("K1", chop - base, 0.15)
            self.key[k] = chop - 1
        if velo is not None:
            self.turn("K2", VEL.index(velo) - VEL.index(96), 0.15)
        self.turn("K3", nudge, 0.15)
        if prob is not None:
            self.turn("K4", prob // 5 - 20, 0.15)        # PROB: 100 % is position 20, 5 % a detent
        self.turn("K4", probd, 0.15)
        self.at(f"stepup {n}", 0.45)

    def chops(self, row):
        """a CHOP track's 16 steps as in video_dump ("1..6..5...4.4..."): tapped when the chop is the last played,
        else held and turned to it"""
        for i, c in enumerate(row):
            if c == ".":
                continue
            ch = "0123456789ABCDEFG".index(c)
            if ch == self.key.get(self.trk, 0) + 1:
                self.tap(i + 1)
            else:
                self.edit(i + 1, chop=ch)

    def bank_to(self, b):
        while self.bank < b:
            self.btn("OCTUP", 0.35)
            self.bank += 1
        while self.bank > b:
            self.btn("OCTDN", 0.35)
            self.bank -= 1

    def knob(self, role, d, gap=0.3, to=None):
        """turn a knob by d units as a hand does, watching the screen (video_render seek): fast while far, then
        single clicks onto the value; to = (parameter, value), the parameter a P_ or G_ name (core.h)"""
        pid = PID[to[0]] if to[0].startswith("P_") else 1000 + GID[to[0]]
        self.at(f"seek {role} {pid} {to[1]}", max(0, abs(d) - 5) / 2.4 * FRAME + min(abs(d), 5) * 0.1 + 0.35 + gap)

    def live(self, row, gap=0.3, late=FRAME):
        """a take: the row ("1..6..5" one char a step: the white key, '.' none) played on the pads in time, from the
        next bar line, as many bars as the row is long; a row longer than a bar starts where the track is (its
        steps count from PLAY), so each hit lands on its own step"""
        bars = len(row) // 16
        self.bar(bars)                                   # (from the pattern's first bar: the row in its order)
        b = int(round((self.t - self.tp) / BAR)) % bars
        t0, ev = self.t, []
        for i in range(len(row)):                        # each hit held a short 16th (the same key twice in a row
            c = row[(b * 16 + i) % len(row)]             # is let go in between)
            if c != ".":
                n = "0123456789ABCDEFG".index(c)
                ev += [(t0 + i * BAR / 16 + late, f"stepdown {n}"), (t0 + i * BAR / 16 + late + 0.1, f"stepup {n}")]
        for t, a in sorted(ev):                          # (a hand a touch behind the beat)
            self.t = t
            self.at(a)
        tail = t0 + len(row) * BAR / 16 + 0.05 - self.t   # after the last hit: the Short skips the empty steps
        self.hold(tail, keep=0.5)
        self.t = t0 + len(row) * BAR / 16 + 0.05
        self.wait(gap)

    def keytap(self, k, hold=0.15, gap=0.4):
        self.at(f"keydown {k}", hold)
        self.at(f"keyup {k}", gap)


def build():
    h = Hand()
    h.at("load C", 1.5)                                  # project C: its sounds, effects, mix and duck

    # off camera, before the first chapter: C's patterns cleared (TOOLS 2/3: CLR*), its sounds kept
    h.btn("SAVE", 0.6)
    h.turn("SELECT", 1, 0.7)
    h.turn("K3", 2, 1.4)
    h.btn("HOME", 0.7)
    h.turn("SELECT", 26, 0.6)                            # (the tempo at 120, as a new project's: chapter 01 sets it)
    h.turn("K1", -7, 2.0)                                # T1 selected (C was saved on T6); the TEMPO popup gone
    h.mark("empty")

    h.chapter("start", "Tempo and a sample", kicker="01 / Start",
              caption="94 BPM, then T8. Hold EDIT: the top keys put a sample on the track, its key again shows it "
                      "as a waveform, and the white keys play its chops.",
              steps=["HOME, SELECT: 94 BPM", "KNOB 1 TRACK: T8", "Hold EDIT, top key 1: BREAK",
                     "Top key 1 again: its chops, on the white keys", "Top key 4: SAMPLECH, again: its chops"],
              chips=["94 BPM", "T8", "TOP 1-4 SAMPLE", "WHITE KEYS CHOPS"])
    h.step(1)
    h.turn("SELECT", -26, 1.0)                           # BPM 120 -> 94 (TRACKS)
    h.mark("bpm")
    h.step(2)
    h.turn("K1", 7, 0.8)                                 # TRACK T1 -> T8 (on SAMPLE4, SAMPLECH)
    h.trk = 7
    h.step(3)
    h.at("btndown EDIT", 0.9)                            # the SAMPLES list (held)
    h.keytap(BLACK[0], gap=1.0)                          # top key 1: T8 on BREAK
    h.step(4)
    h.keytap(BLACK[0], gap=0.5)                          # its key again: CHOP EDIT, the break as a waveform
    h.at("btnup EDIT", 0.6)                              # (the page stays until EDIT is tapped)
    for n in (1, 3, 4):                                  # its kick, snare and hat
        h.at(f"step {n}", 0.8)
    h.btn("EDIT", 0.6)                                   # a tap: out
    h.step(5)
    h.at("btndown EDIT", 0.6)
    h.keytap(BLACK[3], gap=0.9)                          # top key 4: back on SAMPLECH
    h.keytap(BLACK[3], gap=0.5)                          # again: CHOP EDIT
    h.at("btnup EDIT", 0.6)
    for n in (1, 6, 5, 4):                               # the chops the beat is made of
        h.at(f"step {n}", 0.8)
    h.mark("samples")

    h.chapter("cut", "Cut on the device", kicker="02 / CHOP EDIT",
              caption="START and END move a chop's cuts, EQUAL cuts the whole sample evenly. SAVE writes them; "
                      "a long EDIT puts them back.",
              steps=["White key 2: chop 2, it plays", "KNOB 1 START, KNOB 2 END", "KNOB 3 EQUAL: 8 even chops",
                     "Hold EDIT: REVERT, tap EDIT: out"],
              chips=["START", "END", "EQUAL", "REVERT"], pause=1.2)
    h.step(1)
    h.at("step 2", 0.9)
    h.step(2)
    h.turn("K1", 12, 0.3)                                # chop 2's start later ..
    h.at("step 2", 0.9)
    h.turn("K2", -12, 0.3)                               # .. and its end earlier: a shorter hit
    h.at("step 2", 1.0)
    h.step(3)
    h.turn("K3", -8, 0.4)                                # EQUAL (from 16) down to 8: eight even chops
    for n in (1, 2, 3, 4):
        h.at(f"step {n}", 0.6)
    h.mark("equal")
    h.step(4)
    h.at("btndown EDIT", 1.0)                            # held 0.6 s: REVERTED (the cuts as written)
    h.at("btnup EDIT", 0.6)
    h.at("step 1", 0.8)                                  # chop 1 again: T8's current chop
    h.btn("EDIT", 0.8)                                   # a tap: out of CHOP EDIT
    h.key[7] = 0

    h.chapter("chops", "The chops, played in", kicker="03 / T8 · SAMPLECH",
              caption="Four bars of chops, recorded live: arm T8 with REC, press PLAY and play the white keys in time. "
                      "QUANT puts each hit on its step.",
              steps=["SEQ twice: PATTERN, LEN 64: four bars", "HOME, REC: T8 REC ARMED",
                     "PLAY, then the chops on the white keys", "REC again: the take is kept"],
              chips=["LEN 64", "REC", "QUANT 1/16", "4 BARS"])
    h.step(1)
    h.btn("SEQ", 0.4)                                    # STEP 1/5
    h.btn("SEQ", 0.4)                                    # PATTERN 2/5
    h.at("sweep K1 3 24", 1.1)                           # LEN 16 -> 64 (accelerated, it stops at 64)
    h.seq = 1                                            # (SEQ pressed twice: PATTERN 2/5)
    h.step(2)
    h.btn("HOME", 0.6)                                   # TRACKS: the white keys are T8's pads once it is armed
    h.btn("REC", 0.8)
    h.step(3)
    h.play()                                             # the take from PLAY: bar 1 of the four first
    h.mark("t8_rec")
    h.live("1..6..5...4.4...1..6..5...4.4...1..6..5...4.4...3..3..3...3.3..1")
    h.step(4)
    h.btn("REC", 0.6)
    h.key[7] = 0
    h.mark("t8_take")

    h.chapter("kick", "Kick with ghost notes", kicker="04 / T1 · BREAK",
              caption="Chop 1 is the kick, played in. Then the ghost notes in step edit: hold a step, KNOB 2 VELO "
                      "softer, KNOB 4 PROB only sometimes.",
              steps=["ALGORITHM to T1, REC, play the kick", "SEQ: STEP, hold step 4: VELO 64, PROB 60 %",
                     "Step 11: VELO 48, step 16: a little late"],
              chips=["CHOP 1", "VELO 64", "PROB 60 %", "NUDGE +1"])
    h.step(1)
    h.track(0)
    h.btn("REC", 0.3)
    h.live("1..1...1..1..1.1")
    h.btn("REC", 0.4)
    h.mark("t1_take")
    h.step(2)
    h.seq_to(0)
    h.edit(4, velo=64, prob=60)
    h.mark("t1_ghost")
    h.step(3)
    h.edit(11, velo=48, prob=70)
    h.edit(16, velo=56, nudge=1, probd=10)               # PROB: an A/B code, 10 detents past 100 %
    h.wait(0.8)

    h.chapter("snare", "Snare on 2 and 4", kicker="05 / T2 · BREAK",
              caption="T2 on the break, chop 3 played in on 2 and 4. In step edit KNOB 1 changes a step's chop: "
                      "step 16 becomes chop 7, soft, late, only now and then.",
              steps=["ALGORITHM to T2 (the BREAK)", "HOME, REC: chop 3 on 2 and 4, and step 16",
                     "SEQ: hold step 16, KNOB 1: chop 7", "KNOB 2 VELO 56, KNOB 3 late, KNOB 4 PROB 30 %"],
              chips=["CHOP 3", "STEP EDIT", "CHOP 7", "PROB 30 %"])
    h.step(1)
    h.track(1)
    h.wait(0.6)
    h.step(2)
    h.btn("HOME", 0.4)
    h.btn("REC", 0.3)
    h.live("....3.......3..3")
    h.btn("REC", 0.4)
    h.key[1] = 2
    h.step(3)
    h.seq_to(0)
    h.at("stepdown 16", 0.4)
    h.turn("K1", 4, 0.5)                                 # its chop 3 -> 7
    h.step(4)
    h.turn("K2", VEL.index(56) - VEL.index(96), 0.15)
    h.turn("K3", 1, 0.15)
    h.turn("K4", 30 // 5 - 20, 0.15)
    h.at("stepup 16", 0.45)
    h.key[1] = 6
    h.mark("t2_done")
    h.wait(1.0)

    h.chapter("hats", "Hats, pushed late", kicker="06 / T4 · BREAK",
              caption="Two hat chops, 4 and 10, every other step, played in. SHIFT moves the whole track: +2 lays it back.",
              steps=["ALGORITHM to T4 (the BREAK)", "HOME, REC: chop 4 and chop 10 on the 8ths",
                     "SEQ: PATTERN, KNOB 4 SHIFT +2"],
              chips=["CHOP 4", "CHOP 10", "SHIFT +2"])
    h.step(1)
    h.track(3)
    h.wait(0.6)
    h.step(2)
    h.btn("HOME", 0.4)
    h.btn("REC", 0.3)
    h.live("4.4.4.A.4.A.4.A.")
    h.btn("REC", 0.4)
    h.mark("t4_steps")
    h.step(3)
    h.seq_to(1)                                          # PATTERN 2/5
    h.turn("K4", 2, 1.5)
    h.mark("t4_shift")

    h.chapter("swing", "The MPC swing", kicker="07 / SWG",
              caption="SWG per track on PATTERN 2/5: 58 % on the kick, the hats and T3, 62 % and SHIFT -1 on the snare. "
                      "PATTERN 3/5: SWRES 1/8 swings the hats on the 8ths. Then PLAY again, from the top.",
              steps=["PATTERN 2/5, KNOB 3: SWG", "T1, T3, T4: 58 %", "T2: 62 %, SHIFT -1", "PATTERN 3/5: SWRES 1/8 on T4",
                     "STOP, PLAY: the swing from the top"],
              chips=["SWG 58 %", "SWG 62 %", "SWRES 1/8", "96 PPQN"])
    h.step(1)
    h.turn("K3", 8, 0.8)                                 # T4
    h.mark("t4_swing")
    h.step(2)
    h.track(0)
    h.turn("K3", 8, 0.6)
    h.track(2)                                           # T3 (SFX, played in later)
    h.turn("K3", 8, 0.8)
    h.step(3)
    h.track(1)
    h.turn("K3", 12, 0.4)
    h.turn("K4", -1, 0.8)
    h.mark("t2_swing")
    h.step(4)
    h.track(3)
    h.seq_to(2)                                          # PATTERN 3/5
    h.turn("K1", 1, 0.8)                                 # T4 SWRES 1/8 (the user: the hats only; C has T2's too)
    h.step(5)                                            # a swing changed while playing moves the track's grid
    h.btn("PLAY", 0.8)                                   # (seq.c step_samples): STOP, PLAY, every track from step 1
    h.play()

    h.chapter("horns", "A horn stab and its echo", kicker="08 / T6 · HORNS",
              caption="T6 plays HORNS as a key sound, held and cut clean: PLAY KEY, ATK 10, SUS 100, REL 0. "
                      "32 steps long: a stab on step 1, three fading hits on page 2.",
              steps=["T6, EDIT: HORNS, PLAY KEY", "SOUND 5/5: ATK 10, SUS 100, REL 0",
                     "PATTERN: LEN 32; HOME, REC: step 1, 27, 29, 31", "SEQ, OCT+: page 2, VELO 80, 48, 24"],
              chips=["PLAY KEY", "ATK SUS REL", "LEN 32", "VELO 80 48 24"])
    h.step(1)
    h.track(5)
    h.btn("EDIT", 1.4)                                   # SOUND 1/5: SAMPLE2 HORNS, PLAY KEY
    h.mark("t6_sound")
    h.step(2)
    h.turn("SELECT", 4, 1.8)                             # SOUND 5/5: ATK SUS REL
    h.step(3)
    h.seq_to(1)
    h.knob("K1", 16, 0.4, to=("P_SLEN", 32))            # LEN 32
    h.btn("HOME", 0.4)
    h.btn("REC", 0.3)
    h.live("1.........................1.1.1.")
    h.btn("REC", 0.4)
    h.step(4)
    h.seq_to(0)
    h.bank_to(1)
    h.wait(0.4)
    h.edit(11, velo=80)
    h.edit(13, velo=48)
    h.edit(15, velo=24)
    h.mark("t6_done")
    h.bank_to(0)
    h.wait(0.6)

    h.chapter("sfx", "A bed of noise", kicker="09 / T3 · SFX",
              caption="T3 plays SFX once every two bars, swung like the kick, a little reverb under the beat.",
              steps=["T3: PATTERN 2/5, LEN 32", "HOME, REC: one hit on the bar"],
              chips=["LEN 32", "SWG 58 %", "SFX"])
    h.step(1)
    h.track(2)
    h.seq_to(1)
    h.knob("K1", 16, 0.6, to=("P_SLEN", 32))            # LEN 32 (its SWG set in chapter 07)
    h.step(2)
    h.btn("HOME", 0.4)
    h.btn("REC", 0.3)
    h.live("1" + "." * 31)
    h.btn("REC", 0.6)

    h.chapter("effects", "Effects, track by track", kicker="10 / FX",
              caption="Each track's FILTER, sends and INSERT, as project C has them: the kick darker, the hats "
                      "thinner, the horn filtered, driven, echoed and washed in reverb. FX, then ALGORITHM per track.",
              steps=["T1: FILTER LP, CUT 1.9 kHz, RESO 14", "T4: HP, CUT 251 Hz, RESO 9, ENV 6",
                     "T6: LP, CUT 1.8 kHz, RESO 50", "T6 FX: DST 5, DLY 35, REV 60", "T6 INSERT SOFT; T3 REV 15"],
              chips=["FILTER", "DST", "DLY", "REV", "INSERT"])
    h.step(1)
    h.track(0)
    h.fx_to(0)                                           # FILTER 1/8: TYPE CUT RESO ENV
    h.hold(1.6)
    h.step(2)
    h.track(3)
    h.hold(1.6)
    h.step(3)
    h.track(5)
    h.hold(1.6)
    h.step(4)
    h.fx_to(2)                                           # FX 3/8: DST CHO DLY REV
    h.hold(1.6)
    h.step(5)
    h.fx_to(3)                                           # INSERT 4/8: SOFT
    h.hold(1.4)
    h.track(2)
    h.fx_to(2)
    h.hold(1.4)
    h.mark("fx_done")

    h.chapter("mix", "The mix and the duck", kicker="11 / MIX",
              caption="TRACKS holds each level: T1, T4, T8 -2 dB, T2 -3, T3 +6, T6 -8. COMP ducks the beat under the "
                      "kick: SRC T1, the white keys mark the tracks it ducks.",
              steps=["HOME, TRACKS: KNOB 2 LEVEL per track", "HOME, SELECT: COMP 2/3; SRC T1, THRSH -22, REL 122",
                     "T4 to T8 ducked (their white keys)", "COMP 3/3: ATK 1.1", "T8: SOUND 5/5, ATK 5"],
              chips=["LEVEL", "COMP", "SIDECHAIN", "DUCK"])
    h.step(1)
    h.btn("HOME", 0.8)                                   # TRACKS: KNOB 1 TRACK, KNOB 2 LEVEL
    for k in (0, 1, 2, 3, 5, 7):
        h.track(k)
        h.wait(0.5)
    h.mark("levels")
    h.step(2)
    h.btn("HOME", 0.5)                                   # HOME 1/3
    h.turn("SELECT", 1, 0.4)                             # COMP 2/3: SRC THR RAT REL, the ducked tracks
    h.hold(1.4)
    h.step(3)
    h.hold(1.6, keep=0.9)
    h.mark("duck")
    h.step(4)
    h.turn("SELECT", 1, 0.4)                             # COMP 3/3
    h.hold(1.2)
    h.step(5)
    h.btn("EDIT", 0.4)                                   # T8's SOUND 5/5 (where EDIT was left)
    h.hold(1.2)
    h.mark("mix_done")
    h.wait(0.6)

    h.btn("HOME", 0.5)                                   # HOME 1/3, again: TRACKS, the whole beat
    h.btn("HOME", 0.6)
    h.at("dump")
    h.at("pdump")
    h.mark("mix")
    h.turn("ALGO", 7 - h.trk, 0.6)                       # T8, the chops, in focus for the beat (and the hook)
    h.trk = 7
    h.bar(4)
    h.mark("var1_full")                                  # variation 1 from a phrase's downbeat
    h.wait(0.3)
    h.at("dump")
    h.wait(BAR)                                          # (4 bars of it from var1_full: the videos open on them)

    h.chapter("fx", "The FX, in time", kicker="12 / PERFORM",
              caption="Hold FX for PERFORM: each key plays its effect while it is held. Let go on the downbeat.",
              steps=["Hold FX: the PERFORM page", "G#4 GATE on beat 3", "C#5 FLNGR on beat 3",
                     "B4 T.RVB on beat 4", "G#3 R1/16 on beats 3 and 4"],
              chips=["GATE", "FLNGR", "T.RVB", "R1/16"], pause=0.6)
    h.step(1)
    h.at("btndown FX", 0.0)                              # PERFORM: each key on beat 3 or 4, off on the downbeat
    h.mark("fx_on")
    for i, (k, beat) in enumerate(((15, 2), (20, 2), (18, 3), (3, 2))):  # G#4 GATE, C#5 FLANGER, B4 THROW
        h.bar(beat=beat)                                 # REVERB (its tail over the downbeat), G#3 REPEAT 1/16
        h.step(i + 2)
        h.at(f"keydown {k}")
        h.bar()
        h.t -= 2 * FRAME
        h.at(f"keyup {k}", 2 * FRAME)
    h.mark("perform")
    h.wait(0.5)
    h.at("btnup FX", 0.0)

    h.chapter("bonus", "Next project: house", kicker="13 / Project A",
              caption="Hold SAVE and press white key 1: slot A comes in where the 4 bars end. Then the tempo up to 114.",
              steps=["Hold SAVE, white key 1: slot A", "In where the 4 bars end", "TRACKS, SELECT: up to 114 BPM"],
              chips=["CUE A", "114 BPM", "HOUSE"], pause=0.4)
    h.step(1)
    h.at("btndown SAVE", 0.5)                            # the cue map
    h.keytap(0, gap=0.4)                                 # white key 1: slot A, queued
    h.at("btnup SAVE", 0.0)
    h.bar(4)
    h.step(2)
    h.mark("slot_a")
    h.wait(BAR)
    h.step(3)
    for _ in range(10):                                  # 94 -> 114 BPM over about 4 s, 2 at a time
        h.at("turn SELECT 2", 0.4)
    h.mark("bpm114")
    h.wait(1.0)
    h.chapter("end", "", kicker="")
    h.wait(10.0)
    h.at("end")
    return h


def write():
    h = build()
    SCRIPT.parent.mkdir(parents=True, exist_ok=True)
    SCRIPT.write_text("# tools/video/tutorial.py writes this file: the FM-1's hand in the tutorial\n" + "\n".join(h.lines) + "\n")
    (ROOT / "build/video").mkdir(parents=True, exist_ok=True)
    (ROOT / "build/video/tutorial_chapters.json").write_text(json.dumps({"chapters": h.chapters, "marks": h.marks, "play": h.tp, "trims": h.trims}, indent=1))
    print(f"tutorial: {len(h.lines)} lines, {h.t:.1f} s, {len(h.chapters)} chapters -> {SCRIPT}")
    return h


def render():
    write()
    RENDER.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([str(ROOT / "build/video/video_render"), str(ROOT / "build/video/in"), str(SCRIPT), str(RENDER)],
                       capture_output=True, text=True, check=True)
    (RENDER / "dump.txt").write_text(r.stdout)
    print(r.stdout.strip().splitlines()[-1])


def check():
    """the built beat (the dumps at the mix) against project C's: every track's row, settings and step details,
    then every parameter of every track and the globals (the mix, the sends, the duck)"""
    dumps = [x for x in (RENDER / "dump.txt").read_text().split("@ ")[1:] if "variation 1" in x.splitlines()[0]]
    ok = True
    for x in dumps:                                      # after the mix, and again when variation 1 comes back
        ok &= check_one(x.splitlines())
    return check_params() and ok


def pdump_of(text):
    return {(a[0], int(a[1])): int(a[2]) for a in (l.split() for l in text.splitlines())
            if len(a) == 3 and (a[0].startswith("P") or a[0] == "G") and a[1].isdigit()}


def check_params():
    built = pdump_of([x for x in (RENDER / "dump.txt").read_text().split("@ ")[1:] if "params" in x.splitlines()[0]][0])
    tmp = ROOT / "build/video/test/c_params"
    tmp.mkdir(parents=True, exist_ok=True)
    (tmp / "s.txt").write_text("0.5 load C\n1.0 pdump\n1.1 end\n")
    c = pdump_of(subprocess.run([str(ROOT / "build/video/video_render"), str(ROOT / "build/video/in"), str(tmp / "s.txt"),
                                 str(tmp)], capture_output=True, text=True, check=True).stdout)
    name = {v: k for k, v in PID.items()}
    gname = {v: k for k, v in GID.items()}
    skip = {GID[g] for g in ("G_SLOT", "G_BPM") if g in GID}     # the slot shown; the tempo (in the dump's head)
    allow = {("P2", PID["P_SWRES"])}                      # T2 SWRES 1/16 (user 2026-12-10: 1/8 on the hats only)
    bad = [k for k in c if k in built and built[k] != c[k] and not (k[0] == "G" and k[1] in skip) and k not in allow]
    for k in bad:
        n = gname.get(k[1], k[1]) if k[0] == "G" else name.get(k[1], k[1])
        print(f"  {k[0]} {n}: built {built[k]}, C {c[k]}")
    print("tutorial check: every parameter is project C's" if not bad else f"tutorial check: {len(bad)} parameters differ")
    return not bad


def check_one(d):
    head, built = d[0], d[1:]
    c = subprocess.run([str(ROOT / "build/video/video_dump"), str(ROOT / "build/video/in"), "C"], capture_output=True,
                       text=True, check=True).stdout
    want = c.split("== VARIATION 1 ==")[1].split("== VARIATION")[0].strip().splitlines()
    norm = lambda ls: [l for l in ls if l.strip() and not l.startswith("video_render")]
    a, b = norm(built), norm(want)
    if "BPM 94," not in head:
        a.insert(0, head)
        b.insert(0, "BPM 94")
    bad = [(x, y) for x, y in zip(a, b) if x != y] + ([("(lines)", f"{len(a)} vs {len(b)}")] if len(a) != len(b) else [])
    for x, y in bad:
        print(f"  built: {x}\n  C:     {y}")
    print(f"tutorial check @ {head.split()[0]} s:", "variation 1 is project C's" if not bad else f"{len(bad)} differences")
    return not bad


TITLE = "Making your first boom bap beat on FM-1 with FMPC3000"
HOOK = 4 * BAR                                           # both cuts open on the finished beat: 4 bars


def plan():
    return json.loads((ROOT / "build/video/tutorial_chapters.json").read_text())


END_NOTE = "This beat, step by step: the manual's appendix, Making your first boom bap beat."
SHORT_NOTE = "The full video adds a house project. Step by step: the manual's appendix."


def scene(t0, t1, src, ch, layout="mag", **kw):
    """an output range [t0, t1) showing the render from src; the chapter's steps light from their step_t on"""
    d = {"layout": layout, "t0": round(t0, 3), "t1": round(t1, 3), "src": round(src, 3), **kw}
    for k in ("kicker", "title", "caption", "steps", "page", "toc", "features"):
        if ch.get(k):
            d[k] = ch[k]
    if ch.get("chips"):
        d["keys"] = d["chips"] = ch["chips"]
    if ch.get("step_t"):
        d["step_t"] = [round(x - (src - ch["t"]), 3) for x in ch["step_t"]]
    return d


def scenes(fmt):
    p = plan()
    ch, m = p["chapters"], p["marks"]
    for i, c in enumerate(ch):
        c["page"] = f"{i + 1:02d}"
    by = {c["id"]: c for c in ch}
    full = m["var1_full"]                                # variation 1 from a phrase's downbeat, T8 selected
    cover = {"title": TITLE,
             "caption": "Project C's sounds, its patterns cleared: the 94 BPM beat played in, key by key, on the real firmware.",
             "toc": [(f"{i + 1:02d}", c["title"])
                     for i, c in enumerate(ch) if c["id"] != "end"]}
    end_t = json.loads((RENDER / "info.json").read_text())["seconds"]
    if fmt == "yt":
        c0 = ch[0]["t"]
        out = [scene(0, HOOK, full, cover, "cover", fade_out=0.6)]
        for i, c in enumerate(ch):
            a = HOOK + c["t"] - c0
            b = HOOK + ((ch[i + 1]["t"] if i + 1 < len(ch) else end_t) - c0)
            out.append(scene(a, b, c["t"], c, "end" if c["id"] == "end" else "mag",
                             **({"note": END_NOTE} if c["id"] == "end" else {})))
        return out
    # the Short (under 3 minutes): the chapters up to the mix, each from its title (less 3 beats of its pause once
    # the beat plays) to where its work ends, the cut on the beat grid so the groove runs on; PERFORM and the house
    # project are the full video's. Its chapters are numbered again.
    keep = [c for c in ch if c["id"] not in ("bonus", "end")]
    beat = BAR / 4
    for i, c in enumerate(keep):
        c["page"] = f"{i + 1:02d}"
        if c.get("kicker"):
            c["kicker"] = re.sub(r"^\d+ /", f"{i + 1:02d} /", c["kicker"])
    cover = dict(cover, toc=[(c["page"], c["title"]) for c in keep])
    cut = [(full, HOOK, cover, "cover", {"fade_out": 0.6})]
    PH = 4 * BAR                                        # a phrase: the beat (T8's 64 steps) repeats on it
    for c in keep[:-1]:                                 # (the PERFORM chapter: after the mix, below)
        playing = c["t"] > p["play"]
        src = c["t"] + (3 * beat if playing else (2.0 if c["id"] == "start" else 1.0))
        end = (p["marks"]["mix_done"] if c["id"] == "mix" else c["done"]) + 0.3   # (the mix: not the wait for
                                                                                  # the phrase after it)
        if end > p["play"]:                              # on the beat grid from PLAY
            end = p["play"] + -(-(end - p["play"]) // beat) * beat
        tr = [x for x in p.get("trims", []) if src < x[0] and x[1] < end]
        a0, el = src, 0.0                               # (the sound runs on from the chapter's start: only the
        pieces = []                                     # screen skips the rest of a hold; user 2026-12-10)
        for j, (a_, b_) in enumerate(tr):
            pieces.append([src, a_ - src, c, "mag", {"asrc": a0 + el, **({"cont": 1} if j else {})}])
            el += a_ - src
            src = b_
        pieces.append([src, end - src, c, "mag", {"asrc": a0 + el, "cont": 1} if tr else {}])   # (cont: the page
        if c["id"] == "mix":                            # stays, no fade at the cut)
            # from the mix to the end the beat never stops (user 2026-12-10): the mix's sound runs on from its start
            # until PERFORM's, whole phrases later in the render, is in the same place of the phrase: the cut
            # there is seamless. The mix's last page stays up until then.
            pieces[-1][4] = {"asrc": a0 + el, "cont": 1}
            fx = keep[-1]
            sf0 = m["fx_on"] - 0.4                      # PERFORM from just before FX is held
            shown = sum(x[1] for x in pieces)
            n = int((sf0 - a0 - shown) // PH)           # phrases skipped: the most that leave the mix all shown
            pieces[-1][1] += (sf0 - n * PH - a0) - shown
            cut += [tuple(x) for x in pieces]
            fx_end = fx["done"]
            cut.append((sf0, fx_end - sf0, fx, "mag", {}))
            cut.append((fx_end, None, {}, "end", {"note": SHORT_NOTE}))   # (under the back page, the beat on to
            break                                       # 2:59, fading out: SHORT_FADE)
        cut += [tuple(x) for x in pieces]
    n = sum(d for _, d, *_ in cut[:-1])
    cut[-1] = (cut[-1][0], SHORT_LEN - n) + cut[-1][2:]
    out, t = [], 0.0
    for src, dur, c, lay, kw in cut:
        out.append(scene(t, t + dur, src, c, lay, **kw))
        t += dur
    return out


SHORT_LEN, SHORT_FADE = 179.0, 4.0                      # the Short to 2:59, its sound's long fade (user 2026-12-10)


def cut_audio(sc, out, xf=0.012, fade=1.5):
    """the render's own sound, cut as the scenes are (each scene's src onward; the cuts on bar lines), 12 ms
    crossfades at the joints; a scene's fade_out ends its sound; the last fade s fade out"""
    import array
    import wave
    w = wave.open(str(RENDER / "audio.wav"))
    sr, ch = w.getframerate(), w.getnchannels()
    a = array.array("h", w.readframes(w.getnframes()))
    res, nx = array.array("h"), int(xf * sr)
    prev_end = None
    for i, s in enumerate(sc):
        n0 = int(round(s.get("asrc", s["src"]) * sr))   # asrc: the sound from there (a cut that skips screen only)
        n = int(round(s["t1"] * sr)) - int(round(s["t0"] * sr))
        cont = prev_end is not None and abs(n0 - prev_end) <= 2 and "asrc" in s
        prev_end = n0 + n
        seg = a[n0 * ch:(n0 + n) * ch]
        seg.extend([0] * (n * ch - len(seg)))
        if s.get("fade_out"):
            nf = int(s["fade_out"] * sr)
            for j in range(nf):
                g = (1 - j / nf) ** 2
                for c in range(ch):
                    q = (n - nf + j) * ch + c
                    seg[q] = int(seg[q] * g)
        if i and not cont:
            for j in range(nx * ch):
                k = (j // ch) / nx
                q = len(res) - nx * ch + j
                res[q] = int(res[q] * (1 - k) + seg[j] * k)
            seg = seg[nx * ch:]
        res.extend(seg)
    nf = int(fade * sr)
    n = len(res) // ch
    for i in range(nf):
        for c in range(ch):
            res[(n - nf + i) * ch + c] = int(res[(n - nf + i) * ch + c] * (1 - i / nf) ** 2)
    o = wave.open(str(out), "wb")
    o.setnchannels(ch)
    o.setsampwidth(2)
    o.setframerate(sr)
    o.writeframes(res.tobytes())
    o.close()


def video(fmt):
    import compose
    sc = scenes(fmt)
    OUT.mkdir(parents=True, exist_ok=True)
    wav = OUT / f"tutorial_{fmt}.wav"
    cut_audio(sc, wav, fade=SHORT_FADE if fmt == "short" else 1.5)
    W, H = (1920, 1080) if fmt == "yt" else (1080, 1920)
    mp4 = OUT / f"fmpc3000-first-boombap-{'youtube' if fmt == 'yt' else 'shorts'}.mp4"
    enc = subprocess.Popen([str(ROOT / "build/video/encode"), str(W), str(H), "30", str(wav), str(mp4)], stdin=subprocess.PIPE)
    compose.run(sc, RENDER, fmt, out=enc.stdin)
    enc.stdin.close()
    if enc.wait():
        sys.exit(1)
    if fmt == "yt":                                      # the chapters for the YouTube description
        mmss = lambda x: f"{int(x) // 60}:{int(x) % 60:02d}"
        lines = [f"{mmss(s['t0'])} {s.get('title') or 'Credits'}" for s in sc if s["layout"] != "end"]
        (OUT / "fmpc3000-first-boombap-chapters.txt").write_text("\n".join(lines) + "\n")
        print("\n".join(lines))


SHOTS = [("clean", "empty", -0.3), ("t8-take", "t8_take", 1.2), ("kick-ghost", "t1_ghost", -0.55),
         ("snare", "t2_done", -0.55), ("hats-shift", "t4_shift", -0.3), ("swing", "t2_swing", -0.3),
         ("horns", "t6_sound", -0.1), ("duck", "duck", -0.1), ("perform", "perform", -1.0)]


def shots():
    """the appendix's screens (docs/manual/img/23-*.png) from the render's frames, as tests/run_drum_tests.sh makes
    the manual's: 480 x 480, 16 colours"""
    from PIL import Image
    m = plan()["marks"]
    raw = (RENDER / "frames.rgb565").read_bytes()
    for name, mark, dt in SHOTS:
        f = int(round((m[mark] + dt) * 30))
        im = Image.frombytes("RGB", (240, 240), raw[f * 115200:(f + 1) * 115200], "raw", "BGR;16")
        im.resize((480, 480), Image.NEAREST).quantize(colors=16).save(ROOT / f"docs/manual/img/23-{name}.png", optimize=True)
    print(f"tutorial: {len(SHOTS)} screens -> docs/manual/img/23-*.png")


def thumbs():
    """the thumbnails: YouTube 1280 x 720, the Instagram Reels cover 1080 x 1920 (its middle 3:4 shows in the grid)"""
    import compose
    from PIL import Image
    src = plan()["marks"]["var1_full"] + 1.0
    spec = {"layout": "thumb", "t0": 0, "t1": 3, "src": src, "title": "First boom bap beat",
            "kicker": "on FM-1 with FMPC3000", "badge": "94\nBPM", "ghost": "Boom bap",
            "card": str(ROOT / "build/video/assets/mpc3000-cut.png"), "card_cap": "The swing of the MPC3000",
            "folio_l": "FMPC3000 · Tutorial", "folio_r": "M-VAVE FM-1 · Version 0.1.0",
            "tags": ["CHOPS", "GHOST NOTES", "MPC SWING", "HORNS", "FX"]}
    tmp = ROOT / "build/video/test"
    for fmt, name, size in (("yt", "youtube", (1280, 720)), ("short", "instagram", (1080, 1920))):
        compose.run([spec], RENDER, fmt, out=str(tmp), only=[60])
        im = Image.open(tmp / f"{fmt}_00060.png").convert("RGB").resize(size, Image.LANCZOS)
        im.save(OUT / f"fmpc3000-first-boombap-thumb-{name}.jpg", quality=92)
    print(f"tutorial: thumbnails -> {OUT}/fmpc3000-first-boombap-thumb-*.jpg")


def frames(fmt, at):
    """test frames: one PNG per output second in AT, into build/video/test"""
    import compose
    sc = scenes(fmt)
    compose.run(sc, RENDER, fmt, out=str(ROOT / "build/video/test"), only=[int(float(x) * 30) for x in at])


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "script"
    if cmd in ("yt", "short"):
        video(cmd)
    elif cmd == "frames":
        frames(sys.argv[2], sys.argv[3:])
    else:
        {"script": write, "render": render, "check": check, "shots": shots, "thumbs": thumbs}[cmd]()
