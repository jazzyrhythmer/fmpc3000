#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 FMPC-1 contributors
"""The landing page's start-screen animation, rendered by the host UI (tests/ui_host.h, as tests/ui_test.c
test_boot_anim does): the FMPC3000 16-pad logo, the title spelled in, the yellow playhead and BY JAZZY RHYTHMER,
in the BLUE theme, a frame every 20 ms of the 1 s animation (identical frames merged).

  tools/site_boot.py [OUT_DIR]     (default web/site/assets/boot; needs cc, build/gen and Python PIL)

writes fmpc3000-boot.gif (looping, the last frame held) and fmpc3000-boot.png (240 x 240, the last frame, the still).
"""
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
STEP_MS, HOLD_MS = 20, 2600
HARNESS = r"""
#include <stdint.h>
#include <stdio.h>
static uint8_t usr_img[4u * 0x14000u];
#define SMP_USER_XIP(k) ((const uint8_t *)usr_img + (k) * 0x14000u)
#include "ui_host.h"
int main(int argc, char **argv)
{
    char p[512];
    uint32_t i;
    ui_host_init();
    theme_set(THEME_TAG | 2u);                       /* BLUE */
    fm1_ms = 10000u;
    draw_boot_title();                               /* main.c's first frame: the pads, no title */
    snprintf(p, sizeof p, "%s/f%03u.ppm", argv[1], 0u);
    shot(p);
    for (i = 0; ; i++) {
        fm1_ms = 10000u + i * STEP;
        ui_frame();
        if (!boot_anim.on)
            break;
        snprintf(p, sizeof p, "%s/f%03u.ppm", argv[1], i + 1u);
        shot(p);
    }
    return 0;
}
"""


def main(out):
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as d:
        d = Path(d)
        (d / "boot.c").write_text(HARNESS, encoding="utf-8")
        subprocess.run(["cc", "-O2", "-w", f"-DSTEP={STEP_MS}u", "-I" + str(ROOT / "build" / "gen"),
                        "-I" + str(ROOT / "firmware" / "src"), "-I" + str(ROOT / "tests"), "-o", str(d / "boot"),
                        str(d / "boot.c"), "-lm"], check=True)
        (d / "f").mkdir()
        subprocess.run([str(d / "boot"), str(d / "f")], check=True)
        frames = [Image.open(f).convert("RGB") for f in sorted((d / "f").glob("f*.ppm"))]
    merged, ms = [], []
    for im in frames:
        if merged and im.tobytes() == merged[-1].tobytes():
            ms[-1] += STEP_MS
        else:
            merged.append(im)
            ms.append(STEP_MS)
    ms[-1] = HOLD_MS
    merged[-1].save(out / "fmpc3000-boot.png", optimize=True)
    merged[0].save(out / "fmpc3000-boot.gif", save_all=True, append_images=merged[1:], duration=ms, loop=0,
                   optimize=False, disposal=1)
    print(f"site_boot: {out}: fmpc3000-boot.gif ({len(merged)} frames), fmpc3000-boot.png")


if __name__ == "__main__":
    main(Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "web" / "site" / "assets" / "boot")
