#!/bin/sh
# Host suite of the drum fork (no hardware, no toolchain): generated headers, drum_test, guards.
set -e
cd "$(dirname "$0")/.."
PY="${PYTHON:-python3}"
"$PY" tools/build.py --gen-only >/dev/null
OUT=build/host
mkdir -p "$OUT"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/drum_test" tests/drum_test.c -lm
"$OUT/drum_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/sound_pack_test" tests/sound_pack_test.c -lm
"$OUT/sound_pack_test"
cc -O1 -g -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/delay_test" tests/delay_test.c -lm   # (the delay: TIME, PING-PONG; UBSan)
"$OUT/delay_test"
cc -O1 -g -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/reverb_test" tests/reverb_test.c -lm   # (the reverb's HALL; UBSan)
"$OUT/reverb_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/usb_audio_test" tests/usb_audio_test.c -lm
"$OUT/usb_audio_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/usbmode_test" tests/usbmode_test.c tests/usb8_ref.c -lm   # (MENU > USB AUDIO: the reconnect)
"$OUT/usbmode_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/usbmode_test_ble" tests/usbmode_test.c tests/usb8_ref.c -lm   # (.. the Bluetooth build: 10 CH and Bluetooth alternately)
"$OUT/usbmode_test_ble"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/midi_clock_test" tests/midi_clock_test.c -lm
"$OUT/midi_clock_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/sync_test" tests/sync_test.c -lm   # (GLO SYNC / THRU / ROUT: ASan + UBSan)
"$OUT/sync_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/sync_test_ble" tests/sync_test.c -lm   # (.. the Bluetooth build's BLE / BOTH)
"$OUT/sync_test_ble"
cc -O1 -g -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/metro_test" tests/metro_test.c -lm   # (UBSan: the click in the mix)
"$OUT/metro_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ifirmware/src -o "$OUT/led_dim_test" tests/led_dim_test.c   # (the key backlight on the real scan)
"$OUT/led_dim_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ifirmware/src -o "$OUT/enc_test" tests/enc_test.c   # (the knobs on the real scan, #126)
"$OUT/enc_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/perform_test" tests/perform_test.c -lm
"$OUT/perform_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/motion_test" tests/motion_test.c -lm
"$OUT/motion_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/lock_test" tests/lock_test.c -lm   # (locks: ASan + UBSan)
"$OUT/lock_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/micro_test" tests/micro_test.c -lm   # (microtiming, record quantize: ASan + UBSan)
"$OUT/micro_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/song_test" tests/song_test.c -lm
"$OUT/song_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/var_test" tests/var_test.c -lm   # (variations: ASan + UBSan)
"$OUT/var_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/phys_test" tests/phys_test.c -lm
"$OUT/phys_test"
cc -O1 -g -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/filter_test" tests/filter_test.c -lm   # (UBSan: an overflow in the mix aborts: the master limiter hides it otherwise)
"$OUT/filter_test"
cc -O1 -g -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/insert_test" tests/insert_test.c -lm   # (SRR and the INSERT; UBSan: an overflow in the mix aborts)
"$OUT/insert_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/bench_host" tests/bench_host.c -lm
"$OUT/bench_host"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DDM_QCHECK -Ibuild/gen -Ifirmware/src -o "$OUT/drum_test_q" tests/drum_test.c -lm
"$OUT/drum_test_q" > "$OUT/drum_test_q.txt" || { grep FAIL "$OUT/drum_test_q.txt"; exit 1; }
echo "drum_test with Q24 overflow checks: all passed"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/drumsim" tests/drumsim.c -lm
"$OUT/drumsim" build/drum_renders >/dev/null && echo "renders: build/drum_renders"
rm -rf build/ui_shots
mkdir -p build/ui_shots/engines build/ui_shots/seqtools build/ui_shots/seq build/ui_shots/grids build/ui_shots/comp build/ui_shots/lfo build/ui_shots/reson build/ui_shots/perform build/ui_shots/motion build/ui_shots/song build/ui_shots/name build/ui_shots/phys build/ui_shots/filter build/ui_shots/insert build/ui_shots/bt build/ui_shots/fixes build/ui_shots/learn build/ui_shots/voicegraph build/ui_shots/locks build/ui_shots/p2t6 build/ui_shots/boot build/ui_shots/themes/md-red build/ui_shots/themes/red-on-black build/ui_shots/themes/white-on-blue build/ui_shots/themes/black-on-green build/ui_shots/themes/blue-on-white build/ui_shots/themes/green-on-black
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/ui_test" tests/ui_test.c -lm
"$OUT/ui_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/accel_test" tests/accel_test.c -lm   # (the knob acceleration vs upstream's)
"$OUT/accel_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/gfx_test" tests/gfx_test.c -lm
"$OUT/gfx_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/bt_core_test" tests/bt_core_test.c -lm
"$OUT/bt_core_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/smc_test" tests/smc_test.c -lm
"$OUT/smc_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/bt_page_test" tests/bt_page_test.c -lm
"$OUT/bt_page_test"
mkdir -p build/manual_shots docs/manual/img && cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined "-DFELUCCA_VERSION=\"DRUM-$(cat VERSION.txt)\"" -Ibuild/gen -Ifirmware/src -o "$OUT/manual_test" tests/manual_test.c -lm && { "$OUT/manual_test" > "$OUT/manual_test.txt" || { grep -v '^ok' "$OUT/manual_test.txt"; exit 1; }; } && tail -1 "$OUT/manual_test.txt" && { "$PY" -c 'import glob, os, PIL.Image as I; [I.open(p).resize((480, 480), I.NEAREST).quantize(colors=16).save("docs/manual/img/%s.png" % n, optimize=True) for p, n in [(p, os.path.basename(p)[:-4]) for p in sorted(glob.glob("build/manual_shots/*.ppm"))] + [("build/ui_shots/bt/13_devices.ppm", "12-bluetooth"), ("build/ui_shots/bt/12_add_list.ppm", "12-add-device")]]' && echo "manual screens: docs/manual/img" || echo "manual screens: not converted (no PIL?)"; }   # (the manual's screens and its survey: tests/manual_test.c)
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/bt_devs_test" \
    tests/bt_devs_test.c -lm   # (the Bluetooth store, foreign records, torn writes, the saved devices: ASan + UBSan)
