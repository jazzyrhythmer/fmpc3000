// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// The Samples tab, in FMPC3000's terms: four samples, SAMPLE1–SAMPLE4 (web/EDITOR_PROTOCOL.md §2.7, §5), each ONE sound
// cut into up to 16 chops: CHOP 1–16 on the FM-1 (a track's CHOP, the PLAY CHOP keys, a step's chop). On the wire a
// sample is a set (sampset.mjs) whose slots are its chops, joined on one timeline (dm_sample.c); CHOP EDIT on the FM-1
// may re-cut that timeline (the header's spare bytes, sample.mjs parseCuts). A card per sample: its name, chops,
// length and rate; one waveform strip of the whole sample with a tick at each cut and the chop numbers (a click plays
// that chop as the FM-1 decodes it); the chop list (Play, Replace…, up / down, Delete). Load a sound… is the main
// action: a sound file (WAV, AIFF — whatever the browser decodes), mono, trimmed on its waveform, optionally
// normalized, at its own rate (44.1 kHz at most) or a lower one when the room needs it, IMA ADPCM exactly as the FM-1
// decodes it (sample.mjs), then chopped (chop.mjs: transients, beats, equal, or one chop) becomes the whole sample.
// Add a chop… appends a sound as the next chop (kit-style samples). Every write sends the whole sample (SMP_BEGIN,
// the pieces, SMP_END) with progress and Cancel; moving, renaming and deleting chops wait for Write.
// Writes need the FM-1 stopped; a failed or cancelled one leaves the slot empty, never half a set, and the page keeps
// the set to write again or save as a file. SamplesModel holds no DOM (web/editor/test_tab_samples.mjs drives it
// against the mock device); mountSamples draws it.
import { CAP, CMD, DETAIL, LIMITS, RC, crc32 } from "./proto.mjs";
import * as S from "./sample.mjs";
import * as T from "./sampset.mjs";
import * as C from "./chop.mjs";
import { BUSY_MSG } from "./session.mjs";
import { esc } from "./ui.mjs";

const PIECE = LIMITS.piece;
class Cancelled extends Error { constructor(m = "Cancelled.") { super(m); this.cancelled = true; } }
const isSilence = (e) => !!(e && (e.timeout || e.message === BUSY_MSG));
const kib = (n) => `${(n / 1024).toFixed(1)} KiB`;
/** the slots' rooms from sample.mjs's table: "SAMPLE1 holds 44 KiB (about 4.0 s at 22 kHz), SAMPLE2 48 KiB (4.4 s), …" */
const slotSizesText = () => S.SLOT_NAMES.map((n, k) => `${n}${k ? "" : " holds"} ${S.SLOT_SIZE[k] / 1024} KiB (${k ? "" : "about "}` +
  `${(2 * S.SLOT_MAX[k] / 22050).toFixed(1)} s${k ? "" : " at 22 kHz"})`).join(", ");
const hzText = (hz) => `${Math.round(hz).toLocaleString("en-US")} Hz`;
const secText = (s) => `${s.toFixed(s < 10 ? 2 : 1)} s`;
const khzText = (hz) => `${Math.round(hz / 1000)} kHz`;
/** the cuts made on the FM-1 in a slot's bytes as read (null: none) */
const cutsOf = (c) => (c?.raw && c.raw.length >= S.DATA_OFF ? S.parseCuts(c.raw.subarray(S.HDR_SIZE, S.DATA_OFF)) : null);

export class SamplesModel {
  constructor(session) {
    this.s = session;
    this.handlers = new Map();
    this.slots = S.SLOT_NAMES.map(() => null); // SMP_INFO's fields + seconds (null: not read yet)
    this.source = null; // { name, rate, channels, mono, length }
    this.edit = null; // { start, end, normalize, hz, slot, name }
    this.enc = null; // the encoded sample for this.edit (encodeSample's), null: not made yet
    this.op = null; // { what, done, total, slot }
    this.cancelling = false;
    this.cache = new Map(); // slot -> { crc, header, data }: READ once per CRC
    this.sets = S.SLOT_NAMES.map(() => null); // each slot's set as the page holds it: { name, slots, plain, nz, dirty, failed, crc }
    this.chop = null; // { mode auto / beats / equal, sens, bpm, div, count, offset, cuts, edited }
    this.message = "";
    this.error = false;
    this.loading = null;
    this.offs = [
      session.on("resync", () => { if (this.slots[0]) this.refresh(); }),
      session.on("busy", () => this.emit("render")),
      session.on("state", () => this.emit("render")),
      session.on("restore", () => this.emit("render")),
    ];
  }
  on(ev, fn) { if (!this.handlers.has(ev)) this.handlers.set(ev, new Set()); this.handlers.get(ev).add(fn); return () => this.handlers.get(ev).delete(fn); }
  emit(ev, x) { for (const fn of this.handlers.get(ev) || []) fn(x); }
  destroy() { this.offs.forEach((f) => f()); }
  get available() { return this.s.has(CMD.SMP_INFO); }
  get playing() { return !!this.s.state?.playing; }
  get restoreBlocked() { return this.s.restoreBlocked("samples"); }
  say(msg, error = false) { this.message = msg; this.error = error; this.emit("render"); }

  /* ----------------------------------------------------------------- the slots --- */
  async refresh() {
    if (!this.available) { this.say("This FM-1's firmware has no samples for the editor: Update the FM-1 to 1.0.0 or later.", true); return; }
    if (this.loading) return this.loading;
    this.loading = (async () => {
      this.emit("loading", true);
      try {
        for (let k = 0; k < S.SLOT_NAMES.length; k++) {
          this.seen(k, await this.s.request(CMD.SMP_INFO, { slot: k }));
          this.emit("render");
        }
      } catch (e) { if (!isSilence(e)) this.say(e.message, true); } finally { this.loading = null; this.emit("loading", false); }
    })();
    return this.loading;
  }
  /** SMP_INFO's answer for slot k kept; the bytes read before dropped when they are not the slot's any more (another
   * CRC, or cuts made on the FM-1 since: CHOP EDIT changes the header's spare bytes only) */
  seen(k, r) {
    this.slots[k] = { ...r, seconds: S.seconds(r.n, r.rate) };
    const c = this.cache.get(k);
    if (c && (c.crc !== r.crc || (cutsOf(c)?.n || 0) !== (r.valid ? r.cuts || 0 : 0))) this.cache.delete(k);
  }
  async info(k) {
    this.seen(k, await this.s.request(CMD.SMP_INFO, { slot: k }));
    this.emit("render");
    return this.slots[k];
  }

  /* ---------------------------------------------------------------- a sound file --- */
  /** a decoded file: { name, rate, channels: [Float32Array] }; into the first empty slot (as a new slot of it) */
  setSource(src) {
    const mono = S.mixdown(src.channels);
    this.source = { name: src.name, rate: src.rate, channels: src.channels, mono, length: mono.length };
    const empty = this.slots.findIndex((x) => x && !x.valid);
    this.edit = { start: 0, end: mono.length, normalize: false, slot: empty >= 0 ? empty : 0, name: S.cleanName(src.name), hz: 0, into: "add", index: -1 };
    this.edit.hz = S.pickRate(this.choices()).hz;
    this.enc = null;
    this.chop = null;
    this.say("");
  }
  /** the bytes the edited sample may take: the whole slot ("set": it replaces the set), the room left ("add"), the
   * room with slot index's bytes ("replace") */
  maxFor(into = this.edit.into) {
    const k = this.edit.slot, set = this.sets[k], max = S.SLOT_MAX[k];
    if (into === "set" && this.chop) { // the whole sample as chops: their names take room, and a byte each for odd lengths
      const n = Math.min(this.chop.cuts.length + 1, T.MAX_SLOTS);
      return n > 1 ? Math.max(0, max - T.namesBytes(n) - n) : max;
    }
    if (into === "set") return max;
    if (this.chop && into === "add") { // the slices: each its name, and a byte each for odd lengths
      const r = this.room(k), have = set ? set.slots.reduce((a, x) => a + T.slotBytes(x), 0) : r.used, n = Math.min(this.chop.cuts.length + 1, r.room);
      return Math.max(0, max - have - T.namesBytes(r.count + n) - n);
    }
    if (!set) return this.room(k).free;
    if (into === "replace") {
      const others = set.slots.filter((_, i) => i !== this.edit.index);
      return Math.max(0, max - others.reduce((a, x) => a + T.slotBytes(x), 0) - T.namesBytes(others.length + 1));
    }
    return T.roomFor(set.slots, max).free;
  }
  /** the rates offered for the trimmed source into the target */
  choices() {
    const e = this.edit;
    return S.rateChoices(this.source.rate, Math.max(1, e.end - e.start), this.maxFor());
  }
  /** change the trim, normalize, slot, target (into, index), name or rate. The rate follows (the highest that fits)
   * unless one is given */
  setEdit(patch) {
    const e = this.edit, n = this.source.length;
    Object.assign(e, patch);
    e.start = Math.max(0, Math.min(n - 1, Math.round(e.start)));
    e.end = Math.max(e.start + 1, Math.min(n, Math.round(e.end)));
    if (patch.slot !== undefined && patch.into === undefined && e.into === "replace") { e.into = "add"; e.index = -1; }
    if (patch.name !== undefined) e.name = S.cleanName(patch.name);
    const moved = ["start", "end", "slot", "into", "index"].some((k) => patch[k] !== undefined);
    if (patch.hz !== undefined) e.hzUser = true;
    else if (moved || !e.hz) { e.hzUser = false; e.hz = S.pickRate(this.choices()).hz; }
    this.enc = null;
    if (this.chop && (patch.start !== undefined || patch.end !== undefined)) { this.chopCompute(); this.chopRate(); }
    this.emit("render");
  }
  /** chopping: the rate follows the slices (their names take room) unless one was chosen */
  chopRate() { if (this.chop && !this.edit.hzUser) { this.edit.hz = S.pickRate(this.choices()).hz; this.enc = null; } }
  /** what the edit makes: { hz, n, bytes, fits, seconds, label, max } (into: the target, else the edit's) */
  plan(into = this.edit.into) {
    const e = this.edit, n = Math.max(1, S.lengthAt(e.end - e.start, this.source.rate, e.hz)), bytes = Math.ceil(n / 2), max = this.maxFor(into);
    return { hz: e.hz, n, bytes, fits: bytes <= max, seconds: n / e.hz, label: S.qualityOf(e.hz), max };
  }
  /** the encoded sample replacing a whole slot (made once per edit) */
  prepare() {
    if (this.enc) return this.enc;
    const p = this.plan("set");
    if (!p.fits) throw new S.SampleError(`Too long for ${S.SLOT_NAMES[this.edit.slot]} (${kib(p.bytes)} of ${kib(p.max)}): trim it or pick a lower rate.`);
    this.enc = S.encodeSample(S.render(this.source, this.edit), this.edit.hz, this.edit.name);
    return this.enc;
  }
  /** what the FM-1 will play: the encoded bytes decoded as the device decodes them */
  preview() {
    if (this.edit.into === "set") { const e = this.prepare(); return { pcm: S.adpcmDecode(e.data, e.n), hz: e.hz }; }
    const s = this.encodeSlot();
    return { pcm: S.adpcmDecode(s.data, s.n), hz: this.edit.hz };
  }
  /** the edit as a slot of a set */
  encodeSlot() { return T.makeSlot(S.render(this.source, this.edit), this.edit.hz, this.edit.name); }

