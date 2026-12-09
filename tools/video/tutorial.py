#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The tutorial "My First Boom Bap Beat on the FMPC3000" (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md
Task 7; the manual's appendix docs/manual/23-first-beat.md walks the same steps). Project C (the user's backup) is
built from an empty kit, key by key, on the real firmware (tests/video_render.c); its variation 1 must come out as C's
(check: tools/video/tutorial.py check). Then variation 4, the PERFORM keys and, as a bonus, project A.
  tools/video/tutorial.py script            writes tools/video/scripts/tutorial.txt (the FM-1's hand) and its chapters
  tools/video/tutorial.py render            the renderer on it -> build/video/tutorial
  tools/video/tutorial.py check             the built variation 1 against project C (video_dump)
  tools/video/tutorial.py yt|short          the MP4s
  tools/video/tutorial.py shots             the manual's screens (docs/manual/img/23-*.png)"""
import json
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


class Hand:
    """the FM-1 played on a clock: each action writes its script lines and moves the time on"""

    def __init__(self):
        self.t, self.lines, self.marks, self.chapters = 0.5, [], {}, []
        self.key = {}                                    # each track's last played chop (track_t key_nt), 0-based
        self.trk, self.bank = 0, 0

    def at(self, verb, gap=0.0):
        self.lines.append(f"{self.t:.2f} {verb}")
        self.t += gap

    def wait(self, s):
        self.t += s

    def mark(self, name):
        self.marks[name] = round(self.t, 2)

    def chapter(self, cid, title, pause=2.0, **kw):
        """a chapter starts: its title shows, the hand waits for it to be read"""
        self.chapters.append(dict(id=cid, title=title, t=round(self.t, 2), **kw))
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
    h.at("load C", 1.5)                                  # the user's flash; C loaded (TRACKS), then emptied on the FM-1

    h.chapter("start", "A clean start", kicker="01 / Start",
              caption="TOOLS 2/3: INIT* for the default kit, CLR* to clear every pattern. Then 94 BPM.",
              steps=["SAVE, SELECT: TOOLS 2/3", "KNOB 4 twice: INIT*", "KNOB 3 twice: CLR*"],
              chips=["INIT*", "CLR*", "94 BPM"])
    h.btn("SAVE", 0.6)
    h.turn("SELECT", 1, 0.7)
    h.turn("K4", 2, 1.2)
    h.turn("K3", 2, 1.4)
    h.btn("HOME", 0.7)
    h.mark("empty")
    h.turn("SELECT", -26, 1.0)                           # BPM 120 -> 94 (TRACKS)
    h.mark("bpm")

    h.chapter("chops", "The chops come first", kicker="02 / T8 · SAMPLECH",
              caption="A new step takes the chop played last. Hold a step and turn KNOB 1 to change it.",
              steps=["SEQ: the STEP page, ALGORITHM to T8", "Hold a step, KNOB 1: its chop", "Hold SEQ: COPY PAGE, FILL"],
              chips=["CHOP:06", "LEN 64", "FILL"])
    h.btn("SEQ", 0.5)
    h.track(7)
    h.btn("SEQ", 0.4)                                    # PATTERN 2/5: LEN
    h.at("sweep K1 3 24", 1.1)                           # LEN 16 -> 64 (accelerated, it stops at 64)
    h.btn("SEQ", 0.3)                                    # 3/5
    h.btn("SEQ", 0.3)                                    # 4/5
    h.btn("SEQ", 0.3)                                    # 5/5
    h.btn("SEQ", 0.5)                                    # STEP 1/5
    h.mark("t8_step")
    h.chops("1..6..5...4.4...")
    h.mark("t8_bar1")
    h.at("btndown SEQ", 0.6)                             # TOOLS
    h.keytap(BLACK[2])                                   # A#3 COPY PAGE
    h.keytap(BLACK[5], gap=0.6)                          # F#4 FILL
    h.mark("t8_fill")
    h.at("btnup SEQ", 0.5)
    h.bank_to(3)
    h.key[7] = 3                                         # (what the steps of bank 4 hold: their chops, turned from)
    for n, cur, new in ((1, 1, 3), (4, 6, 3), (7, 5, 3), (11, 4, 3), (13, 4, 3)):
        h.edit(n, chop=new, cur=cur)
    h.edit(16, chop=1)
    h.mark("t8_bar4")
    h.bank_to(0)
    h.btn("PLAY", 3.0)
    h.mark("t8_play")

    h.chapter("kick", "Kick with ghost notes", kicker="03 / T1 · BREAK",
              caption="Chop 1 is the kick. Ghost notes: soft (VELO, KNOB 2), only sometimes (PROB, KNOB 4).",
              steps=["ALGORITHM to T1, tap the steps", "Hold a step: KNOB 2 VELO, KNOB 4 PROB", "KNOB 3 NUDGE: a little late"],
              chips=["VELO 64", "PROB 60 %", "NUDGE +1"])
    h.track(0)
    h.chops("1..1...1..1..1.1")
    h.mark("t1_steps")
    h.edit(4, velo=64, prob=60)
    h.mark("t1_ghost")
    h.edit(11, velo=48, prob=70)
    h.edit(16, velo=56, nudge=1, probd=10)               # PROB: an A/B code, 10 detents past 100 %
    h.wait(1.2)

    h.chapter("snare", "Snare on 2 and 4", kicker="04 / T2 · BREAK",
              caption="Chop 3 on steps 5 and 13. Chop 7, soft and late, on step 16 plays only now and then.",
              steps=["T2: SAMPLE1 on the SOUND page", "Steps 5 and 13: chop 3", "Step 16: chop 7, VELO 56, PROB 30 %"],
              chips=["CHOP 3", "CHOP 7", "PROB 30 %"])
    h.track(1)
    h.btn("EDIT", 0.5)                                   # SOUND 1/5: SMPL SAMPLE2 -> SAMPLE1
    h.turn("K1", -1, 0.8)
    h.btn("SEQ", 0.5)
    h.chops("....3.......3...")
    h.edit(16, chop=7, velo=56, nudge=1, prob=30)
    h.mark("t2_done")
    h.wait(2.0)

    h.chapter("hats", "Hats, pushed late", kicker="05 / T4 · BREAK",
              caption="Two hat chops, 4 and 10, every other step. SHIFT moves the whole track: +2 lays it back.",
              steps=["T4: SAMPLE1", "Chop 4 and chop 10 on the 8ths", "SEQ again: PATTERN, KNOB 4 SHIFT +2"],
              chips=["CHOP 4", "CHOP 10", "SHIFT +2"])
    h.track(3)
    h.btn("EDIT", 0.5)
    h.turn("K1", -3, 0.8)
    h.btn("SEQ", 0.5)
    h.chops("4.4.4.A.4.A.4.A.")
    h.mark("t4_steps")
    h.btn("SEQ", 0.6)                                    # PATTERN 2/5
    h.turn("K4", 2, 1.5)
    h.mark("t4_shift")

    h.chapter("swing", "The MPC swing", kicker="06 / SWG",
              caption="SWG per track on PATTERN 2/5: 58 % on the kick and the hats, 62 % and SHIFT -1 on the snare.",
              steps=["PATTERN 2/5, KNOB 3: SWG", "T1, T3, T4: 58 %", "T2: 62 %, SHIFT -1"],
              chips=["SWG 58 %", "SWG 62 %", "96 PPQN"])
    h.turn("K3", 8, 0.8)                                 # T4
    h.mark("t4_swing")
    h.track(0)
    h.turn("K3", 8, 0.8)
    h.track(1)
    h.turn("K3", 12, 0.4)
    h.turn("K4", -1, 0.8)
    h.mark("t2_swing")
    h.track(2)
    h.turn("K3", 8, 1.2)
    h.btn("SEQ", 0.3)                                    # 3/5
    h.btn("SEQ", 0.3)
    h.btn("SEQ", 0.3)
    h.btn("SEQ", 2.0)                                    # STEP
    h.bank = 0

    h.chapter("horns", "A horn stab and its echo", kicker="07 / T6 · HORNS",
              caption="T6 plays SAMPLE2 on PLAY KEY, 32 steps long: a stab on step 1, three fading hits at the end.",
              steps=["T6: SAMPLE2, PLAY KEY", "LEN 32 (PATTERN, KNOB 1)", "Steps 27, 29, 31: VELO 80, 48, 24"],
              chips=["PLAY KEY", "LEN 32", "VELO 80 48 24"])
    h.track(5)
    h.btn("EDIT", 0.5)
    h.turn("K1", -2, 0.4)
    h.turn("K3", -1, 0.8)
    h.mark("t6_sound")
    h.btn("SEQ", 0.4)
    h.btn("SEQ", 0.4)
    h.turn("K1", 16, 0.6)                                # LEN 32
    for _ in range(4):
        h.btn("SEQ", 0.3)
    h.tap(1)
    h.bank_to(1)
    h.edit(11, velo=80)
    h.edit(13, velo=48)
    h.edit(15, velo=24)
    h.mark("t6_done")
    h.bank_to(0)
    h.wait(1.5)

    h.chapter("sfx", "Effects every two bars", kicker="08 / T3 · SFX",
              caption="T3 plays SAMPLE3 once every 32 steps. Then the mix on TRACKS: LEVEL on KNOB 2.",
              steps=["T3: LEN 32, step 1", "HOME: TRACKS", "KNOB 2: each track's LEVEL"],
              chips=["LEN 32", "LEVEL"])
    h.track(2)
    h.btn("SEQ", 0.4)
    h.turn("K1", 16, 0.6)
    for _ in range(4):
        h.btn("SEQ", 0.3)
    h.tap(1, 0.8)
    h.btn("HOME", 0.6)                                   # TRACKS: the levels (KNOB 1 the track)
    for k, lv in ((0, 4), (1, 2), (2, 20), (3, 4), (5, -8), (7, 4)):
        h.turn("K1", k - h.trk, 0.2)
        h.trk = k
        h.turn("K2", lv, 0.3)
    h.mark("mix")
    h.at("dump")
    h.wait(4.0)

    h.chapter("var4", "Variation 4 and the FX", kicker="09 / Variation 4 · PERFORM",
              caption="Black key 4: a copy to change. Four on the floor, percussion, then hold FX.",
              steps=["Black key 4: variation 4", "T1 four on the floor, T5 percussion", "Hold FX: the PERFORM keys"],
              chips=["VAR 4", "FOUR ON THE FLOOR", "FX HOLD"])
    h.keytap(BLACK[3], gap=1.2)                          # variation 4 (a copy of 1)
    h.mark("var4")
    h.btn("SEQ", 0.5)
    h.turn("ALGO", 0 - h.trk, 0.35)
    h.trk = 0
    for n in (4, 8, 11, 14, 16, 5, 9, 13):
        h.tap(n)
    h.track(4)
    h.btn("EDIT", 0.5)
    h.turn("K1", -3, 0.6)
    h.btn("SEQ", 0.5)
    h.key[4] = 0
    h.chops("1G.C.C.C1C1C.C.C")
    h.mark("t5_done")
    h.at("dump")
    h.btn("HOME", 1.5)
    h.at("btndown FX", 0.8)
    for k, dur in ((0, 1.6), (13, 1.6), (8, 1.4), (20, 1.6), (10, 1.6)):
        h.at(f"keydown {k}", dur)
        h.at(f"keyup {k}", 0.5)
    h.mark("perform")
    h.at("btnup FX", 0.6)

    h.chapter("full", "The whole beat", kicker="10 / The beat",
              caption="Variation 1 and variation 4, eight bars each. SAVE keeps it in a slot.",
              steps=["Black key 1: variation 1", "Black key 4: variation 4", "SAVE: SLOT, then SAVE twice"],
              chips=["VAR 1", "VAR 4", "SAVE"])
    h.turn("ALGO", 7 - h.trk, 0.6)                     # T8, the chops, in focus for the beat (and the hook)
    h.trk = 7
    h.keytap(BLACK[0], gap=14.0)                         # variation 1 (T5 empty) once the playing one comes round
    h.mark("var1_full")
    h.keytap(BLACK[3], gap=12.0)

    h.chapter("bonus", "Bonus: the kit as house", kicker="Bonus / Project A",
              caption="The same four samples at 120 BPM: a four-on-the-floor house beat.",
              steps=["SAVE: SLOT A", "KNOB 3 twice: LOAD"], chips=["120 BPM", "HOUSE", "SAME SAMPLES"])
    h.btn("PLAY", 0.4)
    h.at("load A", 0.8)
    h.btn("PLAY", 14.0)
    h.chapter("end", "", kicker="")
    h.wait(8.0)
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
    r = subprocess.run([str(ROOT / "build/video/video_render"), str(ROOT / "build/video/in"), str(SCRIPT), str(RENDER)],
                       capture_output=True, text=True, check=True)
    (RENDER / "dump.txt").write_text(r.stdout)
    print(r.stdout.strip().splitlines()[-1])


def check():
    """the built variation 1 (the dump at the mix) against project C's: every track's row, settings and step details"""
    d = (RENDER / "dump.txt").read_text().split("@ ")[1].splitlines()
    head, built = d[0], d[1:]
    c = subprocess.run([str(ROOT / "build/video/video_dump"), str(ROOT / "build/video/in"), "C"], capture_output=True,
                       text=True, check=True).stdout
    want = c.split("== VARIATION 1 ==")[1].split("== VARIATION")[0].strip().splitlines()
    norm = lambda ls: [" ".join(w if "(no hits)" not in l or not w.startswith("SAMPLE") else "-" for w in l.split())
                       for l in ls if l.strip() and not l.startswith("video_render")]   # (an empty track's sample: unheard)
    a, b = norm(built), norm(want)
    if "BPM 94," not in head:
        a.insert(0, head)
        b.insert(0, "BPM 94")
    bad = [(x, y) for x, y in zip(a, b) if x != y] + ([("(lines)", f"{len(a)} vs {len(b)}")] if len(a) != len(b) else [])
    for x, y in bad:
        print(f"  built: {x}\n  C:     {y}")
    print("tutorial check:", "variation 1 is project C's" if not bad else f"{len(bad)} differences")
    return not bad


HOOK = 8.0                                               # the YouTube cut opens on the finished beat


def plan():
    return json.loads((ROOT / "build/video/tutorial_chapters.json").read_text())


def scene(t0, t1, src, ch, layout="build"):
    d = {"layout": layout, "t0": round(t0, 3), "t1": round(t1, 3), "src": round(src, 3)}
    for k in ("kicker", "title", "caption", "steps"):
        if ch.get(k):
            d[k] = ch[k]
    if ch.get("chips"):
        d["keys"] = d["chips"] = ch["chips"]
    return d


def scenes(fmt):
    p = plan()
    ch, m = p["chapters"], p["marks"]
    by = {c["id"]: c for c in ch}
    full = m["var1_full"] - 6.0                         # variation 1 playing, T8 selected
    hook = {"kicker": "FMPC3000 · M-VAVE FM-1 · Tutorial", "title": "My first boom bap beat."}
    end_t = json.loads((RENDER / "info.json").read_text())["seconds"]
    if fmt == "yt":
        c0 = ch[0]["t"]
        out = [scene(0, HOOK, full, hook, "device")]
        for i, c in enumerate(ch):
            a = HOOK + c["t"] - c0
            b = HOOK + ((ch[i + 1]["t"] if i + 1 < len(ch) else end_t) - c0)
            out.append(scene(a, b, c["t"], c, "end" if c["id"] == "end" else "build"))
        return out
    cut = [(4.0, full, hook, "device"),                  # the Short: the beat, then the build in moments, the drop
           (9.0, m["t8_step"] - 0.6, by["chops"], "build"),
           (8.0, by["kick"]["t"] + 2.0, by["kick"], "build"),
           (7.0, by["swing"]["t"] + 1.8, by["swing"], "build"),
           (6.0, by["horns"]["t"] + 9.5, by["horns"], "build"),
           (11.0, m["perform"] - 9.4, by["var4"], "build"),
           (7.0, full + 14.0, {}, "end")]
    out, t = [], 0.0
    for dur, src, c, lay in cut:
        out.append(scene(t, t + dur, src, c, lay))
        t += dur
    return out


def cut_audio(sc, out, xf=0.012):
    """the render's own sound, cut as the scenes are (each scene's src onward), 12 ms crossfades at the joints"""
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
        lines = [f"{mmss(s['t0'])} {s.get('title') or 'Credits'}" for s in sc if s["layout"] != "end" or s["t0"] == 0]
        (OUT / "fmpc3000-first-boombap-chapters.txt").write_text("\n".join(lines) + "\n")
        print("\n".join(lines))


SHOTS = [("clean", "empty", -0.3), ("t8-chops", "t8_bar1", -0.1), ("t8-tools", "t8_fill", -0.1),
         ("t8-bar4", "t8_bar4", -0.1), ("kick-ghost", "t1_ghost", -0.55), ("snare", "t2_done", -0.55),
         ("hats-shift", "t4_shift", -0.3), ("swing", "t2_swing", -0.3), ("horns", "t6_sound", -0.1),
         ("mix", "mix", -0.1), ("var4", "t5_done", -0.1), ("perform", "perform", -1.0)]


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
        {"script": write, "render": render, "check": check, "shots": shots}[cmd]()
