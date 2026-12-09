#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""A contact sheet of a render's screens at given seconds (writing scripts):  sheet.py RENDER_DIR OUT.png T1 T2 ..."""
import sys
from PIL import Image, ImageDraw
d, out, ts = sys.argv[1], sys.argv[2], [float(x) for x in sys.argv[3:]]
fb = open(f"{d}/frames.rgb565", "rb")
cols = 6
sh = Image.new("RGB", (cols * 250, ((len(ts) + cols - 1) // cols) * 268), (20, 20, 20))
for i, t in enumerate(ts):
    fb.seek(int(t * 30) * 115200)
    im = Image.frombytes("RGB", (240, 240), fb.read(115200), "raw", "BGR;16")
    x, y = (i % cols) * 250, (i // cols) * 268
    sh.paste(im, (x + 5, y + 24))
    ImageDraw.Draw(sh).text((x + 6, y + 6), f"{t:.1f}s", fill=(255, 216, 74))
sh.save(out)