  /* ------------------------------------------------------------------- the sets --- */
  /** slot k's set (READ when it holds one; once per CRC, and never over changes not written yet) */
  async openSet(k, force = false) {
    const x = this.slots[k] || await this.info(k), cur = this.sets[k];
    if (cur && !force && (cur.dirty || cur.crc === (x.valid ? x.crc : 0))) return cur;
    let set = { name: S.SLOT_NAMES[k], slots: [], plain: true, nz: 0, dirty: false, failed: false, crc: 0 };
    if (x.valid) {
      const r = await this.readSlot(k), p = T.parseSet(r.header, r.data);
      set = { name: p.name || S.SLOT_NAMES[k], slots: p.slots, plain: p.plain, nz: p.nz, dirty: false, failed: false, crc: r.crc };
    }
    this.sets[k] = set;
    this.emit("render");
    return set;
  }
  /** slot k's room: { used, max, free (for one more sample), room (samples left), count } (a set not read yet: from
   * SMP_INFO) */
  room(k) {
    const set = this.sets[k], max = S.SLOT_MAX[k];
    if (set) return { ...T.roomFor(set.slots, max), used: T.setBytes(set.slots), max, count: set.slots.length };
    const x = this.slots[k], used = x?.valid ? x.len : 0, count = x?.valid ? x.nz : 0;
    return { used, max, count, room: T.MAX_SLOTS - count, free: Math.max(0, max - used - T.namesBytes(count + 1) + T.namesBytes(count)) };
  }
  /** the set, if the page may change it (a set made elsewhere: Error .relayout until relayout(k)) */
  mutable(k) {
    const set = this.sets[k], name = S.SLOT_NAMES[k];
    if (!set) throw new Error(`${name} is not read yet.`);
    if (!set.plain) {
      throw Object.assign(new Error(`${name} was made elsewhere (${set.nz} zones, ${set.slots.length} sounds): changing it lays it out again as ${set.slots.length} chops.`), { relayout: true });
    }
    return set;
  }
  relayout(k) { const set = this.sets[k]; if (set) { set.plain = true; set.dirty = true; this.emit("render"); } }
  changed(set) { set.dirty = true; this.emit("render"); }
  renameSlot(k, i, name) { const set = this.mutable(k); set.slots[i] = { ...set.slots[i], name: S.cleanName(name) }; this.changed(set); }
  moveSlot(k, i, to) {
    const set = this.mutable(k), n = set.slots.length;
    if (to < 0 || to >= n || i === to) return;
    const [x] = set.slots.splice(i, 1);
    set.slots.splice(to, 0, x);
    this.changed(set);
  }
  deleteSlot(k, i) { const set = this.mutable(k); set.slots.splice(i, 1); this.changed(set); }
  /** changes not written: the set as the FM-1 has it (READ again) */
  async revertSet(k) { this.sets[k] = null; this.say(""); return this.openSet(k, true); }
  /** slot i of set k as the FM-1 plays it: { pcm, hz } */
  slotSound(k, i) { return T.decodeSlot(this.sets[k].slots[i]); }
  /** the set as the page holds it, as a file (.fsmp: restores like a backup) */
  setFile(k) {
    const set = this.sets[k], img = T.composeSet(set.slots, set.slots.length === 1 ? set.slots[0].name : set.name, S.SLOT_MAX[k]);
    return { bytes: S.backupBytes(img.header, img.data), name: S.backupName(k, set.name) };
  }
  /** the set to the FM-1, whole (header last); an empty set clears the slot. Failing, the set stays as edited (failed:
   * the slot is empty now) */
  async writeSet(k) {
    const set = this.sets[k], name = S.SLOT_NAMES[k];
    try {
      if (!set) throw new Error(`${name} is not read yet.`);
      this.stopped("write a sample");
      if (!set.slots.length) {
        await this.s.request(CMD.SMP_CLEAR, { slot: k });
        this.cache.delete(k);
        await this.info(k);
        Object.assign(set, { dirty: false, failed: false, crc: 0, plain: true, nz: 0 });
        this.say(`${name} is empty now.`);
        return;
      }
      if (set.slots.length === 1) set.name = set.slots[0].name; // one sample: the set's name is its name
      const img = T.composeSet(set.slots, set.name, S.SLOT_MAX[k]);
      await this.write(k, img.header, img.data, `Writing ${name} (${set.slots.length} chop${set.slots.length > 1 ? "s" : ""})`);
      const crc = crc32(img.data);
      this.cache.set(k, { crc, header: img.header, data: img.data, info: S.parseHeader(img.header), raw: S.backupBytes(img.header, img.data) });
      Object.assign(set, { dirty: false, failed: false, crc, plain: true, nz: set.slots.length, name: img.name });
      this.say(`${name} written: ${set.slots.length} chop${set.slots.length > 1 ? "s" : ""}, ${kib(img.data.length)} of ${kib(S.SLOT_MAX[k])}.`);
    } catch (e) {
      if (set) { set.dirty = true; set.failed = !this.slots[k]?.valid; }
      this.say(e.cancelled ? `${e.message} The sample is kept here: Write it again or save it as a file.` : e.message, !e.cancelled);
      throw e;
    }
  }
  /** the edited sample as a new slot of its set, written at once */
  async addToSet() {
    try {
      this.stopped("add a chop");
      const k = this.edit.slot, name = S.SLOT_NAMES[k], set = await this.openSet(k);
      this.mutable(k);
      if (set.slots.length >= T.MAX_SLOTS) throw new S.SampleError(`${name} holds ${T.MAX_SLOTS} chops already: delete one first.`);
      const p = this.plan("add");
      if (!p.fits) throw new S.SampleError(`Too long for the room left in ${name} (${kib(p.bytes)} of ${kib(p.max)}): trim it or pick a lower rate.`);
      const slot = this.encodeSlot();
      if (!set.slots.length) set.name = slot.name; // a new set: named after its first sample
      set.slots.push(slot);
      this.changed(set);
      await this.writeSet(k);
      this.say(`Added ${slot.name} to ${name} as chop ${set.slots.length}: ${secText(slot.n / this.edit.hz)} at ${hzText(this.edit.hz)}, ${kib(T.slotBytes(slot))}.`);
      return slot;
    } catch (e) { if (this.message !== e.message && !/kept here/.test(this.message)) this.say(e.message, !e.cancelled); throw e; }
  }
  /** a slot of its set opened in the editor: its sound (as the FM-1 plays it), to trim / normalize / resample it */
  editSlot(k, i) {
    const x = this.sets[k].slots[i];
    this.setSource(T.slotSource(x));
    this.setEdit({ slot: k, into: "replace", index: i, name: x.name, hz: Math.round(S.hzOfQ16(x.rate)) });
  }
  /** the edited sample in place of slot edit.index, written at once */
  async replaceInSet() {
    try {
      this.stopped("replace a chop");
      const k = this.edit.slot, i = this.edit.index, set = await this.openSet(k);
      this.mutable(k);
      if (!(i >= 0 && i < set.slots.length)) throw new Error("That chop is not in the sample any more.");
      const p = this.plan("replace");
      if (!p.fits) throw new S.SampleError(`Too long for ${S.SLOT_NAMES[k]} (${kib(p.bytes)} of ${kib(p.max)}): trim it or pick a lower rate.`);
      const slot = this.encodeSlot();
      set.slots[i] = slot;
      this.changed(set);
      await this.writeSet(k);
      this.say(`Chop ${i + 1} of ${S.SLOT_NAMES[k]} is now ${slot.name}.`);
      return slot;
    } catch (e) { if (this.message !== e.message && !/kept here/.test(this.message)) this.say(e.message, !e.cancelled); throw e; }
  }

