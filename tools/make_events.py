#!/usr/bin/env python3
# encoding: utf-8
#
# This file is part of openchronos-ng.
#
# openchronos-ng is free software: you can redistribute it and/or modify it
# under the terms of the GNU General Public License as published by the Free
# Software Foundation, either version 3 of the License, or (at your option)
# any later version.
#
# Builds events_table.h for modules/event.c from the events file named in
# config.h (CONFIG_MOD_EVENT_FILE, default events.txt) and the melodies in
# melodies/*.rtttl. The header is only rewritten when it changes.
#
# Usage: make_events.py OUTPUT

import os
import re
import sys
import zlib

MAX_EVENTS = 64
TEXT_LEN = 5
# characters of the LCD font (drivers/display.c), lower case is shown upper
TEXT_CHARS = set("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ -=?_^")

# buzzer (drivers/buzzer.c): pitch 1..12 = A, A#, B, C, ... G#, octave 0..3
# shifts the table up; octave 0 starts at A3 (220 Hz), so the range is
# A3 .. G#7. The piezo is loud above ~2 kHz: melodies are moved up by whole
# octaves as far as they fit.
NOTE_NAMES = ["c", "c#", "d", "d#", "e", "f", "f#", "g", "g#", "a", "a#", "b"]
LOWEST = 9 + 12 * 3         # A3 as semitones from C0
HIGHEST = LOWEST + 4 * 12 - 1
GAP_MS = 25                 # silence after each note, repeated notes stay apart
MAX_MS = 1000               # 10 bit duration field, longer notes are split


def config_value(key, default):
    try:
        with open("config.h") as f:
            for line in f:
                m = re.match(r"\s*#\s*define\s+%s\s+(.*?)\s*$" % key, line)
                if m and m.group(1):
                    return m.group(1).strip('"')
    except OSError:
        pass
    return default


def parse_rtttl(path):
    text = " ".join(l.strip() for l in open(path)
                    if l.strip() and not l.lstrip().startswith("#"))
    name, defaults, body = [p.strip() for p in text.split(":", 2)]
    d = {"d": 4, "o": 6, "b": 63}
    for kv in defaults.split(","):
        k, v = kv.split("=")
        d[k.strip()] = int(v)
    whole = 60000 * 4 / d["b"]
    notes = []
    for tok in body.replace(" ", "").split(","):
        m = re.fullmatch(r"(\d*)\.?([a-gp]#?)(\.?)(\d?)(\.?)", tok.lower())
        if not m:
            raise ValueError("%s: bad note '%s'" % (path, tok))
        dur = whole / int(m.group(1) or d["d"])
        if "." in tok:
            dur *= 1.5
        if m.group(2) == "p":
            notes.append((None, dur))
        else:
            octave = int(m.group(4) or d["o"])
            notes.append((NOTE_NAMES.index(m.group(2)) + 12 * octave, dur))
    return name, notes


