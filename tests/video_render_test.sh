#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
# tests/video_render.c on the demo: 2 s of PLAY are 60 frames and 88,200 audio frames (44.1 kHz), not silent, the screen moving.
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=build/video/test_render
GEN=build/sim/gen
[ -f "$GEN/sim_keymap.h" ] || bash tools/build_sim.sh --host-only >/dev/null
mkdir -p "$OUT"
cc -O2 -U_FORTIFY_SOURCE -w -I"$GEN" -Ifirmware/src -Itests '-DFELUCCA_VERSION="DRUM-0.1.0"' \
    -o build/video/video_render tests/video_render.c -lm
printf '0 btn PLAY\n2 end\n' > "$OUT/script.txt"
build/video/video_render - "$OUT/script.txt" "$OUT" >/dev/null
python3 - "$OUT" <<'PY'
import sys, json, wave
d = sys.argv[1]
info = json.load(open(f"{d}/info.json"))
w = wave.open(f"{d}/audio.wav")
fb = open(f"{d}/frames.rgb565", "rb").read()
n = 240 * 240 * 2
ok = [info["frames"] == 60, w.getnframes() == 88200, w.getframerate() == 44100, info["peak"] > 1000,
      len(fb) == 60 * n, fb[:n] != fb[59 * n:], len(open(f"{d}/leds.txt").read().splitlines()) == 60]
print("video_render_test:", "ok" if all(ok) else f"FAILED {ok}")
sys.exit(0 if all(ok) else 1)
PY