"$OUT/bt_devs_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/bt_midi_test" tests/bt_midi_test.c -lm   # (MIDI out, clock out, the release, FM-LINK)
"$OUT/bt_midi_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/bt_fml_test" tests/bt_fml_test.c -lm   # (FM-Link through the sequencer)
"$OUT/bt_fml_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/redraw_test" tests/redraw_test.c -lm   # (the LCD traffic per frame)
"$OUT/redraw_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -DFELUCCA_BLE=1 -Ibuild/gen -Ifirmware/src -o "$OUT/learn_test" tests/learn_test.c -lm   # (MIDI LEARN: ASan + UBSan)
"$OUT/learn_test"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/audio_isr_test" tests/audio_isr_test.c -lm
"$OUT/audio_isr_test"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/boot_test" tests/boot_test.c -lm
"$OUT/boot_test" > "$OUT/boot_test.txt" 2>&1 || { tail -30 "$OUT/boot_test.txt"; exit 1; }
tail -1 "$OUT/boot_test.txt"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/cue_test" tests/cue_test.c -lm   # (cue / variations: ASan + UBSan)
"$OUT/cue_test" > "$OUT/cue_test.txt" 2>&1 || { grep -v "^ok" "$OUT/cue_test.txt" | tail -30; exit 1; }
tail -1 "$OUT/cue_test.txt"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/editor_test" tests/editor_test.c -lm   # (the web editor's core: ASan + UBSan)
"$OUT/editor_test" "$OUT/editor_frames.txt" > "$OUT/editor_test.txt" 2>&1 || { grep -v "^ok" "$OUT/editor_test.txt" | tail -30; exit 1; }
tail -1 "$OUT/editor_test.txt"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/editor_xcheck" tests/editor_xcheck.c -lm   # (the whole editor, scripted)
if command -v node >/dev/null 2>&1; then
    # its frames through the page's codec, byte for byte; one script through the firmware and the mock device
    node tests/editor_wire.mjs "$OUT/editor_frames.txt" "$OUT/editor_xcheck"
else
    echo "editor_wire: SKIPPED (no node)"
fi
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/editor_pattern_test" tests/editor_pattern_test.c -lm   # (the editor's patterns: ASan + UBSan)
"$OUT/editor_pattern_test" > "$OUT/editor_pattern_test.txt" 2>&1 || { grep -v "^ok" "$OUT/editor_pattern_test.txt" | tail -30; exit 1; }
tail -1 "$OUT/editor_pattern_test.txt"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/editor_backup_test" \
    tests/editor_backup_test.c -lm   # (the web editor's backup / restore: ASan + UBSan)
