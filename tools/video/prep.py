#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# FMPC3000: 2026 FMPC3000 contributors
"""The user's backup as the renderer's input (tests/video_render.c): the web editor's files, made by Projects >
Back up all (fmpc3000-backup-*.json) and Samples > Back up (fmpc3000-sample-SAMPLEn-*.fsmp), into DATA_DIR as

  proj_<S>_record.bin, proj_<S>_locks.bin, proj_<S>_vars.bin   each project's three objects (S = A..D; absent: none)
  slot<k>.fsmp                                                  SAMPLE k+1's backup (k = 0..3), as its file

  tools/video/prep.py BACKUP.json FSMP_DIR DATA_DIR
"""
import base64
import json
import re
import sys
import zlib
from pathlib import Path


def main(backup, fsmp_dir, out):
    out = Path(out)
    out.mkdir(parents=True, exist_ok=True)
    d = json.loads(Path(backup).read_text())
    for s, p in d["projects"].items():
        if not p:
            continue
        for key, name in (("record", "record"), ("locks", "locks"), ("variations", "vars")):
            o = p["objects"].get(key)
            if not o:
                continue
            b = base64.b64decode(o["data"])
            if len(b) != int(o["size"]) or zlib.crc32(b) != int(o["crc32"], 16):
                sys.exit(f"prep: project {s} {key}: size or CRC does not match")
            (out / f"proj_{s}_{name}.bin").write_bytes(b)
        print(f"prep: project {s}: {', '.join(k for k in p['objects'] if p['objects'][k])}"
              f"{' (UNSAVED edits on the FM-1 are not in the backup)' if p['summary'].get('unsaved') else ''}")
    for f in sorted(Path(fsmp_dir).glob("*.fsmp")):
        m = re.search(r"SAMPLE([1-4])", f.name)
        if m:
            (out / f"slot{int(m.group(1)) - 1}.fsmp").write_bytes(f.read_bytes())
            print(f"prep: {f.name} -> slot{int(m.group(1)) - 1}.fsmp")


if __name__ == "__main__":
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    main(*sys.argv[1:])
