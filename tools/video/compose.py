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


HN = "/System/Library/Fonts/HelveticaNeue.ttc"
MAG = {"cond": (HN, 9), "hbold": (HN, 1), "hmed": (HN, 10)}   # the magazine pages: Condensed Black, Bold, Medium
GREY = (96, 97, 94)                                         # a step not being done (the site's muted, dimmer)
PAGE = PANEL                                                # the text page: the site's panel on its black


def font(name, size):
    if name in MAG:
        return ImageFont.truetype(MAG[name][0], size, index=MAG[name][1])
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


def mag_step(n, s, f, w, on):
    """a numbered step on the paper page: the one being done in ink on yellow, the others grey"""
    sz = int(f.size * 1.55)
    num = Image.new("RGBA", (sz, sz), (YELLOW + (255,)) if on else (0, 0, 0, 0))
    nd = ImageDraw.Draw(num)
    if not on:
        nd.rectangle([0, 0, sz - 1, sz - 1], outline=GREY, width=3)
    nd.text((sz / 2, sz / 2 + 1), str(n), font=font("cond", int(f.size * 1.05)), fill=INK if on else GREY, anchor="mm")
    t = text_img(s, f, INK if on else GREY, max_w=w - sz - 40)   # (on: ink on the yellow bar)
    im = Image.new("RGBA", (w, max(sz, t.height)))
    if on:
        ImageDraw.Draw(im).rectangle([sz + 8, 0, min(w - 1, sz + 34 + t.width), im.height - 1], fill=YELLOW)
    im.alpha_composite(num, (0, 0))
    im.alpha_composite(t, (sz + 22, max(0, (sz - t.height) // 2 + 2)))
    return im


# ---- the render: screens and LEDs
VERSION = "0.1.0"                                       # the version the cards show (a video sets its own)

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
        self.steps = []                                     # (on, off, xy): the step being done shows "on"
        self.step_box = []                                  # each step's (top, bottom, right edge of its ink)
        self.panels = []                                    # (box, colour): the pages under everything
        getattr(self, "lay_" + spec["layout"])(spec, devices)

    def bg(self):
        im = Image.new("RGBA", (self.W, self.H), BG + (255,))
        d = ImageDraw.Draw(im)
        for box, col in self.panels:
            d.rectangle(box, fill=col)
        for g, xy in getattr(self, "under", []):
            im.alpha_composite(g, (max(0, xy[0]), max(0, xy[1])))
        if self.panels:
            return im
        m = 70 if self.fmt == "yt" else 60
        d.text((m, m - 18), "FMPC3000", font=font("black", 30), fill=PAPER)
        d.text((m + font("black", 30).getlength("FMPC3000") + 16, m - 8), "FOR M-VAVE FM-1", font=font("mono", 18), fill=MUTED)
        badge = pixel_text("VERSION " + VERSION, 3, YELLOW)
        im.alpha_composite(badge, (self.W - m - badge.width, m - 8))
        return im

    def _text_column(self, s, x, y, w, big=104, delay=0.15, center=False):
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
        if s.get("chips"):                                  # in rows; centred in w when center
            y += 10
            ims = [chip(c, font("mono", 22 if self.fmt == "yt" else 26)) for c in s["chips"]]
            rows, cur, cw = [], [], 0
            for ch in ims:
                if cur and cw + ch.width > w:
                    rows.append(cur)
                    cur, cw = [], 0
                cur.append(ch)
                cw += ch.width + 12
            rows.append(cur)
            i = 0
            for r, row in enumerate(rows):
                rw = sum(c.width for c in row) + 12 * (len(row) - 1)
                cx = x + ((w - rw) // 2 if center else 0)
                for ch in row:
                    self.layers.append(Layer(ch, (cx, y), delay + 0.5 + 0.06 * i))
                    cx += ch.width + 12
                    i += 1
                y += ch.height + (12 if r < len(rows) - 1 else 0)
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
                self._text_column({"chips": s["chips"]}, 90, bottom + 20, 900, center=True)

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

    # ---- the tutorial's magazine pages: a paper page of ink type beside the dark page of the live screen
    def _mag_text(self, s, x, y, w, head=104, numsz=230):
        """the big chapter number and the headline beside it, a heavy rule, the deck, the steps; returns the y after"""
        num, _, tag = (s.get("kicker") or "").partition(" / ")
        nf = font("cond", numsz if len(num) <= 2 else int(numsz * 0.42))
        n = text_img(num.upper(), nf, YELLOW, track=-0.02, leading=0.86)
        self.layers.append(Layer(n, (x - 6, y - 8), 0.05, rise=30))
        hx = x + n.width + 28
        tg = chip(tag.upper(), font("mono", 20), fg=YELLOW, line=YELLOW, pad=(12, 6)) if tag else None
        yy = y + 6
        if tg:
            self.layers.append(Layer(tg, (hx, yy), 0.1))
            yy += tg.height + 14
        t = text_img(s["title"].upper(), font("cond", head), PAPER, track=-0.005, max_w=x + w - hx, leading=0.9)
        self.layers.append(Layer(t, (hx, yy), 0.15, rise=24))
        y = max(y + n.height - 10, yy + t.height) + 18
        rule = Image.new("RGBA", (w, 10), PAPER + (255,))
        self.layers.append(Layer(rule, (x, y), 0.2, rise=0))
        y += 10 + 22
        if s.get("caption"):
            c = text_img(s["caption"], font("hmed", 30 if self.fmt == "yt" else 36), TEXT, max_w=w, leading=1.28)
            self.layers.append(Layer(c, (x, y), 0.28))
            y += c.height + 26
        f = font("hbold", 28 if self.fmt == "yt" else 34)
        for i, st in enumerate(s.get("steps", [])):
            a, b = mag_step(i + 1, st, f, w, True), mag_step(i + 1, st, f, w, False)
            self.steps.append((a, b, (x, y)))
            self.step_box.append((y, y + a.height, x + a.getbbox()[2]))
            y += a.height + 12
        return y

    def _folio(self, x, y, w, left, right, col=MUTED, delay=0.0):
        f = font("mono", 17)
        a, b = text_img(left.upper(), f, col), text_img(right.upper(), f, col)
        self.layers.append(Layer(a, (x, y), delay, rise=0))
        self.layers.append(Layer(b, (x + w - b.width, y), delay, rise=0))
        line = Image.new("RGBA", (w, 2), col + (255,))
        self.layers.append(Layer(line, (x, y + a.height + 8), delay, rise=0))

    def lay_mag(self, s, devices):
        page = s.get("page", "")
        if self.fmt == "yt":
            PW = 1010
            self.panels = [((0, 0, PW, 1080), PAGE), ((PW, 0, PW + 1, 1080), RULE)]
            self._folio(70, 46, PW - 140, "FMPC3000 · Making your first boom bap beat", f"p. {page}")
            y = self._mag_text(s, 70, 118, PW - 140)
            sc = 0.66                                       # the FM-1 bottom right, beside the steps it would cover
            while sc > 0.3:
                top, left = 1080 - 34 - 530 * sc, PW - 70 - 868 * sc
                if top >= y + 20 or all(b < top - 6 or r < left - 30 for a, b, r in self.step_box) and \
                        top >= (self.step_box[0][0] if self.step_box else y) - 6:
                    break
                sc = round(sc - 0.02, 2)
            self.dev = (devices(sc), (PW - 70 - round(868 * sc), 1080 - 34 - round(530 * sc)))
            size = 730
            b = self._bezel(size)
            self.big = (size, (PW + (1920 - PW - b) // 2, 1080 - b - 44))
            if s.get("keys"):
                self._text_column({"chips": s["keys"]}, PW + (1920 - PW - b) // 2, 70, b, center=True)
        else:
            y = self._mag_text(s, 64, 120, 952, head=92, numsz=200)
            self.panels = [((0, 0, 1080, y + 24), PAGE), ((0, y + 24, 1080, y + 25), RULE)]
            self._folio(64, 44, 952, "FMPC3000 · Your first boom bap beat", f"p. {page}")
            dev_top = 1920 - 504 - 40
            ch = self._chips_h(s.get("keys"), 952)
            bottom = self._fit_screen(y + 50, dev_top - ch - 10, 680)
            if s.get("keys"):
                self._text_column({"chips": s["keys"]}, 64, bottom + 6, 952, center=True)
            self.dev = (devices(0.95), ((1080 - 825) // 2, dev_top))

    FEATURES = [("4 samples, 16 chops", "cut on the FM-1 or in the editor"),
                ("A chop on every step", "with velocity, nudge, probability"),
                ("MPC3000-style swing", "50-75 % per track, 96 PPQN"),
                ("PERFORM keys", "gate, flanger, throws, repeats")]

    def lay_cover(self, s, devices):
        """the tutorial's cover: the title as a masthead, the yellow rule, "WITH FMPC3000" under it; what the video
        builds (its chapters) and what the firmware does fill the page around the FM-1 playing"""
        self.panels = [((0, 0, self.W, self.H), BG)]
        yt = self.fmt == "yt"
        w = self.W - (140 if yt else 128)
        x = 70 if yt else 64
        self._folio(x, 46, w, "FMPC3000 · " + s.get("folio", "Tutorial"), "M-VAVE FM-1 · Version " + VERSION)
        head, _, tail = s["title"].partition(" with ")
        sub = s.get("sub") or (tail and "with " + tail)
        big = font("cond", 112 if yt else 126)
        t = text_img(head.upper(), big, PAPER, track=-0.01, max_w=(900 if yt else w), leading=0.86)
        self.layers.append(Layer(t, (x - 4, 116), 0.05, rise=34))
        y = 116 + t.height + 18
        self.layers.append(Layer(Image.new("RGBA", (t.width, 12), YELLOW + (255,)), (x, y), 0.15, rise=0))
        y += 12 + 22
        if sub:
            wt = text_img(sub.upper(), big, YELLOW, track=-0.01, leading=0.86, max_w=(900 if yt else w))
            self.layers.append(Layer(wt, (x - 4, y), 0.22, rise=20))
            y += wt.height + 30
        if s.get("caption"):
            c = text_img(s["caption"], font("hmed", 30 if yt else 34), TEXT, max_w=(800 if yt else w), leading=1.3)
            self.layers.append(Layer(c, (x, y), 0.3))
            y += c.height + (44 if yt else 40)
        feats = self.FEATURES
        if yt and s.get("get"):                             # where to get it, under the caption
            self.layers.append(Layer(self._label("Get it · read the manual", 820), (x, y), 0.4))
            u = text_img(s["get"], font("hbold", 44), PAPER, max_w=820)
            self.layers.append(Layer(u, (x, y + 48), 0.45))
            n = text_img(s.get("get_note", ""), font("hmed", 24), MUTED, max_w=820, leading=1.3)
            self.layers.append(Layer(n, (x, y + 48 + u.height + 12), 0.5))
        elif yt and feats:                                  # the firmware, under the caption: 2 x 2
            self.layers.append(Layer(self._label("The firmware", 820), (x, y), 0.4))
            y += 46
            cw = 420
            self._facts(x, y, cw, 0.45)
        toc = s.get("toc") or []
        if toc:                                             # the video's chapters
            if yt:
                tx, ty, cols, cw, rh = 1010, 128, 2, 430, 64
            else:
                tx, ty, cols, cw, rh = x, y + 6, 2, w // 2, 50
            self.layers.append(Layer(self._label("In this video", cols * cw - 30), (tx, ty), 0.4))
            ty += 50
            rows = (len(toc) + cols - 1) // cols
            if yt:                                          # (the rows above the device: it starts at y 520)
                rh = min(rh, (520 - 12 - ty) // rows)
            for i, (n, name) in enumerate(toc):
                c_, r_ = divmod(i, rows)
                self.layers.append(Layer(self._toc_row(n, name, cw - 30, yt), (tx + c_ * cw, ty + r_ * rh), 0.5 + 0.04 * i))
        if yt:
            self.dev = (devices(0.98), (1920 - 851 - 60, 1080 - 520 - 40))
        else:
            self.dev = (devices(1.1), ((1080 - 955) // 2, 1920 - 583 - 90))

    def _fit(self, s, name, w, hi=420):
        """the largest size of font name that sets s in w px"""
        sz = hi
        while sz > 20 and font(name, sz).getlength(s) > w:
            sz -= 2
        return font(name, sz)

    # ---- the update's grid (lay_poster, lay_card): one margin for every line of type, a folio at the top, the type
    # in condensed caps; the yellow band full bleed; the FM-1 and its screen on the same edges as the type
    def _grid(self):
        yt = self.fmt == "yt"
        x = 80 if yt else 72
        return yt, x, self.W - 2 * x

    def _up_folio(self, s):
        yt, x, w = self._grid()
        self.panels = [((0, 0, self.W, self.H), BG)]
        self._folio(x, 48, w, "FMPC3000 · " + s.get("folio", "Update " + VERSION), s.get("folio_r", "Parameter locks"))

    def _caps(self, text, w, hi, col=PAPER):
        """condensed caps, as big as w takes (at most hi px)"""
        f = self._fit(text, "cond", w, hi)
        return text_img(text, f, col, leading=0.86), f

    def _point(self, n, k, d, w, yt):
        """a numbered point: a yellow rule, the number and its name on one line, a line of detail"""
        fn, fk, fd = font("mono", 22 if yt else 24), font("cond", 40 if yt else 46), font("hmed", 22 if yt else 26)
        h = 4 + 14 + fk.size + 8 + fd.size + 8
        im = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        d_ = ImageDraw.Draw(im)
        d_.rectangle((0, 0, w, 3), fill=YELLOW)
        top = 18
        d_.text((0, top + fk.size - fn.size - 4), n, font=fn, fill=YELLOW)
        d_.text((44 if yt else 48, top), k.upper(), font=fk, fill=PAPER)
        d_.text((44 if yt else 48, top + fk.size + 8), d, font=fd, fill=TEXT)
        return im

    def lay_poster(self, s, devices):
        """the update's poster: the version in the FM-1's own pixel font, the title in condensed caps (its last word
        black on a full-bleed yellow band), the line, four numbered points, the FM-1 playing"""
        yt, x, w = self._grid()
        self._up_folio(s)
        ver = s.get("ver", VERSION)
        unit = max(1, pixel_text(ver, 1, YELLOW).width)
        words = s["title"].upper().split()
        head, last = " ".join(words[:-1]), words[-1]
        cw = 900 if yt else w                               # the type's column
        f = self._fit(head, "cond", cw, 260)
        t = text_img(head, f, PAPER, leading=0.86)
        lt = text_img(last, f, BG, leading=0.86)
        if yt:                                              # the block centred on the page, under the folio
            ph = (self._point("01", "X", "x", 400, yt).height + 26) * ((len(s.get("points") or []) + 1) // 2) - 26
            cap_h = self._caps(s["caption"].upper(), cw, 56)[0].height + 44 if s.get("caption") else 0
            total = t.height + 18 + lt.height + 44 + 40 + cap_h + ph
            y = max(110, 90 + (self.H - 90 - total) // 2)
            v = pixel_text(ver, max(4, 640 // unit), YELLOW)
            self.layers.append(Layer(v, (self.W - x - v.width, y + 8), 0.0, rise=0))
        else:
            v = pixel_text(ver, max(4, 560 // unit), YELLOW)
            self.layers.append(Layer(v, (x, 118), 0.0, rise=0))
            y = 118 + v.height + 56
        self.layers.append(Layer(t, (x, y), 0.1, rise=30))
        y += t.height + 18
        pad = 22
        band = Image.new("RGBA", ((x + cw + 40) if yt else self.W, lt.height + 2 * pad), YELLOW + (255,))
        band.alpha_composite(lt, (x, pad))
        self.layers.append(Layer(band, (0, y), 0.2, rise=0))
        y += band.height + 40
        if s.get("caption"):
            c, _ = self._caps(s["caption"].upper(), cw, 56 if yt else 62)
            self.layers.append(Layer(c, (x, y), 0.3))
            y += c.height + 44
        pts = s.get("points") or []
        gap = 40
        pw = (cw - gap) // 2
        for i, (n, k, d) in enumerate(pts):
            im = self._point(n, k, d, pw, yt)
            r, c_ = divmod(i, 2)
            self.layers.append(Layer(im, (x + c_ * (pw + gap), y + r * (im.height + 26)), 0.4 + 0.06 * i))
        if pts:
            y += ((len(pts) + 1) // 2) * (im.height + 26) - 26
        if yt:                                              # the right column: its bottom on the points' bottom
            sc_ = 0.92
            self.dev = (devices(sc_), (self.W - x - round(868 * sc_), y - round(530 * sc_)))
        else:                                               # under the points, as big as the page leaves
            sc_ = min(1.08, (self.H - 64 - y - 56) / 530)
            self.dev = (devices(sc_), ((self.W - round(868 * sc_)) // 2, self.H - 64 - round(530 * sc_)))

    def lay_card(self, s, devices):
        """one feature of the update: the kicker, the title in caps, a line, the chips on the margin; the live screen
        (yt: the right column; the Short: under the type, centred) and the FM-1 under it on the Short"""
        yt, x, w = self._grid()
        self._up_folio(s)
        cw = 760 if yt else w
        k = text_img(s.get("kicker", "").upper(), font("mono", 24 if yt else 28), YELLOW)
        t, _ = self._caps(s["title"].upper(), cw, 120 if yt else 132)
        c = text_img(s.get("caption", ""), font("hmed", 34 if yt else 38), TEXT, max_w=cw, leading=1.28)
        ch = self._chips_h(s.get("chips"), cw)
        h = k.height + 22 + t.height + 30 + c.height + (20 + ch if ch else 0)
        screen = s.get("screen", True)
        if yt and screen:
            size = 800
            b = self._bezel(size)
            top = (self.H - b) // 2 + 30
            self.big = (size, (self.W - x - b, top))
            y = top + (b - h) // 2
        elif yt:                                            # the FM-1 in the right column, the type beside it
            sc_ = 1.0
            dw, dh = round(868 * sc_), round(530 * sc_)
            top = (self.H - dh) // 2 + 30
            self.dev = (devices(sc_), (self.W - x - dw, top))
            y = top + (dh - h) // 2
        elif screen:
            y = 140
        else:                                               # the type and the FM-1 as one block, centred
            y = (self.H - (h + 80 + round(530 * 1.1))) // 2
        self.layers.append(Layer(k, (x, y), 0.1))
        y += k.height + 22
        self.layers.append(Layer(t, (x, y), 0.18, rise=26))
        y += t.height + 30
        self.layers.append(Layer(c, (x, y), 0.28))
        y += c.height
        if ch:
            y = self._text_column({"chips": s["chips"]}, x, y + 10, cw)
        if not yt:
            sc_ = 0.86 if screen else 1.1
            dh = round(530 * sc_)
            self.dev = (devices(sc_), ((self.W - round(868 * sc_)) // 2, self.H - 56 - dh if screen else y + 80))
            if screen:
                y0, y1 = y + 50, self.H - 56 - dh - 40
                size = min(840, int((y1 - y0) / (1 + 2 / 22)))
                b = self._bezel(size)
                self.big = (size, ((self.W - b) // 2, y0 + (y1 - y0 - b) // 2))

    def _label(self, s, w):
        """a section label: yellow mono caps on a hairline"""
        f = font("mono", 20)
        im = Image.new("RGBA", (w, 34), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.text((0, 0), s.upper(), font=f, fill=YELLOW)
        d.line((0, 32, w, 32), fill=RULE + (255,), width=2)
        return im

    def _toc_row(self, n, name, w, yt):
        fn, fb = font("mono", 20 if yt else 22), font("hbold", 27 if yt else 30)
        im = Image.new("RGBA", (w, 44), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.text((0, 8), n, font=fn, fill=MUTED)
        while fb.getlength(name) > w - 54 and len(name) > 4:
            name = name[:-2].rstrip() + "…"
        d.text((54, 2), name, font=fb, fill=YELLOW if n == "+" else PAPER)
        return im

    def _facts(self, x, y, cw, delay):
        for i, (k, v) in enumerate(self.FEATURES):
            self.layers.append(Layer(self._fact(k, v, cw - 20), (x + (i % 2) * cw, y + (i // 2) * 98), delay + 0.06 * i))

    def _fact(self, k, v, w):
        """one firmware fact: a yellow square, the fact in bold, a line of detail"""
        fb, fm = font("hbold", 30), font("hmed", 22)
        im = Image.new("RGBA", (w, 86), (0, 0, 0, 0))
        d = ImageDraw.Draw(im)
        d.rectangle((0, 12, 11, 23), fill=YELLOW)
        d.text((26, 2), k, font=fb, fill=PAPER)
        d.text((26, 44), v, font=fm, fill=MUTED)
        return im

    def lay_thumb(self, s, devices):
        """a thumbnail as a poster: a giant ghost word behind, the folio, the title as big as fits, the yellow rule,
        the line under it, feature chips; the live screen big and tilted over the FM-1, which runs off the page; a
        yellow badge"""
        self.panels = [((0, 0, self.W, self.H), BG)]
        yt = self.fmt == "yt"
        x, w = (70, 1780) if yt else (64, 952)
        if s.get("ghost") and yt:                           # the texture: one huge word in a shade above the page
            g = text_img(s["ghost"].upper(), font("cond", 420 if yt else 400), (30, 32, 31), track=-0.02, leading=0.8)
            gy = (self.H - g.height + 40) if yt else 1120
            self.under = [(g, (x - 20, gy))]
        self._folio(x, 46, w, s.get("folio_l", ""), s.get("folio_r", ""))
        tw = 980 if yt else 952
        fs = 220 if yt else 214
        while True:
            t = text_img(s["title"].upper(), font("cond", fs), PAPER, track=-0.01, max_w=tw, leading=0.84)
            if t.height <= (560 if yt else 600) or fs < 90:
                break
            fs -= 8
        y = 122 if yt else 130
        self.layers.append(Layer(t, (x - 6, y), 0.0, rise=0))
        y += t.height + 22
        self.layers.append(Layer(Image.new("RGBA", (t.width, 16), YELLOW + (255,)), (x, y), 0.0, rise=0))
        y += 16 + 24
        k = text_img(s["kicker"].upper(), font("cond", 92 if yt else 88), YELLOW, leading=0.9, max_w=tw)
        self.layers.append(Layer(k, (x - 3, y), 0.0, rise=0))
        y += k.height + 34
        if s.get("tags"):                                   # the chips, in a row (wrapping) under the kicker
            f = font("mono", 30 if yt else 30)
            cx, cy = x, y
            for tg in s["tags"]:
                c = chip(tg, f, fg=PAPER, line=(90, 92, 88), pad=(20, 10))
                if cx + c.width > x + tw:
                    if yt:                                  # one row on the landscape poster: drop what won't fit
                        break
                    cx, cy = x, cy + c.height + 12
                self.layers.append(Layer(c, (cx, cy), 0.0, rise=0))
                cx += c.width + 12
            y = cy + c.height
        if yt and y > self.H - 300:                         # no room left under the text for the ghost word
            self.under = []
        if yt:                                              # the FM-1 runs off the bottom right; the screen over it
            sc = 1.18
            dxy = (1920 - round(868 * sc) + 70, 1080 - round(530 * sc) + 90)
            self.big = (480, (1920 - 540 - 230, 120), -6)
            if s.get("card"):
                self.big = (400, (1000, 330), -6)
        else:
            sc = 1.3
            dxy = ((1080 - round(868 * sc)) // 2 + 40, 1920 - round(530 * sc) + 80)
            self.big = (500, (1080 - 580 - 70, max(y + 50, dxy[1] - 560)), -6)
            if s.get("card"):
                self.big = (440, (1080 - 500 - 40, max(y + 140, dxy[1] - 440)), -6)
        self.dev = (devices(sc), dxy)
        if s.get("card") and Path(s["card"]).exists():      # the MPC3000 as a tilted photo card with its caption
            self.cards = [self._card(s["card"], 580 if yt else 560, s.get("card_cap", ""),
                                     (1250, 92) if yt else (36, max(y + 30, dxy[1] - 560)), 4, right=yt, top=not yt)]
        if s.get("badge"):                                  # a yellow disc on the screen's corner
            r = 120 if yt else 112
            bimg = Image.new("RGBA", (2 * r, 2 * r), (0, 0, 0, 0))
            d = ImageDraw.Draw(bimg)
            d.ellipse([0, 0, 2 * r - 1, 2 * r - 1], fill=YELLOW + (255,))
            lines = s["badge"].split("\n")
            fs_ = [font("cond", 96 if i == 0 else 40) for i in range(len(lines))]
            hs = [f.getbbox(l)[3] - f.getbbox(l)[1] for f, l in zip(fs_, lines)]
            ty = r - (sum(hs) + 10 * (len(lines) - 1)) // 2
            for f, l, h in zip(fs_, lines, hs):
                bb = f.getbbox(l)
                d.text((r - (bb[2] - bb[0]) // 2 - bb[0], ty - bb[1]), l, font=f, fill=INK)
                ty += h + 10
            bx, by = self.big[1]
            bi = bimg.rotate(8, resample=Image.BICUBIC, expand=True)
            px = min(bx + self.big[0] + 2 * (self.big[0] // 22) - r, self.W - bi.width - 24)
            py = by - 50
            if yt and getattr(self, "cards", None):         # on the card's top-left corner, clear of the photo
                px, py = 1170, 70
            self.layers.append(Layer(bi, (px, py), 0.0, rise=0))

    def _card(self, path, w, cap, xy, ang, right=False, top=False):
        """a cut-out unit (PNG with alpha), a soft shadow under it, a mono caption below"""
        ph = Image.open(path).convert("RGBA")
        ph = ph.resize((w, round(w * ph.height / ph.width)), Image.LANCZOS)
        capf = font("mono", 22)
        ch = capf.getbbox("Ag")[3] + 18 if cap else 0
        cd = Image.new("RGBA", (w, ph.height + ch), (0, 0, 0, 0))
        cd.alpha_composite(ph, (0, ch if top else 0))
        if cap:
            cx = w - int(capf.getlength(cap.upper())) - 10 if right else 10
            ImageDraw.Draw(cd).text((cx, 0 if top else ph.height + 14), cap.upper(), font=capf, fill=MUTED)
        cd = cd.rotate(ang, resample=Image.BICUBIC, expand=True)
        out = Image.new("RGBA", (cd.width + 70, cd.height + 70), (0, 0, 0, 0))
        sh = Image.new("RGBA", ph.size, (0, 0, 0, 0))
        sh.putalpha(ph.getchannel("A").point(lambda v: v * 0.8))
        sh = sh.rotate(ang, resample=Image.BICUBIC, expand=True)
        out.alpha_composite(sh, (26, 40 + (ch if top else 0)))
        out = out.filter(ImageFilter.GaussianBlur(20))
        out.alpha_composite(cd, (0, 0))
        return out, xy

    def lay_device(self, s, devices):
        if self.fmt == "yt":
            self.dev = (devices(1.45), ((1920 - 1259) // 2, 1080 - 769 - 36))
            self._text_column({k: s.get(k) for k in ("kicker", "title")}, 110, 110, 1700, big=56)
        else:
            y = self._text_column({k: s.get(k) for k in ("kicker", "title", "caption")}, 80, 220, 920, big=96)
            self.dev = (devices(1.12), ((1080 - 972) // 2, max(y + 60, 1000)))

    def lay_end(self, s, devices):
        """the back page: FMPC3000 as a masthead, the tagline, the yellow rule, where to get it, then the credits in
        columns; the FM-1 still playing"""
        self.panels = [((0, 0, self.W, self.H), BG)]
        yt = self.fmt == "yt"
        w = self.W - (140 if yt else 128)
        x = 70 if yt else 64
        self._folio(x, 46, w, "FMPC3000 · " + s.get("folio", "Tutorial"), "M-VAVE FM-1 · Version " + VERSION)
        cw = 860 if yt else w                               # the text column
        t = text_img("FMPC3000", font("black", 166 if yt else 170), PAPER, track=-0.085, leading=1.0)
        if yt:
            self.dev = (devices(0.95), (1920 - 825 - 70, 1080 - 504 - 120))
            y = 150
        else:
            self.dev = (devices(1.1), ((1080 - 955) // 2, 1920 - 583 - 64))
            y = 130
        self.layers.append(Layer(t, (x - 8, y), 0.1, rise=30))
        y += t.height + 6
        tag = text_img(s.get("tag", "FOUR SAMPLES. THAT SWING."), font("cond", 66 if yt else 72), YELLOW, leading=0.9)
        self.layers.append(Layer(tag, (x, y), 0.25))
        y += tag.height + 26
        self.layers.append(Layer(Image.new("RGBA", (min(cw, t.width), 12), YELLOW + (255,)), (x, y), 0.3, rise=0))
        y += 12 + 30
        self.layers.append(Layer(self._label("Get it · read the manual", min(cw, t.width)), (x, y), 0.4))
        y += 48
        u = text_img("jazzyrhythmer.github.io/fmpc3000", font("hbold", 46 if yt else 50), PAPER, max_w=cw)
        self.layers.append(Layer(u, (x, y), 0.45))
        y += u.height + 10
        m = text_img(s.get("note", "Install it in Chrome or Edge over USB; the web editor and the manual are there too."),
                     font("hmed", 24 if yt else 28), TEXT, max_w=min(cw, t.width), leading=1.3)
        self.layers.append(Layer(m, (x, y), 0.5))
        y += m.height + (54 if yt else 44)
        cols = [("Built on", ["Hortator by DEADACTIVE", "Felucca by Leo Kuroshita", "/ Hügelton Instruments"]),
                ("License", ["GPL-3.0 · Version " + VERSION, "Not affiliated with M-VAVE", "or Akai Professional"])]
        ccw = min(cw, t.width) // 2
        for i, (h, lines) in enumerate(cols):
            self.layers.append(Layer(self._label(h, ccw - 30), (x + i * ccw, y), 0.6 + 0.08 * i))
            im = text_img("\n".join(lines), font("hmed", 22 if yt else 25), MUTED, leading=1.4)
            self.layers.append(Layer(im, (x + i * ccw, y + 48), 0.65 + 0.08 * i))
        if s.get("facts"):                                  # (a video's own: its feature's points)
            self.FEATURES = s["facts"]
        if yt:                                              # the firmware, above the FM-1
            self.layers.append(Layer(self._label(s.get("facts_label", "The firmware"), 800), (1050, 128), 0.5))
            self._facts(1050, 178, 410, 0.55)
        else:                                               # under the credits
            fy = y + 48 + im.height + 40
            self.layers.append(Layer(self._label(s.get("facts_label", "The firmware"), w), (x, fy), 0.8))
            self._facts(x, fy + 50, w // 2, 0.85)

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
        for cd, xy in getattr(self, "cards", []):           # a photo card: over the FM-1, under the big screen
            im.alpha_composite(cd, xy)
        if self.big:
            size, xy = self.big[:2]
            fr = framed_screen(scr, size)
            if len(self.big) > 2:                           # tilted, with a soft shadow under it
                fr = fr.rotate(self.big[2], resample=Image.BICUBIC, expand=True)
                sh = Image.new("RGBA", fr.size, (0, 0, 0, 0))
                sh.putalpha(fr.getchannel("A").point(lambda v: v * 0.7))
                sh = sh.filter(ImageFilter.GaussianBlur(24))
                im.alpha_composite(sh, (xy[0] + 18, xy[1] + 30))
            im.alpha_composite(fr, xy)
        ta = t + (99 if self.spec.get("cont") else 0)      # cont: a scene going on from the last (the Short's cut
        for l in self.layers:                               # inside a chapter): no coming in, no fade
            l.draw(im, ta)
        if self.steps:
            st = self.spec.get("step_t")
            on = max([i for i, x in enumerate(st) if x <= t] or [-1]) if st else None
            for i, (a, b, xy) in enumerate(self.steps):
                Layer(a if on is None or i == on else b, xy, 0.35 + 0.1 * i, rise=10).draw(im, ta)
        if t < 0.2 and not self.spec.get("cont"):                                         # a short fade in from black at each cut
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
