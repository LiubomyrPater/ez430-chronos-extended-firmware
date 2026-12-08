#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 LiubomyrPater
"""Build the user manual: docs/manual/manual.<lang>.html ->
docs/manual/chronos-manual.<lang>.pdf, for every language there (uk, en).

The source is HTML with one extra tag, drawn here as an SVG picture of the
watch's LCD:

    <lcd l1="1230" l2="03-12" on="col1 bell" blink="heart" />

    l1     line 1, 4 characters (left to right)
    l2     line 2, 5 characters, or 6 when the first is the half digit
           on the left (it shows only "1")
    on     symbols that are on (names in SYMBOLS below)
    blink  symbols or digits that blink: symbol names, l1d3..l1d0,
           l2d5..l2d0 (digits counted from the right, as in the firmware)
    note   small text under the picture

<lcdmap /> draws the whole LCD with numbered callouts.

<arcs on="arc1 arc2" blink="" note="..." /> draws only the radio arcs
(arc1 the smallest), for frames of their animation.

The characters are drawn with the 7-segment font of the firmware
(lcd_font in drivers/display.c), so the pictures show what the watch
shows (lower case letters are blank there).

Chromium (or Google Chrome) prints the HTML to PDF:

    python3 tools/manual.py            # all languages
    python3 tools/manual.py en         # one language
    python3 tools/manual.py --html     # only build/manual/manual.<lang>.html
"""

import glob
import html
import math
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MANUAL_DIR = os.path.join(ROOT, "docs", "manual")
OUT_DIR = os.path.join(ROOT, "build", "manual")

# colours: LCD glass, unlit segment, lit, blinking
BG = "#cfd8c8"
GHOST = "#bcc6b4"
ON = "#1b211f"
BLINK = "#d35400"
SKEW = 0.105                    # italic digits (tan 6 degrees)


# --------------------------------------------------------------- font

def read_font():
    """lcd_font of drivers/display.c: {char: set of segments 'A'..'G'}"""
    src = open(os.path.join(ROOT, "drivers", "display.c")).read()
    start = int(re.search(r"#define LCD_FONT_START_CHAR (0x[0-9a-fA-F]+)",
                          src).group(1), 16)
    body = re.search(r"static const uint8_t lcd_font\[\] = \{(.*?)\};",
                     src, re.S).group(1)
    font = {}
    lines = [l for l in body.split("\n") if "Displays" in l]
    for i, line in enumerate(lines):
        code = line.split("//")[0]
        font[chr(start + i)] = set(re.findall(r"SEG_([A-G])", code))
    font["-"] = {"G"}           # not in the table, display_char() adds it
    font[" "] = set()
    return font


FONT = read_font()


# ----------------------------------------------------------- geometry

def hseg(x1, x2, y, t):
    return [(x1, y), (x1 + t / 2, y - t / 2), (x2 - t / 2, y - t / 2),
            (x2, y), (x2 - t / 2, y + t / 2), (x1 + t / 2, y + t / 2)]


def vseg(x, y1, y2, t):
    return [(x, y1), (x + t / 2, y1 + t / 2), (x + t / 2, y2 - t / 2),
            (x, y2), (x - t / 2, y2 - t / 2), (x - t / 2, y1 + t / 2)]


def digit_segments(w, h, t, g=1.2):
    return {
        "A": hseg(t / 2 + g, w - t / 2 - g, t / 2, t),
        "G": hseg(t / 2 + g, w - t / 2 - g, h / 2, t),
        "D": hseg(t / 2 + g, w - t / 2 - g, h - t / 2, t),
        "F": vseg(t / 2, t / 2 + g, h / 2 - g, t),
        "B": vseg(w - t / 2, t / 2 + g, h / 2 - g, t),
        "E": vseg(t / 2, h / 2 + g, h - t / 2 - g, t),
        "C": vseg(w - t / 2, h / 2 + g, h - t / 2 - g, t),
    }


def skew(points, x0, y0, base):
    """place at (x0, y0), slanted around the baseline y0 + base"""
    return [(x0 + x + SKEW * (base - y), y0 + y) for x, y in points]


def poly(points, fill):
    p = " ".join("%.1f,%.1f" % xy for xy in points)
    return '<polygon points="%s" fill="%s"/>' % (p, fill)


