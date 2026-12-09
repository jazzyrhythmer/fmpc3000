// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// FMPC-1: 2026 FMPC-1 contributors
//
// Hortator editor protocol 1 (web/EDITOR_PROTOCOL.md): node checks, no browser, no hardware. From the repo root:
//   node web/editor/test_editor.mjs
// - the copies agree: firmware/src/editor_proto.h, proto.mjs, the doc's tables, device_data.json (= the firmware's
//   tables now: tools/gen_editor_data.sh --check, when a C compiler is there)
// - the codec: pack7, the value types, every command's request and reply round trip, the frame whitelist
// - the objects and files: byte-exact round trips, re-sealing, refusals of newer / damaged / foreign files
// - the mock device: every command and its refusals, pushes, cue, backup, restore, the update silence, duplicates
// - FMPC-1, sample-only: no Presets tab, no model picker, Hortator's preset commands answered RC.UNSUPPORTED and never
//   sent by the page's tabs

import { execFileSync } from "node:child_process";
import { readFileSync } from "node:fs";
import { join } from "node:path";
import * as P from "./proto.mjs";
import { OTA_REQ, UPDATE_HANDSHAKE, createMockDevice, isUpdateTraffic, loadDeviceData } from "./mock_device.mjs";
import { connect } from "./session.mjs";
import { SoundModel } from "./tab_sound.mjs";
import { PatternsModel } from "./tab_patterns.mjs";
import { ProjectsModel } from "./tab_projects.mjs";
import { SamplesModel } from "./tab_samples.mjs";

const { CMD, PUSH, RC, DETAIL, CAP, NONE, LK, RS, RK, SCOPE, STEP, U14_NONE } = P;
let failed = 0, passed = 0;
const ok = (cond, what) => { if (cond) passed++; else { failed++; console.log(`FAIL ${what}`); } };
const eqb = (a, b) => !!a && !!b && a.length === b.length && a.every((x, i) => x === b[i]);
const eqn = (a, b) => (!a && !b) || eqb(a, b); // (null = null)
const same = (a, b) => JSON.stringify(a) === JSON.stringify(b);
const HERE = new URL(".", import.meta.url).pathname, ROOT = join(HERE, "../..");
const data = await loadDeviceData();
const fresh = (o) => createMockDevice(data, o);

/* ---------------------------------------------- SAMPL's ATK SUS REL LOOP, PLAY, CUT in the record --- */
{
  const rec = P.decodeProject(fresh().flashObjects(0).record), ia = data.P.indexOf("SATK");
  rec.tracks[4].p[ia] = 9; rec.tracks[4].p[ia + 1] = 100; rec.tracks[4].p[ia + 2] = 127; rec.tracks[4].p[ia + 3] = 2; rec.tracks[4].p[ia + 4] = 0; rec.tracks[4].p[ia + 5] = 0;
  rec.tracks[4].p[ia + 6] = -25; rec.tracks[4].p[ia + 7] = 1;
  const rb = P.encodeProject(rec), back = P.decodeProject(rb), x2 = P.LAYOUT.project.xp2 + 4 * 4;
  ok(back.tracks[4].p.length === 84 && same(back.tracks[4].p.slice(ia), [9, 100, 127, 2, 0, 0, -25, 1]) && same(back.tracks[0].p.slice(ia), [0, 0, 40, 0, 1, 1, 0, 0])
    && rb[x2] === 9 && rb[x2 + 2] === 87 && rb[P.LAYOUT.project.xp2] === 0 && rb[P.LAYOUT.project.xp3 + 4 * 4] === 0 && rb[P.LAYOUT.project.xp3] === 1
    && rb[P.LAYOUT.project.xp3 + 1] === 1 && rb[P.LAYOUT.project.xp3 + 2] === 0 && rb[P.LAYOUT.project.xp3 + 4 * 4 + 2] === 256 - 25
    && rb[P.LAYOUT.project.xp3 + 4 * 4 + 3] === 1 && rb[P.LAYOUT.project.xp3 + 3] === 0
    && eqb(P.encodeProject(back), rb),
  "project: ATK SUS REL LOOP in xp2, PLAY CUT SHIFT SWRES in xp3 (their offset from the power-on value; the kit's PLAY CHOP, CUT ON), round trip");
  const L = P.LAYOUT.project;
  ok(P.magicText(new DataView(rb.buffer).getUint32(0, true)) === "FMP1" && back.format === "FMP1" && back.full && back.ok
    && [0, 1, 2, 3, 4, 5, 6, 7].every((k) => rb[L.rsv_pre + 2 * k] === 0xff && rb[L.rsv_pre + 2 * k + 1] === 0xff && rb[L.rsv_pre_ed + k] === 0)
    && back.tracks.every((t) => t.pre === undefined && t.preEd === undefined),
  "project: an FMP1 record; Hortator's preset references reserved (0xFFFF, 0), not decoded");
  const fdrg = Uint8Array.from(rb), v = new DataView(fdrg.buffer);
  v.setUint32(0, 0x47524446, true); // Hortator's "FDRG": the same layout, not an FMPC-1 object
  v.setUint32(L.sum, P.fnv1a(fdrg, L.sum), true);
  const h = P.decodeProject(fdrg);
  ok(!h.full && !h.ok && h.format === "FDRG" && !P.decodeProject(rb.slice(0, 3000)).ok && eqb(P.sealProject({ record: fdrg }, 2).record, fdrg),
    "project: Hortator's FDRG (and a short record) not decoded, not sealed");
}

