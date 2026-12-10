#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The tutorial "Making your first boom bap beat" on the FM-1 with FMPC3000 (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md
Task 7; the manual's appendix docs/manual/23-first-beat.md walks the same steps). Project C (the user's backup) is
built from an empty kit, key by key, on the real firmware (tests/video_render.c); its variation 1 must come out as C's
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


class Hand:
    """the FM-1 played on a clock: each action writes its script lines and moves the time on"""

    def __init__(self):
        self.t, self.lines, self.marks, self.chapters = 0.5, [], {}, []
        self.key = {}                                    # each track's last played chop (track_t key_nt), 0-based
        self.trk, self.bank = 0, 0
        self.tp = None                                   # when PLAY started the sequencer: the bar grid from it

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

    def mark(self, name):
        self.marks[name] = round(self.t, 2)

    def chapter(self, cid, title, pause=2.0, every=1, **kw):
        """a chapter starts on a bar line (once the beat plays), after two whole bars of what the last one made:
        its title shows, the hand waits for it to be read"""
        if self.tp is not None:
            self.bar()
            self.t += 2 * BAR
        self.bar(every)
        self.chapters.append(dict(id=cid, title=title, t=round(self.t, 4), **kw))
        self.t += pause

    def btn(self, b, gap=0.45):
        self.at(f"btn {b}", gap)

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

    def keytap(self, k, hold=0.15, gap=0.4):
        self.at(f"keydown {k}", hold)
        self.at(f"keyup {k}", gap)


