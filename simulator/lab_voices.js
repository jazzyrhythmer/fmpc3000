// SPDX-License-Identifier: GPL-3.0-only
// Drum machine fork: 2026 DEADACTIVE
// FMPC-1: 2026 FMPC-1 contributors
// Piece 1, the voices: SAMPL on a chop of one of the demo's three sample slots (ids.slots: SAMPLE1 CHORDS, SAMPLE2 BASS,
// SAMPLE3 DRUMS, sim_demo.c), its four SOUND knobs (TUNE DECAY TONE DRIVE); one hit rendered by the firmware (lab_voice)
// drawn as its waveform (the window fits the hit's length) and its spectrum. Play loops the hit on the quarters; the
// pad hits it. The chips: each slot's chops, 1 .. n.
import { el, knob, chips, scope, hitPad } from './lab_ui.js?v=6bb09c7218';
import { tailLength, spectrum } from './lab_dsp.js?v=6bb09c7218';
import * as draw from './lab_draw.js?v=6bb09c7218';

const SETS = ['SAMPLE1', 'SAMPLE2', 'SAMPLE3'];

function groups(ids) {                               // [[title, [{ label, value }, ...]], ...]: a slot's chops
  return ids.slots.map((s, set) => [`${SETS[set]} ${s.name} (${s.chops})`,
    Array.from({ length: s.chops }, (_, c) => ({ label: String(c + 1), value: set * 16 + c }))]);
}

export default function voices(plate, { lab, ids, audition, screen }) {
  const { fs, models, P, DM } = ids, edit = models[DM.SAMPL].edit;
  const state = { sound: 2 * 16, e: edit.slice(0, 4).map(d => d.def) };   // SAMPLE3 (DRUMS), chop 1
  let player = null, buf = new Float32Array(0), view = 0, db = new Float32Array(1), queued = false;

  const apply = t => {                                // the state onto an instance: the analyser or the player
    t.call('sound', 0, state.sound >> 4, state.sound & 15);
    state.e.forEach((v, k) => t.call('param', 0, P.E0 + k, v));
  };
  const local = { call: (fn, ...a) => lab[fn](...a) };

  const render = () => {                              // one hit from silence, coalesced to a frame
    queued = false;
    lab.reset();
    apply(local);
    buf = lab.voice(Math.round(fs * 1.5), false);
    view = Math.min(buf.length, Math.max(fs / 8, tailLength(buf) * 1.1));
    db = spectrum(buf);
    waveScope.redraw();
    specScope.redraw();
    screen();
  };
  const queue = () => { if (!queued) { queued = true; requestAnimationFrame(render); } };

  const waveScope = scope('wave', (g, w, h) => {
    const pk = draw.peakDb(buf, view);                // drawn to its peak; the level in numbers
    draw.wave(g, w, h - 16, buf, view, { scale: 0.92 / 10 ** (pk / 20) });
    draw.timeAxis(g, w, h, view / fs, `peak ${pk < -0.05 ? '\u2212' : ''}${Math.abs(pk).toFixed(1)} dB`);
  });
  const specScope = scope('spec', (g, w, h) => draw.spectrum(g, w, h, db, fs));

  const families = el('div', 'families');
  const pickers = groups(ids).map(([name, list]) => {
    const fam = el('div', 'family');
    const c = chips(list, state.sound, setSound, name);
    fam.append(el('span', 'family-name', name), c.root);
    families.append(fam);
    return c;
  });
  const knobsRow = el('div', 'knobs');
  let knobs = [];
  function buildKnobs() {
    knobsRow.replaceChildren();
    knobs = edit.slice(0, 4).map((d, k) => {
      const kn = knob(d, v => {
        state.e[k] = v;
        player?.call('param', 0, P.E0 + k, v);
        queue();
      }, { value: state.e[k] });
      knobsRow.append(kn.root);
      return kn;
    });
  }
  function setSound(v) {
    state.sound = v;
    for (const c of pickers) c.pick(v);
    buildKnobs();
    if (player) apply(player);
    queue();
  }

  const pad = hitPad(audition);

  const scopes = el('div', 'scopes two');
  scopes.append(waveScope.canvas, specScope.canvas);
  const controls = el('div', 'controls-row'), hand = el('div', 'play-slot');
  hand.append(pad);
  controls.append(knobsRow, hand);
  plate.append(families, scopes, controls);
  buildKnobs();
  render();

  return {
    start(p, loop) {                                // Play: the hit on every quarter of a 16-step bar
      player = p;
      apply(p);
      for (let s = 0; s < 16; s++) p.call('step', 0, s, s % 4 === 0, s === 0);
      if (loop) p.call('play', true);
    },
    stop() { player = null; },
  };
}
