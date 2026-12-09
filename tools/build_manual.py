#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
# Drum machine fork: 2026 DEADACTIVE
"""Build the FMPC3000 manual: docs/manual/*.md -> docs/manual/index.html (one self-contained page).

  tools/build_manual.py [OUT.html]

Each docs/manual/NN-slug.md is a section: its `# Title` line, then `##` subsections. The page shows one section
at a time (#slug, #slug/sub), has the site's top bar and footer (web/brand.py), a contents column, previous / next links
and a search over every paragraph, table row and heading (all in the page: no server). Markdown subset: # ## ### headings, paragraphs, - lists, 1. lists, > notes,
| tables |, ``` code ```, **bold**, *italic*, `code`, [text](url), [[KEY]] for a key / knob chip, and
!video[caption](../assets/video/NAME.mp4) on a line of its own: a film from the site (its poster NAME-poster.jpg), and
![alt](img/NN-name.png) on a line of its own: a screen (docs/manual/img, made by tests/run_drum_tests.sh from
tests/manual_test.c), embedded in the page as a data URI with its alt text as the caption.
"""
import base64
import html
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "docs" / "manual"
sys.path.insert(0, str(ROOT / "web"))
import brand  # noqa: E402  (the site's top bar, footer and styles: web/brand.py)


def slugify(s):
    return re.sub(r"[^a-z0-9]+", "-", s.lower()).strip("-") or "x"


def inline(s):
    s = html.escape(s, quote=False)
    s = re.sub(r"`([^`]+)`", lambda m: "<code>" + m.group(1) + "</code>", s)
    s = re.sub(r"&lt;(https?://[^\s&]+)&gt;", r'<a href="\1" target="_blank" rel="noopener">\1</a>', s)
    s = re.sub(r"\[\[([^\]]+)\]\]", r'<kbd>\1</kbd>', s)
    s = re.sub(r"\*\*([^*]+)\*\*", r"<b>\1</b>", s)
    s = re.sub(r"(?<![*\w])\*([^*\s][^*]*)\*(?!\w)", r"<i>\1</i>", s)
    s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)",
               lambda m: f'<a href="{m.group(2)}"' + (' target="_blank" rel="noopener"' if m.group(2).startswith("http") else "")
               + f">{m.group(1)}</a>", s)
    return s


def plain(s):
    s = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", s)
    return re.sub(r"[`*]|\[\[|\]\]", "", s)