def build():
    h = Hand()
    h.at("load B", 1.5)                                  # an unused slot (build/video/in_tut: the samples and A only)

    # off camera, before the first chapter: slot B's demo kit cleared (TOOLS 2/3: INIT*, CLR*)
    h.btn("SAVE", 0.6)
    h.turn("SELECT", 1, 0.7)
    h.turn("K4", 2, 1.2)
    h.turn("K3", 2, 1.4)
    h.btn("HOME", 0.7)
    h.mark("empty")

    h.chapter("start", "Tempo and a sample", kicker="01 / Start",
              caption="94 BPM, then T8. Hold EDIT for the SAMPLES list: the top keys put a sample on the track, "
                      "the white keys play its chops.",
              steps=["HOME, SELECT: 94 BPM", "KNOB 1 TRACK: T8", "Hold EDIT: the SAMPLES list",
                     "Top key 1: BREAK, white keys: its chops", "Top key 4: SAMPLECH, its chops"],
              chips=["94 BPM", "T8", "TOP 1-4 SAMPLE", "WHITE KEYS CHOPS"])
    h.step(1)
    h.turn("SELECT", -26, 1.0)                           # BPM 120 -> 94 (TRACKS)
    h.mark("bpm")
    h.step(2)
    h.turn("K1", 7, 0.8)                                 # TRACK T1 -> T8 (on SAMPLE4, SAMPLECH)
    h.trk = 7
    h.step(3)
    h.at("btndown EDIT", 1.0)                            # the SAMPLES list (held)
    h.step(4)
    h.keytap(BLACK[0], gap=0.8)                          # top key 1: T8 on BREAK (said, its chop previewed)
    for n in (1, 3, 4):                                  # its kick, snare and hat
        h.at(f"step {n}", 0.7)
    h.step(5)
    h.keytap(BLACK[3], gap=0.8)                          # top key 4: back on SAMPLECH
    for n in (6, 5, 4, 1):                               # the chops the beat is made of; chop 1 last: T8's current
        h.at(f"step {n}", 0.8)
    h.key[7] = 0
    h.mark("samples")

    h.chapter("cut", "Cut on the device", kicker="02 / CHOP EDIT",
              caption="START and END move a chop's cuts, EQUAL cuts the whole sample evenly. SAVE writes them; "
                      "a long EDIT puts them back.",
              steps=["Top key 4 again: CHOP EDIT", "White key: pick a chop, it plays", "KNOB 1 START, KNOB 2 END",
                     "KNOB 3 EQUAL: 8 even chops", "Hold EDIT: REVERT, tap EDIT: out"],
              chips=["START", "END", "EQUAL", "REVERT"])
    h.step(1)
    h.keytap(BLACK[3], gap=1.0)                          # the slot the track is on, again: CHOP EDIT
    h.at("btnup EDIT", 0.8)                              # (the panel stays until EDIT is tapped)
    h.step(2)
    for n in (2, 3, 2):
        h.at(f"step {n}", 0.8)
    h.step(3)
    h.turn("K1", 12, 0.3)                                # chop 2's start later ..
    h.at("step 2", 0.9)
    h.turn("K2", -12, 0.3)                               # .. and its end earlier: a shorter hit
    h.at("step 2", 1.0)
    h.step(4)
    h.turn("K3", -8, 0.4)                                # EQUAL (from 16) down to 8: eight even chops
    for n in (1, 2, 3, 4):
        h.at(f"step {n}", 0.6)
    h.mark("equal")
    h.step(5)
    h.at("btndown EDIT", 1.0)                            # held 0.6 s: REVERTED (the cuts as written)
    h.at("btnup EDIT", 0.6)
    h.at("step 1", 0.8)                                  # chop 1 again: T8's current chop
    h.btn("EDIT", 0.8)                                   # a tap: out of CHOP EDIT
    h.key[7] = 0

    h.chapter("chops", "The chops come first", kicker="03 / T8 · SAMPLECH",
              caption="Four bars of chops: bars 1 to 3 the same, bar 4 a variation on other chops to turn the loop around.",
              steps=["SEQ: T8, LEN 64: four bars", "Bar 1: hold a step, KNOB 1 picks its chop",
                     "Hold SEQ: COPY PAGE, FILL: bar 1 in all four", "OCT+ 3 times: page 4 shows bar 4 (steps 49-64)",
                     "Bar 4, the variation: chop 3, then chop 1"],
              chips=["LEN 64", "BARS 1-3 THE SAME", "BAR 4 VARIES"])
    h.step(1)
    h.btn("SEQ", 0.5)
    h.track(7)
    h.btn("SEQ", 0.4)                                    # PATTERN 2/5: LEN
    h.at("sweep K1 3 24", 1.1)                           # LEN 16 -> 64 (accelerated, it stops at 64)
    h.btn("SEQ", 0.3)                                    # 3/5
    h.btn("SEQ", 0.3)                                    # 4/5
    h.btn("SEQ", 0.3)                                    # 5/5
    h.btn("SEQ", 0.5)                                    # STEP 1/5
    h.mark("t8_step")
    h.step(2)
    h.chops("1..6..5...4.4...")
    h.mark("t8_bar1")
    h.wait(0.4)
    h.step(3)
    h.at("btndown SEQ", 0.6)                             # TOOLS
    h.keytap(BLACK[2], gap=0.6)                          # A#3 COPY PAGE
    h.keytap(BLACK[5], gap=0.9)                          # F#4 FILL
    h.mark("t8_fill")
    h.at("btnup SEQ", 0.6)
    h.step(4)
    for _ in range(3):                                   # page by page: the fill on each
        h.btn("OCTUP", 0.6)
        h.bank += 1
    h.wait(0.5)
    h.step(5)
    h.key[7] = 3                                         # (what the steps of bank 4 hold: their chops, turned from)
    for n, cur, new in ((1, 1, 3), (4, 6, 3), (7, 5, 3), (11, 4, 3), (13, 4, 3)):
        h.edit(n, chop=new, cur=cur)
        h.wait(0.2)
    h.edit(16, chop=1)
    h.mark("t8_bar4")
    h.wait(0.8)
    h.bank_to(0)
    h.wait(0.3)
    h.play()
    h.mark("t8_play")

    h.chapter("kick", "Kick with ghost notes", kicker="04 / T1 · BREAK",
              caption="Chop 1 is the kick. Ghost notes: soft (VELO, KNOB 2), only sometimes (PROB, KNOB 4).",
              steps=["ALGORITHM to T1, tap the steps", "Hold a step: KNOB 2 VELO, KNOB 4 PROB", "KNOB 3 NUDGE: a little late"],
              chips=["VELO 64", "PROB 60 %", "NUDGE +1"])
    h.step(1)
    h.track(0)
    h.chops("1..1...1..1..1.1")
    h.mark("t1_steps")
    h.step(2)
    h.edit(4, velo=64, prob=60)
    h.mark("t1_ghost")
    h.edit(11, velo=48, prob=70)
    h.step(3)
    h.edit(16, velo=56, nudge=1, probd=10)               # PROB: an A/B code, 10 detents past 100 %
    h.wait(1.2)

    h.chapter("snare", "Snare on 2 and 4", kicker="05 / T2 · BREAK",
              caption="Chop 3 on steps 5 and 13. Chop 7, soft and late, on step 16 plays only now and then.",
              steps=["T2: SAMPLE1 on the SOUND page", "Steps 5 and 13: chop 3", "Step 16: chop 7, VELO 56, PROB 30 %"],
              chips=["CHOP 3", "CHOP 7", "PROB 30 %"])
    h.step(1)
    h.track(1)
    h.btn("EDIT", 0.5)                                   # SOUND 1/5: SMPL SAMPLE2 -> SAMPLE1
    h.turn("K1", -1, 0.8)
    h.btn("SEQ", 0.5)
    h.step(2)
    h.chops("....3.......3...")
    h.step(3)
    h.edit(16, chop=7, velo=56, nudge=1, prob=30)
    h.mark("t2_done")
    h.wait(2.0)

    h.chapter("hats", "Hats, pushed late", kicker="06 / T4 · BREAK",
              caption="Two hat chops, 4 and 10, every other step. SHIFT moves the whole track: +2 lays it back.",
              steps=["T4: SAMPLE1", "Chop 4 and chop 10 on the 8ths", "SEQ again: PATTERN, KNOB 4 SHIFT +2"],
              chips=["CHOP 4", "CHOP 10", "SHIFT +2"])
    h.step(1)
    h.track(3)
    h.btn("EDIT", 0.5)
    h.turn("K1", -3, 0.8)
    h.btn("SEQ", 0.5)
    h.step(2)
    h.chops("4.4.4.A.4.A.4.A.")
    h.mark("t4_steps")
    h.step(3)
    h.btn("SEQ", 0.6)                                    # PATTERN 2/5
    h.turn("K4", 2, 1.5)
    h.mark("t4_shift")

    h.chapter("swing", "The MPC swing", kicker="07 / SWG",
              caption="SWG per track on PATTERN 2/5: 58 % on the kick and the hats, 62 % and SHIFT -1 on the snare.",
              steps=["PATTERN 2/5, KNOB 3: SWG", "T1, T4: 58 %", "T2: 62 %, SHIFT -1"],
              chips=["SWG 58 %", "SWG 62 %", "96 PPQN"])
    h.step(1)
    h.turn("K3", 8, 0.8)                                 # T4
    h.mark("t4_swing")
    h.step(2)
    h.track(0)
    h.turn("K3", 8, 0.8)
    h.step(3)
    h.track(1)
    h.turn("K3", 12, 0.4)
    h.turn("K4", -1, 0.8)
    h.mark("t2_swing")
    h.wait(0.8)
    h.btn("SEQ", 0.3)                                    # 3/5
    h.btn("SEQ", 0.3)
    h.btn("SEQ", 0.3)
    h.btn("SEQ", 2.0)                                    # STEP
    h.bank = 0

    h.chapter("horns", "A horn stab and its echo", kicker="08 / T6 · HORNS",
              caption="T6 plays SAMPLE2 on PLAY KEY, 32 steps long: a stab on step 1, three fading hits on page 2.",
              steps=["T6: SAMPLE2, PLAY KEY", "LEN 32 (PATTERN, KNOB 1), step 1",
                     "OCT+: page 2 shows bar 2 (steps 17-32)", "Steps 27, 29, 31: VELO 80, 48, 24"],
              chips=["PLAY KEY", "LEN 32", "PAGE 2/2", "VELO 80 48 24"])
    h.step(1)
    h.track(5)
    h.btn("EDIT", 0.5)
    h.turn("K1", -2, 0.4)
    h.turn("K3", -1, 0.8)
    h.mark("t6_sound")
    h.step(2)
    h.btn("SEQ", 0.4)
    h.btn("SEQ", 0.4)
    h.turn("K1", 16, 0.6)                                # LEN 32
    for _ in range(4):
        h.btn("SEQ", 0.3)
    h.tap(1)
    h.step(3)
    h.bank_to(1)
    h.wait(0.6)
    h.step(4)
    h.edit(11, velo=80)
    h.edit(13, velo=48)
    h.edit(15, velo=24)
    h.mark("t6_done")
    h.wait(0.6)
    h.bank_to(0)
    h.wait(1.0)

    h.btn("HOME", 0.6)                                   # TRACKS: the whole beat
    h.at("dump")
    h.mark("mix")
    h.turn("ALGO", 7 - h.trk, 0.6)                       # T8, the chops, in focus for the beat (and the hook)
    h.trk = 7
    h.bar(4)
    h.mark("var1_full")                                  # variation 1 from a phrase's downbeat
    h.wait(0.3)
    h.at("dump")

    h.chapter("fx", "The FX, in time", kicker="09 / PERFORM",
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

    h.chapter("bonus", "Next project: house", kicker="10 / Project A",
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
    (ROOT / "build/video/tutorial_chapters.json").write_text(json.dumps({"chapters": h.chapters, "marks": h.marks}, indent=1))
    print(f"tutorial: {len(h.lines)} lines, {h.t:.1f} s, {len(h.chapters)} chapters -> {SCRIPT}")
    return h


def render():
    write()
    RENDER.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([str(ROOT / "build/video/video_render"), str(ROOT / "build/video/in_tut"), str(SCRIPT), str(RENDER)],
                       capture_output=True, text=True, check=True)
    (RENDER / "dump.txt").write_text(r.stdout)
    print(r.stdout.strip().splitlines()[-1])


def check():
    """the built variation 1 (the dump at the mix) against project C's: every track's row, settings and step details"""
    dumps = [x for x in (RENDER / "dump.txt").read_text().split("@ ")[1:] if "variation 1" in x.splitlines()[0]]
    ok = True
    for x in dumps:                                      # after the mix, and again when variation 1 comes back
        ok &= check_one(x.splitlines())
    return ok


def check_one(d):
    head, built = d[0], d[1:]
    c = subprocess.run([str(ROOT / "build/video/video_dump"), str(ROOT / "build/video/in"), "C"], capture_output=True,
                       text=True, check=True).stdout
    want = c.split("== VARIATION 1 ==")[1].split("== VARIATION")[0].strip().splitlines()
    norm = lambda ls: [" ".join(w if "(no hits)" not in l or not w.startswith("SAMPLE") else "-" for w in l.split())
                       for l in ls if l.strip() and not l.startswith("video_render")]   # (an empty track's sample: unheard)
    nomix = lambda ls: [re.sub(r" LEV \d+", "", l) for l in ls if not l.startswith("T3 ")]   # (no SFX, no mix)
    a, b = nomix(norm(built)), nomix(norm(want))
    if "BPM 94," not in head:
        a.insert(0, head)
        b.insert(0, "BPM 94")
    bad = [(x, y) for x, y in zip(a, b) if x != y] + ([("(lines)", f"{len(a)} vs {len(b)}")] if len(a) != len(b) else [])
    for x, y in bad:
        print(f"  built: {x}\n  C:     {y}")
    print(f"tutorial check @ {head.split()[0]} s:", "variation 1 is project C's" if not bad else f"{len(bad)} differences")
    return not bad


TITLE = "Making your first boom bap beat on FM-1 with FMPC3000"
HOOK = 3 * BAR + 0.5                                     # the YouTube cut opens on the finished beat: 3 bars, the
                                                         # 4th downbeat ringing out


def plan():
    return json.loads((ROOT / "build/video/tutorial_chapters.json").read_text())


END_NOTE = "This beat, step by step: the manual's appendix, Making your first boom bap beat."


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
             "caption": "From an empty kit to a finished 94 BPM beat, key by key, on the real firmware.",
             "toc": [(f"{i + 1:02d}", c["title"])
                     for i, c in enumerate(ch) if c["id"] != "end"]}
    end_t = json.loads((RENDER / "info.json").read_text())["seconds"]
    if fmt == "yt":
        c0 = ch[0]["t"]
        out = [scene(0, HOOK, full, cover, "cover", fade_out=2.0)]
        for i, c in enumerate(ch):
            a = HOOK + c["t"] - c0
            b = HOOK + ((ch[i + 1]["t"] if i + 1 < len(ch) else end_t) - c0)
            out.append(scene(a, b, c["t"], c, "end" if c["id"] == "end" else "mag",
                             **({"note": END_NOTE} if c["id"] == "end" else {})))
        return out
    # the Short (under 3 minutes): every chapter, without the two bars of what it made (the cuts on
    # bar lines once the beat plays); the hats and the hook shorter still; project A runs into the back page
    nxt = {c["id"]: (ch[i + 1]["t"] if i + 1 < len(ch) else end_t) for i, c in enumerate(ch)}
    cut = [(full, 2 * BAR, cover, "cover", {"fade_out": 1.5}),
           (by["start"]["t"], nxt["start"] - by["start"]["t"], by["start"], "mag", {}),
           (by["cut"]["t"], nxt["cut"] - by["cut"]["t"] - 0.5, by["cut"], "mag", {})]
    for cid, short in (("chops", 2), ("kick", 2), ("snare", 2), ("hats", 2), ("swing", 2)):
        c = by[cid]
        cut.append((c["t"], nxt[cid] - c["t"] - short * BAR, c, "mag", {}))
    cut += [(by["horns"]["t"], m["var1_full"] - BAR - by["horns"]["t"], by["horns"], "mag", {}),
            (by["fx"]["t"], nxt["fx"] - BAR - by["fx"]["t"], by["fx"], "mag", {}),
            (by["bonus"]["t"], m["bpm114"] + 1.0 - by["bonus"]["t"], by["bonus"], "mag", {}),
            (by["end"]["t"], 4.0, {}, "end", {"note": END_NOTE})]
    out, t = [], 0.0
    for src, dur, c, lay, kw in cut:
        out.append(scene(t, t + dur, src, c, lay, **kw))
        t += dur
    return out


def cut_audio(sc, out, xf=0.012):
    """the render's own sound, cut as the scenes are (each scene's src onward; the cuts on bar lines), 12 ms
    crossfades at the joints; a scene's fade_out ends its sound; the last 1.5 s fade out"""
    import array
    import wave
    w = wave.open(str(RENDER / "audio.wav"))
    sr, ch = w.getframerate(), w.getnchannels()
    a = array.array("h", w.readframes(w.getnframes()))
    res, nx = array.array("h"), int(xf * sr)
    for i, s in enumerate(sc):
        n0 = int(round(s["src"] * sr))
        n = int(round(s["t1"] * sr)) - int(round(s["t0"] * sr))
        seg = a[n0 * ch:(n0 + n) * ch]
        seg.extend([0] * (n * ch - len(seg)))
        if s.get("fade_out"):
            nf = int(s["fade_out"] * sr)
            for j in range(nf):
                g = (1 - j / nf) ** 2
                for c in range(ch):
                    q = (n - nf + j) * ch + c
                    seg[q] = int(seg[q] * g)
        if i:
            for j in range(nx * ch):
                k = (j // ch) / nx
                q = len(res) - nx * ch + j
                res[q] = int(res[q] * (1 - k) + seg[j] * k)
            seg = seg[nx * ch:]
        res.extend(seg)
    nf = int(1.5 * sr)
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
    cut_audio(sc, wav)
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


SHOTS = [("clean", "empty", -0.3), ("t8-chops", "t8_bar1", -0.1), ("t8-tools", "t8_fill", -0.1),
         ("t8-bar4", "t8_bar4", -0.1), ("kick-ghost", "t1_ghost", -0.55), ("snare", "t2_done", -0.55),
         ("hats-shift", "t4_shift", -0.3), ("swing", "t2_swing", -0.3), ("horns", "t6_sound", -0.1),
         ("perform", "perform", -1.0)]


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
