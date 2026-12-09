// SPDX-License-Identifier: GPL-3.0-only
// FMPC3000 landing page: the swing figure and the start-screen pause. No libraries, nothing fetched.
(() => {
  // THE SWING: two beats on the 96 PPQN grid, as on the MPC3000 and with the firmware's own arithmetic
  // (firmware/src/drum_core.c sw_ticks / sw_res): SWRES 1/16 is a 1/16 track on the 16th grid, 1/8 a 1/8 track on the
  // 8th grid; every 2nd note of the grid (the even 16th / 8th) moves. SWG 50..75 % is kept as v = (% - 50) x 5, and the
  // even note of a pair of `pair` ticks is delayed by (pair x v + 250) / 500 ticks (integer), never past the next one.
  const PPQN = 96, BEATS = matchMedia("(max-width: 700px)").matches ? 1 : 2, NMAX = BEATS * 4;
  const stepOf = (res) => (res === 16 ? 24 : 48);
  const delay = (pct, res) => Math.min(stepOf(res), Math.floor((2 * stepOf(res) * (pct - 50) * 5 + 250) / 500));
  const moved = (i) => i % 2 === 1;
  const svg = document.getElementById("swing-svg");
  if (svg) {
    const NS = "http://www.w3.org/2000/svg", VW = BEATS === 2 ? 760 : 400, X0 = 22, X1 = VW - 22, W = (X1 - X0) / (BEATS * PPQN);
    svg.setAttribute("viewBox", `0 0 ${VW} 192`);
    const x = (t) => X0 + t * W;
    const el = (name, attrs, text) => {
      const e = document.createElementNS(NS, name);
      for (const k in attrs) e.setAttribute(k, attrs[k]);
      if (text != null) e.textContent = text;
      svg.appendChild(e);
      return e;
    };
    const SQ = 16, YS = 26, YW = 164, YR0 = 76, YR1 = 104;
    const top = el("text", { x: X0 - SQ / 2, y: 16, fill: "#b9c4f0", "font-size": 10, "letter-spacing": 1 }, "");
    const straight = [];
    for (let i = 0; i < NMAX; i++)
      straight.push(el("rect", { y: YS, width: SQ, height: SQ, fill: "none", stroke: "#eeeee2", "stroke-width": 1.5, rx: 2 }));
    for (let t = 0; t <= BEATS * PPQN; t++) {            // the tick grid: every tick, the 16ths taller, the beats whole
      const beat = t % PPQN === 0, six = t % 24 === 0;
      el("line", { x1: x(t), x2: x(t), y1: beat ? YR0 - 10 : six ? YR0 : YR0 + 12, y2: beat ? YR1 + 10 : six ? YR1 : YR1 - 12,
        stroke: beat ? "#eeeee2" : six ? "#7f95e8" : "#33489a", "stroke-width": beat ? 1.5 : 1 });
      if (six) el("text", { x: x(t), y: YR1 + 24, fill: beat ? "#eeeee2" : "#9fb0ef", "font-size": 10, "text-anchor": "middle" }, String(t % PPQN));
      // (the 16th ticks stay drawn in 1/8 too: the 8th grid is every other one)
    }
    for (let b = 0; b < BEATS; b++)
      el("text", { x: x(b * PPQN) + 6, y: YR0 - 4, fill: "#eeeee2", "font-size": 9, "letter-spacing": 1 }, `BEAT ${b + 1}`);
    el("text", { x: X1 - 6, y: YR0 - 4, fill: "#9fb0ef", "font-size": 9, "text-anchor": "end", "letter-spacing": 1 }, BEATS === 2 ? "96 TICKS A BEAT" : "96 TICKS");
    const label = el("text", { x: X0 - SQ / 2, y: YW - 12, fill: "#ffd84a", "font-size": 10, "letter-spacing": 1 }, "");
    const ghosts = [], paths = [], steps = [];
    for (let i = 0; i < NMAX; i++) {
      ghosts.push(el("rect", { y: YW, width: SQ, height: SQ, fill: "none", stroke: "#5a6fc4", "stroke-width": 1, "stroke-dasharray": "2 2", rx: 2 }));
      paths.push(el("line", { y1: YW + SQ / 2, y2: YW + SQ / 2, stroke: "#ffd84a", "stroke-width": 2 }));
    }
    for (let i = 0; i < NMAX; i++) steps.push(el("rect", { y: YW, width: SQ, height: SQ, rx: 2, "stroke-width": 1.5 }));
    const pctIn = document.getElementById("swing-pct"), out = document.getElementById("swing-out");
    const readout = document.getElementById("swing-readout");
    let res = 16;
    const draw = () => {
      const pct = Number(pctIn.value), STEP = stepOf(res), N = BEATS * PPQN / STEP, d = delay(pct, res);
      out.textContent = `${pct} %`;
      top.textContent = `STRAIGHT ${res}THS`;
      label.textContent = `SWUNG · SWG ${pct} % · SWRES 1/${res}`;
      for (let i = 0; i < NMAX; i++) {
        straight[i].setAttribute("x", x(i * STEP) - SQ / 2);
        straight[i].setAttribute("visibility", i < N ? "visible" : "hidden");
        if (i >= N) {
          for (const e of [ghosts[i], paths[i], steps[i]]) e.setAttribute("visibility", "hidden");
          continue;
        }
        steps[i].setAttribute("visibility", "visible");
        const m = moved(i) && d > 0, t = i * STEP + (moved(i) ? d : 0);
        ghosts[i].setAttribute("x", x(i * STEP) - SQ / 2);
        ghosts[i].setAttribute("visibility", m ? "visible" : "hidden");
        paths[i].setAttribute("x1", x(i * STEP));
        paths[i].setAttribute("x2", x(t));
        paths[i].setAttribute("visibility", m ? "visible" : "hidden");
        const sq = m ? SQ - 6 : SQ;                      // a moved step on top, inset: where it meets the next, both show
        steps[i].setAttribute("x", x(t) - sq / 2);
        steps[i].setAttribute("y", YW + (SQ - sq) / 2);
        steps[i].setAttribute("width", sq);
        steps[i].setAttribute("height", sq);
        steps[i].setAttribute("fill", m ? "#ffd84a" : "#eeeee2");
        steps[i].setAttribute("stroke", m ? "#ffd84a" : "#eeeee2");
      }
      for (let i = 0; i < N; i++) if (moved(i)) svg.appendChild(steps[i]);
      const from = STEP, which = res === 16 ? "every 2nd 16th (the even 16ths)" : "every 2nd 8th (the off-beat 8th)";
      let text = `SWG ${pct} %, SWRES 1/${res}, on the 1/${res} grid: `;
      if (d === 0) text += `straight. Every step stays on its tick.`;
      else text += `${which} moves from tick ${from} to tick <b>${from + d}</b> of the beat (+${d} ticks); the 1st of each pair stays on the grid.`;
      readout.innerHTML = text;
    };
    pctIn.addEventListener("input", draw);
    for (const b of document.querySelectorAll("[data-res]"))
      b.addEventListener("click", () => {
        res = Number(b.dataset.res);
        document.querySelectorAll("[data-res]").forEach((o) => o.setAttribute("aria-pressed", String(o === b)));
        draw();
      });
    for (const b of document.querySelectorAll("[data-pct]"))
      b.addEventListener("click", () => { pctIn.value = b.dataset.pct; draw(); });
    draw();
  }

  // the start screen: paused for reduced motion (CSS), and on the button
  const toggle = document.getElementById("motion-toggle"), home = document.querySelector(".launch-home");
  if (toggle && home) {
    let paused = matchMedia("(prefers-reduced-motion: reduce)").matches;
    const apply = () => {
      home.classList.toggle("motion-paused", paused);
      home.classList.toggle("motion-playing", !paused);
      toggle.setAttribute("aria-pressed", String(paused));
      toggle.textContent = paused ? "PLAY" : "PAUSE";
    };
    toggle.addEventListener("click", () => { paused = !paused; apply(); });
    apply();
  }
})();
