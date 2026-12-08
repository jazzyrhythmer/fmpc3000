// SPDX-License-Identifier: GPL-3.0-only
// FMPC-1: 2026 FMPC-1 contributors
// Web MIDI (with SysEx) before and after the browser's question, shared by the installer (web/index_pkg.html, inlined
// by web/make_site.py) and the editor (app.mjs). Why: a refusal has several causes that need different steps, and the
// old pages said "not allowed" for all of them:
// - an in-app / embedded browser (the Claude app's pane, Electron, Facebook, Instagram, LINE, KakaoTalk, NAVER, an
//   Android WebView...) never grants MIDI;
// - Safari, iOS (every browser there) and some others have no Web MIDI at all;
// - Chrome / Edge with MIDI blocked for the origin: jazzyrhythmer.github.io is shared by the FMPC3000, Rhythmer and
//   Jazzy pages, so a Block given on any of them blocks this one too;
// - the question dismissed (Chrome stops asking for a while after a few dismissals);
// - a frame or a page not served over https (SecurityError).
// Pure functions of a navigator-like object (the tests pass a fake one), plus midiHelpHtml (a string) and
// midiWireCopy (the page's "Copy page link" button). Nothing runs at import time.

/** user-agent tokens of in-app / embedded browsers that never grant Web MIDI */
export const MIDI_INAPP = [
  [/\bClaude\//, "the Claude app's browser"], [/\bElectron\//, "an app's built-in browser"],
  [/FBAN|FBAV|FB_IAB|FBIOS/, "Facebook's browser"], [/Instagram/, "Instagram's browser"], [/\bLine\//, "LINE's browser"],
  [/KAKAOTALK/i, "KakaoTalk's browser"], [/NAVER\(inapp|\bNAVER\//, "NAVER's browser"], [/DaumApps/, "Daum's browser"],
  [/MicroMessenger/, "WeChat's browser"], [/Snapchat/, "Snapchat's browser"], [/Pinterest/, "Pinterest's browser"],
  [/musical_ly|BytedanceWebview|TikTok/, "TikTok's browser"], [/LinkedInApp/, "LinkedIn's browser"],
  [/\bTwitter|TwitterAndroid/, "X's browser"], [/; wv\)/, "an Android app's built-in browser"],
];

/** what the browser itself says, before any question: { kind, name }
 * kind: "inapp" (an embedded browser: guidance first, Install / Connect still allowed), "nomidi" (no Web MIDI API),
 * "firefox" (Web MIDI behind a site add-on), "ok" */
export function midiBrowser(nav = globalThis.navigator) {
  const ua = String(nav?.userAgent || "");
  for (const [re, name] of MIDI_INAPP) if (re.test(ua)) return { kind: "inapp", name };
  const ios = /\b(iPad|iPhone|iPod)\b/.test(ua) || (/Macintosh/.test(ua) && (nav?.maxTouchPoints || 0) > 1);
  if (!nav || typeof nav.requestMIDIAccess !== "function" || ios)
    return { kind: "nomidi", name: ios ? "iOS" : /Safari\//.test(ua) && !/Chrom(e|ium)\//.test(ua) ? "Safari" : /Firefox\//.test(ua) ? "Firefox" : "this browser" };
  if (/Firefox\//.test(ua)) return { kind: "firefox", name: "Firefox" };
  return { kind: "ok", name: "" };
}

/** the browser's MIDI-with-SysEx permission: "granted", "prompt", "denied" or "unknown" (no Permissions API for midi) */
export async function midiPermission(nav = globalThis.navigator) {
  try {
    const st = await midiStatus(nav);
    return st && ["granted", "prompt", "denied"].includes(st.state) ? st.state : "unknown";
  } catch { return "unknown"; }
}
async function midiStatus(nav) {
  if (!nav?.permissions || typeof nav.permissions.query !== "function") return null;
  return nav.permissions.query({ name: "midi", sysex: true });
}

/** cb(state) now and on every change of the permission (PermissionStatus change: the page follows the site setting
 * without a reload where the browser reports it); returns a function that stops listening */
export async function midiWatch(cb, nav = globalThis.navigator) {
  let st = null;
  try { st = await midiStatus(nav); } catch { st = null; }
  if (!st || !["granted", "prompt", "denied"].includes(st.state)) { cb("unknown"); return () => {}; }
  const on = () => cb(st.state);
  if (typeof st.addEventListener === "function") st.addEventListener("change", on);
  else st.onchange = on;
  cb(st.state);
  return () => { if (typeof st.removeEventListener === "function") st.removeEventListener("change", on); else st.onchange = null; };
}

/** the code for a requestMIDIAccess rejection, by the error's name and the permission state after it:
 * "blocked" (NotAllowedError, denied), "dismissed" (NotAllowedError, still prompt), "denied" (NotAllowedError, state
 * unknown: the old wording), "insecure" (SecurityError), "nomidi" (NotSupportedError / no API), "midierr" (others) */
export async function midiFailure(e, nav = globalThis.navigator) {
  const name = (e && e.name) || "";
  if (!nav || typeof nav.requestMIDIAccess !== "function" || name === "NotSupportedError") return "nomidi";
  if (name === "SecurityError") return "insecure";
  if (name === "NotAllowedError") {
    const st = await midiPermission(nav);
    return st === "denied" ? "blocked" : st === "prompt" ? "dismissed" : st === "granted" ? "midierr" : "denied";
  }
  return "midierr";
}

/** the preflight's code before the user acts: "inapp", "nomidi", "firefox" (installer only: firefoxOk false),
 * "blocked", "prompt", "granted" or "" (nothing known) */
export function midiPreflight(browser, state, { firefoxOk = false } = {}) {
  if (browser.kind === "inapp") return "inapp";
  if (browser.kind === "nomidi") return "nomidi";
  if (browser.kind === "firefox" && !firefoxOk) return "firefox";
  return state === "denied" ? "blocked" : state === "prompt" ? "prompt" : state === "granted" ? "granted" : "";
}

const escH = (s) => String(s ?? "").replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" })[c]);
const ORIGIN = "jazzyrhythmer.github.io";
export const MIDI_STEPS = [
  "Click the site-settings icon left of the address.",
  "Open “Site settings”.",
  "Set “MIDI devices” (with SysEx: “control and reprogram”) to Allow.",
  "Reload this page.",
];
/** the guidance for a code as HTML (no user input in it but the page's own URL, escaped): { tone, html } or null.
 * opts: action ("Install" / "Connect"), url (this page), browser (midiBrowser), state (midiPermission), error (name) */
export function midiHelp(code, { action = "Install", url = "", browser = { name: "" }, state = "", error = "" } = {}) {
  const link = `<p class="midi-link"><code>${escH(url)}</code> <button type="button" class="midi-copy" data-url="${escH(url)}">Copy page link</button></p>`;
  const steps = `<ol class="midi-steps">${MIDI_STEPS.map((s) => `<li>${escH(s)}</li>`).join("")}</ol>
    <p class="midi-fine">The setting belongs to ${ORIGIN} and is shared with the Rhythmer and Jazzy pages: a Block given on any of them blocks this page too.</p>`;
  const t = {
    granted: ["ok", "MIDI is allowed", `<p>Ready: this browser allows MIDI devices for this site.</p>`],
    prompt: ["info", "Your browser will ask", `<p>Your browser will ask to allow MIDI devices: choose <b>Allow</b>.</p>`],
    blocked: ["warn", "MIDI is blocked for this site", `<p>Chrome or Edge is set to block MIDI devices here. To allow them:</p>${steps}${url ? link : ""}`],
    dismissed: ["warn", "MIDI was not allowed", `<p>The browser's question was closed without Allow. Press ${escH(action)} again and choose <b>Allow</b>.
      If the browser does not ask any more, allow MIDI by hand:</p>${steps}`],
    denied: ["warn", "MIDI was not allowed", `<p>If the browser asked, press ${escH(action)} again and choose <b>Allow</b>. If it did not ask, MIDI is blocked for this site:</p>${steps}`],
    insecure: ["warn", "Open this page directly", `<p>MIDI cannot be used here: the page is inside another page, or not served over https. Open it directly in Chrome or Edge:</p>${link}`],
    inapp: ["warn", "Open this page in Chrome or Edge", `<p>This looks like ${escH(browser.name || "an in-app browser")}, which never allows MIDI devices${
      state === "denied" ? " (it reports MIDI as blocked)" : ""}. Open this page in Chrome or Edge on a computer.</p>${link}`],
    nomidi: ["warn", "Open this page in Chrome or Edge", `<p>${escH(browser.name && browser.name !== "this browser" ? browser.name : "This browser")} has no Web MIDI.
      Open this page in Chrome or Edge on a computer.</p>${link}`],
    firefox: ["warn", "Open this page in Chrome or Edge", `<p>The installer runs in Chrome or Edge. Open this page in Chrome or Edge on a computer.</p>${link}`],
    midierr: ["warn", "MIDI could not start", `<p>The browser could not open MIDI${error ? ` (${escH(error)})` : ""}. Replug the USB cable, close other apps that use MIDI and press ${escH(action)} again.</p>`],
  }[code];
  if (!t) return null;
  return { tone: t[0], html: `<p class="midi-title">${escH(t[1])}</p>${t[2]}` };
}

/** the "Copy page link" buttons inside root: the clipboard, or the link selected for a manual copy */
export function midiWireCopy(root, nav = globalThis.navigator) {
  root.addEventListener("click", async (e) => {
    const b = e.target.closest?.("button.midi-copy");
    if (!b) return;
    try { await nav.clipboard.writeText(b.dataset.url); b.textContent = "Link copied"; }
    catch {
      const c = b.parentElement?.querySelector("code");
      const r = c && globalThis.document?.createRange?.();
      if (r) { r.selectNodeContents(c); const sel = globalThis.getSelection(); sel.removeAllRanges(); sel.addRange(r); }
      b.textContent = "Select and copy the link";
    }
  });
}
