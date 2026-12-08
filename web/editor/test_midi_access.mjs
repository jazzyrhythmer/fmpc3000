// SPDX-License-Identifier: GPL-3.0-only
// FMPC-1: 2026 FMPC-1 contributors
// midi_access.mjs against fake navigators (no node: modules, so jsc runs it too): the preflight (in-app UA, no Web MIDI,
// iOS, Firefox, denied / prompt / granted), the error mapping at Install / Connect (NotAllowedError + denied = blocked,
// + prompt = dismissed, SecurityError, NotSupportedError, others), the permission change followed, and the guidance.
// Run by test_editor.mjs, and by tests/install_test.py (jsc or node, when present).
import { midiBrowser, midiFailure, midiHelp, midiPermission, midiPreflight, midiWatch } from "./midi_access.mjs";

const CHROME = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/131.0.0.0 Safari/537.36";
/** a navigator: ua, the midi permission state (null: no Permissions API for midi), whether Web MIDI exists, and the
 * error requestMIDIAccess rejects with (null: it resolves) */
export function fakeNav({ ua = CHROME, state = "granted", midi = true, reject = null, touch = 0 } = {}) {
  const status = { state, listeners: [], addEventListener(t, f) { this.listeners.push(f); }, removeEventListener(t, f) { this.listeners = this.listeners.filter((x) => x !== f); },
    set(s) { this.state = s; this.listeners.forEach((f) => f()); } };
  const nav = { userAgent: ua, maxTouchPoints: touch, status, asked: [] };
  if (state !== null) nav.permissions = { query: async (d) => { nav.asked.push(d); if (d.name !== "midi") throw new TypeError("x"); return status; } };
  if (midi) nav.requestMIDIAccess = async () => { if (reject) throw Object.assign(new Error(reject), { name: reject }); return { inputs: new Map(), outputs: new Map() }; };
  return nav;
}