  /* ----------------------------------------------------------------------- chop --- */
  chopStart() {
    this.chop = { mode: "auto", sens: 50, bpm: 120, div: 16, count: 8, offset: 0, cuts: [], edited: false, tempo: null };
    this.chopCompute();
    this.chopRate();
    this.emit("render");
    return this.chop;
  }
  chopStop() { this.chop = null; if (!this.edit.hzUser) this.edit.hz = S.pickRate(this.choices()).hz; this.emit("render"); }
  /** the cuts of the chop's mode over the trimmed source (absolute positions); manual edits dropped */
  chopCompute() {
    const c = this.chop, e = this.edit, x = this.source.mono.subarray(e.start, e.end), n = x.length, r = this.source.rate;
    const rel = c.mode === "beats" ? C.beatCuts(n, r, c.bpm, c.div, c.offset) : c.mode === "equal" ? C.equalCuts(n, c.count) : C.detectTransients(x, r, c.sens);
    c.cuts = rel.map((v) => v + e.start);
    c.edited = false;
  }
  chopSet(patch) {
    Object.assign(this.chop, patch);
    this.chopCompute();
    this.chopRate();
    this.emit("render");
  }
  /** the trimmed source's tempo (detected once per trim): { bpm, whole } */
  chopTempo() {
    const e = this.edit, key = `${e.start}:${e.end}`, c = this.chop;
    if (!c.tempo || c.tempo.key !== key) c.tempo = { key, ...C.detectTempo(this.source.mono.subarray(e.start, e.end), this.source.rate) };
    return c.tempo;
  }
  /** a cut by hand: "add" at a; "move" cut a to b; "remove" cut a */
  chopCut(op, a, b) {
    const c = this.chop, e = this.edit, inside = (v) => v - e.start, n = e.end - e.start;
    const rel = c.cuts.map(inside);
    const out = op === "add" ? C.addCut(rel, inside(a), n) : op === "move" ? C.moveCut(rel, a, inside(b), n) : C.removeCut(rel, a);
    c.cuts = out.map((v) => v + e.start);
    c.edited = true;
    this.chopRate();
    this.emit("render");
  }
  /** the trimmed source as the slices will hold it (normalized as a whole, at the edit's rate), made once per edit */
  chopPcm() {
    const e = this.edit, key = `${e.start}:${e.end}:${e.normalize}:${e.hz}`;
    if (!this.chopCache || this.chopCache.key !== key) this.chopCache = { key, pcm: S.render(this.source, e) };
    return this.chopCache.pcm;
  }
  /** the slices: { slices [{ start, end (source samples), a, b (at the rate), n, bytes }], fit, lost, room } */
  chopPlan() {
    const e = this.edit, k = e.slot, f = e.hz / this.source.rate, len = Math.max(1, S.lengthAt(e.end - e.start, this.source.rate, e.hz));
    const slices = C.slices(e.end - e.start, this.chop.cuts.map((v) => v - e.start)).map(([s0, s1]) => {
      const a = Math.min(len, Math.round(s0 * f)), b = s1 === e.end - e.start ? len : Math.min(len, Math.round(s1 * f));
      return { start: s0 + e.start, end: s1 + e.start, a, b, n: Math.max(0, b - a), bytes: Math.ceil(Math.max(0, b - a) / 2) };
    }).filter((x) => x.n > 0);
    const whole = e.into === "set", set = whole ? null : this.sets[k], have = set ? set.slots : [], max = S.SLOT_MAX[k];
    const used = whole ? 0 : set ? have.reduce((a, x) => a + T.slotBytes(x), 0) : this.room(k).used, count = whole ? 0 : set ? have.length : this.room(k).count;
    const fit = C.fitting(slices.map((x) => x.bytes + T.SLOT_TRAILER), max - used - T.SLOT_TRAILER * count - 5, T.MAX_SLOTS - count);
    return { slices, fit: fit.n, lost: slices.length - fit.n, bytes: fit.bytes, room: T.MAX_SLOTS - count };
  }
  /** slice i as the FM-1 will play it */
  chopPreview(i) {
    const sl = this.chopPlan().slices[i], pcm = this.chopPcm().subarray(sl.a, sl.b);
    return { pcm: S.adpcmDecode(S.adpcmEncode(pcm), pcm.length), hz: this.edit.hz };
  }
  /** the slices that fit added to the set as slots (named after the file: "BREAK 1" ..), written at once */
  async chopAdd() {
    try {
      this.stopped("add the chops");
      const k = this.edit.slot, name = S.SLOT_NAMES[k], set = await this.openSet(k);
      this.mutable(k);
      const pl = this.chopPlan();
      if (!pl.fit) throw new S.SampleError(pl.room ? `No chop fits the room left in ${name}: pick a lower rate or a shorter part.` : `${name} holds ${T.MAX_SLOTS} chops already.`);
      const pcm = this.chopPcm(), full = S.cleanName(this.source.name), base = full.replace(/[\d\s._-]+$/, "") || full;
      if (!set.slots.length) set.name = full;
      pl.slices.slice(0, pl.fit).forEach((x, i) => {
        const num = String(i + 1), nm = `${base.slice(0, T.NAME_LEN - 1 - num.length).trim()} ${num}`;
        set.slots.push(T.makeSlot(pcm.slice(x.a, x.b), this.edit.hz, nm));
      });
      this.changed(set);
      await this.writeSet(k);
      this.chop = null;
      this.say(`Added ${pl.fit} chop${pl.fit > 1 ? "s" : ""} to ${name}${pl.lost ? `; ${pl.lost} did not fit (${pl.room - pl.fit <= 0 ? `${T.MAX_SLOTS} chops at most` : "no room left"})` : ""}.`);
    } catch (e) { if (this.message !== e.message && !/kept here/.test(this.message)) this.say(e.message, !e.cancelled); throw e; }
  }
  /** Load a sound…: the chopped sound becomes the whole sample (its chops in order, named after the file: "BREAK 1" ..),
   * written at once; one chop (no cuts): the single sample an upload makes */
  async loadWhole() {
    if (this.edit.into !== "set") throw new Error("Load a sound… replaces the whole sample.");
    if (!this.chop || !this.chop.cuts.length) {
      const set = this.sets[this.edit.slot];
      if (set) set.dirty = false;
      return this.upload();
    }
    try {
      this.stopped("write the sample");
      const k = this.edit.slot, name = S.SLOT_NAMES[k], pl = this.chopPlan();
      if (!pl.fit) throw new S.SampleError(`No chop fits ${name}: pick a lower rate or a shorter part.`);
      const pcm = this.chopPcm(), full = S.cleanName(this.source.name), base = full.replace(/[\d\s._-]+$/, "") || full;
      const slots = pl.slices.slice(0, pl.fit).map((x, i) => {
        const num = String(i + 1), nm = `${base.slice(0, T.NAME_LEN - 1 - num.length).trim()} ${num}`;
        return T.makeSlot(pcm.slice(x.a, x.b), this.edit.hz, nm);
      });
      this.sets[k] = { name: full, slots, plain: true, nz: 0, dirty: true, failed: false, crc: 0 };
      await this.writeSet(k);
      this.chop = null;
      this.say(`${name} is now ${full}: ${pl.fit} chop${pl.fit > 1 ? "s" : ""}${pl.lost ? `; ${pl.lost} did not fit (${pl.fit >= T.MAX_SLOTS ? `${T.MAX_SLOTS} chops at most` : "no room left"})` : ""}.`);
      return this.sets[k];
    } catch (e) { if (this.message !== e.message && !/kept here/.test(this.message)) this.say(e.message, !e.cancelled); throw e; }
  }

  /* ------------------------------------------------------- the sample's timeline --- */
  /** sample k as the FM-1 joins it (dm_sample.c: its zones on one timeline, zone j from off * 2 for n samples) and
   * cuts it: { pcm, n, hz, chops [{ a, b, hz, name }], device (the cuts are CHOP EDIT's), pending (changes not
   * written) }, or null (empty, or not read yet). Changes not written: the page's chops joined in order. */
  timeline(k) {
    const set = this.sets[k], x = this.slots[k];
    if (set && set.dirty) {
      if (!set.slots.length) return null;
      const memo = this.tlMemo?.get(set);
      if (memo && memo.slots.length === set.slots.length && memo.slots.every((sl, i) => sl === set.slots[i])) return memo.tl;
      const parts = set.slots.map((sl) => T.decodeSlot(sl)), n = parts.reduce((a, q) => a + q.pcm.length, 0), pcm = new Int16Array(n), chops = [];
      let at = 0;
      parts.forEach((q, i) => { pcm.set(q.pcm, at); chops.push({ a: at, b: at + q.pcm.length, hz: q.hz, name: set.slots[i].name }); at += q.pcm.length; });
      const tl = { pcm, n, hz: parts[0].hz, chops, device: false, pending: true };
      (this.tlMemo ||= new WeakMap()).set(set, { slots: set.slots.slice(), tl });
      return tl;
    }
    const c = this.cache.get(k);
    if (!x?.valid || !c || c.crc !== x.crc) return null;
    if (c.tl && c.tlNames === (set?.plain ? set.slots.map((sl) => sl.name).join() : "")) return c.tl;
    const info = c.info || S.parseHeader(c.header), zones = info.zones.filter((z) => z.n > 0);
    if (!zones.length) return null;
    const n = zones.reduce((a, z) => Math.max(a, z.off * 2 + z.n), 0), pcm = new Int16Array(n);
    for (const z of zones) pcm.set(S.adpcmDecode(c.data.subarray(z.off), z.n).subarray(0, n - z.off * 2), z.off * 2);
    const zoneAt = (a) => zones.find((z) => a >= z.off * 2 && a < z.off * 2 + z.n) || zones[0];
    const cuts = cutsOf(c);
    let chops;
    if (cuts) {
      const at = [0, ...cuts.cuts.map((f) => Math.round(f * n)), n];
      chops = at.slice(0, -1).map((a, i) => ({ a, b: at[i + 1], hz: zoneAt(a).hz, name: "" }));
    } else {
      const seen = new Set(), names = set && set.plain ? set.slots.map((sl) => sl.name) : [];
      chops = zones.filter((z) => !seen.has(z.off) && seen.add(z.off)).sort((p, q) => p.off - q.off)
        .map((z, i) => ({ a: z.off * 2, b: z.off * 2 + z.n, hz: z.hz, name: names[i] || "" }));
    }
    c.tlNames = set?.plain ? set.slots.map((sl) => sl.name).join() : "";
    c.tl = { pcm, n, hz: zones[0].hz, chops, device: !!cuts, pending: false };
    return c.tl;
  }
  /** chop i of sample k as the FM-1 plays it: { pcm, hz } */
  chopSound(k, i) {
    const t = this.timeline(k), c = t && t.chops[i];
    if (!c) throw new Error(`${S.SLOT_NAMES[k]} has no chop ${i + 1}.`);
    return { pcm: t.pcm.subarray(c.a, c.b), hz: c.hz };
  }
  /** what the card says: { chops, seconds (null: not known before the sample is read), hz } (from the timeline once
   * read, else SMP_INFO), null: empty */
  summary(k) {
    const x = this.slots[k], t = this.timeline(k);
    if (t) return { chops: t.chops.length, seconds: t.chops.reduce((a, c) => a + (c.b - c.a) / c.hz, 0), hz: t.hz };
    if (!x?.valid) return null;
    const n = x.cuts || x.nz || 1;
    return { chops: n, seconds: n === 1 ? x.seconds : null, hz: S.hzOfQ16(x.rate) };
  }

