#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The videos' composer (docs/superpowers/plans/2026-12-09-fmpc3000-videos.md): a render of tests/video_render.c (the
live screen and the LEDs) laid into the site's look, scene by scene, as raw BGRA frames for tools/video/encode.swift.

A video is one continuous render; its scenes are time ranges of it with their overlay:
  {"t0": s, "t1": s, "layout": "title"|"feature"|"build"|"device"|"end",
   "kicker": str, "title": str, "caption": str, "steps": [str], "chips": [str], "keys": [str]}
Text is checked against its box: a caption that does not fit stops the render (no overflow in 9:16).
"""
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
FPS = 30
# the site (web/brand.css) and the firmware
BG = (12, 13, 13)
PANEL = (21, 21, 18)
PAPER = (237, 237, 223)
INK = (16, 16, 16)
TEXT = (197, 197, 188)
MUTED = (142, 142, 135)
RULE = (52, 54, 54)
BLUE = (29, 63, 184)
YELLOW = (255, 216, 74)
SUP = "/System/Library/Fonts/Supplemental/"


def font(name, size):
    return ImageFont.truetype({"black": SUP + "Arial Black.ttf", "bold": SUP + "Arial Bold.ttf",
                               "sans": SUP + "Arial.ttf", "mono": "/System/Library/Fonts/Menlo.ttc"}[name], size)


# ---- the firmware's pixel font (felucca_font.h MD_F3, as gfx.c md_text draws it)
def _md_font():
    src = (ROOT / "build/sim/gen/felucca_font.h").read_text()
    w = [int(x) for x in re.search(r"MD_F3_W\[\d+\] = \{([^}]*)\}", src).group(1).split(",")]
    rows = [int(x, 16) for x in re.findall(r"0x[0-9a-f]+", re.search(r"MD_F3_ROWS\[\d+\] = \{([^}]*)\}", src).group(1))]
    return w, rows


MD_W, MD_ROWS = _md_font()


def pixel_text(s, sc, color):
    """s in the FM-1's own font, each font pixel sc x sc (RGBA, transparent)"""
    s = s.upper()
    glyphs = [ord(c) - 32 for c in s if 32 <= ord(c) <= 126 and MD_W[ord(c) - 32]]
    width = sum(MD_W[g] + 1 for g in glyphs) - 1 if glyphs else 1
    im = Image.new("RGBA", (width * sc, 5 * sc))
    d = ImageDraw.Draw(im)
    x = 0
    for g in glyphs:
        w = MD_W[g]
        for r in range(5):
            bits = MD_ROWS[g * 5 + r]
            for k in range(w):
                if bits >> (w - 1 - k) & 1:
                    d.rectangle([(x + k) * sc, r * sc, (x + k + 1) * sc - 1, (r + 1) * sc - 1], fill=color)
        x += w + 1
    return im


# ---- text blocks (RGBA images), measured
def text_img(s, f, color, track=0.0, max_w=None, leading=1.15):
    """lines of s (\\n splits; max_w wraps words); track = letter spacing in em (the masthead's -.085em)"""
    lines = []
    for para in s.split("\n"):
        words, cur = para.split(" "), ""
        for wd in words:
            t = (cur + " " + wd).strip()
            if max_w and _w(t, f, track) > max_w and cur:
                lines.append(cur)
                cur = wd
            else:
                cur = t
        lines.append(cur)
    asc, desc = f.getmetrics()
    lh = int((asc + desc) * leading)
    width = max(_w(t, f, track) for t in lines)
    if max_w and width > max_w:
        raise SystemExit(f"compose: does not fit in {max_w}px: {s!r}")
    im = Image.new("RGBA", (int(width) + 4, lh * len(lines)))
    d = ImageDraw.Draw(im)
    for i, t in enumerate(lines):
        x = 0.0
        for ch in t:
            d.text((x, i * lh), ch, font=f, fill=color)
            x += f.getlength(ch) + track * f.size
    return im


def _w(t, f, track):
    return sum(f.getlength(c) + track * f.size for c in t) - (track * f.size if t else 0)


def chip(s, f, fg=TEXT, line=RULE, fill=None, pad=(18, 9)):
    tw = int(f.getlength(s))
    asc, desc = f.getmetrics()
    im = Image.new("RGBA", (tw + 2 * pad[0], asc + desc + 2 * pad[1]))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, im.width - 1, im.height - 1], radius=im.height // 2, outline=line, width=2, fill=fill)
    d.text((pad[0], pad[1]), s, font=f, fill=fg)
    return im