# line 1: big digits, line 2: smaller ones; (x, y, w, h, t)
L1 = {3: (50, 14, 34, 62, 7), 2: (90, 14, 34, 62, 7),
      1: (146, 14, 34, 62, 7), 0: (192, 14, 34, 62, 7)}
L2 = {4: (30, 136, 30, 54, 6), 3: (74, 136, 30, 54, 6),
      2: (110, 136, 30, 54, 6), 1: (154, 136, 30, 54, 6),
      0: (190, 136, 30, 54, 6)}
L2_HALF = (4, 136, 26, 54, 6)   # only the right part ("1")

W, H = 290, 228

SYMBOLS = ["am", "pm", "up", "down", "pct", "total", "avg", "max", "batt",
           "ft", "k", "m", "i", "ps", "ph", "deg", "kcal", "km", "mi",
           "heart", "stopwatch", "record", "bell", "arc1", "arc2", "arc3",
           "col1", "dp1", "dp0", "l2col1", "l2col0", "l2dp"]


class Lcd:
    def __init__(self, on=(), blink=(), ghost=True):
        self.on = set(on)
        self.blink = set(blink)
        self.ghost = ghost
        self.out = []

    def colour(self, name, lit):
        if not lit:
            return GHOST if self.ghost else None
        return BLINK if name in self.blink else ON

    def sym(self, name):
        return self.colour(name, name in self.on)

    # --- elements
    def digit(self, cell, ch, name):
        x, y, w, h, t = cell
        segs = digit_segments(w, h, t)
        lit = FONT.get(ch, set())
        for s, pts in segs.items():
            c = self.colour(name, s in lit)
            if c:
                self.out.append(poly(skew(pts, x, y, h), c))

    def half_digit(self, ch):
        x, y, w, h, t = L2_HALF
        segs = digit_segments(w, h, t)
        lit = ch in "1L"
        for s in "BC":
            c = self.colour("l2d5", lit)
            if c:
                self.out.append(poly(skew(segs[s], x, y, h), c))

    def dot(self, name, x, y, r=3.2):
        c = self.sym(name)
        if c:
            self.out.append('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="%s"/>'
                            % (x, y, r, c))

    def text(self, name, x, y, s, size, weight="bold", anchor="start"):
        c = self.sym(name)
        if c:
            self.out.append(
                '<text x="%.1f" y="%.1f" font-family="DejaVu Sans, sans-serif" '
                'font-size="%s" font-weight="%s" fill="%s" text-anchor="%s">%s'
                '</text>' % (x, y, size, weight, c, anchor, html.escape(s)))

    def path(self, name, d, stroke=None, width=0):
        c = self.sym(name)
        if not c:
            return
        if stroke:
            self.out.append('<path d="%s" fill="none" stroke="%s" '
                            'stroke-width="%s" stroke-linecap="round"/>'
                            % (d, c, width))
        else:
            self.out.append('<path d="%s" fill="%s"/>' % (d, c))

    # --- the whole LCD
    def draw(self, l1, l2):
        self.out.append('<rect x="0.5" y="0.5" width="%d" height="%d" rx="16" '
                        'fill="%s" stroke="#55605a" stroke-width="1"/>'
                        % (W - 1, H - 1, BG))
        # left of line 1: AM/PM, arrows
        am = "am" in self.on
        self.text("pm" if not am else "am", 10, 26, "AM" if am else "PM", 11)
        self.path("up", "M 22 36 L 31 51 L 13 51 Z")
        self.path("down", "M 13 58 L 31 58 L 22 73 Z")
        # line 1
        l1 = (l1 + "    ")[:4]
        for i, ch in enumerate(l1):
            pos = 3 - i
            self.digit(L1[pos], ch, "l1d%d" % pos)
        self.dot("col1", 137 + SKEW * 40, 34)
        self.dot("col1", 137 + SKEW * 16, 58)
        self.dot("dp1", 135, 73)
        self.dot("dp0", 186, 73)
        self.path("deg", "M 236 14 a 4 4 0 1 0 0.1 0", self.sym("deg"), 2)
        # units right of line 1
        self.text("pct", 246, 30, "%", 17)
        self.text("ft", 248, 45, "ft", 12)
        self.text("k", 246, 61, "k", 12)
        self.text("m", 254, 61, "m", 12)
        self.text("i", 266, 61, "i", 12)
        self.text("ps", 244, 77, "/s", 11)
        self.text("ph", 262, 77, "/h", 11)
        # icon row
        self.path("heart", "M 34 104 c -6 -9 -18 -2 -11 8 l 11 11 l 11 -11 "
                  "c 7 -10 -5 -17 -11 -8 Z")
        c = self.sym("stopwatch")
        if c:
            self.out.append('<circle cx="80" cy="113" r="10" fill="none" '
                            'stroke="%s" stroke-width="3"/>' % c)
            self.out.append('<path d="M 80 113 L 80 106 M 80 113 L 85 116 '
                            'M 77 100 L 83 100" stroke="%s" stroke-width="2.4" '
                            'stroke-linecap="round"/>' % c)
        c = self.sym("record")
        if c:
            self.out.append('<circle cx="122" cy="112" r="11" fill="none" '
                            'stroke="%s" stroke-width="2.6"/>' % c)
            self.out.append('<text x="122" y="117.5" font-family="DejaVu Sans, '
                            'sans-serif" font-size="15" font-weight="bold" '
                            'fill="%s" text-anchor="middle">R</text>' % c)
        self.path("bell", "M 165 99 c -8 0 -10 7 -10 13 l -4 7 l 28 0 l -4 -7 "
                  "c 0 -6 -2 -13 -10 -13 Z M 162 121 a 3 3 0 0 0 6 0 Z")
        # the dot of the arcs is part of the first arc
        self.dot("arc1", 197, 112, 2.6)
        for n, r in ((1, 7), (2, 12.5), (3, 18)):
            a = math.radians(48)
            x1, y1 = 197 + r * math.cos(a), 112 - r * math.sin(a)
            x2, y2 = 197 + r * math.cos(a), 112 + r * math.sin(a)
            self.path("arc%d" % n, "M %.1f %.1f A %s %s 0 0 1 %.1f %.1f"
                      % (x1, y1, r, r, x2, y2), self.sym("arc%d" % n), 3)
        # line 2: 6 characters with the half digit, else 5
        if len(l2) >= 6:
            self.half_digit(l2[0])
            l2 = l2[1:]
        else:
            self.half_digit(" ")
        l2 = (l2 + "     ")[:5]
        for i, ch in enumerate(l2):
            pos = 4 - i
            self.digit(L2[pos], ch, "l2d%d" % pos)
        self.dot("l2col1", 69 + SKEW * 36, 152, 2.8)
        self.dot("l2col1", 69 + SKEW * 14, 173, 2.8)
        self.dot("l2col0", 149 + SKEW * 36, 152, 2.8)
        self.dot("l2col0", 149 + SKEW * 14, 173, 2.8)
        self.dot("l2dp", 147, 187, 2.8)
        # units right of line 2
        self.text("kcal", 230, 151, "kcal", 12)
        self.text("km", 232, 168, "km", 12)
        self.text("mi", 232, 185, "mi", 12)
        # bottom row
        self.text("total", 22, 214, "TOTAL", 12)
        self.text("avg", 78, 214, "AVG", 12)
        self.text("max", 112, 214, "MAX", 12)
        c = self.sym("batt")
        if c:
            self.out.append('<rect x="156" y="203" width="28" height="12" '
                            'rx="1.5" fill="%s"/><rect x="184" y="206" width="3" '
                            'height="6" fill="%s"/>' % (c, c))
        return self.out