def render(md):
    """markdown subset -> (html, [(subsection id, title)], [search records])"""
    lines = md.split("\n")
    out, subs, recs = [], [], []
    i, cur = 0, {"id": "", "title": ""}

    def rec(text):
        text = plain(text).strip()
        if text:
            recs.append({"s": cur["id"], "t": text})

    while i < len(lines):
        ln = lines[i]
        if not ln.strip():
            i += 1
        elif ln.startswith("```"):
            j = i + 1
            while j < len(lines) and not lines[j].startswith("```"):
                j += 1
            code = "\n".join(lines[i + 1:j])
            out.append(f"<pre>{html.escape(code)}</pre>")
            rec(code.replace("\n", " "))
            i = j + 1
        elif re.match(r"#{2,3} ", ln):
            lvl = len(ln.split()[0])
            title = ln[lvl + 1:].strip()
            sid = slugify(title)
            if lvl == 2:
                cur = {"id": sid, "title": title}
                subs.append((sid, title))
            out.append(f'<h{lvl} id="{{sec}}/{sid}">{inline(title)}</h{lvl}>' if lvl == 2
                       else f'<h3 id="{{sec}}/{cur["id"]}-{sid}">{inline(title)}</h3>')
            rec(title)
            i += 1
        elif ln.startswith("|"):
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append([c.strip() for c in lines[i].strip().strip("|").split("|")])
                i += 1
            head, body = rows[0], [r for r in rows[2:]]
            t = "<div class=tw><table><thead><tr>" + "".join(f"<th>{inline(c)}</th>" for c in head) + "</tr></thead><tbody>"
            for r in body:
                t += "<tr>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>"
                rec(" · ".join(r))
            out.append(t + "</tbody></table></div>")
        elif re.match(r"(- |\d+\. )", ln):
            ordered = ln[0].isdigit()
            items = []
            while i < len(lines) and re.match(r"(- |\d+\. |  +\S)", lines[i]):
                if re.match(r"(- |\d+\. )", lines[i]):
                    items.append(re.sub(r"^(- |\d+\. )", "", lines[i]))
                else:
                    items[-1] += " " + lines[i].strip()
                i += 1
            tag = "ol" if ordered else "ul"
            out.append(f"<{tag}>" + "".join(f"<li>{inline(x)}</li>" for x in items) + f"</{tag}>")
            for x in items:
                rec(x)
        elif re.match(r"!video\[[^\]]*\]\([^)]+\.mp4\)\s*$", ln):
            m = re.match(r"!video\[([^\]]*)\]\(([^)]+)\.mp4\)", ln)
            cap, src = html.escape(m.group(1)), html.escape(m.group(2))
            out.append(f'<figure class="jr-video"><video controls preload="none" playsinline width="1920" height="1080" '
                       f'poster="{src}-poster.jpg"><source src="{src}.mp4" type="video/mp4"><a href="{src}.mp4">{cap}</a>'
                       f"</video><figcaption>{cap}</figcaption></figure>")
            rec(m.group(1))
            i += 1
        elif re.match(r"!\[[^\]]*\]\([^)]+\)\s*$", ln):
            m = re.match(r"!\[([^\]]*)\]\(([^)]+)\)", ln)
            img = SRC / m.group(2)
            if not img.is_file():
                raise SystemExit(f"missing image {img} (run tests/run_drum_tests.sh)")
            uri = "data:image/png;base64," + base64.b64encode(img.read_bytes()).decode()
            alt = html.escape(m.group(1))
            out.append(f'<figure class="jr-screen"><img src="{uri}" alt="{alt}" width="240" height="240">'
                       f"<figcaption>{alt}</figcaption></figure>")
            i += 1
        elif ln.startswith(">"):
            buf = []
            while i < len(lines) and lines[i].startswith(">"):
                buf.append(lines[i][1:].strip())
                i += 1
            p = " ".join(buf)
            out.append(f'<p class="note">{inline(p)}</p>')
            rec(p)
        else:
            buf = []
            while i < len(lines) and lines[i].strip() and not re.match(r"(#|\||```|- |\d+\. |>|!\[|!video\[)", lines[i]):
                buf.append(lines[i].strip())
                i += 1
            p = " ".join(buf)
            out.append(f"<p>{inline(p)}</p>")
            rec(p)
    return "\n".join(out), subs, recs