"$OUT/editor_backup_test" > "$OUT/editor_backup_test.txt" 2>&1 || { grep -v "^ok" "$OUT/editor_backup_test.txt" | tail -30; exit 1; }
tail -1 "$OUT/editor_backup_test.txt"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function \
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/editor_sample_test" \
    tests/editor_sample_test.c -lm   # (the web editor's user sample slots: ASan + UBSan)
"$OUT/editor_sample_test" > "$OUT/editor_sample_test.txt" 2>&1 || { grep -v "^ok" "$OUT/editor_sample_test.txt" | tail -30; exit 1; }
tail -1 "$OUT/editor_sample_test.txt"
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/sample_xcheck" \
    tests/sample_xcheck.c -lm   # (the firmware's sample decoder; no sanitizer: zones read through the slot XIP base)
cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/sample_set_xcheck" \
    tests/sample_set_xcheck.c -lm   # (the firmware's SLOT list and decoder on the editor's sets of several samples)
if command -v node >/dev/null 2>&1; then
    # the web editor's samples and sets decoded by the firmware = the page's preview, bit for bit, in its SLOT order
    node tests/sample_xcheck.mjs "$OUT/sample_xcheck" "$OUT/sample_set_xcheck" > "$OUT/sample_xcheck.txt" 2>&1 || { grep -v "^ok" "$OUT/sample_xcheck.txt" | tail -30; exit 1; }
    tail -1 "$OUT/sample_xcheck.txt"
else
    echo "sample_xcheck: SKIPPED (no node)"
fi
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base,array-bounds -fno-sanitize-recover=all -Wall \
    -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/slot_test" \
    tests/slot_test.c -lm   # (the SAMPLE / LAYER sample knobs: SLOT, START, END, old KEY values: ASan + UBSan; a user
                            # slot's zones read through its XIP base)
"$OUT/slot_test" > "$OUT/slot_test.txt" 2>&1 || { grep -v "^ok" "$OUT/slot_test.txt" | tail -30; exit 1; }
tail -1 "$OUT/slot_test.txt"
cc -O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base,array-bounds -fno-sanitize-recover=all -Wall \
    -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -o "$OUT/sampenv_test" \
    tests/sampenv_test.c -lm   # (the SAMPLE model's ATK SUS REL LOOP: the defaults bit-identical, the gate, the loops
                               # exact both ways, projects / locks: ASan + UBSan)
"$OUT/sampenv_test" > "$OUT/sampenv_test.txt" 2>&1 || { grep -v "^ok" "$OUT/sampenv_test.txt" | tail -40; exit 1; }
tail -1 "$OUT/sampenv_test.txt"
XF="-O1 -g -fsanitize=address,undefined -fno-sanitize=shift-base -fno-sanitize-recover=all -Wall -Wno-unused-function
    -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src"   # (the variations across the two builds)
cc $XF -o "$OUT/xbuild_std" tests/xbuild_test.c -lm
cc $XF -DFELUCCA_BLE=1 -o "$OUT/xbuild_ble" tests/xbuild_test.c -lm
"$OUT/xbuild_std" std-make "$OUT/xbuild.img" > "$OUT/xbuild.txt" 2>&1 &&
    "$OUT/xbuild_ble" ble "$OUT/xbuild.img" >> "$OUT/xbuild.txt" 2>&1 &&
    "$OUT/xbuild_std" std-check "$OUT/xbuild.img" >> "$OUT/xbuild.txt" 2>&1 &&
    "$OUT/xbuild_ble" ble-alone >> "$OUT/xbuild.txt" 2>&1 || { grep -v "^ok" "$OUT/xbuild.txt" | tail -30; exit 1; }
grep "^xbuild_test" "$OUT/xbuild.txt"
cc -O2 -DCUE_COST -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src \
    -o "$OUT/cue_cost" tests/cue_test.c -lm   # (the switch block's cost, worst case: host instructions)
"$OUT/cue_cost"
cc -O1 -g -fsanitize=signed-integer-overflow -fno-sanitize-recover=all -Wall -Wno-unused-function -Wno-int-to-pointer-cast \
    -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -Itests -o "$OUT/comp_overflow" tests/comp_overflow.c -lm