def arcs_svg(on=(), blink=(), width=60):
    """only the radio arcs of the LCD (the rest is outside the view)"""
    body = Lcd(on, blink).draw("", "")
    return ('<svg class="arcs" xmlns="http://www.w3.org/2000/svg" '
            'viewBox="186 90 36 41" width="%d">'
            '<rect x="186" y="90" width="36" height="41" rx="5" fill="%s"/>'
            '%s</svg>' % (width, BG, "".join(body[1:])))


def lcd_svg(l1="", l2="", on=(), blink=(), width=230, callouts=None):
    lcd = Lcd(on, blink)
    body = lcd.draw(l1, l2)
    extra = []
    vb_w = W
    if callouts:
        for n, (x, y) in callouts.items():
            extra.append('<circle cx="%s" cy="%s" r="8" fill="#c0392b"/>'
                         '<text x="%s" y="%s" font-family="DejaVu Sans, '
                         'sans-serif" font-size="10" font-weight="bold" '
                         'fill="white" text-anchor="middle">%s</text>'
                         % (x, y, x, y + 3.6, n))
    return ('<svg class="lcd" xmlns="http://www.w3.org/2000/svg" '
            'viewBox="-12 -12 %d %d" width="%d">%s%s</svg>'
            % (vb_w + 24, H + 24, width, "".join(body), "".join(extra)))