def step_row(n, s, f, w):
    """a numbered step: the number in a yellow box, the text after it"""
    num = Image.new("RGBA", (int(f.size * 1.6), int(f.size * 1.6)), YELLOW)
    nd = ImageDraw.Draw(num)
    nd.text((num.width / 2, num.height / 2), str(n), font=f, fill=INK, anchor="mm")
    t = text_img(s, f, PAPER, max_w=w - num.width - 22)
    im = Image.new("RGBA", (w, max(num.height, t.height)))
    im.alpha_composite(num, (0, 0))
    im.alpha_composite(t, (num.width + 22, max(0, (num.height - t.height) // 2)))
    return im


# ---- the render: screens and LEDs
class Render:
    def __init__(self, d):
        self.d = Path(d)
        self.fb = open(self.d / "frames.rgb565", "rb")
        self.leds = [tuple(int(x) for x in l.split()[1:]) for l in open(self.d / "leds.txt")]
        self.n = len(self.leds)

    def screen(self, i):
        i = max(0, min(self.n - 1, i))
        self.fb.seek(i * 240 * 240 * 2)
        return Image.frombytes("RGB", (240, 240), self.fb.read(240 * 240 * 2), "raw", "BGR;16")


# ---- the FM-1 photo with the live screen and its LEDs
PHOTO = Image.open(ROOT / "tools/fig/fm1-photo.png").convert("RGBA")
CROP = (66, 234, 934, 764)                                  # the device in the photo
LCD = (322, 311, 148)                                       # the display: x, y, size (photo pixels)
BTN = {b: (565 + 52.6 * i, 420) for i, b in enumerate(["FX", "SCL", "ENV", "LFO", "EDIT", "GLO"])}
BTN.update({b: (565 + 52.6 * i, 473) for i, b in enumerate(["HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"])})
BTN.update({"OCTDN": (160, 485), "OCTUP": (225, 485)})
BTN_ORDER = ["FX", "SCL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC", "OCTDN", "OCTUP"]
LONG_X = [141, 189, 237, 285, 332, 380, 427, 476, 523, 571, 619, 666, 714, 762, 810, 858]
SHORT_X = [165, 213, 261, 356, 404, 499, 547, 595, 690, 738, 833]
WHITE = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26]
BLACK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25]
KEY_POS = {n: (LONG_X[i], 665, 50) for i, n in enumerate(WHITE)}
KEY_POS.update({n: (SHORT_X[i], 578, 40) for i, n in enumerate(BLACK)})


class Device:
    """the photo at scale s, its screen and LEDs drawn per frame"""

    def __init__(self, s):
        self.s = s
        w, h = CROP[2] - CROP[0], CROP[3] - CROP[1]
        self.base = PHOTO.crop(CROP).resize((round(w * s), round(h * s)), Image.LANCZOS)
        self.size = self.base.size
        r = round(LCD[2] * s)
        self.lcd = (round((LCD[0] - CROP[0]) * s), round((LCD[1] - CROP[1]) * s), r)
        self.mask = Image.new("L", (r, r), 0)
        ImageDraw.Draw(self.mask).rounded_rectangle([0, 0, r - 1, r - 1], radius=max(2, round(5 * s)), fill=255)
        self.glow_btn = self._glow(round(30 * s), round(26 * s), (255, 255, 255), 0.5)   # lit: white, see-through
        self.glow_key = {h: self._glow(round(14 * s), round(h * s * 0.62), (255, 255, 255), 0.55) for h in (50, 40)}
        self.cache = {}

    def _glow(self, rw, rh, color, a):
        pad = max(6, rw)
        im = Image.new("RGBA", (2 * (rw + pad), 2 * (rh + pad)), color + (0,))
        m = Image.new("L", im.size, 0)
        ImageDraw.Draw(m).rounded_rectangle([pad, pad, pad + 2 * rw, pad + 2 * rh], radius=min(rw, rh), fill=int(255 * a))
        im.putalpha(m.filter(ImageFilter.GaussianBlur(pad / 2.2)))
        return im

    def at(self, p):
        return ((p[0] - CROP[0]) * self.s, (p[1] - CROP[1]) * self.s)

    def frame(self, screen, btn, keys):
        im = self.base.copy()
        x, y, r = self.lcd
        im.paste(screen.resize((r, r), Image.LANCZOS if r < 240 else Image.NEAREST), (x, y), self.mask)
        for i, b in enumerate(BTN_ORDER):
            if btn >> i & 1:
                cx, cy = self.at(BTN[b])
                g = self.glow_btn
                im.alpha_composite(g, (round(cx - g.width / 2), round(cy - g.height / 2)))
        for n, (kx, ky, h) in KEY_POS.items():
            if keys >> n & 1:
                cx, cy = self.at((kx, ky))
                g = self.glow_key[h]
                im.alpha_composite(g, (round(cx - g.width / 2), round(cy - g.height / 2)))
        return im


def framed_screen(screen, size):
    """the live screen big (NEAREST: its pixels), in a dark bezel like the FM-1's"""
    pad = size // 22
    im = Image.new("RGBA", (size + 2 * pad, size + 2 * pad), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rounded_rectangle([0, 0, im.width - 1, im.height - 1], radius=pad * 2, fill=(22, 22, 22, 255), outline=(60, 60, 58, 255), width=2)
    im.paste(screen.resize((size, size), Image.NEAREST), (pad, pad))
    return im


def ease(t):
    t = max(0.0, min(1.0, t))
    return 1 - (1 - t) ** 3


class Layer:
    """an element: its image, where, and when it comes in (seconds after the scene starts)"""

    def __init__(self, img, xy, delay=0.0, rise=18):
        self.img, self.xy, self.delay, self.rise = img, xy, delay, rise

    def draw(self, canvas, t):
        k = ease((t - self.delay) / 0.45)
        if k <= 0:
            return
        im = self.img
        if k < 1:
            im = im.copy()
            im.putalpha(im.getchannel("A").point(lambda a: int(a * k)))
        canvas.alpha_composite(im, (int(self.xy[0]), int(self.xy[1] + (1 - k) * self.rise)))


# ---- layouts
class Scene:
    def __init__(self, spec, fmt, devices):
        self.spec, self.fmt = spec, fmt
        self.W, self.H = (1920, 1080) if fmt == "yt" else (1080, 1920)
        self.f0 = round(spec["t0"] * FPS)
        self.f1 = round(spec["t1"] * FPS)
        self.src = round(spec.get("src", spec["t0"]) * FPS) - self.f0   # render frame = output frame + src
        self.shots = None
        self.layers = []
        self.dev = None
        self.big = None
        getattr(self, "lay_" + spec["layout"])(spec, devices)

    def bg(self):
        im = Image.new("RGBA", (self.W, self.H), BG + (255,))
        d = ImageDraw.Draw(im)
        m = 70 if self.fmt == "yt" else 60
        d.text((m, m - 18), "FMPC3000", font=font("black", 30), fill=PAPER)
        d.text((m + font("black", 30).getlength("FMPC3000") + 16, m - 8), "FOR M-VAVE FM-1", font=font("mono", 18), fill=MUTED)
        badge = pixel_text("VERSION 0.1.0", 3, YELLOW)
        im.alpha_composite(badge, (self.W - m - badge.width, m - 8))
        return im

    def _text_column(self, s, x, y, w, big=104, delay=0.15):
        """kicker, title, caption, steps, chips stacked from (x, y); returns the y after them"""
        if s.get("kicker"):
            k = text_img(s["kicker"].upper(), font("mono", 26 if self.fmt == "yt" else 30), YELLOW)
            self.layers.append(Layer(k, (x, y), delay))
            y += k.height + 18
        if s.get("title"):
            t = text_img(s["title"], font("black", big), PAPER, track=-0.06, max_w=w, leading=1.02)
            self.layers.append(Layer(t, (x, y), delay + 0.08, rise=26))
            y += t.height + 26
        if s.get("caption"):
            c = text_img(s["caption"], font("sans", 36 if self.fmt == "yt" else 42), TEXT, max_w=w, leading=1.3)
            self.layers.append(Layer(c, (x, y), delay + 0.2))
            y += c.height + 30
        for i, st in enumerate(s.get("steps", [])):
            r = step_row(i + 1, st, font("bold", 30 if self.fmt == "yt" else 36), w)
            self.layers.append(Layer(r, (x, y), delay + 0.35 + 0.15 * i))
            y += r.height + 16
        if s.get("chips"):
            y += 10
            cx = x
            for i, c in enumerate(s["chips"]):
                ch = chip(c, font("mono", 22 if self.fmt == "yt" else 26))
                if cx + ch.width > x + w:
                    cx, y = x, y + ch.height + 12
                self.layers.append(Layer(ch, (cx, y), delay + 0.5 + 0.06 * i))
                cx += ch.width + 12
            y += ch.height
        return y

    def _bezel(self, size):
        return size + 2 * (size // 22)

    def _fit_screen(self, y0, y1, cap):
        """the biggest framed screen between y0 and y1 (at most cap), centred; returns its bottom"""
        size = min(cap, int((y1 - y0) / (1 + 2 / 22)))
        b = self._bezel(size)
        self.big = (size, ((self.W - b) // 2, y0 + (y1 - y0 - b) // 2))
        return y0 + (y1 - y0 + b) // 2

    def _chips_h(self, chips, w):
        if not chips:
            return 0
        f = font("mono", 22 if self.fmt == "yt" else 26)
        x, rows = 0, 1
        for c in chips:
            cw = chip(c, f).width
            if x + cw > w:
                x, rows = 0, rows + 1
            x += cw + 12
        return rows * (chip("X", f).height + 12) + 10

    def lay_title(self, s, devices):
        yt = self.fmt == "yt"
        t = text_img(s.get("title", "FMPC3000"), font("black", 175 if yt else 190), PAPER, track=-0.085, leading=1.0)
        rest = {"kicker": s.get("kicker"), "caption": s.get("caption"), "chips": s.get("chips")}
        if yt:
            self.dev = (devices(0.92), (1920 - 799 - 80, (1080 - 488) // 2 + 20))
            self.layers.append(Layer(t, (90, 300), 0.1, rise=30))
            self._text_column(rest, 100, 300 + t.height + 30, 900, delay=0.4)
        else:
            self.layers.append(Layer(t, ((self.W - t.width) // 2, 260), 0.1, rise=30))
            self._text_column(rest, 90, 260 + t.height + 40, 900, delay=0.4)
            self.dev = (devices(1.1), ((1080 - 955) // 2, 1920 - 583 - 120))

    def lay_feature(self, s, devices):
        if self.fmt == "yt":
            self._text_column(s, 110, 220, 800)
            self.big = (690, (1920 - 110 - 690 - 64, (1080 - 690 - 64) // 2 + 30))
        else:
            y = self._text_column({k: v for k, v in s.items() if k != "chips"}, 90, 180, 900, big=96)
            ch = self._chips_h(s.get("chips"), 900)
            bottom = self._fit_screen(y + 10, 1920 - 90 - ch, 820)
            if s.get("chips"):
                self._text_column({"chips": s["chips"]}, 90, bottom + 20, 900)

    def lay_build(self, s, devices):
        if self.fmt == "yt":
            y = self._text_column({k: s.get(k) for k in ("kicker", "title", "caption", "steps")}, 90, 110, 930, big=72)
            sc = round(min(0.72, (1080 - 40 - (y + 64)) / 530), 2)   # the FM-1 in what is left, 64 px under the steps
            self.dev = (devices(sc), (90, 1080 - 40 - round(530 * sc)))
            self.big = (730, (1920 - 794 - 60, 1080 - 794 - 40))  # the live screen, filling the right column
            if s.get("keys"):
                self._text_column({"chips": s["keys"]}, 1920 - 794 - 60, 150, 794)
        else:
            y = self._text_column({k: s.get(k) for k in ("kicker", "title", "caption", "steps")}, 80, 150, 920, big=78)
            dev_top = 1920 - 504 - 50
            ch = self._chips_h(s.get("keys"), 920)
            bottom = self._fit_screen(y, dev_top - ch - 10, 700)
            if s.get("keys"):
                self._text_column({"chips": s["keys"]}, 80, bottom + 6, 920)
            self.dev = (devices(0.95), ((1080 - 825) // 2, dev_top))

    def lay_device(self, s, devices):
        if self.fmt == "yt":
            self.dev = (devices(1.45), ((1920 - 1259) // 2, 1080 - 769 - 36))
            self._text_column({k: s.get(k) for k in ("kicker", "title")}, 110, 110, 1700, big=56)
        else:
            y = self._text_column({k: s.get(k) for k in ("kicker", "title", "caption")}, 80, 220, 920, big=96)
            self.dev = (devices(1.12), ((1080 - 972) // 2, max(y + 60, 1000)))

    def lay_end(self, s, devices):
        yt = self.fmt == "yt"
        t = text_img("FMPC3000", font("black", 170 if yt else 160), PAPER, track=-0.085, leading=1.0)
        lines = [("FREE FIRMWARE FOR THE M-VAVE FM-1", "mono", 30, YELLOW),
                 ("jazzyrhythmer.github.io/fmpc3000", "bold", 44, PAPER),
                 ("Built on Hortator by DEADACTIVE and Felucca by Leo Kuroshita / Hügelton Instruments", "sans", 24, MUTED),
                 ("GPL-3.0 · VERSION 0.1.0 · not affiliated with M-VAVE or Akai Professional", "sans", 24, MUTED)]
        if yt:
            self.dev = (devices(0.95), (1920 - 825 - 80, (1080 - 504) // 2 + 20))
            x, y = 100, 300
        else:
            self.dev = (devices(1.1), ((1080 - 955) // 2, 260))
            x, y = 80, 920
        self.layers.append(Layer(t, (x, y), 0.1, rise=30))
        y += t.height + 20
        for i, (s_, fn, sz, col) in enumerate(lines):
            im = text_img(s_, font(fn, sz), col, max_w=(860 if yt else 920), leading=1.35)
            self.layers.append(Layer(im, (x, y), 0.35 + 0.12 * i))
            y += im.height + (18 if i < 2 else 6)

    def lay_editor(self, s, devices):
        """the web editor in a browser window (its screenshots panned, one after the other) beside the live FM-1"""
        shots = [Image.open(ROOT / "build/video/editor" / f"{n}.png").convert("RGB") for n in s.get("shots", ["sound", "patterns"])]
        if self.fmt == "yt":
            y = self._text_column({k: s.get(k) for k in ("kicker", "title", "caption")}, 90, 130, 1000, big=72)
            box = (90, max(y + 10, 470), 1080, 1080 - 60)
            self.dev = (devices(0.82), (1920 - 712 - 70, 1080 - 435 - 90))
        else:
            y = self._text_column({k: s.get(k) for k in ("kicker", "title", "caption")}, 80, 170, 920, big=84)
            box = (60, y + 10, 1020, y + 10 + 640)
            self.dev = (devices(1.05), ((1080 - 911) // 2, 1920 - 556 - 80))
        self.shots = (shots, box)

    def draw_shots(self, im, k):
        shots, (x0, y0, x1, y1) = self.shots
        n = len(shots)
        i = min(n - 1, int(k * n))
        kk = k * n - i                                      # 0..1 within this shot
        w, h = x1 - x0, y1 - y0 - 34
        src = shots[i]
        cw = src.width * (0.5 if w > 1000 * 0.9 else 0.42)  # the page's left part (readable), its rows panned down
        ch = cw * h / w
        top = 120 * 2 + (src.height - ch - 240) * ease(kk) * 0.55
        view = src.crop((60 * 2, int(top), int(60 * 2 + cw), int(top + ch))).resize((w, h), Image.LANCZOS)
        d = ImageDraw.Draw(im)
        d.rounded_rectangle([x0 - 2, y0 - 2, x1 + 1, y1 + 1], radius=14, fill=(40, 40, 38))
        d.rounded_rectangle([x0, y0, x1 - 1, y0 + 40], radius=12, fill=(30, 30, 28))
        for j, c in enumerate([(255, 95, 86), (255, 189, 46), (39, 201, 63)]):
            d.ellipse([x0 + 16 + 22 * j, y0 + 14, x0 + 28 + 22 * j, y0 + 26], fill=c)
        d.text((x0 + 100, y0 + 10), "jazzyrhythmer.github.io/fmpc3000/webapp/editor/", font=font("mono", 18), fill=MUTED)
        im.paste(view, (x0, y0 + 34))

    def frame(self, render, f, base):
        t = (f - self.f0) / FPS
        im = base.copy()
        rf = f + self.src
        scr = render.screen(rf)
        btn, keys = render.leds[max(0, min(rf, render.n - 1))]
        if self.shots:
            self.draw_shots(im, (f - self.f0) / max(1, self.f1 - self.f0))
        if self.dev:
            dv, xy = self.dev
            im.alpha_composite(dv.frame(scr, btn, keys), xy)
        if self.big:
            size, xy = self.big
            im.alpha_composite(framed_screen(scr, size), xy)
        for l in self.layers:
            l.draw(im, t)
        if t < 0.2:                                         # a short fade in from black at each cut
            im = Image.blend(Image.new("RGBA", im.size, BG + (255,)), im, t / 0.2)
        return im


def run(scenes, render_dir, fmt, out=sys.stdout.buffer, only=None):
    render = Render(render_dir)
    devs = {}

    def devices(s):
        if s not in devs:
            devs[s] = Device(s)
        return devs[s]

    for sp in scenes:
        sc = Scene(sp, fmt, devices)
        base = sc.bg()
        frames = range(sc.f0, sc.f1) if only is None else [f for f in only if sc.f0 <= f < sc.f1]
        for f in frames:
            im = sc.frame(render, f, base)
            if hasattr(out, "write"):
                out.write(im.tobytes("raw", "BGRA"))
            else:
                im.convert("RGB").save(Path(out) / f"{fmt}_{f:05d}.png")