"$OUT/comp_overflow"
"$PY" -c "import glob,PIL.Image as I; [I.open(p).resize((480,480),I.NEAREST).save(p[:-4]+'.png') for p in glob.glob('build/ui_shots/**/*.ppm', recursive=True)]" && rm -f build/ui_shots/*.ppm build/ui_shots/engines/*.ppm build/ui_shots/seq/*.ppm build/ui_shots/grids/*.ppm build/ui_shots/comp/*.ppm build/ui_shots/lfo/*.ppm build/ui_shots/reson/*.ppm build/ui_shots/perform/*.ppm build/ui_shots/motion/*.ppm build/ui_shots/song/*.ppm build/ui_shots/name/*.ppm build/ui_shots/phys/*.ppm build/ui_shots/filter/*.ppm build/ui_shots/insert/*.ppm build/ui_shots/bt/*.ppm build/ui_shots/fixes/*.ppm build/ui_shots/learn/*.ppm build/ui_shots/voicegraph/*.ppm build/ui_shots/locks/*.ppm build/ui_shots/p2t6/*.ppm build/ui_shots/seqtools/*.ppm build/ui_shots/themes/*.ppm build/ui_shots/themes/*/*.ppm && echo "screens: build/ui_shots" && "$PY" tools/theme_sheet.py
REF=build/drum_ref
FID=""
if sh tests/fetch_ref.sh >/dev/null 2>&1; then
    python3 tools/gen_grids_tables.py "$REF/eurorack/grids/resources.cc" "$OUT/grids_tables.h"
    cmp -s "$OUT/grids_tables.h" firmware/src/grids_tables.h || { echo "FAIL  grids_tables.h differs from the reference (tools/gen_grids_tables.py)"; exit 1; }
    E="$REF/eurorack"
    c++ -std=c++11 -O1 -w -Itests/grids_stub -I"$E" -I. -o "$REF/grids_ref" tests/grids_ref.cc "$E/grids/pattern_generator.cc" \
        "$E/grids/resources.cc" "$E/avrlib/random.cc"
    "$REF/grids_ref" "$REF/grids_ref.bin"
    cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -Itests \
        -o "$OUT/grids_fidelity" tests/grids_fidelity.c -lm
    "$OUT/grids_fidelity" "$REF/grids_ref.bin"
    python3 tools/gen_comp_tables.py "$REF/eurorack/streams/resources.cc" "$OUT/comp_tables.h"
    cmp -s "$OUT/comp_tables.h" firmware/src/comp_tables.h || { echo "FAIL  comp_tables.h differs from the reference (tools/gen_comp_tables.py)"; exit 1; }
    python3 tools/gen_comp_tables.py "$REF/eurorack/streams/resources.cc" "$REF/comp_lp31k.h" --lp31k
    c++ -std=c++11 -O1 -w -DTEST -I"$E" -I. -o "$REF/comp_ref" tests/comp_ref.cc "$E/streams/compressor.cc" "$E/streams/resources.cc"
    "$REF/comp_ref" "$REF/comp_ref.bin"
    cc -O2 -Wall -Wno-unused-function -Wno-int-to-pointer-cast -Wno-macro-redefined -Ibuild/gen -Ifirmware/src -Itests -I"$REF" \
        -o "$OUT/comp_fidelity" tests/comp_fidelity.c -lm
    "$OUT/comp_fidelity" "$REF/comp_ref.bin"
else
    echo "fidelity: SKIPPED (offline: tests/fetch_ref.sh could not fetch the reference)"
    FID=" (fidelity SKIPPED: offline)"
fi
if sh tests/fetch_daisysp.sh >/dev/null 2>&1; then
    DS=build/drum_ref/DaisySP/Source
    cc -O2 -w -c -o "$OUT/phys_fixed.o" tests/phys_fixed.c
    c++ -O2 -std=c++14 -w -I"$DS" -I"$DS/Utility" -o "$OUT/phys_ref" tests/phys_ref.cpp \
        "$DS/PhysicalModeling/modalvoice.cpp" "$DS/PhysicalModeling/resonator.cpp" "$DS/Filters/svf.cpp" \
        "$DS/Dynamics/crossfade.cpp" "$OUT/phys_fixed.o"
    "$OUT/phys_ref" | tail -1
else
    echo "phys_ref: SKIPPED (offline: tests/fetch_daisysp.sh could not fetch DaisySP)"
    FID=" (fidelity SKIPPED: offline)"
fi
sh tests/guard_test.sh
python3 tools/check_untouched.py
echo "ALL DRUM HOST TESTS PASSED$FID"
