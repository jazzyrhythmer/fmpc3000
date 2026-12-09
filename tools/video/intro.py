#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The firmware's intro video (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md): YouTube 16:9, then the Short.
The FM-1's hand is tools/video/scripts/intro.txt (rendered by tests/video_render.c into build/video/intro); the music
is the user's Vinyl Wobble (80 BPM, a bar = 3 s), cut on bar lines.
  tools/video/intro.py yt|short|thumbs"""
import subprocess
import sys
import wave
import array
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import compose  # noqa: E402

ROOT = Path(__file__).resolve().parents[2]
MUSIC = "/Users/dave/Desktop/Vinyl Wobble [0m00s-2m02s].wav"
OUT = ROOT / "build/video/out"

CHIPS = ["4 SAMPLES", "CHOP EDIT", "MPC SWING", "WEB EDITOR", "FX PERFORM"]
TITLE = {"layout": "cover", "folio": "Film", "title": "A lo-fi sampler on the M-VAVE FM-1", "sub": "FMPC3000",
         "caption": "Load four samples, chop them on the device, put a chop on every step and let the swing do the rest.",
         "toc": [("01", "Four samples"), ("02", "Cut on the device"), ("03", "MPC3000 swing"), ("04", "Grit"),
                 ("05", "The web editor"), ("06", "Perform")],
         "get": "jazzyrhythmer.github.io/fmpc3000", "get_note": "Install it in Chrome or Edge over USB. Version 0.1.0."}
SAMPLES = {"layout": "feature", "kicker": "01 / Four samples", "title": "Load four.",
           "caption": "SAMPLE1 to SAMPLE4 hold your own sounds: here a break in 16 chops, horns, effects and a loop.",
           "steps": ["Hold EDIT for the SAMPLES list", "The black keys play its chops"],
           "chips": ["BREAK", "HORNS", "SFX", "SAMPLECH"]}
CHOP = {"layout": "feature", "kicker": "02 / Cut on the device", "title": "Cut on the device.",
        "caption": "START and END move the cuts, EQUAL cuts the whole sample into 1 to 16 chops. SAVE writes them; hold EDIT to go back.",
        "steps": ["Hold EDIT, press the sample's key again", "Black keys pick a chop, the knobs move it"],
        "chips": ["START", "END", "EQUAL", "LOOP"]}
SWING = {"layout": "feature", "kicker": "03 / MPC3000 swing", "title": "Only the off-beat moves.",
         "caption": "SWG works as on the MPC3000: 50 % is straight, about 66 % leans toward a triplet, 75 % is a dotted feel.",
         "steps": ["SEQ twice: the PATTERN page", "KNOB 3 turns SWG, per track"],
         "chips": ["SWG 50–75 %", "96 PPQN", "SWRES 1/16 · 1/8"]}
GRIT = {"layout": "feature", "kicker": "04 / Grit", "title": "Grit is a setting.",
        "caption": "4-bit ADPCM samples, then DRIVE, TONE, sample-rate reduction and the filter on every track.",
        "chips": ["DRIVE", "TONE", "SRR", "FILTER"]}
EDITOR = {"layout": "editor", "kicker": "05 / Web editor", "title": "Start with the editor.",
          "caption": "Every page of every track, the patterns, projects and your samples, live over USB in Chrome or Edge."}
PERFORM = {"layout": "feature", "kicker": "06 / Perform", "title": "Hold FX. Play the keys.",
           "caption": "Repeat, vinyl, reverse, tape stop, flanger and more on the keys while the beat plays.",
           "steps": ["Hold FX: the PERFORM page", "Hold a key for its effect"],
           "chips": ["REPEAT", "VINYL", "REVERSE", "TAPE STOP", "FLANGER"]}
HOOK = {"layout": "device", "kicker": "On the M-VAVE FM-1 · project C · 80 BPM",
        "title": "Four samples. That swing."}
END = {"layout": "end", "folio": "Film"}


def sc(t0, t1, spec, src=None):
    d = dict(spec, t0=t0, t1=t1)
    if src is not None:
        d["src"] = src
    return d


# the cuts: (music from, music to) in seconds; scenes on the output's clock, src = the render's time
CUTS = {
    "yt": ([(0, 45), (93, 121.75)], [
        sc(0, 6, TITLE), sc(6, 12, HOOK), sc(12, 21, SAMPLES), sc(21, 30, CHOP), sc(30, 39, SWING),
        sc(39, 45, GRIT), sc(45, 54, EDITOR, 46.8), sc(54, 63, PERFORM), sc(63, 73.75, END)]),
}
CUTS["short"] = CUTS["yt"]                                # the Short: the same film, the same length, restacked


def music_edit(cuts, out, fade_end=2.0, xf=0.01):
    w = wave.open(MUSIC)
    sr, ch = w.getframerate(), w.getnchannels()
    a = array.array("h", w.readframes(w.getnframes()))
    res = array.array("h")
    n_xf = int(xf * sr)
    for i, (t0, t1) in enumerate(cuts):
        seg = a[int(t0 * sr) * ch:int(t1 * sr) * ch]
        if i and n_xf:                                  # 10 ms crossfade over the joint (both cuts on bar lines)
            for j in range(n_xf * ch):
                k = (j // ch) / n_xf
                res[len(res) - n_xf * ch + j] = int(res[len(res) - n_xf * ch + j] * (1 - k) + seg[j] * k)
            seg = seg[n_xf * ch:]
        res.extend(seg)
    n = len(res) // ch
    nf = int(fade_end * sr)
    for i in range(nf):                                 # the last bar faded out
        g = (1 - i / nf) ** 2
        for c in range(ch):
            p = (n - nf + i) * ch + c
            res[p] = int(res[p] * g)
    o = wave.open(str(out), "wb")
    o.setnchannels(ch)
    o.setsampwidth(2)
    o.setframerate(sr)
    o.writeframes(res.tobytes())
    o.close()
    return n / sr


def main(fmt):
    OUT.mkdir(parents=True, exist_ok=True)
    cuts, scenes = CUTS[fmt]
    wav = OUT / f"intro_{fmt}.wav"
    if Path(MUSIC).exists():
        secs = music_edit(cuts, wav)
    else:                                               # the music moved: the YouTube edit made before (same cuts)
        wav = OUT / "intro_yt.wav"
        w = wave.open(str(wav))
        secs = w.getnframes() / w.getframerate()
    assert abs(secs - scenes[-1]["t1"]) < 0.05, (secs, scenes[-1]["t1"])
    W, H = (1920, 1080) if fmt == "yt" else (1080, 1920)
    mp4 = OUT / f"fmpc3000-intro-{'youtube' if fmt == 'yt' else 'shorts'}.mp4"
    enc = subprocess.Popen([str(ROOT / "build/video/encode"), str(W), str(H), "30", str(wav), str(mp4)], stdin=subprocess.PIPE)
    compose.run(scenes, ROOT / "build/video/intro", fmt, out=enc.stdin)
    enc.stdin.close()
    sys.exit(enc.wait())


def thumbs():
    """the thumbnails: YouTube 1280 x 720, the Instagram Reels cover 1080 x 1920"""
    from PIL import Image
    spec = {"layout": "thumb", "t0": 0, "t1": 3, "src": 8.0, "title": "Four samples. That swing.",
            "kicker": "FMPC3000 for the M-VAVE FM-1", "badge": "MPC\nSWING", "ghost": "Swing",
            "card": str(ROOT / "build/video/assets/mpc3000-cut.png"), "card_cap": "The swing of the MPC3000",
            "folio_l": "FMPC3000 · Film", "folio_r": "M-VAVE FM-1 · Version 0.1.0",
            "tags": ["4 SAMPLES", "CHOP EDIT", "MPC SWING", "WEB EDITOR", "PERFORM FX"]}
    tmp = ROOT / "build/video/test"
    for fmt, name, size in (("yt", "youtube", (1280, 720)), ("short", "instagram", (1080, 1920))):
        compose.run([spec], ROOT / "build/video/intro", fmt, out=str(tmp), only=[60])
        im = Image.open(tmp / f"{fmt}_00060.png").convert("RGB").resize(size, Image.LANCZOS)
        im.save(OUT / f"fmpc3000-intro-thumb-{name}.jpg", quality=92)
    print(f"intro: thumbnails -> {OUT}/fmpc3000-intro-thumb-*.jpg")


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "thumbs":
        thumbs()
    else:
        main(sys.argv[1] if len(sys.argv) > 1 else "yt")