def encode_melody(notes):
    pitches = [n for n, _ in notes if n is not None]
    shift = 0
    while max(pitches) + shift + 12 <= HIGHEST:
        shift += 12
    while min(pitches) + shift < LOWEST:
        shift += 12
    if max(pitches) + shift > HIGHEST:
        raise ValueError("melody range too wide for the buzzer")
    words = []
    for n, dur in notes:
        dur = int(round(dur))
        if n is None:
            tone_ms, gap = dur, 0
            code = 0
        else:
            s = n + shift - LOWEST          # semitones above A3
            code = ((s // 12) << 4) | (s % 12 + 1)
            tone_ms, gap = dur - GAP_MS, GAP_MS
        while tone_ms > MAX_MS:
            words.append((MAX_MS << 6) | code)
            tone_ms -= MAX_MS
        words.append((tone_ms << 6) | code)
        if gap:
            words.append(gap << 6)
    words.append(0x000F)
    return words


def parse_events(path, melodies):
    events = []
    for no, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.split("#", 1)[0].strip()
        if not line:
            continue
        m = re.fullmatch(r"(\d{1,2})\.(\d{1,2})(?:\.(\d{4}))?\s+(\d{1,2}):(\d{2})"
                         r"\s+(\S.{0,%d}?)(?:\s+([a-z0-9_]+))?" % (TEXT_LEN - 1),
                         line)
        where = "%s:%d" % (path, no)
        if not m:
            raise ValueError("%s: expected 'DD.MM[.YYYY] HH:MM TEXT [MELODY]'"
                             % where)
        day, mon, hh, mm = (int(m.group(i)) for i in (1, 2, 4, 5))
        year = int(m.group(3) or 0)
        mdays = [31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
        if not (1 <= mon <= 12 and 1 <= day <= mdays[mon - 1]):
            raise ValueError("%s: no such date" % where)
        if year and (mon == 2 and day == 29 and year % 4):
            raise ValueError("%s: %d is no leap year" % (where, year))
        if year and not 2012 <= year <= 2099:
            raise ValueError("%s: year out of range" % where)
        if hh > 23 or mm > 59:
            raise ValueError("%s: no such time" % where)
        text = m.group(6).upper()
        bad = [c for c in text if c not in TEXT_CHARS]
        if bad:
            raise ValueError("%s: the LCD cannot show '%s'" % (where, "".join(bad)))
        melody = 0
        name = m.group(7)
        if name:
            if name in melodies:
                melody = melodies.index(name) + 1
            else:
                print("make_events: %s: no melody '%s', using the alarm beep"
                      % (where, name))
        events.append((mon, day, hh, mm, year, text, melody))
    if len(events) > MAX_EVENTS:
        raise ValueError("%s: more than %d events" % (path, MAX_EVENTS))
    seen = set()
    for e in events:
        if e[:5] in seen:
            print("make_events: warning: two events at %02d.%02d %02d:%02d"
                  % (e[1], e[0], e[2], e[3]))
        seen.add(e[:5])
    return sorted(events)


def main():
    out = sys.argv[1]
    path = config_value("CONFIG_MOD_EVENT_FILE", "events.txt")

    names, codes = [], []
    for f in sorted(os.listdir("melodies")):
        if f.endswith(".rtttl"):
            name, notes = parse_rtttl(os.path.join("melodies", f))
            names.append(f[:-6])
            codes.append(encode_melody(notes))

    if os.path.exists(path):
        events = parse_events(path, names)
    else:
        print("make_events: %s not found, no events (see events.example.txt)"
              % path)
        events = []

    lines = ["/* This file is autogenerated by tools/make_events.py from %s"
             % path,
             "   and the melodies in melodies/, do not edit! */", ""]
    for name, words in zip(names, codes):
        lines.append("static const note melody_%s[] = {" % name)
        for i in range(0, len(words), 8):
            lines.append("    " + ", ".join("0x%04x" % w for w in words[i:i + 8])
                         + ",")
        lines.append("};")
        lines.append("")
    lines.append("/* 0: the alarm beep */")
    lines.append("static const note *const event_melodies[] = {")
    lines.append("    0,")
    for name in names:
        lines.append("    melody_%s," % name)
    lines.append("};")
    lines.append("")
    lines.append("#define EVENT_COUNT %d" % len(events))
    table = "".join("%r" % (e,) for e in events)
    lines.append("#define EVENT_TABLE_ID 0x%04x" % (zlib.crc32(table.encode()) & 0xffff))
    lines.append("")
    lines.append("/* sorted by month, day, time; year 0: every year */")
    lines.append("static const struct event event_table[%d] = {" % max(len(events), 1))
    for mon, day, hh, mm, year, text, melody in events:
        lines.append('    {%2d, %2d, %4d, %2d, %2d, "%s", %d},'
                     % (day, mon, year, hh, mm, text, melody))
    if not events:
        lines.append("    {0},")
    lines.append("};")
    text = "\n".join(lines) + "\n"

    try:
        with open(out) as f:
            if f.read() == text:
                return
    except OSError:
        pass
    with open(out, "w") as f:
        f.write(text)
    print("make_events: %d events, %d melodies" % (len(events), len(names)))


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError) as e:
        print("make_events: error: %s" % e)
        sys.exit(1)