  /* ------------------------------------------------------------ writing a slot --- */
  stopped(what) {
    if (this.playing) throw new Error(`The FM-1 is playing: stop it to ${what}.`);
    const other = this.restoreBlocked;
    if (other) throw new Error(`${other} Wait for it to finish.`);
  }
  tick() { if (this.op) { this.op.done++; this.emit("progress", this.op); } }
  /** BEGIN, the pieces, END (the session's restore lock held): the slot's new sample; Cancel: CLEAR */
  async write(k, header, data, what) {
    const name = S.SLOT_NAMES[k];
    this.stopped("write a sample");
    const unlock = this.s.lockRestore("samples", `a sample into ${name}`);
    this.op = { what, done: 0, total: Math.ceil(data.length / PIECE) + 2, slot: k };
    this.cancelling = false;
    this.cache.delete(k);
    this.emit("progress", this.op);
    this.emit("render"); // (Upload, the cards' actions: off while it runs)
    let begun = false;
    try {
      await this.s.request(CMD.SMP_BEGIN, { slot: k, len: data.length, crc: crc32(data) });
      begun = true;
      this.tick();
      for (let off = 0; off < data.length; off += PIECE) {
        if (this.cancelling) throw new Cancelled();
        await this.s.request(CMD.SMP_DATA, { slot: k, offset: off, data: data.subarray(off, off + PIECE) });
        this.tick();
      }
      if (this.cancelling) throw new Cancelled();
      await this.s.request(CMD.SMP_END, { slot: k, header });
      this.tick();
    } catch (e) {
      if (e.cancelled) {
        await this.s.request(CMD.SMP_CLEAR, { slot: k }).catch(() => {});
        throw new Cancelled(`Cancelled: ${name} is empty.`);
      }
      const empty = begun ? ` ${name} is empty.` : " Nothing was written.";
      if (e.rc === RC.STOP) throw new Error(begun ? `The FM-1 started playing: the upload stopped and ${name} is empty. Stop it and try again.`
        : `The FM-1 is playing: stop it to write a sample. Nothing was written.`);
      if (e.rc === RC.REFUSED && e.detail === DETAIL.REFUSED_DATA) throw new Error(`The FM-1 refused this sample's data (it could look like an update record).${empty} Change the trim a little and try again.`);
      throw new Error(`${e.message}${/\.$/.test(e.message) ? "" : "."}${empty}`);
    } finally {
      this.op = null;
      this.emit("progress", null);
      unlock();
      await this.info(k).catch(() => {});
    }
  }
  async upload() {
    try {
      this.stopped("upload");
      const enc = this.prepare(), k = this.edit.slot;
      await this.write(k, enc.header, enc.data, `Uploading ${enc.name} to ${S.SLOT_NAMES[k]}`);
      this.sets[k] = null;
      this.say(`Uploaded ${enc.name} to ${S.SLOT_NAMES[k]}: ${secText(enc.n / enc.hz)} at ${hzText(enc.hz)}, ${kib(enc.data.length)}.`);
      return enc;
    } catch (e) { this.say(e.message, !e.cancelled); throw e; }
  }
  cancel() { if (this.op) { this.cancelling = true; this.emit("render"); } }

  /* ------------------------------------------------------------ reading a slot --- */
  /** the slot's raw bytes (READ, piece by piece): { header, data, info } */
  async readSlot(k) {
    const i = await this.info(k);
    if (!i.valid) throw new Error(`${S.SLOT_NAMES[k]} is empty.`);
    const c = this.cache.get(k);
    if (c && c.crc === i.crc) return c;
    const total = S.DATA_OFF + i.len, b = new Uint8Array(total);
    for (let off = 0; off < total; off += PIECE) {
      const r = await this.s.request(CMD.SMP_READ, { slot: k, offset: off, crc: i.crc });
      b.set(r.data, off);
    }
    const header = b.slice(0, S.HDR_SIZE), data = b.slice(S.DATA_OFF), info = S.parseHeader(header);
    if (crc32(data) !== i.crc) throw new Error(`${S.SLOT_NAMES[k]} read back damaged: read it again.`);
    const out = { crc: i.crc, header, data, info, raw: b };
    this.cache.set(k, out);
    return out;
  }
  /** the slot's first zone decoded as the FM-1 decodes it */
  async slotPreview(k) {
    const { data, info } = await this.readSlot(k), z = info.zones[0];
    return { pcm: S.adpcmDecode(data.subarray(z.off), z.n), hz: z.hz };
  }
  async backup(k) {
    try {
      this.cache.delete(k); // (the cuts made on the FM-1 change no CRC: read the header block as it is now)
      const r = await this.readSlot(k);
      this.say(`${S.SLOT_NAMES[k]} backed up.`);
      return { bytes: S.backupBytes(r.raw.subarray(0, S.DATA_OFF), r.data), name: S.backupName(k, r.info.name) };
    } catch (e) { this.say(e.message, true); throw e; }
  }
  /** a backup file (.fsmp) into slot k: checked first (nothing sent when it fails) */
  async restore(k, bytes) {
    try {
      const f = S.parseBackup(bytes, k);
      this.stopped("restore a sample");
      await this.write(k, f.header, f.data, `Restoring ${f.info.name || "the sample"} into ${S.SLOT_NAMES[k]}`);
      this.sets[k] = null;
      this.say(`Restored ${f.info.name || "the sample"} into ${S.SLOT_NAMES[k]}.`);
    } catch (e) { this.say(e.message, !e.cancelled); throw e; }
  }
  async clear(k) {
    try {
      this.stopped("clear a SAMPLE");
      await this.s.request(CMD.SMP_CLEAR, { slot: k });
      this.cache.delete(k);
      this.sets[k] = null;
      await this.info(k);
      this.say(`${S.SLOT_NAMES[k]} cleared.`);
    } catch (e) { this.say(e.message, true); throw e; }
  }
  async rename(k, name) {
    try {
      this.stopped("rename a sample");
      await this.s.request(CMD.SMP_RENAME, { slot: k, name: S.cleanName(name) });
      this.cache.delete(k);
      if (this.sets[k] && !this.sets[k].dirty) this.sets[k] = null;
      else if (this.sets[k]) this.sets[k].name = S.cleanName(name);
      await this.info(k);
      this.say(`${S.SLOT_NAMES[k]} is now ${this.slots[k].name}.`);
    } catch (e) { this.say(e.message, true); throw e; }
  }
}