/* ------------------------------------------------------------ the copies agree --- */
{
  const h = readFileSync(join(ROOT, "firmware/src/editor_proto.h"), "utf8").replace(/\/\*[\s\S]*?\*\//g, "");
  const E = {};
  for (const m of h.matchAll(/enum\s*\{([^}]*)\}/g)) {
    let v = -1;
    for (const part of m[1].split(",").map((s) => s.trim()).filter(Boolean)) {
      const [n, x] = part.split("=").map((s) => s.trim());
      v = x !== undefined ? (/^ED_/.test(x.split(/\s/)[0]) ? E[x.split(/\s/)[0]] + Number(x.split("+")[1] || 0) : Number(x)) : v + 1;
      E[n] = v;
    }
  }
  for (const m of h.matchAll(/#define\s+(ED_\w+)\s+(0x[0-9A-Fa-f]+|\d+)u?\b/g)) E[m[1]] = Number(m[2]);
  const toC = (k) => k.replace(/([a-z])([A-Z])/g, "$1_$2").toUpperCase();
  ok(Object.entries(CMD).every(([k, v]) => E[`ED_${k}`] === v) && E.ED_CMD_N === 28, "header: command ids = proto.mjs CMD");
  ok(Object.entries(PUSH).every(([k, v]) => E[`ED_P_${k}`] === v), "header: push ids");
  const rcName = { OK: "ED_OK", BAD: "ED_E_BAD", REFUSED: "ED_E_REFUSED", STOP: "ED_E_STOP", FLASH: "ED_E_FLASH", STALE: "ED_E_STALE",
    BUSY: "ED_E_BUSY", UNSUPPORTED: "ED_RC_UNSUPPORTED" };
  ok(Object.entries(RC).every(([k, v]) => E[rcName[k]] === v) && RC.UNSUPPORTED === 7, "header: rc codes (7: UNSUPPORTED)");
  ok(Object.entries(DETAIL).every(([k, v]) => E[`ED_D_${toC(k)}`] === v) && !Object.values(DETAIL).some((v) => v === 17 || v === 18)
    && E.ED_D_PRESET_EMPTY === undefined && E.ED_D_ACID_CAP === undefined, "header: detail codes (no PRESET_EMPTY, ACID_CAP)");
  ok(Object.entries(CAP).every(([k, v]) => E[`ED_CAP_${k}`] === v), "header: capability bits");
  ok(Object.entries(P.DF).every(([k, v]) => E[`ED_DF_${k === "RO" ? "RO" : k}`] === v) && E.ED_SF_RESTORING === P.SF.RESTORING
    && E.ED_SF_SONG === P.SF.SONG && E.ED_SF_NOFLASH === P.SF.NOFLASH, "header: DESC / state flags");
  ok(E.ED_H0 === P.HDR[0] && E.ED_H1 === P.HDR[1] && E.ED_H2 === P.HDR[2] && E.ED_PROTO_MAJOR === P.PROTO.major
    && E.ED_PROTO_MINOR === P.PROTO.minor && E.ED_SEQ_PUSH === P.SEQ_PUSH && E.ED_NONE === NONE && E.ED_U14_NONE === U14_NONE
    && E.ED_REQ_MAX === P.LIMITS.req && E.ED_REPLY_MAX === P.LIMITS.reply && E.ED_PIECE === P.LIMITS.piece
    && E.ED_STATE_N === P.LIMITS.state && E.ED_DESC_ORDER === P.DESC_ORDER, "header: framing constants");
  ok(E.ED_SILENCE_MS === P.TIMING.silence && E.ED_WATCH_MS === P.TIMING.watch && E.ED_RESTORE_IDLE_MS === P.TIMING.restoreIdle
    && E.ED_DUP_MS === P.TIMING.dup, "header: timing");
  ok(E.ED_SZ_PRESETS === undefined && P.SZ.PRESETS === undefined && E.ED_OBJ_PRESETS === P.OBJ.PRESETS && E.ED_RK_PRESETS === RK.PRESETS
    && E.ED_SZ_PROJECT === P.SZ.PROJECT && E.ED_SZ_LOCKS === P.SZ.LOCKS
    && E.ED_SZ_VARS_MIN === P.SZ.VARS_MIN && E.ED_SZ_VARS_MAX === P.SZ.VARS_MAX && E.ED_OBJ_PROJECT === P.OBJ.PROJECT
    && E.ED_OBJ_LOCKS === P.OBJ.LOCKS && E.ED_OBJ_VARS === P.OBJ.VARS && E.ED_OBJ_N === P.OBJ.N, "header: objects and sizes");
  ok(E.ED_STEP_ON === STEP.ON && E.ED_STEP_ACC === STEP.ACC && E.ED_STEP_SLIDE === STEP.SLIDE && E.ED_STEP_TIE === STEP.TIE
    && E.ED_STEP_RAT_SHIFT === STEP.RAT_SHIFT && E.ED_NT_OFFSET === STEP.NT_OFFSET && E.ED_LK_CLEAR_TRACK === LK.CLEAR_TRACK
    && E.ED_RS_ABORT === RS.ABORT && E.ED_RK_PROJECT === RK.PROJECT && E.ED_SC_MODEL === SCOPE.MODEL
    && E.ED_LK_KIND_LOCK === LK.LOCK && E.ED_CUE_VAR === P.CUE.VAR, "header: field enums");
  /* the per-command argument lengths (the device's length check) = what encodeRequest builds */
  const len = (cmd, args) => P.encodeRequest(cmd, 0, args).length - 7;
  const k = { scope: 0, track: 0, id: 0 };
  const L = [[CMD.INFO, {}, "INFO"], [CMD.PAGES, { first: 0 }, "PAGES"], [CMD.DESC, { ...k, first: 0 }, "DESC"],
    [CMD.GET, { ...k, count: 1 }, "GET"], [CMD.SET, { ...k, value: 0 }, "SET"], [CMD.DUMP, { track: 0 }, "DUMP"],
    [CMD.SELECT, { track: 0 }, "SELECT"], [CMD.WATCH, { on: 1 }, "WATCH"], [CMD.STEPS_GET, { slot: 0, var: 0, track: 0 }, "STEPS_GET"],
    [CMD.LOCKS_GET, { slot: 0, track: 0, first: 0 }, "LOCKS_GET"],
    [CMD.LOCK_EDIT, { op: 0, track: 0, step: 0, param: 0, value: 0 }, "LOCK_EDIT"], [CMD.CUE, { kind: 0, n: 0 }, "CUE"],
    [CMD.SAVE, { slot: 0 }, "SAVE"], [CMD.BACKUP_LIST, {}, "BACKUP_LIST"], [CMD.BACKUP_GET, { obj: 0, offset: 0, seq: 0 }, "BACKUP_GET"],
    [CMD.TEXT, { ...k, value: 0 }, "TEXT"], [CMD.SMP_INFO, { slot: 0 }, "SMP_INFO"],
    [CMD.SMP_BEGIN, { slot: 0, len: 1, crc: 0 }, "SMP_BEGIN"], [CMD.SMP_END, { slot: 0, header: new Uint8Array(480) }, "SMP_END"],
    [CMD.SMP_READ, { slot: 0, offset: 0, crc: 0 }, "SMP_READ"], [CMD.SMP_CLEAR, { slot: 0 }, "SMP_CLEAR"]];
  ok(L.every(([c, a, n]) => len(c, a) === E[`ED_LEN_${n}`]) && E.ED_LEN_NAMES === undefined && E.ED_LEN_PRESET_LOAD === undefined,
    "header: ED_LEN_* = the request lengths (none for NAMES / PRESET_LOAD: rc 7 at any length)");
  ok(len(CMD.STEPS_SET, { slot: 0, var: 0, track: 0, first: 0, steps: [{ flags: 0, cond: 0, note: 60 }] }) === E.ED_LEN_STEPS_SET_MIN + 3
    && len(CMD.STEPS_SET, { slot: 0, var: 0, track: 0, first: 0, steps: [P.emptyStep(), P.emptyStep()] }) === E.ED_LEN_STEPS_SET_MIN + 8
    && E.ED_MICRO_OFFSET === STEP.MICRO_OFFSET && data.consts.MICRO_MAX === STEP.MICRO_MAX && E.ED_CAP_NUDGE === CAP.NUDGE
    && len(CMD.RESTORE, { op: RS.BEGIN, kind: 0, slot: 0, magic: 0, parts: [0, 1, 2].map(() => ({ size: 0, crc: 0 })) }) === E.ED_LEN_RESTORE_BEGIN
    && len(CMD.RESTORE, { op: RS.DATA, part: 0, offset: 0, data: [] }) === E.ED_LEN_RESTORE_DATA_MIN
    && len(CMD.RESTORE, { op: RS.COMMIT }) === E.ED_LEN_RESTORE_OP
    && len(CMD.SMP_DATA, { slot: 0, offset: 0, data: [] }) === E.ED_LEN_SMP_DATA_MIN
    && len(CMD.SMP_RENAME, { slot: 0, name: "A" }) === E.ED_LEN_SMP_RENAME_MIN && E.ED_SMP_HDR === 480
    && E.ED_CAP_SAMPLES === CAP.SAMPLES && CAP.SAMPLES === 0x80 && E.ED_CAP_VELO === CAP.VELO && CAP.VELO === 0x100
    && len(CMD.STEPS_SET, { slot: 0, var: 0, track: 0, first: 0, steps: [{ ...P.emptyStep(), vel: 40 }, P.emptyStep()] }) === E.ED_LEN_STEPS_SET_MIN + 10, "header: variable-length minimums");

  const doc = readFileSync(join(ROOT, "web/EDITOR_PROTOCOL.md"), "utf8");
  const rows = new Map([...doc.matchAll(/^\| (\d+) \| ([A-Z_]+) \| /gm)].map((m) => [m[2], Number(m[1])]));
  ok(Object.entries(CMD).every(([n, v]) => rows.get(n) === v), "doc: the command table = CMD");
  const pushes = new Map([...doc.matchAll(/^\| 0x(4[0-9A-F]) \| ([A-Z_]+) \| /gm)].map((m) => [m[2], parseInt(m[1], 16)]));
  ok(Object.entries(PUSH).every(([n, v]) => pushes.get(n) === v), "doc: the push table = PUSH");
  ok(/Hortator editor protocol 1/.test(doc) && /hugelton\/Felucca/.test(doc) && /DEADACTIVE/.test(doc) && /GPL-3\.0/.test(doc),
    "doc: titled protocol 1, credits upstream Felucca (GPL-3.0) and DEADACTIVE");

  /* proto.mjs's layouts and magics = the firmware's (device_data.json) */
  const lay = data.layout, c = data.consts;
  ok(Object.entries(P.LAYOUT.project).every(([n, v]) => lay.project[n] === v) && Object.entries(P.LAYOUT.locks).every(([n, v]) => lay.locks[n] === v)
    && Object.entries(P.LAYOUT.vars).every(([n, v]) => lay.vars[n] === v) && lay.songSize === 36 && lay.project.rsv_pre === P.LAYOUT.project.rsv_pre
    && lay.project.pre === undefined, "layout: object offsets = the firmware's structs (rsv_pre / rsv_pre_ed: Hortator's preset words, reserved)");
  ok(!("presets" in data) && !("banks" in data) && !("uprFx" in data) && !("oldProjects" in data) && !lay.presets && c.NMODELS === 1
    && same(data.modelList, [c.DM_SMPL]) && data.models.length === 1 && data.models[c.DM_SMPL].name === "SAMPL" && !("LAYOUT" in P && "smpl" in P.LAYOUT)
    && P.CAP.UPR2 === 0x40 && P.PROTO.minor === 4, "device data: one model (SAMPL, its id the firmware's DM_SMPL), no presets, no older records");
  ok(P.LAYOUT.pcount === c.P_COUNT && P.LAYOUT.gcount === c.G_COUNT && P.LAYOUT.pStored === c.P_NSTORED && P.LAYOUT.gStored === c.G_NSTORED
    && P.LAYOUT.lkMax === c.LK_MAX && P.LAYOUT.nameLen === c.NAME_LEN && P.SZ.VARS_MAX === c.VAR_BYTES
    && P.NAME_SET === data.nameSet, "layout: counts = the firmware's");
  ok(P.LAYOUT.xp2Def.every((d, j) => data.tp[data.P.indexOf("SATK") + j].def === d) && P.LAYOUT.xp2Def.length === 4
    && data.P.indexOf("SATK") === c.P_NSTORED + P.LAYOUT.xpDef.length && data.P.indexOf("SWRES") === c.P_COUNT - 1
    && same(P.LAYOUT.xp3Def, ["SPLAY", "SCUT", "SHIFT", "SWRES"].map((n) => data.tp[data.P.indexOf(n)].def)),
  "layout: ATK SUS REL LOOP (xp2), PLAY CUT SHIFT SWRES (xp3), their defaults");
  ok(P.LAYOUT.xpDef.every((d, j) => data.tp[c.P_NSTORED + j].def === d)
    && same(P.LAYOUT.timing, ["SLEN", "SDIV", "SSWING", "SRC"].map((n) => data.P.indexOf(n))), "layout: the step-byte parameters' defaults, the timing ids");
  ok(P.MAGIC.PROJ === data.magic.PROJ && P.MAGIC.LK === data.magic.LK && P.MAGIC.VAR === data.magic.VAR && P.magicText(P.MAGIC.PROJ) === "FMP1"
    && same(Object.keys(P.MAGIC), ["PROJ", "LK", "VAR"]) && P.OLD_PROJECTS === undefined && P.isFullRecord === undefined, "layout: magics (FMP1 LKB1 VAR1; no older records)");
  ok(P.ID.MODEL === data.P.indexOf("MODEL") && P.ID.RMODEL === data.P.indexOf("RMODEL") && P.ID.ITYPE === data.P.indexOf("ITYPE")
    && P.ID.GMODE === data.G.indexOf("GMODE") && P.ID.SYNC === data.G.indexOf("SYNC"), "ids: the core.h ids the page names = device_data.json's");
  ok(P.LAYOUT.rsvPre === 0xffff && P.LAYOUT.preNone === undefined && same(data.fmt.slice(0, 3), ["INT", "PCT", "BIPCT"])
    && data.fmt.length === 30 && data.fmt[29] === "SWG", "layout: the reserved preset words (PROJ_PRE_NONE), the F_ list (SWG last)");
  ok([data.tp[data.P.indexOf("SSWING")], data.gp[data.G.indexOf("SWING")]].every((d) => d.label === "SWG" && data.fmt[d.fmt] === "SWG" && d.min === 0 && d.max === 125 && d.def === 0)
    && data.tp[data.P.indexOf("SWRES")].label === "SWRES" && same(data.tp[data.P.indexOf("SWRES")].names, ["1/16", "1/8"]),
  "SWG (track, global): MPC 3000 swing, 0..125 shown 50..75 %; SWRES 1/16 1/8");
  let gen = "skipped (no cc)";
  try { execFileSync("cc", ["--version"], { stdio: "ignore" }); gen = ""; } catch { /* no compiler */ }
  if (!gen) {
    try { execFileSync("sh", [join(ROOT, "tools/gen_editor_data.sh"), "--check"], { stdio: "pipe" }); gen = "ok"; } catch (e) { gen = String(e.stderr || e); }
    ok(gen === "ok", `device_data.json = tests/editor_ids.c's output now (${gen})`);
  } else console.log(`device_data.json check ${gen}`);
}

/* ------------------------------------------------------------------- the codec --- */
{
  let all = true;
  for (let n = 0; n <= 300; n++) {
    const d = Uint8Array.from({ length: n }, (_, i) => (i * 37 + n * 11) & 255), p = P.pack7(d);
    all &&= p.length === P.packedSize(n) && p.every((x) => x < 128) && eqb(P.unpack7(p), d);
  }
  ok(all && P.pack7(new Uint8Array(256)).length === 293, "pack7: round trips 0..300 bytes, 256 -> 293");
  let bad = 0;
  for (const f of [() => P.unpack7([0]), () => P.unpack7([0, 1, 2, 3, 4, 5, 6, 7, 0]), () => P.unpack7([0, 128])]) try { f(); } catch { bad++; }
  ok(bad === 3, "pack7: a group without data or a byte above 127 is refused");
  const w = new P.Writer().u7(127).u14(16383).v14(-8192).v14(8191).u35(0xffffffff).u35(0).str("A ~");
  const r = new P.Reader(w.b);
  ok(r.u7() === 127 && r.u14() === 16383 && r.v14() === -8192 && r.v14() === 8191 && r.u35() === 0xffffffff && r.u35() === 0
    && r.str() === "A ~" && !r.left(), "values: u7 u14 v14 u35 str round trip at their limits");
  bad = 0;
  for (const f of [() => new P.Writer().u7(128), () => new P.Writer().v14(8192), () => new P.Writer().str("é"), () => new P.Writer().u35(-1)]) try { f(); } catch { bad++; }
  ok(bad === 4, "values: out of range refused");
  ok(P.crc32(new TextEncoder().encode("123456789")) === 0xcbf43926 && P.fnv1a(new TextEncoder().encode("a")) === 0xe40c292c,
    "checksums: CRC-32 and FNV-1a check values");
  const blob = Uint8Array.from({ length: 1000 }, (_, i) => (i * 7) & 255);
  ok([0, 1, 2, 3, 999, 1000].every((n) => P.toBase64(blob.slice(0, n)) === Buffer.from(blob.slice(0, n)).toString("base64")
    && eqb(P.fromBase64(P.toBase64(blob.slice(0, n))), blob.slice(0, n))), "base64: as node's, round trip");
  /* the whitelist: only F0 7D 48 54 frames of known commands with a request seq */
  bad = 0;
  for (const f of [() => P.encodeRequest(0, 0), () => P.encodeRequest(28, 0), () => P.encodeRequest(PUSH.STATE, 0, {}),
    () => P.encodeRequest(CMD.INFO, 127), () => P.encodeRequest(CMD.INFO, -1),
    () => P.encodeRequest(CMD.RESTORE, 0, { op: RS.DATA, part: 0, offset: 0, data: new Uint8Array(600) })]) try { f(); } catch { bad++; }
  ok(bad === 6, "whitelist: no unknown command, push id, bad seq or request over 640 bytes can be built");
}

/* ------------------------------------------------- every command against the mock --- */
const m = fresh();
const seen = []; // every frame the device sent (size and header checked at the end)
const feed0 = m.feed.bind(m);
m.feed = (f) => { const out = feed0(f); seen.push(...out); return out; };
const q = (cmd, args) => m.request(cmd, args);
{
  const info = q(CMD.INFO);
  ok(info.rc === 0 && info.magic === "HORTATOR" && info.major === 1 && info.minor === 4 && info.caps === 0x1bd && !(info.caps & (CAP.PRESETS | CAP.UPR2)) && info.ntrk === 8 && info.pcount === 84
    && info.gcount === 42 && info.nmodels === 1 && info.nfact === 0 && info.nuser === 0 && info.nbanks === 0 && info.nslot === 4 && info.maxreq === 640
    && info.state.slot === 0 && info.state.used === 7 && info.state.dirty === 0 && P.checkInfo(info).ok, "INFO: the device, A loaded, nothing unsaved");
  ok(info.state.vmask[0] === 0b10111 && info.state.vmask[1] === 0b11 && info.state.vmask[3] === 1, "INFO: the variations used per slot");
  ok(P.classifyPort("FMPC3000") === "fm1" && P.classifyPort("FMPC3000 MIDI 1") === "fm1" && P.classifyPort("FMPC3000 Port 1") === "fm1"
    && P.classifyPort("FMPC3000:FMPC3000 MIDI 1 20:0") === "fm1" && P.classifyPort("FMPC3000 8ch MIDI 1") === "fm1"
    && P.classifyPort("FMPC3000 8ch Port 1") === "fm1"
    && P.classifyPort("Hortator") === "fm1" && P.classifyPort("Hortator 8ch MIDI 1") === "fm1" && P.classifyPort("Felucca") === "fm1"
    && P.classifyPort("FM-1") === "fm1" && P.classifyPort("Felucca Update") === "update" && P.classifyPort("FM-1_BLE") === null
    && P.classifyPort("IAC Driver Bus 1") === null, "detect: a port's name only says whom to ask first (FM-1 names), not who answers");
  const newer = fresh({ major: 2 }).request(CMD.INFO), foreign = fresh({ magic: "SOMETHNG" }).request(CMD.INFO), old = fresh({ editor: false });
  ok(P.checkInfo(newer).why === "newer" && P.checkInfo(foreign).why === "magic" && old.request(CMD.INFO) === undefined
    && P.checkInfo(null).why === "noeditor" && P.checkInfo({ ...info, major: 0 }).why === "older", "detect: refuses a newer major, another magic, no editor, an older major");

  const pages = [];
  for (let first = 0; ;) {
    const r = q(CMD.PAGES, { first });
    pages.push(...r.pages);
    first += r.pages.length;
    if (first >= r.total || !r.pages.length) break;
  }
  const t0 = q(CMD.DUMP, { track: NONE });
  ok(pages.length > 20 && pages.filter((p) => /^DEST \d$/.test(p.title)).length === 4 && !pages.some((p) => ["PROJECT", "COPY", "TOOLS", "MOTION", "SONG", "STEP", "TRACKS"].includes(p.title))
    && pages[0].title === "SOUND" && same(pages[0].ids, ["E4", "E5", "SPLAY", "SCUT"].map((n) => data.P.indexOf(n))) && !pages.some((p) => p.scope === 0 && p.ids.includes(P.ID.MODEL))
    && pages.some((p) => p.title === "DLY" && p.ids[0] === data.G.indexOf("DMODE")),
  "PAGES: paged, DEST x 4, no slot / motion / song / tools pages, SOUND list from the SAMPLE page SET SLOT PLAY CUT (no MODEL knob), DLY MODE");
  ok(t0.p.length === 84 && t0.g.length === 42 && t0.p[0] === data.consts.DM_SMPL && t0.model === data.consts.DM_SMPL && t0.preset === U14_NONE && t0.edited === 0,
    "DUMP: 84 parameters, 42 globals, SAMPL, no preset (U14_NONE), not edited");
  const names = [];
  let d0;
  for (let first = 0; ;) {
    d0 = q(CMD.DESC, { scope: SCOPE.TRACK, track: NONE, id: 0, first });
    names.push(...d0.items);
    first += d0.items.length;
    if (first >= d0.nnames || !d0.items.length) break;
  }
  const ord = q(CMD.DESC, { scope: SCOPE.TRACK, track: NONE, id: 0, first: P.DESC_ORDER });
  ok(d0.label === "MODEL" && d0.nnames === 1 && same(names, ["SAMPL"]) && (d0.flags & P.DF.ORDER) && same(ord.items, [data.consts.DM_SMPL]),
    "DESC: MODEL's one name (SAMPL), its knob order");
  const div = q(CMD.DESC, { scope: SCOPE.TRACK, track: 0, id: data.P.indexOf("SDIV"), first: P.DESC_ORDER });
  const ldest = q(CMD.DESC, { scope: SCOPE.TRACK, track: 0, id: data.P.indexOf("LFO1_DEST"), first: 0 });
  const e1 = q(CMD.DESC, { scope: SCOPE.TRACK, track: 0, id: 2, first: 0 }), mdl = q(CMD.DESC, { scope: SCOPE.MODEL, track: 0, id: 0, first: 0 });
  const ro = q(CMD.DESC, { scope: SCOPE.GLOBAL, track: 0, id: data.G.indexOf("SLOT"), first: 0 });
  ok(same(div.items, data.tp[data.P.indexOf("SDIV")].order) && ldest.nnames === 28 && ldest.items[0] === "OFF" && ldest.items[11] === "R.TUN" && ldest.items[19] === "SRR" && ldest.items[24] === "MIX"
    && (e1.flags & (P.DF.LOCK | P.DF.CONTEXT)) === (P.DF.LOCK | P.DF.CONTEXT) && mdl.label === data.models[0].edit[0].label
    && (ro.flags & P.DF.RO) && same(ro.items, ["A", "B", "C", "D"]), "DESC: an order, LDEST names, LOCK / CONTEXT / RO flags, scope MODEL");
  const vals = [];
  for (let id = 0; id < 82;) { const r = q(CMD.GET, { scope: 0, track: 0, id, count: 82 - id }); vals.push(...r.values); id += r.values.length; }
  ok(vals.length === 82 && vals.every((v, i) => v.value === t0.p[i]) && vals[0].text === "SAMPL", "GET: all 82 values with their texts, about 25 a reply");
  const lvl = data.P.indexOf("LEVEL"), s1 = q(CMD.SET, { scope: 0, track: 0, id: lvl, value: 500 }), tx = q(CMD.TEXT, { scope: 0, track: 0, id: lvl, value: 3 });
  ok(s1.value === 127 && q(CMD.DUMP, { track: 0 }).p[lvl] === 127 && tx.value === 3 && q(CMD.DUMP, { track: 0 }).p[lvl] === 127,
    "SET: clamped, kept; TEXT changes nothing");
  const r1 = q(CMD.SET, { scope: SCOPE.GLOBAL, track: 0, id: data.G.indexOf("LOAD"), value: 1 });
  ok(r1.rc === RC.BAD && r1.detail === DETAIL.RANGE && r1.msg, "SET: a read-only global -> rc 1");
  const before = q(CMD.DUMP, { track: 1 }), m0 = q(CMD.SET, { scope: 0, track: 1, id: P.ID.MODEL, value: data.consts.DM_SMPL });
  const m3 = q(CMD.SET, { scope: 0, track: 1, id: P.ID.MODEL, value: 3 }), mNeg = q(CMD.SET, { scope: 0, track: 1, id: P.ID.MODEL, value: -1 });
  ok(m0.rc === 0 && m0.value === data.consts.DM_SMPL && m0.text === "SAMPL" && m3.rc === RC.BAD && m3.detail === DETAIL.RANGE && m3.msg === "OUT OF RANGE"
    && mNeg.detail === DETAIL.RANGE && same(q(CMD.DUMP, { track: 1 }).p, before.p), "SET MODEL: SAMPL accepted (nothing changes), any other refused rc 1 (45), not clamped");
  ok(q(CMD.SELECT, { track: 3 }).track === 3 && q(CMD.SELECT, { track: NONE }).track === 3 && q(CMD.SELECT, { track: 8 }).rc === RC.BAD, "SELECT: select, query, range");
  m.request(CMD.SELECT, { track: 0 });

  /* Hortator's presets: NAMES and PRESET_LOAD answer rc 7 (UNSUPPORTED, detail 46) at any length; nothing changes */
  const d5 = q(CMD.DUMP, { track: 5 }), nm = q(CMD.NAMES, { bank: 0, first: 0 }), pl = q(CMD.PRESET_LOAD, { track: 5, id: 60 });
  const raw = (cmd, args) => P.decodeFrame(m.feed(Uint8Array.from([0xf0, 0x7d, 0x48, 0x54, cmd, 33, ...args, 0xf7]))[0]);
  const short = raw(CMD.NAMES, []), long = raw(CMD.PRESET_LOAD, [5, 0, 0, 1, 2, 3]);
  ok([nm, pl, short, long].every((r) => r.rc === RC.UNSUPPORTED && r.detail === DETAIL.NO_CAP && r.msg === "NOT SUPPORTED")
    && same(q(CMD.DUMP, { track: 5 }).p, d5.p), "NAMES / PRESET_LOAD: rc 7 NOT SUPPORTED (any length), the track untouched");
}

/* patterns: steps, switch-to-edit, locks, cue, save --------------------------------------------- */
{
  const g = q(CMD.STEPS_GET, { slot: NONE, var: 0, track: 0 });
  ok(g.live === 1 && g.used === 1 && same(g.timing, [16, 2, 0, 0]) && g.steps[0].flags === (STEP.ON | STEP.ACC) && g.steps[1].flags === 0,
    "STEPS_GET: the live steps and timing");
  const v3 = q(CMD.STEPS_GET, { slot: 0, var: 2, track: 2 }), v4 = q(CMD.STEPS_GET, { slot: 0, var: 3, track: 0 });
  ok(v3.live === 0 && v3.used === 1 && v3.steps.slice(0, 16).every((s) => s.flags & STEP.ON) && v4.used === 0 && same(v4.timing, [0, 0, 0, 0])
    && q(CMD.STEPS_GET, { slot: 3, var: 0, track: 0 }).detail === DETAIL.EMPTY_SLOT, "STEPS_GET: another variation, an unused one, an empty slot");
  const st = { flags: STEP.ON | STEP.TIE | (2 << STEP.RAT_SHIFT), cond: 57, note: 67, micro: -20, vel: 40 }; // (VELO: minor 4)
  m.play();
  const no = q(CMD.STEPS_SET, { slot: 0, var: 1, track: 0, first: 3, steps: [st] }), queued = m.state();
  const again = q(CMD.STEPS_SET, { slot: 0, var: 1, track: 0, first: 3, steps: [st] });
  ok(no.rc === RC.STALE && no.detail === DETAIL.CUE_FIRST && queued.var === 0 && queued.qvar === 1 && again.detail === DETAIL.CUE_FIRST
    && !m.q.now, "STEPS_SET playing, another variation: its key pressed (switch queued), rc 5 CUE FIRST; resent early: rc 5 again, no 'at the next step'");
  m.boundary();
  const yes = q(CMD.STEPS_SET, { slot: NONE, var: 1, track: 0, first: 3, steps: [st] });
  m.stop();
  ok(yes.count === 1 && m.state().var === 1 && same(q(CMD.STEPS_GET, { slot: 0, var: 1, track: 0 }).steps[3], st)
    && (m.state().dirty & 1), "STEPS_SET: resent after the switch (STATE push): the edit lands, A unsaved");
  const now = q(CMD.STEPS_SET, { slot: 0, var: 2, track: 7, first: 0, steps: [st] });
  ok(now.rc === RC.OK && m.state().var === 2 && same(q(CMD.STEPS_GET, { slot: NONE, var: 2, track: 7 }).steps[0], st),
    "STEPS_SET stopped, another variation: switched at once (its key), the edit lands, rc 0");
  m.setSong(true);
  const sng = q(CMD.STEPS_SET, { slot: NONE, var: 2, track: 7, first: 0, steps: [st] });
  m.setSong(false);
  ok(sng.rc === RC.REFUSED && sng.detail === DETAIL.CUE_SONG && sng.msg === "STOP TO EDIT", "STEPS_SET while a song plays: rc 2 detail 2 STOP TO EDIT");
  const lk = q(CMD.LOCKS_GET, { slot: NONE, track: 2, first: 0 });
  const set = q(CMD.LOCK_EDIT, { op: LK.SET, track: 2, step: 0, param: 2, value: 500 });
  const mute = q(CMD.LOCK_EDIT, { op: LK.SET, track: 2, step: 0, param: data.P.indexOf("MUTE"), value: 1 });
  ok(lk.total === 8 && lk.locks.every((e) => e.kind === LK.LOCK && e.param === 2) && set.count === 9 && set.value === data.models[m.tracks[2].p[0]].edit[1].max
    && mute.detail === DETAIL.NOT_LOCKABLE, "LOCKS_GET / LOCK_EDIT: list, set (clamped), not lockable");
  ok(q(CMD.LOCK_EDIT, { op: LK.CLEAR, track: 2, step: 0, param: 2, value: 0 }).count === 8
    && q(CMD.LOCK_EDIT, { op: LK.CLEAR_STEP, track: 2, step: 1, param: 0, value: 0 }).count === 7
    && q(CMD.LOCK_EDIT, { op: LK.CLEAR_TRACK, track: 3, step: 0, param: 0, value: 0 }).count === 0
    && q(CMD.LOCKS_GET, { slot: 0, track: 3, first: 0 }).total === 4, "LOCK_EDIT: clear one, a step, a track (MOTION events stay)");
  ok(q(CMD.CUE, { kind: P.CUE.SLOT, n: 3 }).detail === DETAIL.CUE_EMPTY && /SLOT D EMPTY/.test(m.request(CMD.CUE, { kind: 0, n: 3 }).msg),
    "CUE: an empty slot refused with the device's message");
  m.setSong(true);
  const song = q(CMD.CUE, { kind: P.CUE.VAR, n: 0 });
  m.setSong(false);
  m.faults.cueFull = true;
  const full = q(CMD.CUE, { kind: P.CUE.VAR, n: 0 });
  m.faults.cueFull = false;
  m.faults.cuePark = 2;
  const park = q(CMD.CUE, { kind: P.CUE.SLOT, n: 1 });
  m.faults.cuePark = -1;
  ok(song.detail === DETAIL.CUE_SONG && full.detail === DETAIL.CUE_FULL && park.detail === DETAIL.CUE_PARK + 2 && park.msg === "SAVE C FIRST",
    "CUE: SONG, VARIATIONS FULL, SAVE c FIRST refusals");
  ok(q(CMD.SAVE, { slot: NONE }).rc === 0 && !(m.state().dirty & 1), "SAVE: stopped, A saved");
  m.play();
  const qd = q(CMD.CUE, { kind: P.CUE.SLOT, n: 1 });
  ok(qd.state.qslot === 1 && qd.state.slot === 0 && q(CMD.SAVE, { slot: NONE }).rc === RC.STOP, "CUE while playing: queued; SAVE while playing: STOP");
  q(CMD.CUE, { kind: P.CUE.SLOT, n: 1 });
  ok(m.q.now === true, "CUE: the same key again -> at the next step");
  m.boundary();
  ok(m.state().slot === 1 && m.state().qslot === NONE && q(CMD.STEPS_GET, { slot: NONE, var: 0, track: 0 }).timing[0] === 32, "CUE: the switch at the boundary");
  q(CMD.CUE, { kind: P.CUE.VAR, n: 1 });
  q(CMD.CUE, { kind: P.CUE.VAR, n: 0 });
  ok(m.state().qvar === NONE, "CUE: the playing variation's key cancels the queue");
  /* duplicates: the same (cmd, seq) is not done twice */
  const seq = 40;
  m.request(CMD.CUE, { kind: P.CUE.SLOT, n: 2 }, seq);
  m.request(CMD.CUE, { kind: P.CUE.SLOT, n: 2 }, seq);
  const once = m.q.now === false;
  m.request(CMD.CUE, { kind: P.CUE.SLOT, n: 2 }, seq + 1);
  ok(once && m.q.now === true, "duplicates: a retried CUE (same seq) acts once, a new seq acts");
  m.stop();
  m.request(CMD.CUE, { kind: P.CUE.SLOT, n: 0 });
}

/* pushes ------------------------------------------------------------------------- */
{
  q(CMD.WATCH, { on: 1 });
  const fcut = data.P.indexOf("FCUT");
  const pushes = m.turn(m.sel, fcut, 33).map(P.decodeFrame).filter((x) => x.cmd === PUSH.CHANGED);
  ok(pushes.length === 1 && pushes[0].push && pushes[0].cmd === PUSH.CHANGED && pushes[0].id === fcut && pushes[0].value === 33 && pushes[0].text,
    "WATCH: a knob turned on the device -> CHANGED with its text");
  q(CMD.SET, { scope: 0, track: NONE, id: fcut, value: 50 });
  ok(m.pushed.length === 0, "WATCH: the editor's own SET is not echoed");
  const sel = m.select(4).map(P.decodeFrame);
  ok(sel.some((x) => x.cmd === PUSH.STATE && x.state.sel === 4), "WATCH: a selection on the device -> STATE");
  const ed = m.editStep(4, 9, { flags: STEP.ON }).map(P.decodeFrame), lo = m.lockOnDevice(4, 9, 2, 10).map(P.decodeFrame);
  ok(ed.some((x) => x.cmd === PUSH.STEPS_CHANGED && x.track === 4) && lo.some((x) => x.cmd === PUSH.LOCKS_CHANGED && x.track === 4),
    "WATCH: steps / locks changed on the device -> STEPS_CHANGED / LOCKS_CHANGED");
  m.play();
  const sw = m.request(CMD.CUE, { kind: P.CUE.VAR, n: 0 }) && m.boundary().map(P.decodeFrame);
  const sc = sw.filter((x) => x.cmd === PUSH.STEPS_CHANGED);
  ok(sw.some((x) => x.cmd === PUSH.STATE) && sc.length === 1 && sc[0].track === NONE,
    "WATCH: a variation switch -> STATE and one STEPS_CHANGED for several tracks (7F), as editor_pattern.c");
  for (let i = 1; i <= 6; i++) m.tracks[m.sel].p[i] = (m.tracks[m.sel].p[i] + 1) % 100; // six knobs in one pass
  const many = m.poll();
  ok(many.length === 4 && m.poll().length === 2, "WATCH: at most 4 pushes a pass, the rest next pass");
  m.stop();
  m.request(CMD.CUE, { kind: P.CUE.VAR, n: 1 }); // stopped: the switch at once
  const swp = m.pushed;
  ok(swp.some((x) => x.cmd === PUSH.STATE && x.state.var === 1), "WATCH: a stopped CUE's switch -> a STATE push in the same pass");
  m.request(CMD.CUE, { kind: P.CUE.VAR, n: 0 });
  m.drain();
  m.advance(3001);
  ok(m.turn(0, fcut, 70).length === 0, "WATCH: ends 3 s after the last request");
  m.request(CMD.CUE, { kind: P.CUE.VAR, n: 0 });
  m.request(CMD.SELECT, { track: 0 });
}

/* backup, files, restore ------------------------------------------------------------- */
/* NUDGE (minor 1, CAP.NUDGE): each step's micro after the steps; a STEPS_SET without it keeps the device's */
{
  const d = fresh(), get = () => d.request(CMD.STEPS_GET, { slot: NONE, var: 0, track: 5 }).steps;
  const set = (first, steps) => d.request(CMD.STEPS_SET, { slot: NONE, var: 0, track: 5, first, steps });
  set(0, [{ flags: 1, cond: 0, note: 60, micro: 50 }, { flags: 1, cond: 0, note: 60, micro: -50 }, { flags: 1, cond: 3, note: 60, micro: 7 }]);
  const g1 = get();
  set(0, [{ flags: 3, cond: 0, note: 60 }, { flags: 0, cond: 0, note: 60 }]);
  const g2 = get();
  ok(g1[0].micro === 50 && g1[1].micro === -50 && g1[2].micro === 7 && g1[3].micro === 0 && g2[0].micro === 50 && g2[0].flags === 3
    && g2[1].micro === 0 && g2[2].micro === 7, "NUDGE: STEPS_SET with it writes it; without it (an older page) keeps the device's, a step written empty gets 0");
  const o = fresh({ minor: 0, caps: 0x1f }), og = o.request(CMD.STEPS_GET, { slot: NONE, var: 0, track: 0 });
  ok(og.rc === 0 && og.steps.every((s) => s.micro === undefined)
    && o.request(CMD.STEPS_SET, { slot: NONE, var: 0, track: 0, first: 0, steps: [P.emptyStep()] }).detail === DETAIL.LENGTH
    && o.request(CMD.STEPS_SET, { slot: NONE, var: 0, track: 0, first: 0, steps: [{ flags: 1, cond: 0, note: 60 }] }).rc === 0,
  "NUDGE: a firmware without it (minor 0): no micro in STEPS_GET; a STEPS_SET carrying it is refused (BAD LENGTH), without it works");
  const rows = Array.from({ length: 8 }, () => Array.from({ length: 64 }, P.emptyStep));
  rows[0][0] = { flags: 1, cond: 0, note: 60, micro: 0 };
  rows[0][4] = { flags: 1, cond: 0, note: 60, micro: -25 };
  rows[3][9] = { flags: 0, cond: 0, note: 60, micro: 12 }; // (a nudge alone makes a step set, as varpack.c)
  const vb = P.encodeVars({ slot: 1, entries: [{ timing: Array(8).fill([16, 2, 0, 0]), steps: rows }, null, null, null, null, null, null] });
  const dv = P.decodeVars(vb).entries[0].steps;
  ok(vb.length === 8 + 2 + 96 + 3 * 3 + 2 + 12 && vb[8 + 2 + 96 + 3] === 0x41 && dv[0][4].micro === -25 && dv[3][9].micro === 12
    && dv[0][0].micro === 0 && eqb(P.encodeVars(P.decodeVars(vb)), vb), "NUDGE: variations: flags bit 6 + a micro byte only for a nudged step; round trip");
  const pr = P.decodeProject(d.flashObjects(0).record);
  pr.tracks[2].steps[3].micro = -33;
  const rb = P.encodeProject(pr), back = P.decodeProject(rb);
  ok(back.format === "FMP1" && back.tracks[2].steps[3].micro === -33 && same(back.tracks.map((t) => t.p), pr.tracks.map((t) => t.p))
    && rb[P.LAYOUT.project.t + 2 * P.LAYOUT.project.trk + P.LAYOUT.project.trkStep + 4 * 3 + 3] === 256 - 33,
  "NUDGE: an FMP1 record: every step's spare byte its micro, KEYF / SRR / the INSERT in xp");
}

function backupAll(dev) {
  const list = dev.request(CMD.BACKUP_LIST).objects, objs = [null]; // objs[obj] (object 0: Hortator's presets, none)
  for (const o of list) {
    if (!o.present) { objs[o.obj] = null; continue; }
    const parts = [];
    for (let off = 0; off < o.size; off += 256) parts.push(...dev.request(CMD.BACKUP_GET, { obj: o.obj, offset: off, seq: o.seq }).data);
    objs[o.obj] = Uint8Array.from(parts);
  }
  const byObj = [null];
  for (const o of list) byObj[o.obj] = o;
  return { list, byObj, objs };
}
function restore(dev, kind, slot, parts) {
  const b = dev.request(CMD.RESTORE, { op: RS.BEGIN, kind, slot, magic: new DataView(parts[0].buffer, parts[0].byteOffset).getUint32(0, true),
    parts: [0, 1, 2].map((i) => (parts[i] ? { size: parts[i].length, crc: P.crc32(parts[i]) } : { size: 0, crc: 0 })) });
  if (b.rc) return b;
  for (let i = 0; i < 3; i++) for (let off = 0; parts[i] && off < parts[i].length; off += 256) {
    const r = dev.request(CMD.RESTORE, { op: RS.DATA, part: i, offset: off, data: parts[i].slice(off, off + 256) });
    if (r.rc) return r;
  }
  return dev.request(CMD.RESTORE, { op: RS.COMMIT });
}
{
  const { list: list12, byObj: list, objs } = backupAll(m);
  ok(list12.length === 12 && list12.every((o, i) => o.obj === i + 1) && objs.every((b, i) => !b || P.crc32(b) === list[i].crc)
    && !list[4].present && !list[8].present && !list[12].present && list[11].present === 0 && list[9].present === 1,
  "BACKUP: objects 1..12 listed (no presets), each its own id, read in pieces, CRCs match; D empty, C without variations");
  ok(eqb(objs[1], m.flash.rec[0].bytes) && eqb(objs[5], m.flash.lk[0].bytes) && eqb(objs[9], m.flash.vr[0].bytes),
    "BACKUP: the bytes are flash's");
  ok(eqb(P.encodeProject(P.decodeProject(objs[1])), objs[1]) && P.decodeProject(objs[1]).format === "FMP1"
    && eqb(P.encodeLocks(P.decodeLocks(objs[5])), objs[5]) && eqb(P.encodeVars(P.decodeVars(objs[9])), objs[9]),
  "objects: record (FMP1), lock bank, variations decode -> encode byte for byte");
  const g0 = m.request(CMD.BACKUP_GET, { obj: P.OBJ.PRESETS, offset: 0, seq: 0 }), g13 = m.request(CMD.BACKUP_GET, { obj: 13, offset: 0, seq: 0 });
  ok(g0.rc === RC.UNSUPPORTED && g0.detail === DETAIL.NO_CAP && g0.msg === "NOT SUPPORTED" && g13.rc === RC.BAD && g13.detail === DETAIL.RANGE,
    "BACKUP_GET: object 0 (Hortator's presets) rc 7 NOT SUPPORTED; past 12 out of range");
  const stale = m.request(CMD.BACKUP_GET, { obj: 1, offset: 0, seq: list[1].seq + 1 }), absent = m.request(CMD.BACKUP_GET, { obj: 4, offset: 0, seq: 0 });
  ok(stale.rc === RC.STALE && stale.detail === DETAIL.CHANGED && absent.detail === DETAIL.NOT_PRESENT
    && m.request(CMD.BACKUP_GET, { obj: 1, offset: 100, seq: list[1].seq }).rc === RC.BAD, "BACKUP_GET: changed, not present, a bad offset");
  m.request(CMD.SET, { scope: 0, track: 0, id: data.P.indexOf("PAN"), value: 20 });
  const ul = m.request(CMD.BACKUP_LIST).objects;
  ok((ul[0].obj === 1 && ul[0].flags & P.BF.UNSAVED) && (ul[4].obj === 5 && ul[4].flags & P.BF.UNSAVED) && !(ul[1].flags & P.BF.UNSAVED)
    && !(ul[3].flags & P.BF.UNSAVED), "BACKUP_LIST: unsaved edits flagged (A's three objects; D, empty, not)");

  /* files */
  const modelNames = data.models.map((x) => x.name), meta = { firmware: "1.0.0", created: "2026-10-31T00:00:00.000Z" };
  const projects = [0, 1, 2, 3].map((s) => (objs[1 + s] ? { record: objs[1 + s], locks: objs[5 + s], vars: objs[9 + s], unsaved: s === 0 } : null));
  const file = JSON.parse(JSON.stringify(P.makeBackupFile(projects, meta, modelNames)));
  const back = P.readBackupFile({ ...file, unknownKey: 1 });
  ok(file.version === 3 && P.FILE_VERSION === 3 && file.format === "hortator-backup" && !("presets" in file) && file.projects.A.summary.name === "TECHNO 1"
    && same(file.projects.A.summary.variations, [1, 2, 3, 5]) && same(file.projects.A.summary.models, Array(8).fill("SAMPL"))
    && file.projects.A.summary.locks === P.decodeLocks(objs[5]).events.filter((e) => e.kind === LK.LOCK).length && file.projects.A.summary.unsaved
    && file.projects.D === null && file.projects.A.summary.format === "FMP1", "files: backup-all (the four projects, no presets) with summaries");
  ok(back.projects.every((p, s) => (!p && !projects[s]) || (eqb(p.record, projects[s].record) && eqn(p.locks, projects[s].locks) && eqn(p.vars, projects[s].vars)))
    && same(Object.keys(back), ["projects"]), "files: backup -> JSON -> read: byte-exact, unknown keys ignored");
  const refuseWhy = (f, fn) => { try { fn(f); return "accepted"; } catch (e) { return e.why; } };
  const damaged = JSON.parse(JSON.stringify(file));
  damaged.projects.A.objects.record.crc32 = "00000000";
  ok(refuseWhy({ ...file, version: 4 }, P.readBackupFile) === "newer" && refuseWhy({ ...file, format: "hortator-project" }, P.readBackupFile) === "format"
    && refuseWhy(damaged, P.readBackupFile) === "damaged", "files: newer version, wrong format, damaged CRC refused");
  ok(refuseWhy({ ...file, version: 2, presets: { slots: [] } }, P.readBackupFile) === "hortator" && refuseWhy({ ...file, version: 1 }, P.readBackupFile) === "hortator",
    "files: Hortator's backups (versions 1, 2: presets, FDR* records) refused, not converted");
  const pf = JSON.parse(JSON.stringify(P.makeProjectFile(projects[1], 1, meta, modelNames)));
  const rp = P.readProjectFile(pf);
  ok(pf.slot === "B" && pf.version === 3 && rp.slot === 1 && eqb(rp.record, projects[1].record) && refuseWhy({ ...pf, version: 9 }, P.readProjectFile) === "newer",
    "files: a project file round trip");
  const fdrg = Uint8Array.from(projects[1].record), fv = new DataView(fdrg.buffer);
  fv.setUint32(0, 0x47524446, true);
  fv.setUint32(P.LAYOUT.project.sum, P.fnv1a(fdrg, P.LAYOUT.project.sum), true);
  const hf = JSON.parse(JSON.stringify(P.makeProjectFile({ record: fdrg, locks: null, vars: null }, 1, meta, modelNames)));
  ok(refuseWhy(hf, P.readProjectFile) === "unknown" && refuseWhy({ ...pf, version: 2 }, P.readProjectFile) === "hortator",
    "files: a project file holding Hortator's FDRG record, or a Hortator file, refused");

  /* project restore: A -> D (copy to another slot), re-sealed */
  const before = m.request(CMD.BACKUP_LIST).objects.find((o) => o.obj === 4);
  const cp = restore(m, RK.PROJECT, 3, [objs[1], objs[5], objs[9]]);
  const after = backupAll(m);
  ok(cp.rc === 0 && cp.slot === 3 && (cp.state.used & 8) && after.objs[4] && after.objs[8][4] === 3 && after.objs[12][4] === 3
    && P.decodeProject(after.objs[4]).ok && P.decodeProject(after.objs[4]).lk_link === P.lockLink(after.objs[8])
    && P.decodeProject(after.objs[4]).var_link === P.varLink(after.objs[12]) && before.present === 0,
  "RESTORE project A into D: written, re-sealed (slot bytes, links, sum)");
  ok(same(m.request(CMD.STEPS_GET, { slot: 3, var: 2, track: 2 }).steps, m.request(CMD.STEPS_GET, { slot: 0, var: 2, track: 2 }).steps)
    && m.request(CMD.LOCKS_GET, { slot: 3, track: 2, first: 0 }).total === m.request(CMD.LOCKS_GET, { slot: 0, track: 2, first: 0 }).total,
  "RESTORE: D now plays A's variations and locks");
  /* refusals */
  m.play();
  const pr = restore(m, RK.PROJECT, 3, [objs[2], objs[6], objs[10]]);
  m.stop();
  const hort = objs[1].slice(), hv = new DataView(hort.buffer);
  hv.setUint32(0, 0x47524446, true); // Hortator's "FDRG"
  hv.setUint32(P.LAYOUT.project.sum, P.fnv1a(hort, P.LAYOUT.project.sum), true);
  const nw = restore(m, RK.PROJECT, 3, [hort]);
  const wrongCrc = m.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PROJECT, slot: 3, magic: P.MAGIC.PROJ, parts: [{ size: 3840, crc: 1 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
  for (let off = 0; off < 3840; off += 256) m.request(CMD.RESTORE, { op: RS.DATA, part: 0, offset: off, data: objs[2].slice(off, off + 256) });
  const crcBad = m.request(CMD.RESTORE, { op: RS.COMMIT });
  ok(pr.rc === RC.STOP && nw.rc === RC.REFUSED && nw.detail === DETAIL.BAD_OBJECT && wrongCrc.rc === 0 && crcBad.detail === DETAIL.CRC,
    "RESTORE: refused while playing, Hortator's FDRG record (BAD OBJECT), a CRC mismatch");
  {
    /* RESTORE kind 0 (Hortator's presets): rc 7, a restore running goes on */
    const d = fresh();
    const k0 = d.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PRESETS, slot: 0, magic: 0x32525055, parts: [{ size: 3204, crc: 0 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
    const b1 = d.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PROJECT, slot: 3, magic: P.MAGIC.PROJ, parts: [{ size: 3840, crc: 0 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
    const k1 = d.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PRESETS, slot: 0, magic: 0, parts: [{ size: 0, crc: 0 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
    d.play();
    const k2 = d.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PRESETS, slot: 0, magic: 0, parts: [{ size: 0, crc: 0 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
    ok([k0, k1, k2].every((r) => r.rc === RC.UNSUPPORTED && r.detail === DETAIL.NO_CAP && r.msg === "NOT SUPPORTED") && b1.rc === 0 && d.restore && d.restore.slot === 3,
      "RESTORE kind 0 (Hortator's presets): rc 7 NOT SUPPORTED, even playing; a restore running goes on");
  }
  m.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PROJECT, slot: 2, magic: P.MAGIC.PROJ, parts: [{ size: 3840, crc: P.crc32(objs[2]) }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
  const order = m.request(CMD.RESTORE, { op: RS.DATA, part: 0, offset: 512, data: objs[2].slice(512, 768) });
  const busy = m.request(CMD.SET, { scope: 0, track: 0, id: 9, value: 10 }), rd = m.request(CMD.DUMP, { track: 0 });
  ok(order.rc === RC.STALE && order.detail === DETAIL.ORDER && busy.rc === RC.BUSY && busy.detail === DETAIL.RESTORING && rd.rc === 0
    && (m.state().flags & P.SF.RESTORING), "RESTORE: out of order, RESTORING refuses writes, reads go on");
  m.request(CMD.RESTORE, { op: RS.DATA, part: 0, offset: 0, data: objs[2].slice(0, 256) });
  ok(m.request(CMD.RESTORE, { op: RS.DATA, part: 0, offset: 0, data: objs[2].slice(0, 256) }).rc === 0, "RESTORE: a retried piece is accepted again");
  m.advance(3001);
  ok(!(m.state().flags & P.SF.RESTORING) && m.request(CMD.RESTORE, { op: RS.COMMIT }).detail === DETAIL.NOT_RESTORING, "RESTORE: 3 s idle -> dropped");
}

/* the update path: silence, faults ----------------------------------------------------- */
{
  const d = fresh();
  d.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PROJECT, slot: 3, magic: P.MAGIC.PROJ, parts: [{ size: P.SZ.PROJECT, crc: 0 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
  const began = !!d.restore;
  d.updateFrame();
  ok(began && d.request(CMD.INFO) === undefined && !d.restore, "silence: an update frame -> no reply, the restore dropped");
  d.advance(9000);
  ok(d.request(CMD.INFO) === undefined, "silence: still silent at 9 s");
  d.advance(1001);
  ok(d.request(CMD.INFO).rc === 0, "silence: answers again after 10 s");
  d.otaReq();
  ok(d.request(CMD.INFO) === undefined, "silence: the upgrade command too");
  d.advance(10001);
  d.faults.noReply = 2;
  ok(d.request(CMD.INFO) === undefined && d.request(CMD.INFO) === undefined && d.request(CMD.INFO).rc === 0, "faults: n requests unanswered (timeouts)");
  d.faults.refuse[CMD.SAVE] = { rc: RC.FLASH, msg: "SAVE ERROR" };
  ok(d.request(CMD.SAVE, { slot: NONE }).rc === RC.FLASH && d.request(CMD.SAVE, { slot: NONE }).rc === 0, "faults: a refusal injected once");
  const u = d.feed(Uint8Array.from([0xf0, 0x7d, 0x48, 0x54, 28, 3, 0xf7])).map(P.decodeFrame);
  const caps = fresh({ caps: P.CAP.LIVE }).request(CMD.STEPS_GET, { slot: 0, var: 0, track: 0 });
  ok(u[0].rc === RC.BAD && u[0].detail === DETAIL.UNKNOWN && u[0].seq === 3 && caps.rc === RC.BAD && caps.detail === DETAIL.NO_CAP,
    "unknown command -> rc 1 (43); a missing capability -> rc 1 (46)");
  ok(d.feed(Uint8Array.from([0xf0, 0x7d, 0x46, 0x4c, 1, 0xf7])).length === 0 && !d.silent, "another 7D frame (upstream Felucca's) is ignored, no silence");
  const r = fresh();
  r.request(CMD.RESTORE, { op: RS.BEGIN, kind: RK.PROJECT, slot: 3, magic: P.MAGIC.PROJ, parts: [{ size: P.SZ.PROJECT, crc: 0 }, { size: 0, crc: 0 }, { size: 0, crc: 0 }] });
  const others = [[0xf0, 0x7e, 0x7f, 0x06, 0x01, 0xf7], [0xf0, 0x7f, 0x7f, 0x04, 0x01, 0x00, 0x40, 0xf7], [0xf0, 0x00, 0x20, 0x29, 0x02, 0xf7],
    [0xf0, 0x00, 0x32, 0x44, 0, 0, 0, 0x40, 0x7f, 0xf7], [0xf0, 0x22, 0x24, 0x35, 0x7d, 0x00, 0xf7]];
  ok(others.every((f) => r.feed(Uint8Array.from(f)).length === 0) && !r.silent && r.restore && r.request(CMD.INFO).rc === 0,
    "other SysEx (a DAW's F0 7E identity request, F0 7F, another maker's, a near miss): no silence, the restore kept");
  const all = Array.from({ length: 32 }, (_, c) => { const f = [...UPDATE_HANDSHAKE]; f[3] = 1 | c << 2; return f; });
  ok(all.every((f) => { const x = fresh(); x.feed(Uint8Array.from(f)); return x.silent; }) && isUpdateTraffic(OTA_REQ)
    && (() => { const x = fresh(); x.otaReq(); return x.silent; })(), "every update frame (wire 00 32 xx, xx & 3 = 1) and the upgrade command silence it");
}

/* Web MIDI access ------------------------------------------------------------------- */
{
  const d = fresh({ name: "Hortator" });
  const a = d.access, inp = [...a.inputs.values()][0], out = [...a.outputs.values()][0];
  const got = await new Promise((res) => { inp.onmidimessage = (e) => res(P.decodeFrame(e.data)); out.send(P.encodeRequest(CMD.INFO, 9)); });
  ok(inp.name === "Hortator" && got.seq === 9 && got.magic === "HORTATOR", "access: a Web MIDI port pair answering asynchronously");
  ok(d.received.every((f) => f[1] === 0x7d && f[2] === 0x48 && f[3] === 0x54), "whitelist: every frame the tests sent through the access is an editor frame");
}

/* FMPC-1, sample-only: the editor has no Presets tab and no model (engine) picker, and its tabs never send a preset
 * command. `document`: the page as app.mjs builds it (a tab button per TABS entry, data-tab = its id) plus every
 * element id editor.html and the tab modules' views write */
{
  const app = readFileSync(join(HERE, "app.mjs"), "utf8"), html = readFileSync(join(ROOT, "web/editor.html"), "utf8");
  const files = [...app.matchAll(/import \{ tab as (\w+) \} from "\.\/(tab_\w+\.mjs)"/g)].map((x) => x[2]);
  const tabs = (await Promise.all(files.map((f) => import(`./${f}`)))).map((x) => x.tab);
  const texts = [html, app, ...files.map((f) => readFileSync(join(HERE, f), "utf8"))];
  const ids = new Set(texts.flatMap((t) => [...t.matchAll(/\bid="([\w-]+)"/g)].map((x) => x[1])));
  const els = [...tabs.map((t) => ({ dataset: { tab: t.id }, id: "" })), ...[...ids].map((id) => ({ dataset: {}, id }))];
  const document = { querySelector(sel) {
    const t = sel.match(/^\[data-tab="([^"]+)"\]$/), i = sel.match(/^#([\w-]+)$/);
    return els.find((e) => (t && e.dataset.tab === t[1]) || (i && e.id === i[1])) || null;
  } };
  ok(tabs.map((t) => t.id).join() === "sound,patterns,projects,samples" && document.querySelector('[data-tab="sound"]') && document.querySelector("#connect"),
    "page: the tabs Sound / Patterns / Projects / Samples (the document stand-in finds them, and the page's own ids)");
  const assert = { ok: (c, what) => ok(!!c, what), equal: (a, b, what) => ok(a === b, `${what} (${a}, ${b} expected)`) }; // (counted, as ok)
  assert.ok(!document.querySelector('[data-tab="presets"]'), 'no Presets tab');
  assert.ok(!document.querySelector('#engine'), 'no engine picker');
  ok(!texts.some((t) => /\bid="(engine|model)"|data-tab="presets"|tab_presets/.test(t)), "page: no engine / model picker, no presets tab in any source");

  /* every tab's model loaded and used against a mock, as the page would: the frames it sent */
  const dev = fresh();
  const FAST = { timeout: 25, longTimeout: 60, tries: 3, silence: 60, backoff: 25, backoffMax: 100, giveUp: 100000, keepAlive: 100000 };
  const s = (await connect(dev.access, { timing: FAST })).session;
  const snd = new SoundModel(s), pat = new PatternsModel(s), prj = new ProjectsModel(s), smp = new SamplesModel(s);
  await snd.load();
  await pat.load();
  await prj.refresh();
  await prj.backupAll();
  await prj.copySlot(0, 3);
  await smp.refresh();
  const sentCommands = dev.received.map((f) => { try { return P.decodeRequest(f); } catch { return null; } }).filter((x) => x && !x.unknown);
  ok(sentCommands.length > 50 && [CMD.INFO, CMD.PAGES, CMD.DUMP, CMD.STEPS_GET, CMD.BACKUP_LIST, CMD.BACKUP_GET, CMD.RESTORE, CMD.SMP_INFO].every((c) => sentCommands.some((x) => x.cmd === c)),
    "tabs: Sound, Patterns, Projects (back up all, copy), Samples talked to the device");
  const presetCmd = (c) => c.cmd === CMD.PRESET_LOAD || c.cmd === CMD.NAMES || (c.cmd === CMD.BACKUP_GET && c.args.obj === P.OBJ.PRESETS)
    || (c.cmd === CMD.RESTORE && c.args.op === RS.BEGIN && c.args.kind === RK.PRESETS);
  // (CMD.UP_LIST .. CMD.UP_ERASE: the brief's names for Hortator's preset commands; the protocol's are NAMES, PRESET_LOAD,
  // object 0 and restore kind 0, matched by presetCmd)
  ok(CMD.UP_LIST === undefined && CMD.UP_ERASE === undefined, "protocol: no UP_* command ids (Hortator's presets: NAMES, PRESET_LOAD, object 0, kind 0)");
  assert.equal(sentCommands.filter(c => c.cmd === CMD.PRESET_LOAD || c.cmd >= CMD.UP_LIST && c.cmd <= CMD.UP_ERASE).length, 0, 'never sends preset commands');
  assert.equal(sentCommands.filter(presetCmd).length, 0, 'never sends preset commands (NAMES, PRESET_LOAD, BACKUP_GET object 0, RESTORE kind 0)');
  [snd, pat, prj, smp].forEach((x) => x.destroy && x.destroy());
  s.close();
}

/* the user sample slots: sample.mjs and the mock's SMP_* (test_sample.mjs) */
{
  const r = await (await import("./test_sample.mjs")).runSampleTests((x) => console.log(x));
  passed += r.passed;
  failed += r.failed;
}
/* sample sets and chopping: sampset.mjs, chop.mjs (test_sampset.mjs) */
{
  const r = await (await import("./test_sampset.mjs")).runSampsetTests((x) => console.log(x));
  passed += r.passed;
  failed += r.failed;
}
/* Web MIDI before and after the browser's question: midi_access.mjs (test_midi_access.mjs) */
{
  const r = await (await import("./test_midi_access.mjs")).runMidiTests((x) => console.log(x));
  passed += r.passed;
  failed += r.failed;
}

ok(seen.length > 100 && seen.every((f) => f.length <= P.LIMITS.reply && P.isEditorFrame(f)), "every reply and push <= 400 bytes, editor framed");
ok(m.received.every((f) => P.isEditorFrame(f) && f.length - 2 <= P.LIMITS.req), "every request the tests built <= 640 bytes, editor framed");
console.log(failed ? `EDITOR TESTS FAILED (${failed} of ${passed + failed})` : `editor tests passed (${passed})`);
process.exit(failed ? 1 : 0);
