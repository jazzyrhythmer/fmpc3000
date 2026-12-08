# SPDX-License-Identifier: GPL-3.0-only
"""The site's look on its other pages: the installer (web/index_pkg.html), the editor (web/editor.html, via
web/make_site.py) and the manual (tools/build_manual.py). One source for each part:

  the top bar     the landing page's own <header class="jr-site-header"> (web/site/index.html), its links pointed
                  back at the landing page, the current section marked, the mark inlined (no files fetched)
  the footer      the landing page's own <footer>, the same way
  the styles      web/site/platform-navigation.css (the top bar, as on every Jazzy Rhythmer site) + web/brand.css
                  (the landing page's tokens and components: type, buttons, cards, notices, steps, screens, footer)

A page holds the markers <!--BRAND:CSS-->, <!--BRAND:HEADER--> and <!--BRAND:FOOTER--> once each; apply() fills
them in, so the built page stays one self-contained file (no <link>, no <img>, no fonts: Arial and the system
monospace, as on the landing page).
"""
import re
from pathlib import Path

HERE = Path(__file__).resolve().parent
SITE = HERE / "site"
MARKS = ("<!--BRAND:CSS-->", "<!--BRAND:HEADER-->", "<!--BRAND:FOOTER-->")


def mark_svg(size=24, cls="jr-mark"):
    """the FMPC3000 mark (web/site/fmpc3000-mark.svg) inline, decorative"""
    svg = (SITE / "fmpc3000-mark.svg").read_text(encoding="utf-8").strip()
    svg = svg.replace(' xmlns="http://www.w3.org/2000/svg"', "")  # (inline in HTML it needs none; the editor's test allows no bare URL)
    return svg.replace("<svg ", f'<svg class="{cls}" width="{size}" height="{size}" aria-hidden="true" focusable="false" ', 1)


def _rebase(block, root):
    """the landing page's links from a page `root` below it: relative ones get root in front, the rest stay"""
    def fix(m):
        url = m.group(1)
        if re.match(r"[a-z]+:|//", url):
            return m.group(0)
        return f'href="{root}{url}"'
    block = re.sub(r'href="([^"]*)"', fix, block)
    return re.sub(r'<img [^>]*src="(?:[^"]*/)?fmpc3000-mark\.svg"[^>]*>', lambda _: mark_svg(), block)


def _landing_block(tag, start):
    page = (SITE / "index.html").read_text(encoding="utf-8")
    i = page.find(start)
    j = page.find(f"</{tag}>", i)
    if i < 0 or j < 0:
        raise SystemExit(f"web/site/index.html: no {start}...</{tag}>; update web/brand.py")
    return page[i:j + len(tag) + 3]


def header(root, current):
    """the landing page's top bar for a page `root` below it, `current` (a data-section) marked"""
    h = _rebase(_landing_block("header", '<header class="jr-site-header'), root)
    h = re.sub(r'(<a data-section="[^"]+" href="[^"]*")\s+aria-current="page"', r"\1", h)
    h, n = re.subn(rf'(<a data-section="{current}" href="[^"]*")', r'\1 aria-current="page"', h)
    if n != 1:
        raise SystemExit(f"web/site/index.html: no section {current!r} in the top bar")
    return h


def footer(root):
    """the landing page's footer for a page `root` below it"""
    return _rebase(_landing_block("footer", "<footer>"), root)


def css():
    """the styles, for a <style> element"""
    return ((SITE / "platform-navigation.css").read_text(encoding="utf-8") + "\n"
            + (HERE / "brand.css").read_text(encoding="utf-8"))


def apply(html, root, current, where="page"):
    """html with its three markers filled in"""
    for m in MARKS:
        if html.count(m) != 1:
            raise SystemExit(f"{where} must contain {m} once; update web/brand.py")
    return (html.replace(MARKS[0], f"<style>\n{css()}\n</style>")
            .replace(MARKS[1], header(root, current))
            .replace(MARKS[2], footer(root)))