# callouts of the map: number -> position (legend in manual.html)
MAP_CALLOUTS = {
    1: (4, 4), 2: (4, 46), 3: (70, 2), 4: (140, 2), 5: (236, 2),
    6: (282, 30), 7: (282, 61), 8: (34, 94), 9: (80, 94), 10: (122, 94),
    11: (165, 92), 12: (222, 96), 13: (2, 150), 14: (150, 200),
    15: (282, 168), 16: (22, 224), 17: (196, 214),
}


def lcd_map():
    return lcd_svg("8888", "188888", on=SYMBOLS, width=430,
                   callouts=MAP_CALLOUTS)


# ----------------------------------------------------------- template

def attrs(s):
    return {k: html.unescape(v) for k, v in re.findall(r'(\w+)="([^"]*)"', s)}


def render_tag(m):
    a = attrs(m.group(1))
    svg = lcd_svg(a.get("l1", ""), a.get("l2", ""),
                  a.get("on", "").split(), a.get("blink", "").split(),
                  int(a.get("width", "200")))
    for name in a.get("on", "").split() + a.get("blink", "").split():
        if name not in SYMBOLS and not re.match(r"l[12]d\d$", name):
            raise SystemExit("unknown LCD symbol: %s" % name)
    note = a.get("note")
    cap = '<figcaption>%s</figcaption>' % note if note else ""
    return '<figure class="screen">%s%s</figure>' % (svg, cap)


def render_arcs(m):
    a = attrs(m.group(1))
    names = a.get("on", "").split() + a.get("blink", "").split()
    for name in names:
        if name not in ("arc1", "arc2", "arc3"):
            raise SystemExit("unknown arc: %s" % name)
    note = a.get("note")
    cap = '<figcaption>%s</figcaption>' % note if note else ""
    return '<figure class="arcfig">%s%s</figure>' % (
        arcs_svg(a.get("on", "").split(), a.get("blink", "").split()), cap)


def build_html(lang):
    src = open(os.path.join(MANUAL_DIR, "manual.%s.html" % lang),
               encoding="utf-8").read()
    src = re.sub(r"<lcdmap\s*/>", lcd_map(), src)
    src = re.sub(r"<arcs\s+([^>]*?)/>", render_arcs, src)
    src = re.sub(r"<lcd\s+([^>]*?)/>", render_tag, src)
    os.makedirs(OUT_DIR, exist_ok=True)
    out = os.path.join(OUT_DIR, "manual.%s.html" % lang)
    open(out, "w", encoding="utf-8").write(src)
    return out


def browser():
    for b in ("chromium", "google-chrome-stable", "google-chrome"):
        p = shutil.which(b)
        if p:
            return p
    raise SystemExit("Chromium or Google Chrome is needed for the PDF")


def languages():
    return sorted(re.match(r"manual\.(\w+)\.html$", os.path.basename(f))
                  .group(1) for f in glob.glob(os.path.join(MANUAL_DIR,
                                                            "manual.*.html")))


def main():
    langs = [a for a in sys.argv[1:] if not a.startswith("-")] or languages()
    for lang in langs:
        out = build_html(lang)
        print("HTML:", os.path.relpath(out, ROOT))
        if "--html" in sys.argv:
            continue
        pdf = os.path.join(MANUAL_DIR, "chronos-manual.%s.pdf" % lang)
        subprocess.run([browser(), "--headless", "--disable-gpu",
                        "--no-pdf-header-footer", "--print-to-pdf=" + pdf,
                        "file://" + out], check=True,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        print("PDF: ", os.path.relpath(pdf, ROOT))


if __name__ == "__main__":
    main()