/* ------------------------------------------------------------------------ the DOM --- */
const CSS = `
.smp-intro { color: var(--c4); max-width: 78ch; margin: 0 0 18px; font-size: 14px; line-height: 1.7; }
.smp-intro b { color: var(--w); font-weight: 700; }
.smp-intro .fine { display: block; color: var(--c3); font-size: 12px; margin-top: 8px; }
.smp-top { display: flex; flex-wrap: wrap; gap: 8px; margin: 0 0 16px; }
.smp-grid { display: grid; grid-template-columns: repeat(auto-fill, minmax(min(100%, 560px), 1fr)); gap: 16px; }
.smp-card { border: 1px solid var(--line, #48483e); background: transparent; margin: 0; }
.smp-card .smp-hd { display: flex; justify-content: space-between; align-items: baseline; gap: 12px; padding: 14px 16px 12px; border-bottom: 1px solid var(--c1); }
.smp-card h4 { margin: 0; font: 500 20px/1.2 var(--jr-sans, Arial, sans-serif); letter-spacing: -.4px; color: var(--w); text-transform: none; min-width: 0; overflow-wrap: anywhere; border: 0; padding: 0; background: none; }
.smp-card h4 .k { font: 10px/1 var(--mono); letter-spacing: 1.2px; color: var(--c3); margin-right: 10px; vertical-align: 3px; }
.smp-card .st { font: 10px/1.4 var(--mono); letter-spacing: .8px; text-transform: uppercase; color: var(--c3); white-space: nowrap; }
.smp-card .st.on { color: var(--c5); }
.smp-card .st.dirty { background: var(--fm-yellow, #ffd84a); color: var(--k); padding: 3px 7px; }
.smp-card .body { padding: 14px 16px 16px; display: grid; gap: 12px; }
.smp-card .empty { color: var(--c3); margin: 0; font-size: 13px; }
.smp-strip { display: block; width: 100%; height: 76px; background: var(--k); border: 1px solid var(--c2); cursor: pointer; }
.smp-strip.dev { border-color: var(--fm-yellow, #ffd84a); }
.smp-used { display: flex; align-items: center; gap: 12px; margin: 0; font: 10px/1.4 var(--mono); letter-spacing: .5px; color: var(--c3); }
.smp-card .bar, .smp-run .bar { display: inline-block; flex: 0 0 96px; height: 4px; background: var(--c1); }
.smp-run .bar { flex: 1 1 auto; width: 100%; }
.smp-card .bar i, .smp-run .bar i { display: block; height: 100%; background: var(--c5); }
.smp-card .bar.full i { background: var(--fm-yellow, #ffd84a); }
.smp-acts { display: flex; flex-wrap: wrap; gap: 8px; margin: 0; }
.smp-acts.quiet { gap: 4px 14px; }
.smp-acts.quiet .smp-btn { border: 0; padding: 4px 0; min-height: 28px; color: var(--c4); text-decoration: underline; text-underline-offset: 4px; text-decoration-color: var(--c2); background: none; }
.smp-acts.quiet .smp-btn:hover:not(:disabled) { color: var(--w); text-decoration-color: currentColor; background: none; }
.smp-acts.quiet .smp-btn:disabled { color: var(--c3); text-decoration: none; opacity: .7; }
.smp-acts.quiet .smp-btn.main { color: var(--k); background: var(--fm-yellow, #ffd84a); text-decoration: none; padding: 4px 10px; }
.smp-list { width: 100%; border-collapse: collapse; font: 12px/1.4 var(--mono); }
.smp-list td { padding: 5px 6px; border-top: 1px solid var(--c1); white-space: nowrap; color: var(--c4); }
.smp-list tr:first-child td { border-top: 0; }
.smp-list td.n { color: var(--w); width: 3ch; }
.smp-list td.len { color: var(--c4); }
.smp-list td.nm { width: 100%; }
.smp-list td.acts { text-align: right; }
.smp-list button { background: none; color: var(--c4); border: 0; cursor: pointer; padding: 4px 5px; min-height: 28px; font: 10px/1 var(--mono); letter-spacing: .6px; text-transform: uppercase; }
.smp-list button.nmb { text-transform: none; letter-spacing: 0; font-size: 11px; color: var(--c3); padding-left: 0; }
.smp-list button:hover:not(:disabled) { color: var(--w); }
.smp-list button:disabled { opacity: .35; cursor: default; }
.smp-note { color: var(--c3); max-width: 78ch; margin: 0; font-size: 12px; line-height: 1.6; }
.smp-note.dev { color: var(--c5); border-left: 3px solid var(--fm-yellow, #ffd84a); padding-left: 10px; }
.smp-note.warn { color: var(--c5); border-left: 3px solid var(--c3); padding-left: 10px; }
.smp-edit { margin: 0 0 18px; border: 1px solid var(--c3); }
.smp-edit > h4 { margin: 0; padding: 14px 16px 12px; border-bottom: 1px solid var(--c1); font: 500 20px/1.2 var(--jr-sans, Arial, sans-serif); letter-spacing: -.4px; color: var(--w); text-transform: none; background: none; }
.smp-edit .body { padding: 14px 16px 16px; display: grid; gap: 12px; }
.smp-step { font: 10px/1.4 var(--mono); letter-spacing: 1.2px; text-transform: uppercase; color: var(--c3); margin: 4px 0 0; }
.smp-wave { width: 100%; height: 120px; background: var(--k); border: 1px solid var(--c2); cursor: ew-resize; touch-action: none; display: block; }
.smp-wave.chop { cursor: crosshair; }
.smp-trim { display: grid; grid-template-columns: auto 1fr auto; gap: 4px 10px; align-items: center; font: 11px var(--mono); color: var(--c3); }
.smp-trim input[type=range] { width: 100%; }
.smp-row { display: flex; flex-wrap: wrap; gap: 8px 16px; align-items: center; }
.smp-row label { color: var(--c3); font: 11px/1.4 var(--mono); letter-spacing: .4px; }
.smp-row select, .smp-row input[type=text], .smp-row input[type=number] { background: var(--k); color: var(--c5); border: 1px solid var(--c2); border-radius: 0; font: 12px var(--mono); padding: 5px 6px; min-height: 32px; }
.smp-row input[type=text] { width: 11ch; text-transform: uppercase; }
.smp-row input[type=number] { width: 8ch; }
.smp-plan { color: var(--c4); font: 11px/1.5 var(--mono); }
.smp-plan.bad { background: var(--fm-yellow, #ffd84a); color: var(--k); padding: 2px 8px; }
.smp-modes { display: flex; flex-wrap: wrap; gap: 0; }
.smp-modes .smp-btn { margin-left: -1px; }
.smp-chop { display: grid; gap: 10px; }
.smp-slices { display: flex; flex-wrap: wrap; gap: 4px; }
.smp-slices .smp-btn { min-width: 5ch; min-height: 30px; padding: 4px 6px; justify-content: center; }
.smp-slices .smp-btn.lost { opacity: .4; text-decoration: line-through; }
.smp-cplan { font: 11px/1.5 var(--mono); color: var(--c4); }
.smp-run { display: grid; grid-template-columns: auto 1fr auto auto; gap: 12px; align-items: center; margin: 0 0 14px; font: 11px var(--mono); color: var(--c5); }
.smp-btn { display: inline-flex; align-items: center; gap: 8px; background: transparent; color: var(--w); border: 1px solid var(--edge, #616161); cursor: pointer; padding: 8px 12px; min-height: 34px; font: 10px/1.2 var(--mono); letter-spacing: .6px; text-transform: uppercase; border-radius: 0; }
.smp-btn:hover:not(:disabled) { background: #c7c7c7; border-color: #c7c7c7; color: #111; }
.smp-btn.main { background: var(--w); color: var(--k); border-color: var(--w); }
.smp-btn.main:hover:not(:disabled) { background: #fff; border-color: #fff; }
.smp-btn.on { background: var(--fm-yellow, #ffd84a); border-color: var(--fm-yellow, #ffd84a); color: var(--k); position: relative; }
.smp-btn:disabled { border-style: dashed; color: var(--c3); cursor: default; background: transparent; }
.smp-msg { margin: 0 0 14px; color: var(--c5); font-size: 13px; border-left: 3px solid var(--c3); padding: 4px 0 4px 10px; }
.smp-msg.err { border-left-color: var(--fm-yellow, #ffd84a); color: var(--w); }
@media (max-width: 760px) {
  .smp-card .smp-hd { flex-direction: column; gap: 6px; }
  .smp-list td.nm { display: none; }
  .smp-list button { padding: 4px 3px; }
}
`;
function style() {
  if (document.getElementById("smp-style")) return;
  const s = document.createElement("style");
  s.id = "smp-style";
  s.textContent = CSS;
  document.head.append(s);
}
function download(bytes, name) {
  const url = URL.createObjectURL(new Blob([bytes], { type: "application/octet-stream" }));
  const a = Object.assign(document.createElement("a"), { href: url, download: name });
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(url), 10000);
}
function pickFile(accept) {
  return new Promise((res) => {
    const i = Object.assign(document.createElement("input"), { type: "file", accept });
    i.addEventListener("change", () => res(i.files && i.files[0] ? i.files[0] : null));
    i.click();
  });
}
/** a sound file -> { name, rate, channels }: decoded at the file's own rate when its header says it (WAV, AIFF) */
export async function decodeFile(file) {
  const buf = await file.arrayBuffer(), rate = S.sniffRate(new Uint8Array(buf.slice(0, 4096)));
  const Ctx = globalThis.OfflineAudioContext || globalThis.webkitOfflineAudioContext;
  let ab;
  try {
    const ctx = rate >= 3000 && rate <= 384000 ? new Ctx(1, 1, rate) : new (globalThis.AudioContext || globalThis.webkitAudioContext)();
    ab = await ctx.decodeAudioData(buf);
    ctx.close?.();
  } catch { throw new Error(`${file.name}: this browser cannot decode it (use WAV or AIFF).`); }
  return { name: file.name, rate: ab.sampleRate, channels: Array.from({ length: ab.numberOfChannels }, (_, c) => ab.getChannelData(c)) };
}
let audio = null, playing = null;
function play(pcm, hz) {
  const Ctx = globalThis.AudioContext || globalThis.webkitAudioContext;
  if (!Ctx || !pcm.length) return;
  audio = audio || new Ctx();
  try { playing?.stop(); } catch { /* ended */ }
  const b = audio.createBuffer(1, pcm.length, Math.max(3000, Math.round(hz))), ch = b.getChannelData(0);
  for (let i = 0; i < pcm.length; i++) ch[i] = pcm[i] / 32768;
  const src = audio.createBufferSource();
  src.buffer = b;
  src.connect(audio.destination);
  src.start();
  playing = src;
}
function drawWave(cv, mono, e, cuts) {
  const w = cv.clientWidth || 600, hgt = cv.clientHeight || 120, dpr = globalThis.devicePixelRatio || 1;
  cv.width = Math.round(w * dpr);
  cv.height = Math.round(hgt * dpr);
  const g = cv.getContext("2d"), css = getComputedStyle(document.documentElement), col = (v) => css.getPropertyValue(v).trim() || "#fff";
  g.scale(dpr, dpr);
  g.fillStyle = col("--k");
  g.fillRect(0, 0, w, hgt);
  const n = mono.length, per = n / w, mid = hgt / 2;
  for (let x = 0; x < w; x++) {
    let lo = 0, hi = 0;
    const a = Math.floor(x * per), b = Math.max(a + 1, Math.floor((x + 1) * per));
    for (let i = a; i < b && i < n; i += Math.max(1, Math.floor((b - a) / 64))) { const v = mono[i]; if (v < lo) lo = v; if (v > hi) hi = v; }
    const inside = a >= e.start && a < e.end;
    g.fillStyle = inside ? col("--w") : col("--c2");
    g.fillRect(x, mid - hi * mid, 1, Math.max(1, (hi - lo) * mid));
  }
  g.fillStyle = col("--c4");
  for (const at of [e.start, e.end]) g.fillRect(Math.min(w - 2, Math.round(at / per)), 0, 2, hgt);
  if (cuts) {
    g.font = "12px monospace";
    cuts.forEach((c, i) => {
      const x = Math.min(w - 1, Math.round(c.at / per));
      g.fillStyle = c.lost ? col("--c2") : col("--c5");
      g.fillRect(x, 0, 1, hgt);
      g.fillRect(x - 3, 0, 7, 3);
      if (c.label) { g.fillStyle = c.lost ? col("--c2") : col("--c3"); g.fillText(c.label, x + 3, hgt - 4); }
      void i;
    });
  }
}