TEMPLATE = r"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>FMPC3000 Manual</title>
<meta name="description" content="The complete manual for FMPC3000, sample-chop firmware for the M-VAVE FM-1.">
<!--BRAND:CSS-->
<style>
/* the manual on the landing page's look (web/brand.css): its top bar and footer, a contents column, a reading measure */
html { scroll-padding-top:84px; }
body { display:flex; flex-direction:column; }
body > footer, body > .jr-credits { width:100%; }
.jr-site-header { position:relative; }
.mbar { position:sticky; top:0; z-index:40; background:var(--jr-bg); border-bottom:1px solid var(--jr-rule); }
.mbar-in { max-width:1420px; margin:0 auto; padding:10px 5%; display:flex; gap:18px; align-items:center; min-height:61px; }
.mbar .crumb { font:10px/1.4 var(--jr-mono); letter-spacing:1.3px; text-transform:uppercase; color:var(--jr-muted); white-space:nowrap; text-decoration:none; }
.mbar .crumb b { color:var(--jr-paper); font-weight:400; }
.mbar .crumb:hover b { text-decoration:underline; text-underline-offset:4px; }
#q { flex:1; min-width:0; max-width:520px; margin-left:auto; background:transparent; border:1px solid var(--jr-line); color:var(--jr-paper); font:13px/1.2 var(--jr-mono); padding:10px 12px; min-height:40px; border-radius:0; }
#q:focus-visible { outline:2px solid #fff; outline-offset:2px; border-color:var(--jr-paper); }
#q::placeholder { color:var(--jr-dim); }
#menu { display:none; }
.layout { display:grid; grid-template-columns:250px minmax(0,1fr); gap:64px; width:100%; max-width:1420px; margin:0 auto; padding:0 5%; flex:1; }
nav#side { position:sticky; top:61px; align-self:start; max-height:calc(100vh - 61px); overflow:auto; padding:36px 8px 48px 0; }
nav#side a { display:block; text-decoration:none; color:var(--jr-muted); font-size:13px; line-height:1.4; padding:5px 0 5px 14px; border-left:1px solid var(--jr-rule); }
nav#side a.sec { font:10px/1.4 var(--jr-mono); letter-spacing:1.1px; text-transform:uppercase; color:var(--jr-text); padding-top:9px; padding-bottom:9px; }
nav#side a.sec::before { content:attr(data-n); color:var(--jr-dim); margin-right:10px; }
nav#side a.sub { display:none; padding-left:38px; }
nav#side a.sub.show { display:block; }
nav#side a:hover { color:var(--jr-paper); border-left-color:var(--jr-paper); }
nav#side a.on { color:var(--jr-paper); border-left:3px solid var(--fm-yellow); padding-left:12px; }
main { padding:44px 0 96px; min-width:0; counter-reset:sub; }
main:focus { outline:none; }
main h1 { font:900 clamp(40px,6vw,88px)/.95 var(--jr-sans); letter-spacing:-.045em; color:var(--jr-paper); margin:0 0 30px; max-width:14ch; padding-right:.05em; }
main h2 { counter-increment:sub; font:500 clamp(24px,2.6vw,34px)/1.15 var(--jr-sans); letter-spacing:-1px; color:var(--jr-paper); margin:68px 0 18px; padding-top:22px; border-top:1px solid var(--jr-rule); max-width:30ch; }
main h2::before { content:counter(sub, decimal-leading-zero) " /"; display:block; font:10px/1.4 var(--jr-mono); letter-spacing:1.4px; color:var(--jr-dim); margin-bottom:14px; }
main h3 { font:10px/1.4 var(--jr-mono); letter-spacing:1.4px; text-transform:uppercase; color:var(--jr-text); margin:38px 0 14px; display:flex; gap:10px; align-items:center; }
main h3::before { content:""; width:5px; height:5px; background:var(--fm-yellow); flex-shrink:0; }
main p, main li { color:var(--jr-body); font-size:16px; line-height:1.75; }
main p { margin:0 0 16px; max-width:68ch; }
main ul, main ol { padding-left:22px; max-width:68ch; margin:0 0 18px; }
main li { margin:6px 0; }
main li::marker { color:var(--jr-dim); }
main b { color:var(--jr-paper); font-weight:700; }
main i { color:var(--jr-paper); }
main a { color:var(--jr-paper); text-underline-offset:4px; text-decoration-color:var(--jr-edge); }
main a:hover { text-decoration-color:currentColor; }
main kbd { vertical-align:1px; margin:0 1px; }
pre { background:#141412; border:1px solid var(--jr-soft); color:#eeeee2; padding:16px 18px; overflow:auto; font:13px/1.65 var(--jr-mono); max-width:80ch; margin:0 0 20px; }
main figure.jr-screen { margin:24px 0 32px; }
main figure.jr-video { margin:24px 0 32px; } main figure.jr-video video { display:block; width:100%; max-width:960px; height:auto; aspect-ratio:16/9; background:#0c0d0d; border:1px solid #343636; }
.note { border:1px solid var(--jr-line); border-left:3px solid var(--fm-yellow); background:var(--jr-panel); padding:14px 18px !important; }
.tw { overflow-x:auto; margin:20px 0 30px; border-top:1px solid var(--jr-line); }
table { border-collapse:collapse; min-width:100%; }
th { text-align:left; font:9px/1.4 var(--jr-mono); letter-spacing:1px; text-transform:uppercase; color:var(--jr-dim); font-weight:400; padding:12px 20px 10px 0; border-bottom:1px solid var(--jr-line); white-space:nowrap; }
td { vertical-align:top; padding:10px 20px 10px 0; border-bottom:1px solid var(--jr-soft); color:var(--jr-body); font-size:14px; line-height:1.6; }
td:first-child { color:var(--jr-paper); }
td:first-child b { white-space:nowrap; }
.lead { font-size:18px !important; color:var(--jr-text) !important; }
.pager { display:grid; grid-template-columns:1fr 1fr; gap:16px; margin-top:96px; padding-top:24px; border-top:1px solid var(--jr-rule); }
.pager a { display:block; text-decoration:none; border:1px solid var(--jr-line); padding:16px 18px; color:var(--jr-paper); font-size:18px; letter-spacing:-.3px; }
.pager a:last-child { text-align:right; }
.pager a:hover { background:var(--jr-paper); color:var(--jr-ink); border-color:var(--jr-paper); }
.pager small { display:block; font:9px/1.4 var(--jr-mono); letter-spacing:1.2px; text-transform:uppercase; color:var(--jr-dim); margin-bottom:6px; }
.pager a:hover small { color:#4a4a44; }
.hits { display:grid; border-top:1px solid var(--jr-rule); max-width:80ch; }
.hit { display:block; text-decoration:none !important; color:var(--jr-body) !important; padding:16px 0; border-bottom:1px solid var(--jr-rule); font-size:15px; line-height:1.6; }
.hit:hover { color:var(--jr-paper) !important; }
.hit small { display:block; font:9px/1.4 var(--jr-mono); letter-spacing:1.2px; text-transform:uppercase; color:var(--jr-dim); margin-bottom:6px; }
mark { background:var(--fm-yellow); color:var(--jr-ink); padding:0 2px; }
.empty { color:var(--jr-muted) !important; }
.cover .grid { display:grid; grid-template-columns:repeat(auto-fill,minmax(250px,1fr)); margin-top:44px; border-top:1px solid var(--jr-line); border-left:1px solid var(--jr-line); }
.cover .grid a { display:block; text-decoration:none; border-right:1px solid var(--jr-line); border-bottom:1px solid var(--jr-line); padding:20px; min-height:150px; }
.cover .grid a:hover { background:var(--jr-paper); }
.cover .grid i { font:9px/1 var(--jr-mono); letter-spacing:1px; color:var(--jr-dim); font-style:normal; }
.cover .grid b { display:block; font:500 20px/1.25 var(--jr-sans); color:var(--jr-paper); letter-spacing:-.4px; margin:12px 0 8px; }
.cover .grid small { display:block; font-size:13px; line-height:1.6; color:var(--jr-muted); }
.cover .grid a:hover b, .cover .grid a:hover small, .cover .grid a:hover i { color:var(--jr-ink); }
@media (max-width:900px) {
  .layout { display:block; }
  .mbar-in { gap:10px; }
  .mbar .crumb { display:none; }
  #menu { display:inline-flex; }
  #q { margin-left:0; }
  nav#side { display:none; position:fixed; inset:61px 0 0 0; max-height:none; z-index:35; background:var(--jr-bg); padding:20px 5% 48px; border-top:1px solid var(--jr-rule); }
  body.open nav#side { display:block; }
  body.open { overflow:hidden; }
  main { padding:30px 0 64px; }
  main p, main li { font-size:15px; }
  .pager { grid-template-columns:1fr; }
  .pager a:last-child { text-align:left; }
}
@media print { .mbar, nav#side, .pager { display:none !important; } .layout { display:block; } main *, .jr-credits * { color:#000 !important; background:none !important; } }
</style>
</head>
<body>
<a class="jr-skip" href="#main">Skip to the manual</a>
<!--BRAND:HEADER-->
<div class="mbar"><div class="mbar-in">
  <button class="btn small" id="menu" aria-label="Contents" aria-expanded="false" aria-controls="side">Contents</button>
  <a class="crumb" href="#">FMPC3000 / <b>Manual</b></a>
  <input id="q" type="search" placeholder="Search the manual ( / )" autocomplete="off" aria-label="Search the manual">
</div></div>
<div class="layout">
  <nav id="side" aria-label="Sections"></nav>
  <main id="main" tabindex="-1"></main>
</div>
<div class="jr-credits">
  <p>FMPC3000 is a fork of Hortator by DEADACTIVE, built on Felucca by Leo Kuroshita (@kurogedelic), <a href="https://hugelton.com" target="_blank" rel="noopener">Hügelton Instruments</a>. GPL-3.0, no warranty. <a href="https://github.com/DeadActive/hortator" target="_blank" rel="noopener">Hortator source</a>.</p>
  <p>Drum algorithms (Plaits, stmlib), GRIDS and the compressor (Streams): Emilie Gillet, <a href="https://github.com/pichenettes/eurorack" target="_blank" rel="noopener">Mutable Instruments</a>. SKIN and RESON: <a href="https://github.com/electro-smith/DaisySP" target="_blank" rel="noopener">DaisySP</a>. Samples: Versilian Studios VSCO-2 CE and VCSL (CC0 1.0). The device screens' font: Terminus (Dimitar Toshkov Zhekov, SIL OFL 1.1). Machinedrum is a trademark of Elektron; M-VAVE and FM-1 are trademarks of their owners; FMPC3000 is not affiliated with either.</p>
</div>
<!--BRAND:FOOTER-->
<script>
const SECTIONS = /*SECTIONS*/;
const INDEX = /*INDEX*/;
const VERSION = /*VERSION*/;
const $ = s => document.querySelector(s);
const main = $('#main'), side = $('#side'), q = $('#q');
const esc = s => s.replace(/[&<>"]/g, c => ({'&':'&amp;','<':'&lt;','>':'&gt;','"':'&quot;'}[c]));
const secById = Object.fromEntries(SECTIONS.map(s => [s.id, s]));

function buildNav() {
  side.innerHTML = SECTIONS.map((s, i) =>
    `<a class="sec" href="#${s.id}" data-id="${s.id}" data-n="${String(i + 1).padStart(2, '0')}">${esc(s.title)}</a>` +
    s.subs.map(([id, t]) => `<a class="sub" href="#${s.id}/${id}" data-id="${s.id}">${esc(t)}</a>`).join('')).join('');
}
function mark(text, terms) {
  let h = esc(text);
  for (const t of terms) h = h.replace(new RegExp('(' + t.replace(/[.*+?^${}()|[\]\\]/g, '\\$&') + ')(?![^<]*>)', 'ig'), '<mark>$1</mark>');
  return h;
}
function search(query) {
  const terms = query.toLowerCase().split(/\s+/).filter(t => t.length > 0);
  if (!terms.length) return [];
  const hits = [];
  for (const r of INDEX) {
    const low = r.t.toLowerCase();
    if (!terms.every(t => low.includes(t))) continue;
    const head = r.h ? 3 : 0, first = Math.min(...terms.map(t => low.indexOf(t)));
    hits.push({ r, score: head + (first < 40 ? 1 : 0) - low.length / 4000 });
  }
  hits.sort((a, b) => b.score - a.score);
  return { terms, hits: hits.slice(0, 60), total: hits.length };
}
function showSearch(query) {
  const res = search(query);
  if (!res.hits || !res.hits.length) { main.innerHTML = `<h1>Search</h1><p class="empty">Nothing found for “${esc(query)}”.</p>`; return; }
  main.innerHTML = `<h1>Search</h1><p class="empty">${res.total} match${res.total === 1 ? '' : 'es'} for “${esc(query)}”` +
    (res.total > 60 ? ' (the first 60)' : '') + `</p><div class="hits">` + res.hits.map(({ r }) => {
      const s = secById[r.sec], i = Math.max(0, r.t.toLowerCase().indexOf(res.terms[0]) - 60);
      const snip = (i ? '…' : '') + r.t.slice(i, i + 260) + (r.t.length > i + 260 ? '…' : '');
      return `<a class="hit" href="#${r.sec}${r.s ? '/' + r.s : ''}" data-q="${esc(query)}"><small>${esc(s.title)}${r.s ? ' › ' + esc(r.subt) : ''}</small>${mark(snip, res.terms)}</a>`;
    }).join('') + `</div>`;
  side.querySelectorAll('a.on').forEach(a => a.classList.remove('on'));
}
function cover() {
  main.innerHTML = `<div class="cover"><h1>FMPC3000 manual</h1>
    <p class="lead">Everything the sample-chop firmware for the M-VAVE FM-1 does, section by section. Version ${esc(VERSION)}.</p>
    <p>New here? Start with <a href="#quick-start">Quick start</a>. Looking for one thing? Type in the search box, or press <kbd>/</kbd>.</p>
    <div class="grid">${SECTIONS.map((s, i) => `<a href="#${s.id}"><i>${String(i + 1).padStart(2, '0')}</i><b>${esc(s.title)}</b><small>${esc(s.blurb)}</small></a>`).join('')}</div></div>`;
  side.querySelectorAll('a.on').forEach(a => a.classList.remove('on'));
  document.title = 'FMPC3000 Manual';
}
function showSection(id, sub, hl) {
  const s = secById[id];
  if (!s) return cover();
  const i = SECTIONS.indexOf(s), p = SECTIONS[i - 1], n = SECTIONS[i + 1];
  main.innerHTML = s.html.replaceAll('{sec}', s.id) +
    `<div class="pager">${p ? `<a href="#${p.id}"><small>Previous</small>← ${esc(p.title)}</a>` : '<span></span>'}` +
    `${n ? `<a href="#${n.id}"><small>Next</small>${esc(n.title)} →</a>` : '<span></span>'}</div>`;
  side.querySelectorAll('a.sec').forEach(a => { a.classList.toggle('on', a.dataset.id === id); if (a.dataset.id === id) a.setAttribute('aria-current', 'page'); else a.removeAttribute('aria-current'); });
  side.querySelectorAll('a.sub').forEach(a => a.classList.toggle('show', a.dataset.id === id));
  document.title = s.title + ' · FMPC3000 Manual';
  const target = sub && document.getElementById(id + '/' + sub);
  if (target) target.scrollIntoView(); else window.scrollTo(0, 0);
  if (hl) { // highlight the searched words in the section
    const terms = hl.toLowerCase().split(/\s+/).filter(Boolean);
    const w = document.createTreeWalker(main, NodeFilter.SHOW_TEXT);
    const nodes = []; while (w.nextNode()) nodes.push(w.currentNode);
    for (const node of nodes) {
      if (!terms.some(t => node.nodeValue.toLowerCase().includes(t))) continue;
      const span = document.createElement('span'); span.innerHTML = mark(node.nodeValue, terms); node.replaceWith(span);
    }
  }
}
function setOpen(on) {
  document.body.classList.toggle('open', on);
  $('#menu').setAttribute('aria-expanded', String(on));
  if (on) window.scrollTo(0, $('.mbar').offsetTop); // the contents open under the search bar
}
function route() {
  setOpen(false);
  const h = decodeURIComponent(location.hash.slice(1));
  if (!h) return cover();
  const [id, sub] = h.split('/');
  showSection(id, sub, q.value.trim() && h === lastHit ? q.value.trim() : '');
}
let lastHit = '';
main.addEventListener('click', e => {
  const a = e.target.closest('a.hit'); if (a) lastHit = decodeURIComponent(a.getAttribute('href').slice(1));
});
let timer;
q.addEventListener('input', () => {
  clearTimeout(timer);
  timer = setTimeout(() => { const v = q.value.trim(); if (v) showSearch(v); else route(); }, 120);
});
q.addEventListener('keydown', e => { if (e.key === 'Escape') { q.value = ''; q.blur(); route(); } });
document.addEventListener('keydown', e => {
  if (e.key === '/' && document.activeElement !== q && !e.metaKey && !e.ctrlKey) { e.preventDefault(); q.focus(); q.select(); }
});
$('#menu').addEventListener('click', () => setOpen(!document.body.classList.contains('open')));
document.addEventListener('keydown', e => { if (e.key === 'Escape' && document.body.classList.contains('open')) { setOpen(false); $('#menu').focus(); } });
window.addEventListener('hashchange', route);
buildNav(); route();
</script>
</body>
</html>
"""


def build(out):
    files = sorted(SRC.glob("[0-9][0-9]-*.md"))
    if not files:
        raise SystemExit(f"no sections in {SRC}")
    sections, index = [], []
    for f in files:
        text = f.read_text(encoding="utf-8")
        m = re.match(r"# (.+)\n+(?:<!--blurb: (.+?)-->\n+)?", text)
        if not m:
            raise SystemExit(f"{f.name}: must start with '# Title' (and optionally <!--blurb: ...-->)")
        title, blurb = m.group(1).strip(), (m.group(2) or "").strip()
        sid = f.stem[3:]
        body, subs, recs = render(text[m.end():])
        titles = dict(subs)
        sections.append({"id": sid, "title": title, "blurb": blurb, "subs": subs,
                         "html": f'<h1 id="{sid}">{inline(title)}</h1>\n' + body})
        index.append({"sec": sid, "s": "", "subt": "", "h": 1, "t": title})
        for r in recs:
            index.append({"sec": sid, "s": r["s"], "subt": titles.get(r["s"], ""), "h": 0, "t": r["t"]})
    version = (ROOT / "VERSION.txt").read_text().strip()
    safe = lambda o: json.dumps(o, ensure_ascii=False).replace("</", "<\\/")      # nothing can close the <script>
    page = (brand.apply(TEMPLATE, "../", "manual", "the manual's template").replace("/*SECTIONS*/", safe(sections))
            .replace("/*INDEX*/", safe(index))
            .replace("/*VERSION*/", json.dumps(version)))
    Path(out).write_text(page, encoding="utf-8")
    words = sum(len(r["t"].split()) for r in index)
    print(f"manual: {out}: {len(sections)} sections, {len(index)} entries, ~{words} words, {len(page)} B")


if __name__ == "__main__":
    build(sys.argv[1] if len(sys.argv) > 1 else SRC / "index.html")
