#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The manual's two map figures (docs/manual/img), drawn with PIL:

  00-panel-map.png   the FM-1 (tools/fig/fm1-photo.png, M-VAVE's product photo) with an FMPC3000 screen in its
                     display and the six zones numbered
  00-screen-map.png  a STEP screen (docs/manual/img/04-step.png, from tests/manual_test.c) with its five regions marked,
                     the rows from firmware/src/ui.c (Y_HEAD .. Y_CRUMB)

  tools/manual_figs.py            (needs Python PIL; uses a system sans / mono font if there is one)

Run it after the manual's screens are made (tests/run_drum_tests.sh), then tools/build_manual.py.
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent.parent
IMG = ROOT / "docs" / "manual" / "img"
BG, PANEL, LINE, PAPER, INK, ACC, DIM = "#0c0d0d", "#1a1a17", "#55554c", "#ededdf", "#101010", "#ffd84a", "#9a9a90"


def font(size, mono=False, bold=False):
    names = (["/System/Library/Fonts/SFNSMono.ttf", "/System/Library/Fonts/Menlo.ttc",
              "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf"] if mono else
             (["/System/Library/Fonts/Supplemental/Arial Bold.ttf"] if bold else []) +
             ["/System/Library/Fonts/Supplemental/Arial.ttf", "/System/Library/Fonts/Helvetica.ttc",
              "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"])
    for n in names:
        try:
            return ImageFont.truetype(n, size)
        except OSError:
            pass
    return ImageFont.load_default()


def ctext(d, cx, cy, s, f, fill):
    l, t, r, b = d.textbbox((0, 0), s, font=f)
    d.text((cx - (r - l) / 2 - l, cy - (b - t) / 2 - t), s, font=f, fill=fill)


def badge(d, cx, cy, n, r=15):
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=ACC, outline=INK, width=max(2, r // 8))
    ctext(d, cx, cy, str(n), font(r + r // 6, bold=True), INK)


def panel_map():
    """the real FM-1 (tools/fig/fm1-photo.png: M-VAVE's product photo, 1000 x 1000) with an FMPC3000 STEP screen in
    its display, the six zones numbered and the 16 long keys numbered under it"""
    S = 2                                                  # worked at 2x: the screen sharp, the badges legible
    photo = Image.open(ROOT / "tools" / "fig" / "fm1-photo.png").convert("RGBA")
    photo = Image.alpha_composite(Image.new("RGBA", photo.size, BG), photo).convert("RGB")   # its clear edge: BG
    photo = photo.resize((photo.width * S, photo.height * S), Image.LANCZOS)
    scr = Image.open(IMG / "04-step.png").convert("RGB").resize((148 * S, 148 * S), Image.LANCZOS)
    mask = Image.new("L", scr.size, 0)
    ImageDraw.Draw(mask).rounded_rectangle((0, 0, scr.width - 1, scr.height - 1), 5 * S, fill=255)
    photo.paste(scr, (322 * S, 311 * S), mask)
    X0, Y0, X1, Y1 = 66, 234, 934, 764                    # the device, cropped
    dev = photo.crop((X0 * S, Y0 * S, X1 * S, Y1 * S))
    im = Image.new("RGB", (dev.width, dev.height + 100 * S), BG)
    im.paste(dev, (0, 0))
    d = ImageDraw.Draw(im)

    def at(x, y):                                          # photo coordinates to the figure's
        return (x - X0) * S, (y - Y0) * S

    for n, (x, y) in enumerate(((98, 300), (110, 484), (310, 300), (518, 300), (518, 400), (110, 548)), 1):
        badge(d, *at(x, y), n, r=15 * S)
    keys = [141, 189, 237, 285, 332, 380, 427, 476, 523, 571, 619, 666, 714, 762, 810, 858]
    for i, x in enumerate(keys):                           # the white keys' numbers: the steps / pads 1..16
        ctext(d, *at(x, 772), str(i + 1), font(15 * S, mono=True, bold=True), PAPER)
    ctext(d, *at(500, 796), "THE 16 LONG KEYS: STEPS / PADS 1-16 (F3..G5)   THE 11 SHORT KEYS: THE BLACK KEYS",
          font(12 * S, mono=True), DIM)
    ctext(d, *at(500, 822), "1 ROTARY CONTROLS  2 OCT  3 SCREEN  4 KNOB 1-4  5 BUTTONS  6 KEYS",
          font(14 * S, mono=True, bold=True), PAPER)
    im = im.resize((im.width * 3 // 4, im.height * 3 // 4), Image.LANCZOS)   # (the manual inlines it: kept small)
    im.quantize(255, method=Image.Quantize.FASTOCTREE, dither=Image.Dither.NONE).save(IMG / "00-panel-map.png",
                                                                                     optimize=True)


def screen_map():
    src = Image.open(IMG / "04-step.png").convert("RGB")   # 480 x 480: the screen at 2x
    S = src.width // 240
    W = src.width + 600
    im = Image.new("RGB", (W, src.height + 40), BG)
    im.paste(src, (20, 20))
    d = ImageDraw.Draw(im)
    regions = [(0, 16, "1  TOP BAR", "transport, tempo, mode, track, battery"),
               (17, 43, "2  KNOB ROW", "the four values: KNOB 1 to 4"),
               (61, 120, "3  GRAPH AREA", "what the page edits"),
               (181, 31, "4  TRIG STRIP", "16 steps, playhead, bank"),
               (212, 28, "5  BREADCRUMB", "track > sample > page, n/m")]
    big, small = font(24, mono=True, bold=True), font(19, mono=True)
    x0 = 20 + src.width + 18
    for y, h, name, what in regions:
        top, bot = 20 + y * S, 20 + (y + h) * S - 2
        d.rectangle((20, top, 20 + src.width - 1, bot), outline=ACC, width=2)
        d.line((x0 - 10, top + 2, x0 - 10, bot - 2), fill=ACC, width=3)
        d.line((x0 - 14, top + 2, x0 - 6, top + 2), fill=ACC, width=3)
        d.line((x0 - 14, bot - 2, x0 - 6, bot - 2), fill=ACC, width=3)
        mid = (top + bot) / 2
        d.text((x0 + 4, mid - 24 if h > 20 else mid - 20), name, font=big, fill=PAPER)
        d.text((x0 + 4, mid + 4 if h > 20 else mid + 6), what, font=small, fill=DIM)
    im.save(IMG / "00-screen-map.png", optimize=True)


if __name__ == "__main__":
    panel_map()
    screen_map()
    print(f"manual_figs: {IMG}: 00-panel-map.png, 00-screen-map.png")