/** the whole sample on one strip: its chops shaded in turn, a tick at each cut (yellow: cut on the FM-1), their numbers */
function drawStrip(cv, t) {
  const w = cv.clientWidth || 600, hgt = cv.clientHeight || 76, dpr = globalThis.devicePixelRatio || 1;
  cv.width = Math.round(w * dpr);
  cv.height = Math.round(hgt * dpr);
  const g = cv.getContext("2d"), css = getComputedStyle(document.documentElement), col = (v, d) => css.getPropertyValue(v).trim() || d;
  g.scale(dpr, dpr);
  g.fillStyle = col("--k", "#0c0d0d");
  g.fillRect(0, 0, w, hgt);
  const per = t.n / w, top = 16, mid = top + (hgt - top) / 2, amp = (hgt - top) / 2 - 2;
  t.chops.forEach((c, i) => {
    const x0 = c.a / per, x1 = c.b / per;
    g.fillStyle = i % 2 ? "#1b1b17" : "#121210";
    g.fillRect(x0, 0, Math.max(1, x1 - x0), hgt);
  });
  g.fillStyle = col("--c5", "#e5e5da");
  for (let x = 0; x < w; x++) {
    let lo = 0, hi = 0;
    const a = Math.floor(x * per), b = Math.max(a + 1, Math.floor((x + 1) * per));
    for (let i = a; i < b && i < t.n; i += Math.max(1, Math.floor((b - a) / 64))) { const v = t.pcm[i] / 32768; if (v < lo) lo = v; if (v > hi) hi = v; }
    g.fillRect(x, mid - hi * amp, 1, Math.max(1, (hi - lo) * amp));
  }
  const tick = t.device ? col("--fm-yellow", "#ffd84a") : col("--c3", "#9a9a91");
  g.font = `10px ${col("--mono", "monospace")}`;
  t.chops.forEach((c, i) => {
    const x0 = Math.round(c.a / per), x1 = c.b / per;
    if (i) { g.fillStyle = tick; g.fillRect(Math.min(w - 1, x0), 0, 1, hgt); }
    if (x1 - x0 >= 18) { g.fillStyle = col("--c3", "#9a9a91"); g.fillText(String(i + 1).padStart(2, "0"), x0 + 4, 11); }
  });
}

const sizeText = (b) => (b < 1024 ? `${b} B` : kib(b));
const two = (i) => String(i + 1).padStart(2, "0");
/** the card's summary: "8 chops · 1.60 s · 22 kHz", or "empty" (exported for test_tab_samples) */
export function summaryText(m, k) {
  const s = m.summary(k);
  return s ? `${s.chops} chop${s.chops === 1 ? "" : "s"} · ${s.seconds === null ? "" : `${secText(s.seconds)} · `}${khzText(s.hz)}` : "empty";
}
function chopRows(m, k, lock) {
  const set = m.sets[k], t = m.timeline(k);
  if (t && t.device) // cut on the FM-1: those chops play; changing them is CHOP EDIT's (or a new sound)
    return `<table class="smp-list"><tbody>${t.chops.map((c, i) => `<tr data-i="${i}"><td class="n">${two(i)}</td>
      <td class="len">${secText((c.b - c.a) / c.hz)}</td><td class="nm"></td>
      <td class="acts"><button type="button" data-a="tplay" title="Play chop ${i + 1} (as the FM-1 plays it)">Play</button></td></tr>`).join("")}</tbody></table>`;
  if (!set || !set.slots.length) return "";
  const n = set.slots.length, ro = lock || !set.plain;
  return `<table class="smp-list"><tbody>${set.slots.map((x, i) => `<tr data-i="${i}">
    <td class="n">${two(i)}</td><td class="len">${secText(x.n / S.hzOfQ16(x.rate))}</td>
    <td class="nm"><button type="button" class="nmb" data-a="sname" title="Rename chop ${i + 1} (${sizeText(T.slotBytes(x))})"${ro ? " disabled" : ""}>${esc(x.name)}</button></td>
    <td class="acts"><button type="button" data-a="splay" title="Play chop ${i + 1} (as the FM-1 plays it)"${lock ? " disabled" : ""}>Play</button><button type="button" data-a="srepl" title="Replace chop ${i + 1} with a sound file"${ro ? " disabled" : ""}>Replace…</button><button type="button" data-a="sup" title="Move chop ${i + 1} up" aria-label="Move chop ${i + 1} up"${ro || !i ? " disabled" : ""}>↑</button><button type="button" data-a="sdown" title="Move chop ${i + 1} down" aria-label="Move chop ${i + 1} down"${ro || i === n - 1 ? " disabled" : ""}>↓</button><button type="button" data-a="sdel" title="Delete chop ${i + 1}"${ro ? " disabled" : ""}>Delete</button></td></tr>`).join("")}</tbody></table>`;
}
export function cardHtml(m, k, lock) { // (exported for test_tab_samples)
  const x = m.slots[k], name = S.SLOT_NAMES[k], max = S.SLOT_MAX[k], set = m.sets[k];
  if (!x) return `<section class="page smp-card" data-slot="${k}"><div class="smp-hd"><h4>${name}</h4><span class="st">…</span></div></section>`;
  const r = m.room(k), used = set ? r.used : x.valid ? x.len : 0, pct = Math.min(100, Math.round(100 * used / max)), count = set ? set.slots.length : x.valid ? x.nz : 0;
  const t = m.timeline(k), dirty = set?.dirty, title = set && count ? (count === 1 ? set.slots[0].name : set.name) : x.valid ? x.name : "";
  const st = dirty ? `<span class="st dirty">${set.failed ? "not on the FM-1: write again" : "changed: not written"}</span>`
    : `<span class="st${x.valid ? " on" : ""}">${summaryText(m, k)}</span>`;
  const strip = t ? `<canvas class="smp-strip${t.device ? " dev" : ""}" role="img" aria-label="${name}: ${t.chops.length} chop${t.chops.length === 1 ? "" : "s"}${t.device ? ", cut on the FM-1" : ""}. Click a chop to hear it."></canvas>`
    : x.valid && !dirty ? `<p class="empty">Reading ${name}…</p>` : dirty ? "" : `<p class="empty">Empty. Load a sound to make ${name}.</p>`;
  const room = r.room <= 0 || (set && !set.plain);
  return `<section class="page smp-card" data-slot="${k}">
    <div class="smp-hd"><h4>${name}${title ? ` · ${esc(title)}` : ""}</h4>${st}</div>
    <div class="body">${strip}
      ${x.valid && x.cuts ? `<p class="smp-note dev">Cut on the FM-1 into ${x.cuts} chop${x.cuts > 1 ? "s" : ""} (CHOP EDIT): CHOP 1 … ${x.cuts} play them. Writing ${name} from here clears those cuts.</p>` : ""}
      ${set && !set.plain ? `<p class="smp-note warn">Made elsewhere: ${set.slots.length} sounds over ${set.nz} zones. Changing it lays it out again as ${set.slots.length} chops.</p>` : ""}
      ${chopRows(m, k, lock)}
      ${count || dirty ? `<p class="smp-used"><span class="bar${pct > 95 ? " full" : ""}"><i style="width:${pct}%"></i></span><span>${kib(used)} of ${kib(max)} · ${kib(r.free)} free · ${t?.device ? t.chops.length : count} of ${T.MAX_SLOTS} chops</span></p>` : ""}
      <div class="smp-acts"><button type="button" class="smp-btn main" data-a="load"${lock ? " disabled" : ""}>Load a sound…</button></div>
      <div class="smp-acts quiet">
        <button type="button" class="smp-btn" data-a="addto"${lock || room ? " disabled" : ""}>Add a chop…</button>
        <button type="button" class="smp-btn${dirty ? " main" : ""}" data-a="write"${!dirty || lock ? " disabled" : ""}>Write ${name}</button>
        ${dirty ? `<button type="button" class="smp-btn" data-a="revert"${lock ? " disabled" : ""}>Undo changes</button>
        <button type="button" class="smp-btn" data-a="setfile"${lock || !set.slots.length ? " disabled" : ""}>Save as file</button>` : ""}
        ${set && !set.plain ? `<button type="button" class="smp-btn" data-a="relayout"${lock ? " disabled" : ""}>Lay out as chops</button>` : ""}
        <button type="button" class="smp-btn" data-a="backup"${!x.valid || lock ? " disabled" : ""}>Back up</button>
        <button type="button" class="smp-btn" data-a="restore"${lock ? " disabled" : ""}>Restore…</button>
        <button type="button" class="smp-btn" data-a="rename"${!x.valid || lock ? " disabled" : ""}>Rename…</button>
        <button type="button" class="smp-btn" data-a="clear"${!x.valid || lock ? " disabled" : ""}>Clear</button>
      </div></div></section>`;
}

