#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The 0.1.1 video: parameter locks, in the Hortator Short's card grammar (a big title, then a card per feature: a
kicker, a big title, the live screen, a caption, numbered steps, chips; the device and the version to end). One take
on the real firmware (tests/video_render.c) over project C's beat at 94 BPM: the beat never stops, the cards are the
take's own stretches, its sound the take's sound.
  tools/video/plocks.py render            the hand (tools/video/scripts/plocks.txt) -> build/video/plocks
  tools/video/plocks.py short|yt          the MP4s
  tools/video/plocks.py frames short|yt T the composed frame at T s (build/video/test)"""
import json
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import compose  # noqa: E402
import tutorial  # noqa: E402
from tutorial import BAR, Hand, cut_audio  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "tools/video/scripts/plocks.txt"
RENDER = ROOT / "build/video/plocks"
OUT = ROOT / "build/video/out"
VERSION = "0.1.1"
MASTER = Path("/Volumes/SSD/Development/Temp/Claude/claude-501/s/043442785674/scratchpad/master/master")
LUFS, CEIL = -14.5, -1.5                                  # (glue 2:1 then the limiter: about 0.2 dB on average)
TAG = "EVERY STEP, ITS OWN SOUND."
FACTS = [("Page 1: the step", "CHOP, VELO, NUDGE, PROB"),
         ("Page 2, 3: OCT+", "CUT TUNE DECAY DRIV · RATC PAN ATK REV"),
         ("Any page with ENV", "sends, INSERT, LEVEL, the LFOs"),
         ("A whole note", "CUT and DRIVE hold to its end")]


class Take(Hand):
    """the tutorial's hand, with cards: each card starts on a bar line and lights its steps as the hand does them"""

    def __init__(self):
        super().__init__()
        self.cards = []

    def card(self, cid, **kw):
        self.bar()
        if self.cards:
            self.cards[-1]["done"] = round(self.t, 4)
        self.cards.append(dict(id=cid, t=round(self.t, 4), **kw))

    def step(self, i):
        self.cards[-1].setdefault("step_t", []).append(round(self.t - self.cards[-1]["t"], 2))

    def hold_step(self, n, gap=0.25):
        self.at(f"stepdown {n}", gap)

    def sweep(self, role, sign, frames, gap=0.6):
        """a fast turn: one detent every frame for frames frames (accelerated, as a hand spinning the knob)"""
        self.at(f"sweep {role} {sign} {frames}", frames / 30 + gap)

    def let_go(self, n, gap=0.3):
        self.at(f"stepup {n}", gap)


def build():
    h = Take()
    h.at("load C", 1.5)                                  # project C: the boom bap beat made in the tutorial
    h.trk = 5                                            # (C was saved on T6)
    h.at("btndown GLO", 0.6)                             # the MUTE screen: the drums and the horn stab only (T3
    for k in (3, 7, 8):                                  # the noise bed, T7 T8 the chopped sample muted)
        h.at(f"step {k}", 0.3)
    h.at("btnup GLO", 0.6)
    h.btn("SEQ", 0.5)                                    # STEP 1/5
    h.track(1)                                           # T2, the snare
    h.wait(0.6)
    h.play()
    h.bar(4)
    h.mark("v0")                                         # the video from this phrase's downbeat
    h.card("title", layout="poster", title="Parameter locks.", caption="Every step, its own sound.",
           points=[("01", "Hold a step", "CHOP VELO NUDGE PROB"), ("02", "OCT+: page 2", "CUT TUNE DECAY DRIV"),
                   ("03", "OCT+: page 3", "RATC PAN ATK REV"), ("04", "Whole note", "CUT and DRIVE ring out")])
    h.wait(2 * BAR)

    h.card("page1", layout="card", kicker="Page 1", title="Hold a step.",
           caption="A ghost snare: another chop, louder, only sometimes.",
           chips=["CHOP", "VELO", "NUDGE", "PROB"])
    h.bar(beat=0.5)
    h.hold_step(16, 0.5)                                 # T2's ghost on 16
    h.turn("K1", 1, 0.8)                                 # another chop
    h.turn("K2", 5, 0.8)                                 # louder
    h.turn("K4", -4, 1.2)                                # only sometimes
    h.let_go(16)

    h.card("page2", layout="card", kicker="Page 2 · OCT+", title="Tune one snare.",
           caption="The snare on 4 tuned up, the one on 2 cut short.",
           chips=["CUT", "TUNE", "DECAY", "DRIV"])
    h.hold_step(13, 0.4)                                 # the snare on 4
    h.btn("OCTUP", 0.8)                                  # page 2: CUT TUNE DECAY DRIV
    h.turn("K2", 7, 1.0)                                 # TUNE +7
    h.let_go(13, 0.6)
    h.hold_step(5, 0.4)                                  # the snare on 2 (page 2 stays)
    h.sweep("K3", -1, 36, 1.2)                           # DECAY short
    h.let_go(5)

    h.card("page3", layout="card", kicker="Page 3 · OCT+ again", title="Roll, pan, splash.",
           caption="A hat rolls into the reverb and moves right; one snare throws its reverb.",
           chips=["RATC", "PAN", "ATK", "REV"])
    h.track(3)                                           # T4, the hats
    h.hold_step(15, 0.3)
    h.btn("OCTUP", 0.5)                                  # page 3 (page 2 stays from the last card)
    h.turn("K1", 2, 0.4)                                 # RATC 3
    h.sweep("K2", 1, 22, 0.4)                            # PAN right
    h.sweep("K4", 1, 34, 0.8)                            # REV: the roll into the reverb
    h.let_go(15, 0.3)
    h.track(1)                                           # T2: the snare on 4
    h.hold_step(13, 0.3)
    h.sweep("K4", 1, 30, 1.0)                            # REV send up on that snare
    h.btn("OCTUP", 0.6)                                  # page 1 again
    h.let_go(13)

    h.card("riff", layout="card", kicker="Page 2 · the horn", title="One stab, a riff.",
           caption="New horn steps, each with its own TUNE and CUT: up 3 and darker, down 2 and brighter.",
           chips=["TUNE", "CUT", "PER STEP"])
    h.track(5)                                           # T6, the horns: one stab every 2 bars
    h.hold_step(4, 0.3)                                  # an off step: its first lock turns it on
    h.btn("OCTUP", 0.4)                                  # page 2
    h.turn("K2", 3, 0.3)                                 # TUNE +3
    h.turn("K1", -4, 0.6)                                # CUT a little darker
    h.let_go(4, 0.3)
    h.hold_step(11, 0.3)
    h.turn("K2", -2, 0.3)                                # TUNE -2
    h.turn("K1", 8, 0.8)                                 # CUT brighter
    h.let_go(11, 0.4)
    h.wait(BAR)                                          # (the riff once more, as it is)

    h.card("note", layout="card", kicker="Page 2 · a whole note", title="Held to the end.",
           caption="A locked DRIVE lasts the whole note: the first stab rings out driven.",
           chips=["CUT", "DRIVE", "WHOLE NOTE"])
    h.hold_step(1, 0.3)                                  # (page 2 stays)
    h.sweep("K4", 1, 30, 0.1)                            # DRIV up
    h.mark("t6_locked")
    h.wait(2.2)                                          # (held through the stab: its locks on the screen)
    h.let_go(1, 0.4)

    h.card("drop", layout="card", kicker=f"Boom bap · 94 BPM · FMPC3000 {VERSION}", title="Every step, its own sound.",
           caption="A ghost snare, tuned snares, a rolling hat in the reverb, a horn riff from one stab.",
           chips=["CHOP", "VELO", "PROB", "TUNE", "DECAY", "RATC", "PAN", "REV", "CUT", "DRIV"])
    h.btn("HOME", 0.5)                                   # TRACKS: the whole beat with its locks
    h.wait(4 * BAR - 0.5)
    h.card("end", layout="end", folio="Update", tag=TAG, facts=FACTS, facts_label="Parameter locks",
           note=f"Version {VERSION}: install it in Chrome or Edge over USB. Every lock is in the manual.")
    h.wait(4.0)
    h.cards[-1]["done"] = round(h.t, 4)
    h.at("end")
    return h