export async function runMidiTests(log = console.log) {
  let passed = 0, failed = 0;
  const ok = (c, what) => { if (c) passed++; else { failed++; log(`FAIL midi: ${what}`); } };

  /* the preflight */
  ok(midiBrowser(fakeNav()).kind === "ok", "Chrome: no browser guidance");
  for (const [ua, name] of [[`${CHROME} Claude/1.2.3`, "Claude"], [`${CHROME} Electron/33.0.0`, "app"], ["Mozilla/5.0 (iPhone) [FBAN/FBIOS;FBAV/400.0]", "Facebook"],
    [`${CHROME} Instagram 300.0`, "Instagram"], [`${CHROME} Line/13.0.0`, "LINE"], [`${CHROME} KAKAOTALK 10.0`, "KakaoTalk"],
    [`${CHROME} NAVER(inapp; search; 1000; 11.0.0)`, "NAVER"], ["Mozilla/5.0 (Linux; Android 14; Pixel 8; wv) AppleWebKit/537.36 Chrome/131.0 Mobile Safari/537.36", "Android"]]) {
    const b = midiBrowser(fakeNav({ ua }));
    ok(b.kind === "inapp" && b.name.includes(name), `in-app browser: ${name} (${b.kind} ${b.name})`);
  }
  const safari = midiBrowser(fakeNav({ ua: "Mozilla/5.0 (Macintosh; Intel Mac OS X 14_0) AppleWebKit/605.1.15 (KHTML, like Gecko) Version/17.0 Safari/605.1.15", midi: false }));
  ok(safari.kind === "nomidi" && safari.name === "Safari", "Safari: no Web MIDI");
  ok(midiBrowser(fakeNav({ ua: "Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) CriOS/131.0 Mobile Safari/604.1" })).name === "iOS", "iOS (even Chrome there): no Web MIDI");
  ok(midiBrowser(fakeNav({ ua: "Mozilla/5.0 (Macintosh; Intel Mac OS X 10.15; rv:133.0) Gecko/20100101 Firefox/133.0" })).kind === "firefox", "Firefox: its own kind");
  ok(midiPreflight({ kind: "firefox" }, "prompt") === "firefox" && midiPreflight({ kind: "firefox" }, "prompt", { firefoxOk: true }) === "prompt",
    "Firefox: guidance in the installer, the editor goes on");
  ok(midiPreflight({ kind: "inapp" }, "denied") === "inapp", "in-app and denied: the in-app guidance leads");

  const pre = async (nav) => midiPreflight(midiBrowser(nav), await midiPermission(nav));
  ok(await pre(fakeNav({ state: "denied" })) === "blocked", "denied on load: the blocked guidance");
  ok(await pre(fakeNav({ state: "prompt" })) === "prompt", "prompt on load: the browser will ask");
  ok(await pre(fakeNav({ state: "granted" })) === "granted", "granted on load: ready");
  ok(await pre(fakeNav({ state: null })) === "", "no Permissions API for midi: nothing said");
  const nq = fakeNav();
  await midiPermission(nq);
  ok(nq.asked.length === 1 && nq.asked[0].name === "midi" && nq.asked[0].sysex === true, "the query asks for midi with SysEx");
  const thrower = { userAgent: CHROME, requestMIDIAccess() {}, permissions: { query: async () => { throw new TypeError("midi"); } } };
  ok(await midiPermission(thrower) === "unknown", "a query that throws: unknown");

  /* the permission followed */
  const w = fakeNav({ state: "denied" }), seen = [];
  const stop = await midiWatch((s) => seen.push(s), w);
  w.status.set("granted");
  stop();
  w.status.set("prompt");
  ok(seen.join() === "denied,granted", `a change of the site setting is followed, until stopped (${seen})`);

  /* the error mapping */
  const fail = async (o) => { const nav = fakeNav(o); try { await nav.requestMIDIAccess({ sysex: true }); return "resolved"; } catch (e) { return midiFailure(e, nav); } };
  ok(await fail({ state: "denied", reject: "NotAllowedError" }) === "blocked", "NotAllowedError + denied: blocked");
  ok(await fail({ state: "prompt", reject: "NotAllowedError" }) === "dismissed", "NotAllowedError + prompt: the question dismissed");
  ok(await fail({ state: null, reject: "NotAllowedError" }) === "denied", "NotAllowedError, state unknown: the old 'denied'");
  ok(await fail({ reject: "SecurityError" }) === "insecure", "SecurityError: open the page directly");
  ok(await fail({ reject: "NotSupportedError" }) === "nomidi", "NotSupportedError: the browser guidance");
  ok(await fail({ reject: "AbortError" }) === "midierr" && await fail({ reject: "InvalidStateError" }) === "midierr", "AbortError / InvalidStateError: generic");
  ok(await midiFailure(new Error("x"), { userAgent: CHROME }) === "nomidi", "no API: the browser guidance");
  ok(await fail({ state: "granted" }) === "resolved", "granted: requestMIDIAccess goes on unchanged");

  /* the guidance */
  const url = "https://jazzyrhythmer.github.io/fmpc3000/webapp/installer/";
  const b = midiHelp("blocked", { url });
  ok(b.tone === "warn" && /site-settings icon/.test(b.html) && /Site settings/.test(b.html) && /MIDI devices/.test(b.html) && /control and reprogram/.test(b.html)
    && /Reload/.test(b.html) && /jazzyrhythmer\.github\.io/.test(b.html) && /Rhythmer and Jazzy/.test(b.html)
    && /class="midi-copy" data-url="https:/.test(b.html) && />Copy page link</.test(b.html), "blocked: the four steps, the shared origin and Copy page link");
  ok(/Press Connect again and choose <b>Allow<\/b>/.test(midiHelp("dismissed", { action: "Connect" }).html), "dismissed: press the button again and choose Allow");
  const ia = midiHelp("inapp", { url, browser: { name: "the Claude app's browser" }, state: "denied" });
  ok(/Chrome or Edge on a computer/.test(ia.html) && ia.html.includes(`<code>${url}</code>`) && /class="midi-copy" data-url="https:/.test(ia.html)
    && /Claude app/.test(ia.html) && /reports MIDI as blocked/.test(ia.html), "in-app: Chrome or Edge, the URL and Copy page link");
  ok(/directly/.test(midiHelp("insecure", { url }).html) && /AbortError/.test(midiHelp("midierr", { error: "AbortError" }).html), "insecure, generic: their texts");
  ok(midiHelp("prompt").html.includes("choose <b>Allow</b>") && midiHelp("granted").tone === "ok" && midiHelp("") === null, "prompt, granted; nothing for none");
  ok(!/<script|"><img/.test(midiHelp("inapp", { url: '"><img src=x onerror=1>' }).html), "the URL is escaped");
  return { passed, failed };
}