export function mountSamples(el, ctx) {
  style();
  const m = new SamplesModel(ctx.session);
  el.innerHTML = `<div class="snd-head"><h2>Samples</h2><span class="snd-sub">SAMPLE1–SAMPLE4 · up to ${T.MAX_SLOTS} chops each</span>
    <span class="snd-load" hidden>Reading the FM-1…</span></div>
    <p class="smp-intro">The FM-1 has <b>four samples</b>, SAMPLE1–SAMPLE4. Each is one sound cut into up to ${T.MAX_SLOTS} <b>chops</b>:
      CHOP 1–${T.MAX_SLOTS} on the FM-1 (a track's CHOP, the PLAY CHOP keys, a step's chop). Load a sound and chop it here,
      or re-cut a sample on the FM-1 with CHOP EDIT.
      <span class="fine">${slotSizesText()}, half that at 44.1 kHz. Writing needs the FM-1 stopped. Loading a sound or adding
      a chop writes at once; moving, renaming and deleting chops wait for Write. A cancelled or failed write leaves the sample
      empty on the FM-1, and the page keeps it to write again or to save as a file.</span></p>
    <div class="smp-top"><button type="button" class="smp-btn" data-a="reload">Read again</button></div>
    <div class="smp-run" hidden><span class="what"></span><span class="bar"><i></i></span><span class="cnt"></span>
      <button type="button" class="smp-btn" data-a="cancel">Cancel</button></div>
    <div class="smp-msg" role="status" hidden></div>
    <section class="page smp-edit" hidden><h4 class="ttl">Load a sound</h4><div class="body">
      <p class="smp-step">1 · Trim</p>
      <canvas class="smp-wave" aria-label="Waveform: drag to trim"></canvas>
      <div class="smp-trim"><label for="smp-s">Start</label><input type="range" id="smp-s" data-e="start" min="0" step="1"><output data-o="start"></output>
        <label for="smp-e">End</label><input type="range" id="smp-e" data-e="end" min="1" step="1"><output data-o="end"></output></div>
      <div class="smp-row">
        <label>Sample <select data-e="slot">${S.SLOT_NAMES.map((n, k) => `<option value="${k}">${n}</option>`).join("")}</select></label>
        <label>As <select data-e="into"></select></label>
        <label>Name <input type="text" data-e="name" maxlength="8" spellcheck="false"></label>
        <label><input type="checkbox" data-e="normalize"> Normalize</label>
        <label>Rate <select data-e="hz"></select></label></div>
      <div class="smp-row"><span class="smp-plan"></span></div>
      <div class="smp-chopstep">
        <p class="smp-step">2 · Chop</p>
        <div class="smp-row"><div class="smp-modes" role="group" aria-label="Chop">
          <button type="button" class="smp-btn" data-c="one">One chop</button><button type="button" class="smp-btn" data-c="auto">Transients</button><button type="button" class="smp-btn" data-c="beats">Beats</button><button type="button" class="smp-btn" data-c="equal">Equal</button></div></div>
        <div class="smp-chop" hidden>
          <div class="smp-row">
            <span class="c-auto"><label>Sensitivity <input type="range" data-ch="sens" min="0" max="100" step="1"></label></span>
            <span class="c-beats"><label>Tempo <input type="number" data-ch="bpm" min="30" max="300" step="0.1"></label>
              <button type="button" class="smp-btn" data-a="cdetect">Detect</button><button type="button" class="smp-btn" data-a="chalf">÷2</button><button type="button" class="smp-btn" data-a="cdouble">×2</button>
              <label>Every <select data-ch="div"><option value="4">1/4</option><option value="8">1/8</option><option value="16">1/16</option></select></label></span>
            <span class="c-equal"><label>Chops <input type="number" data-ch="count" min="2" max="64" step="1"></label></span></div>
          <div class="smp-row"><span class="smp-note">On the waveform: click to add a cut, drag one to move it, double-click it to remove it. Click a chop below to hear it.</span></div>
          <div class="smp-slices"></div>
          <div class="smp-row"><span class="smp-cplan"></span></div>
        </div>
      </div>
      <div class="smp-row"><button type="button" class="smp-btn" data-a="preview">Preview</button>
        <button type="button" class="smp-btn main" data-a="go">Write</button>
        <button type="button" class="smp-btn" data-a="close">Close</button></div>
    </div></section>
    <div class="smp-grid"></div>`;
  const $ = (s) => el.querySelector(s), grid = $(".smp-grid"), run = $(".smp-run"), msg = $(".smp-msg"), ed = $(".smp-edit");
  const wave = $(".smp-wave"), chopEl = $(".smp-chop"), stepEl = $(".smp-chopstep");
  const fmtAt = (i) => (m.source ? secText(i / m.source.rate) : "");
  const lockNow = () => !!m.op || m.s.busy || !m.s.connected;
  const intoOpts = () => {
    const e = m.edit, k = e.slot, nm = S.SLOT_NAMES[k], set = m.sets[k], r = m.room(k), o = [];
    o.push(["set", `the whole of ${nm} (replaces it)`]);
    o.push(["add", `a new chop: ${r.count + 1} of ${T.MAX_SLOTS} (${kib(r.free)} free)`]);
    if (e.into === "replace" && set && e.index >= 0 && e.index < set.slots.length) o.push(["replace", `chop ${e.index + 1} (${set.slots[e.index].name})`]);
    return o;
  };
  const chopRender = () => {
    stepEl.hidden = m.edit.into === "replace";
    chopEl.hidden = !m.chop;
    for (const b of stepEl.querySelectorAll("[data-c]")) {
      const on = m.chop ? b.dataset.c === m.chop.mode : b.dataset.c === "one";
      b.classList.toggle("on", on);
      b.setAttribute("aria-pressed", String(on));
    }
    if (!m.chop) return null;
    const c = m.chop, pl = m.chopPlan();
    chopEl.querySelector(".c-auto").hidden = c.mode !== "auto";
    chopEl.querySelector(".c-beats").hidden = c.mode !== "beats";
    chopEl.querySelector(".c-equal").hidden = c.mode !== "equal";
    for (const [k, v] of [["sens", c.sens], ["bpm", c.bpm], ["div", c.div], ["count", c.count]]) {
      const i = chopEl.querySelector(`[data-ch="${k}"]`);
      if (document.activeElement !== i) i.value = String(v);
    }
    chopEl.querySelector(".smp-slices").innerHTML = pl.slices.map((x, i) =>
      `<button type="button" class="smp-btn${i >= pl.fit ? " lost" : ""}" data-a="cplay" data-s="${i}" title="Chop ${i + 1}: ${secText(x.n / m.edit.hz)}, ${sizeText(x.bytes)}">${two(i)}</button>`).join("");
    const nm = S.SLOT_NAMES[m.edit.slot];
    chopEl.querySelector(".smp-cplan").textContent = `${pl.slices.length} chop${pl.slices.length === 1 ? "" : "s"}`
      + (pl.lost ? ` · ${pl.fit} fit ${nm}, ${pl.lost} do not (${pl.fit >= pl.room ? `${T.MAX_SLOTS} chops at most` : "no room left: a lower rate fits more"})` : ` · all fit ${nm} (${kib(pl.bytes)})`)
      + (c.edited ? " · cuts edited by hand" : "");
    return pl;
  };
  const renderEdit = () => {
    ed.hidden = !m.source;
    if (!m.source) return;
    const e = m.edit, p = m.plan(), n = m.source.length, lock = lockNow();
    for (const [k, v] of [["start", e.start], ["end", e.end]]) {
      const r = ed.querySelector(`[data-e="${k}"]`);
      r.max = String(n);
      r.value = String(v);
      ed.querySelector(`[data-o="${k}"]`).textContent = fmtAt(v);
    }
    ed.querySelector('[data-e="slot"]').value = String(e.slot);
    ed.querySelector('[data-e="into"]').innerHTML = intoOpts().map(([v, t]) => `<option value="${v}"${v === e.into ? " selected" : ""}>${esc(t)}</option>`).join("");
    const nm = ed.querySelector('[data-e="name"]');
    if (document.activeElement !== nm) nm.value = e.name;
    ed.querySelector('[data-e="normalize"]').checked = !!e.normalize;
    const hz = ed.querySelector('[data-e="hz"]');
    hz.innerHTML = m.choices().map((c) => `<option value="${c.hz}"${c.hz === e.hz ? " selected" : ""}>${hzText(c.hz)} · ${c.label} · ${secText(c.seconds)}${c.fits ? "" : " · too long"}</option>`).join("");
    const pl = chopRender(), name = S.SLOT_NAMES[e.slot], set = m.sets[e.slot], r = m.room(e.slot);
    const full = e.into === "add" && r.room <= 0, plain = !set || set.plain || e.into === "set";
    const fits = pl ? pl.fit > 0 : p.fits && !full;
    const plan = ed.querySelector(".smp-plan");
    plan.textContent = `${secText(p.seconds)} at ${hzText(p.hz)} (${p.label}) · ${kib(p.bytes)} of ${kib(p.max)} ${e.into === "set" ? `in ${name}` : `free in ${name}`}`
      + (full ? ` · ${name} holds ${T.MAX_SLOTS} chops already` : p.fits || pl ? "" : " · too long: trim it or pick a lower rate")
      + `${m.source.channels.length > 1 ? " · mixed to mono" : ""} · source ${hzText(m.source.rate)}`;
    plan.classList.toggle("bad", !fits && !pl);
    ed.querySelector(".ttl").textContent = e.into === "replace" ? `Replace chop ${e.index + 1} of ${name}` : e.into === "add" ? `Add a chop to ${name}` : `Load a sound into ${name}`;
    const go = ed.querySelector('[data-a="go"]'), s = (k) => (k === 1 ? "" : "s");
    go.textContent = e.into === "set" ? (pl ? `Write ${pl.fit} chop${s(pl.fit)} to ${name}` : `Write to ${name} (one chop)`)
      : e.into === "replace" ? `Replace chop ${e.index + 1}` : pl ? `Add ${pl.fit} chop${s(pl.fit)} to ${name}` : `Add as chop ${r.count + 1}`;
    go.disabled = lock || !fits || m.playing || !!m.restoreBlocked || !plain;
    ed.querySelector('[data-a="preview"]').disabled = !p.fits && !pl;
    wave.classList.toggle("chop", !!m.chop);
    const cuts = pl ? pl.slices.map((x, i) => ({ at: x.start, lost: i >= pl.fit, label: two(i) })) : null;
    drawWave(wave, m.source.mono, e, cuts);
  };
  const render = () => {
    const lock = lockNow() || !m.available;
    grid.innerHTML = S.SLOT_NAMES.map((_, k) => cardHtml(m, k, lock)).join("");
    for (const cv of grid.querySelectorAll(".smp-strip")) {
      const t = m.timeline(Number(cv.closest("[data-slot]").dataset.slot));
      if (t) drawStrip(cv, t);
    }
    $('[data-a="reload"]').disabled = lock;
    const text = m.message || (m.restoreBlocked ? `${m.restoreBlocked} Sample writes wait for it.` : m.playing ? "The FM-1 is playing: stop it to write a sample, restore, rename or clear." : "");
    msg.hidden = !text;
    msg.textContent = text;
    msg.classList.toggle("err", !!m.message && m.error);
    renderEdit();
  };
  const progress = (op) => {
    run.hidden = !op;
    if (!op) return;
    $(".smp-run .what").textContent = `${op.what}…`;
    $(".smp-run .bar i").style.width = `${op.total ? Math.round(100 * op.done / op.total) : 0}%`;
    $(".smp-run .cnt").textContent = `${Math.round(100 * op.done / op.total)} %`;
    $('[data-a="cancel"]').disabled = m.cancelling;
  };
  const openSets = async () => {
    for (let k = 0; k < S.SLOT_NAMES.length; k++) {
      const x = m.slots[k], set = m.sets[k];
      if (!x?.valid || set?.dirty) continue;
      if (!set || set.crc !== x.crc || !m.cache.has(k)) await m.openSet(k, !!set).catch((e) => m.say(e.message, true));
    }
  };
  /** a change to a sample made elsewhere: asked first, then laid out again */
  const changing = async (k, fn) => {
    try { return await fn(); } catch (e) {
      if (!e.relayout) throw e;
      if (!(await ctx.confirm(`${e.message} Continue?`))) return null;
      m.relayout(k);
      return fn();
    }
  };
  /** a sound file into sample k: "set" (Load a sound…: the whole sample, chopped by its transients to start with),
   * "add" (Add a chop…), "replace" (chop i) */
  const loadFile = async (k, into, i = -1) => {
    const f = await pickFile("audio/*,.wav,.aif,.aiff,.aifc");
    if (!f) return;
    m.say(`Decoding ${f.name}…`);
    const src = await decodeFile(f);
    await m.openSet(k);
    m.setSource(src);
    m.setEdit(into === "replace" ? { slot: k, into, index: i, name: m.sets[k].slots[i].name } : { slot: k, into });
    if (into === "set") m.chopStart();
    m.say("");
    ed.scrollIntoView?.({ block: "nearest" });
  };
  const close = () => { m.source = null; m.edit = null; m.enc = null; m.chop = null; render(); };
  const act = async (a, k, i, btn) => {
    try {
      if (a === "load") await loadFile(k, "set");
      else if (a === "addto") await loadFile(k, "add");
      else if (a === "srepl") await changing(k, async () => { m.mutable(k); await loadFile(k, "replace", i); });
      else if (a === "reload") { m.cache.clear(); m.sets = m.sets.map((x) => (x?.dirty ? x : null)); m.say(""); await m.refresh(); await openSets(); }
      else if (a === "close") close();
      else if (a === "preview") { const p = m.preview(); play(p.pcm, p.hz); }
      else if (a === "cdetect") { const t = m.chopTempo(); m.chopSet({ bpm: t.bpm }); m.say(`Tempo: ${t.bpm} BPM${t.whole ? ` (${t.whole} beats long)` : ""}.`); }
      else if (a === "chalf") m.chopSet({ bpm: Math.round(m.chop.bpm * 5) / 10 });
      else if (a === "cdouble") m.chopSet({ bpm: Math.round(m.chop.bpm * 20) / 10 });
      else if (a === "cplay") { const p = m.chopPreview(Number(btn.dataset.s)); play(p.pcm, p.hz); }
      else if (a === "go") {
        const e = m.edit, k2 = e.slot, x = m.slots[k2], whole = e.into === "set";
        const done = await changing(k2, async () => {
          if (whole) {
            if (x?.valid && !(await ctx.confirm(`Replace all of ${S.SLOT_NAMES[k2]} (${x.name || "its chops"}) with ${m.source.name}?`))) return null;
            return m.loadWhole();
          }
          if (m.chop) return m.chopAdd();
          if (e.into === "add") return m.addToSet();
          return m.replaceInSet();
        });
        await openSets();
        if (whole && done) { const said = m.message; close(); m.say(said); }
      } else if (a === "cancel") m.cancel();
      else if (a === "write") await m.writeSet(k);
      else if (a === "revert") { if (await ctx.confirm(`Undo the changes to ${S.SLOT_NAMES[k]} (read it again from the FM-1)?`)) await m.revertSet(k); }
      else if (a === "setfile") { const r = m.setFile(k); download(r.bytes, r.name); }
      else if (a === "relayout") { if (await ctx.confirm(`Lay out ${S.SLOT_NAMES[k]} again as plain chops? (Write sends it.)`)) m.relayout(k); }
      else if (a === "splay") { const p = m.slotSound(k, i); play(p.pcm, p.hz); }
      else if (a === "tplay") { const p = m.chopSound(k, i); play(p.pcm, p.hz); }
      else if (a === "sup") await changing(k, () => m.moveSlot(k, i, i - 1));
      else if (a === "sdown") await changing(k, () => m.moveSlot(k, i, i + 1));
      else if (a === "sname") {
        const nm = globalThis.prompt?.(`A name for chop ${i + 1} of ${S.SLOT_NAMES[k]} (8 characters; the FM-1 shows the sample's name):`, m.sets[k].slots[i].name);
        if (nm) await changing(k, () => m.renameSlot(k, i, nm));
      } else if (a === "sdel") {
        if (await ctx.confirm(`Delete chop ${i + 1} (${m.sets[k].slots[i].name}) from ${S.SLOT_NAMES[k]}? (Write sends it.)`)) await changing(k, () => m.deleteSlot(k, i));
      } else if (a === "backup") { const r = await m.backup(k); download(r.bytes, r.name); }
      else if (a === "restore") {
        const f = await pickFile(".fsmp,application/octet-stream");
        if (!f) return;
        const bytes = new Uint8Array(await f.arrayBuffer());
        const info = S.parseBackup(bytes, k).info, x = m.slots[k];
        if (x?.valid && !(await ctx.confirm(`Replace ${x.name || "the sample"} in ${S.SLOT_NAMES[k]} with ${info.name || "the file's sample"}?`))) return;
        await m.restore(k, bytes);
        await openSets();
      } else if (a === "rename") {
        const nm = globalThis.prompt?.(`New name for ${S.SLOT_NAMES[k]} (8 characters):`, m.slots[k].name);
        if (nm) await m.rename(k, nm);
        await openSets();
      } else if (a === "clear") {
        if (await ctx.confirm(`Clear ${S.SLOT_NAMES[k]} (${m.slots[k].name}) and all its chops? Back it up first if you want to keep it.`)) await m.clear(k);
      }
    } catch (e) {
      if (m.message !== e.message && !/kept here/.test(m.message)) m.say(e.message, !e.cancelled);
      ctx.toast?.(e.message);
    }
  };
  el.addEventListener("click", (e) => {
    const b = e.target.closest("button[data-a]");
    if (b && !b.disabled) act(b.dataset.a, Number(b.closest("[data-slot]")?.dataset.slot), Number(b.closest("[data-i]")?.dataset.i), b);
    const c = e.target.closest("button[data-c]");
    if (c && m.source) {
      const mode = c.dataset.c;
      if (mode === "one") { if (m.chop) m.chopStop(); }
      else if (!m.chop) { m.chopStart(); if (mode !== "auto") m.chopSet({ mode }); }
      else m.chopSet({ mode });
    }
    const cv = e.target.closest(".smp-strip");
    if (cv) { // a chop on the strip: played as the FM-1 plays it
      const k = Number(cv.closest("[data-slot]").dataset.slot), t = m.timeline(k), r = cv.getBoundingClientRect();
      const at = t && Math.floor((e.clientX - r.left) / r.width * t.n), i = t ? t.chops.findIndex((q) => at >= q.a && at < q.b) : -1;
      if (i >= 0) { const p = m.chopSound(k, i); play(p.pcm, p.hz); }
    }
  });
  ed.addEventListener("input", (e) => {
    const t = e.target.closest("[data-e]");
    if (t && m.source) {
      const k = t.dataset.e;
      if (k === "start" || k === "end") m.setEdit({ [k]: Number(t.value) });
      else if (k === "slot") { m.setEdit({ slot: Number(t.value) }); m.openSet(Number(t.value)).then(render, () => {}); }
      else if (k === "hz") m.setEdit({ hz: Number(t.value) });
      else if (k === "into") { m.setEdit({ into: t.value }); if (t.value === "replace" && m.chop) m.chopStop(); }
      else if (k === "normalize") m.setEdit({ normalize: t.checked });
    }
    const c = e.target.closest("[data-ch]");
    if (c && m.chop) {
      const v = Number(c.value);
      if (c.dataset.ch === "bpm" && !(v >= 30 && v <= 300)) return;
      if (c.dataset.ch === "count" && !(v >= 2 && v <= 64)) return;
      m.chopSet({ [c.dataset.ch]: v });
    }
  });
  ed.addEventListener("change", (e) => {
    const t = e.target.closest('[data-e="name"]');
    if (t && m.source) m.setEdit({ name: t.value });
  });
  /* the waveform: the trim handles; chopping, the cuts (click adds, drag moves, double-click removes) */
  let drag = null;
  const atX = (ev) => { const r = wave.getBoundingClientRect(); return Math.round(Math.max(0, Math.min(1, (ev.clientX - r.left) / r.width)) * m.source.length); };
  const cutNear = (ev) => {
    const i = C.nearestCut(m.chop.cuts, atX(ev)), r = wave.getBoundingClientRect();
    return i >= 0 && Math.abs(m.chop.cuts[i] - atX(ev)) / m.source.length * r.width <= 6 ? i : -1;
  };
  wave.addEventListener("pointerdown", (ev) => {
    if (!m.source) return;
    const at = atX(ev);
    wave.setPointerCapture(ev.pointerId);
    if (m.chop) {
      const i = cutNear(ev);
      if (i >= 0) drag = { cut: m.chop.cuts[i] };
      else if (at > m.edit.start && at < m.edit.end) { m.chopCut("add", at); drag = { cut: at }; }
      return;
    }
    drag = Math.abs(at - m.edit.start) <= Math.abs(at - m.edit.end) ? "start" : "end";
    m.setEdit({ [drag]: at });
  });
  wave.addEventListener("pointermove", (ev) => {
    if (!drag) return;
    if (typeof drag === "string") { m.setEdit({ [drag]: atX(ev) }); return; }
    const i = m.chop.cuts.indexOf(drag.cut), to = Math.max(m.edit.start + 1, Math.min(m.edit.end - 1, atX(ev)));
    if (i >= 0 && to !== drag.cut) { m.chopCut("move", i, to); drag.cut = m.chop.cuts.includes(to) ? to : drag.cut; }
  });
  wave.addEventListener("pointerup", () => { drag = null; });
  wave.addEventListener("dblclick", (ev) => { if (m.chop) { const i = cutNear(ev); if (i >= 0) m.chopCut("remove", i); } });
  m.on("render", render);
  m.on("progress", progress);
  m.on("loading", (on) => { $(".snd-load").hidden = !on; });
  render();
  return {
    model: m,
    show: () => { if (!m.slots[0] && !m.loading) m.refresh().then(openSets); },
    destroy: () => m.destroy(),
  };
}

export const tab = { id: "samples", title: "Samples", cap: CAP.LIVE, mount: mountSamples };