def write():
    h = build()
    SCRIPT.parent.mkdir(parents=True, exist_ok=True)
    SCRIPT.write_text("# tools/video/plocks.py writes this file: the FM-1's hand in the 0.1.1 video\n" + "\n".join(h.lines) + "\n")
    (ROOT / "build/video/plocks_cards.json").write_text(json.dumps({"cards": h.cards, "marks": h.marks, "play": h.tp}, indent=1))
    return h


def render():
    write()
    RENDER.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([str(ROOT / "build/video/video_render"), str(ROOT / "build/video/in"), str(SCRIPT), str(RENDER)],
                       capture_output=True, text=True, check=True)
    print(r.stdout.strip().splitlines()[-1])


def scenes(fmt):
    """the take from the first card on, uncut: each card its own stretch (src = the take's time)"""
    p = json.loads((ROOT / "build/video/plocks_cards.json").read_text())
    v0, out = p["cards"][0]["t"], []
    for c in p["cards"]:
        out.append(tutorial.scene(c["t"] - v0, c["done"] - v0, c["t"], c, c["layout"],
                                  **{k: c[k] for k in ("folio", "tag", "facts", "facts_label", "note", "points", "screen") if k in c}))
    return out


def video(fmt):
    compose.VERSION = VERSION
    sc = scenes(fmt)
    OUT.mkdir(parents=True, exist_ok=True)
    wav = OUT / f"plocks_{fmt}.wav"
    tutorial.RENDER = RENDER                              # (cut_audio reads the take's sound)
    cut_audio(sc, wav, fade=3.0)
    if MASTER.exists():                                   # mastered: glue, loudness, a true-peak ceiling
        m = wav.with_name(wav.stem + "_master.wav")
        subprocess.run([str(MASTER), str(wav), str(m), str(LUFS), str(CEIL)], check=True)
        wav = m
    W, H = (1920, 1080) if fmt == "yt" else (1080, 1920)
    mp4 = OUT / f"fmpc3000-0.1.1-parameter-locks-{'youtube' if fmt == 'yt' else 'shorts'}.mp4"
    enc = subprocess.Popen([str(ROOT / "build/video/encode"), str(W), str(H), "30", str(wav), str(mp4)], stdin=subprocess.PIPE)
    compose.run(sc, RENDER, fmt, out=enc.stdin)
    enc.stdin.close()
    if enc.wait():
        sys.exit(1)
    print(f"plocks: {sc[-1]['t1']:.1f} s -> {mp4}")


def frames(fmt, at):
    compose.VERSION = VERSION
    sc = scenes(fmt)
    f = int(round(float(at) * 30))
    (ROOT / "build/video/test").mkdir(parents=True, exist_ok=True)
    compose.run(sc, RENDER, fmt, out=str(ROOT / "build/video/test"), only=[f])


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else ""
    if cmd == "render":
        render()
    elif cmd in ("yt", "short"):
        video(cmd)
    elif cmd == "frames":
        frames(sys.argv[2], sys.argv[3])
    else:
        print(__doc__)
