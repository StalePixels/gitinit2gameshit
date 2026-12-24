#!/usr/bin/env python3
"""sp_trk.py: compiles a song, a .spm text file, into the data that the tracker
folder plays.

docs/tracker.md describes the song and the data, and docs/tools.md
("sp.py trk") the command.

Python 3.9 or later, standard library only.

Use it as "sp.py trk COMMAND ..." or run it on its own:
"python3 sp_trk.py COMMAND ...". main(argv) returns the exit status.
"""

import argparse
import os
import re
import sys

BANK = 16384            # the player reads the data in one 16K bank


# ---------------------------------------------------------------------------
# The song
# ---------------------------------------------------------------------------

NAMES = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}
VERSION = 1             # of the .spm format
LENGTHS = {"w": 48, "h": 24, "q": 12, "e": 6, "s": 3, "z": 1.5, "T": 8, "t": 4, "u": 2}
LOWEST = -3             # the note A0
LOW_PERIODS = [         # from A0: the tuning of a tune with a note under C1
    3977, 3754, 3543,
    3345, 3157, 2980, 2812, 2655, 2506, 2365, 2232, 2107, 1989, 1877, 1772,
    1672, 1578, 1490, 1406, 1327, 1253, 1182, 1116, 1053, 994, 939, 886,
    836, 789, 745, 703, 664, 626, 591, 558, 527, 497, 469, 443,
    418, 395, 372, 352, 332, 313, 296, 279, 263, 249, 235, 221,
    209, 197, 186, 176, 166, 157, 148, 140, 132, 124, 117, 111,
    105, 99, 93, 88, 83, 78, 74, 70, 66, 62, 59, 55,
    52, 49, 47, 44, 41, 39, 37, 35, 33, 31, 29, 28,
    26, 25, 23, 22, 21, 20, 18, 17, 16]
JOBS = ("tune", "voice", "bass", "chords", "drums", "echo")
CHANNELS = ["A0", "B0", "C0", "A1", "B1", "C1", "A2", "B2", "C2"]


class ScoreError(Exception):
    """An error with a message for the user. main() prints it, without a traceback."""


def note_number(text):
    """C1 is 0, and A0, the lowest note, is LOWEST."""
    m = re.fullmatch(r"([A-G])(#|b)?(\d)", text)
    if not m:
        raise ScoreError(f"{text}: not a note")
    n = NAMES[m[1]] + {"#": 1, "b": -1, None: 0}[m[2]] + 12 * (int(m[3]) - 1)
    if not LOWEST <= n < 96:
        raise ScoreError(f"{text}: the notes go from A0 to B8")
    return n


def note_name(n):
    return ["C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"][n % 12] + str(n // 12 + 1)


def rows_of(text):
    """The rows of a length: 7, q, q., 2w, h+e."""
    total = 0
    for part in text.split("+"):
        m = re.fullmatch(r"(\d*)([whqeszTtu])(\.?)", part)
        if part.isdigit():
            n = int(part)
        elif m:
            n = int(m[1] or 1) * LENGTHS[m[2]] * (1.5 if m[3] else 1)
        else:
            raise ScoreError(f"{text}: not a length")
        total += n
    if total != int(total) or total < 1:
        raise ScoreError(f"{text}: not a whole number of rows")
    return int(total)


def chord_cells(words, patterns):
    """Puts the patterns in place of {cell C Am*2 G7}: the pattern cellM, cellm or
    cell7 for each chord, or cell when there is no such pattern, moved from C to
    the chord's root, at most 5 semitones down or 6 up."""
    out, cell = [], None
    for w in words:
        if w[0] == "{":
            cell = w[1:]
            continue
        if cell is None:
            out.append(w)
            continue
        m = re.fullmatch(r"([A-G](?:#|b)?)(m|7)?(\*\d+)?", w.rstrip("}"))
        if not m:
            raise ScoreError(f"{w}: not a chord")
        root = note_number(m[1] + "2") % 12
        kinds = [cell + (m[2] or "M"), cell + "M", cell]
        name = next((k for k in kinds if k in patterns), None)
        if not name:
            raise ScoreError(f"{cell}: no such pattern")
        out.append(f"{name}{root - 12 if root > 6 else root:+d}{m[3] or ''}")
        if w[-1] == "}":
            cell = None
    if cell is not None:
        raise ScoreError("{ without }")
    return out


STEP = re.compile(r"(\d+)([<>])?([+-]\d+)?(?:([ps])([+-]\d+))?(?:n([+-]?\d+))?(x)?(e)?(?:([PS])([+-]\d+))?(?:\*(\d+))?")
PERIOD_STAYS, OTHER_STAYS, UP, DOWN = 0x1000, 0x2000, 0x4000, 0x8000       # bits of a long step's number
SCALE, BUZZ, NOTES, MOVES = 0x10, 0x20, 0x40, 0x80                         # bits of an instrument's shape


def in_range(value, low, high, text):
    if not low <= value <= high:
        raise ScoreError(f"{text}: a number from {low} to {high}")
    return value


def buzz(shape, ratio):
    """The multiplier and the shift that make the envelope's period from the tone's."""
    m = re.fullmatch(r"(\d+):(\d+)", ratio)
    if shape not in (8, 10, 12, 14) or not m or not int(m[1]) or not int(m[2]):
        raise ScoreError("buzz has a shape, 8, 10, 12 or 14, and a ratio such as 2:1")
    n = int(m[1]) * (32 if shape in (10, 14) else 16)       # the period is that of the tone, times m[2] / n
    shift, by = 0, 0
    while by < 128:
        by = (2 * 256 * 2 ** shift * int(m[2]) + n) // (2 * n)
        shift += 1
    shift -= 1
    if by == 256:
        by, shift = 128, shift - 1
    if shift < 1 or by > 255 or shift > 15:
        raise ScoreError(f"buzz {shape} {ratio}: the envelope is too far from the note")
    return by, shift


class Instrument:
    def __init__(self, name):
        self.name = name
        self.steps = []         # (ticks, volume, pitch, noise or None, tone, envelope, move, envelope offset)
        self.kind = 0           # SCALE, BUZZ, NOTES, MOVES
        self.loop = None
        self.release = 1
        self.vibrato = (0, 0)
        self.chord = 1
        self.detune = 0
        self.envelope = (0, 0)
        self.fixed = False      # it has an envelope line

    def read_steps(self, words):
        for w in words:
            if w == "/":
                self.loop = len(self.steps)
                continue
            m = STEP.fullmatch(w)
            if not m or int(m[1]) > 15 or not 1 <= int(m[11] or 1) <= 255 or (m[6] and m[9]):
                raise ScoreError(f"{w}: not a step")
            noise = None if m[6] is None else int(m[6])
            slides = bool(m[6]) and m[6][0] in "+-"
            if noise is not None:
                in_range(noise, *((-127, 127) if slides else (0, 31)), w)
            other = in_range(int(m[10] or 0), -128, 127, w)
            move = in_range(int(m[5] or 0), -2048, 2047, w) & 0xFFF
            move |= {"s": PERIOD_STAYS}.get(m[4], 0) | {"<": UP, ">": DOWN}.get(m[2], 0)
            if slides or m[9] == "S":
                move |= OTHER_STAYS
            if move or m[9]:
                self.kind |= MOVES
            self.steps.append((int(m[11] or 1), int(m[1]), int(m[3] or 0), noise, not m[7], bool(m[8]), move, other))

    def uses_envelope(self):
        return bool(self.kind & (BUZZ | NOTES)) or any(s[5] or s[7] for s in self.steps)


def pattern_word(w):
    """What a word such as e10,37 or s-5/2 changes, as (kind, value), or None."""
    m = re.fullmatch(r"e(\d+),(\d+)", w)
    if m:
        return "env", (in_range(int(m[1]), 1, 15, w), in_range(int(m[2]), 0, 65535, w))
    if w == "e-":
        return "env_off", None
    if w == "s0":
        return "slide", (0, 0)
    m = re.fullmatch(r"([es])([+-]\d+)(?:/(\d+))?", w) or re.fullmatch(r"(g)(\d+)(?:/(\d+))?!?", w)
    if m:
        kind = {"e": "env_slide", "s": "slide", "g": "porta"}[m[1]]
        return kind, (in_range(int(m[2]), -32767, 32767, w) | (0x8000 if w[-1] == "!" else 0), in_range(int(m[3] or 1), 0, 255, w))
    m = re.fullmatch(r"n(\d+)", w)
    if m:
        return "noise", in_range(int(m[1]), 0, 31, w)
    m = re.fullmatch(r"o(\d+)?(?:\.(\d+))?", w)
    if m and w != "o":
        return "place", tuple(255 if x is None else in_range(int(x), 0, 254, w) for x in m.groups())
    m = re.fullmatch(r"x(\d+)/(\d+)", w)
    if m:
        return "gate", (in_range(int(m[1]), 0, 255, w), in_range(int(m[2]), 0, 255, w))
    return None


class Pattern:
    """events: (what, rows, note, chord, changes); what is note, glide, rest or hold.
    changes: the @instrument, volume and tempo set just before the event, and
    the words of pattern_word()."""

    def __init__(self, name, bar):
        self.name = name
        self.bar = bar
        self.events = []
        self.rows = 0
        self.length = LENGTHS["q"]
        self.changes = []

    def read(self, words, chords):
        stack = []
        words = list(words)
        i = 0
        while i < len(words):
            w = words[i]
            i += 1
            if w == "(":
                stack.append(i)
                continue
            m = re.fullmatch(r"\)\*(\d+)", w)
            if m:
                body = words[stack.pop():i - 1]
                words[i:i] = body * (int(m[1]) - 1)
                continue
            if w == "|":
                if self.bar and self.rows % self.bar:
                    raise ScoreError(f"pattern {self.name}: a bar line at row {self.rows}, {self.rows % self.bar} past the bar")
                continue
            if w[0] == "@":
                self.changes.append(("ins", w[1:]))
                continue
            if re.fullmatch(r"v\d+", w):
                self.changes.append(("volume", int(w[1:])))
                continue
            if re.fullmatch(r"t[\d.]+", w):
                self.changes.append(("tempo", float(w[1:])))
                continue
            change = pattern_word(w)
            if change:
                self.changes.append(change)
                continue
            head, _, length = w.partition(":")
            if length:
                self.length = rows_of(length)
            what, note, chord = "note", None, None
            if head == "r":
                what = "rest"
            elif head == "-":
                what = "hold"
            elif head[:2] == "-.":
                what, chord = "hold", head[2:]
                if chord and chord not in chords:
                    raise ScoreError(f"{w}: no chord {chord}")
                self.changes.append(("arp", chord or None))
                chord = None
            else:
                if head[0] == "~":
                    what, head = "glide", head[1:]
                head, _, chord = head.partition(".")
                note = note_number(head)
                if chord and chord not in chords:
                    raise ScoreError(f"{w}: no chord {chord}")
            self.events.append((what, self.length, note, chord or None, tuple(self.changes)))
            self.changes = []
            self.rows += self.length
        if stack:
            raise ScoreError(f"pattern {self.name}: ( without )")


class Section:
    def __init__(self, name, rows, tempo, loop):
        self.name, self.rows, self.tempo, self.loop = name, rows, tempo, loop
        self.lines = {}         # channel: Line


class Line:
    def __init__(self):
        self.ins, self.volume, self.echo, self.cells = None, 15, 0, []      # cells: (pattern, transpose)


class Tuning:
    def __init__(self, name, first=0):
        self.name, self.first, self.periods = name, first, []       # first: the note of the first period


class Tune:
    def __init__(self, name, chips, shared):
        self.pack = False
        self.key, self.jobs = "", {}        # for editors; the data has neither
        self.name, self.chips, self.tuning = name, chips, None      # tuning: a Tuning, or None for the player's own
        self.patterns, self.sections = dict(shared), []


class Score:
    def __init__(self):
        self.instruments, self.chords, self.tunes = {}, {}, []
        self.chord_loops = {}   # chord: where it goes back to, for one with a /
        self.tunings = {}
        self.shared = {}        # the patterns that every tune has
        self.title, self.by, self.credits = "", "", []

    def read(self, path):
        now = None
        tune = None
        with open(path) as f:
            for number, line in enumerate(f, 1):
                words = line.split(";")[0].split()
                if not words:
                    continue
                try:
                    if not line[0].isspace():
                        now, tune = self.head(words, tune)
                    else:
                        self.body(words, now, tune)
                except ScoreError as e:
                    raise ScoreError(f"{path}:{number}: {e}") from None
                except (AttributeError, IndexError, KeyError, ValueError):
                    raise ScoreError(f"{path}:{number}: not understood: {' '.join(words)}") from None
        wrong = [f"tuning {t.name}: {len(t.periods)} periods, not 96" for t in self.tunings.values()
                 if len(t.periods) != 96]
        wrong += [f"instrument {i.name}: buzz makes its own envelope, so it has no envelope line"
                  for i in self.instruments.values() if i.kind & BUZZ and i.fixed]
        for t in self.tunes:
            for s in t.sections:
                for c, l in s.lines.items():
                    rows = sum(t.patterns[p].rows for p, _ in l.cells)
                    if rows != s.rows:
                        wrong.append(f"{t.name}, section {s.name}, {c}: {rows} rows, not {s.rows}")
        if wrong:
            raise ScoreError("\n".join(wrong))

    def head(self, words, tune):
        if len(words) < 2:
            raise ScoreError(f"{words[0]}: something is missing after it")
        kind, name = words[0], words[1]
        if kind == "spm":
            if not name.isdigit() or int(name) > VERSION:
                raise ScoreError(f"this is version {name} of the format, and this tool reads up to {VERSION}")
            return None, tune
        if kind in ("title", "by"):
            setattr(self, kind, " ".join(words[1:]))
            return None, tune
        if kind == "credit":
            self.credits.append(" ".join(words[1:]))
            return None, tune
        if kind == "chord":
            notes = words[2:]
            if "/" in notes:
                self.chord_loops[name] = notes.index("/")
                notes.remove("/")
                if not self.chord_loops[name] < len(notes) < 128:
                    raise ScoreError("a chord with / has a note after it, and at most 127 notes")
            self.chords[name] = [int(w) for w in notes]
            return None, tune
        if kind == "tuning":
            first = 0
            if len(words) > 2:
                if words[2] != "from":
                    raise ScoreError(f"{words[2]}: not known")
                first = NAMES[words[3][0]] + {"#": 1, "b": -1}.get(words[3][1:-1], 0) + 12 * (int(words[3][-1]) - 1)
            now = self.tunings[name] = Tuning(name, first)
            return now, tune
        if kind == "instrument":
            now = self.instruments[name] = Instrument(name)
            return now, tune
        if kind == "tune":
            if words[2] != "chips" or words[3] not in ("1", "2", "3"):
                raise ScoreError("a tune has chips 1, 2 or 3")
            tune = Tune(name, int(words[3]), self.shared)
            rest = words[4:]
            while rest:
                w = rest.pop(0)
                if w == "pack":
                    tune.pack = True
                elif w == "tuning" and rest and rest[0] in self.tunings:
                    tune.tuning = self.tunings[rest.pop(0)]
                else:
                    raise ScoreError(f"{w} {' '.join(rest)}: no such tuning" if w == "tuning" else f"{w}: not known")
            self.tunes.append(tune)
            return tune, tune
        if kind == "pattern":
            patterns = tune.patterns if tune else self.shared
            if name in patterns:
                raise ScoreError(f"pattern {name} is there twice")
            now = patterns[name] = Pattern(name, rows_of(words[3]) if len(words) > 3 else 0)
            return now, tune
        if kind == "section":
            tempo, loop = None, False
            rest = words[3:]
            while rest:
                w = rest.pop(0)
                if w == "tempo":
                    tempo = float(rest.pop(0))
                elif w == "loop":
                    loop = True
                else:
                    raise ScoreError(f"{w}: not known")
            now = Section(name, rows_of(words[2]), tempo, loop)
            tune.sections.append(now)
            return now, tune
        raise ScoreError(f"{kind}: not known")

    def body(self, words, now, tune):
        if isinstance(now, Instrument):
            key, values = words[0], words[1:]
            if key == "steps":
                now.read_steps(values)
            elif key in ("release", "chord", "detune"):
                setattr(now, key, int(values[0]))
            elif key == "envelope" and values == ["notes"]:
                now.kind |= NOTES
                now.fixed = True
            elif key in ("vibrato", "envelope"):
                setattr(now, key, (int(values[0]), int(values[1])))
                if key == "envelope":
                    in_range(int(values[0]), 0, 15, "envelope")
                    now.fixed = True
            elif key == "scale" and not values:
                now.kind |= SCALE
            elif key == "buzz":
                by, shift = buzz(int(values[0]), values[1] if len(values) > 1 else "1:1")
                now.envelope = (int(values[0]), by | shift << 8)
                now.kind |= BUZZ
            else:
                raise ScoreError(f"{key}: not known")
        elif isinstance(now, Tune):
            if words[0] == "key":
                if len(words) != 3 or not re.fullmatch(r"[A-G](#|b)?", words[1]) or words[2] not in ("major", "minor"):
                    raise ScoreError("a key is a note and major or minor, such as D minor")
                now.key = " ".join(words[1:])
            elif words[0] == "job":
                if len(words) != 3 or words[1] not in CHANNELS[9 - 3 * now.chips:] or words[2] not in JOBS:
                    raise ScoreError(f"a job has a channel of the tune and one of {', '.join(JOBS)}")
                now.jobs[words[1]] = words[2]
            else:
                raise ScoreError(f"{words[0]}: not known")
        elif isinstance(now, Tuning):
            now.periods += [in_range(int(w), 1, 4095, w) for w in words]
        elif isinstance(now, Pattern):
            now.read(words, self.chords)
        elif isinstance(now, Section):
            channel, rest = words[0], words[1:]
            if channel not in CHANNELS:
                raise ScoreError(f"{channel}: not a channel")
            line = now.lines.setdefault(channel, Line())
            rest = chord_cells(rest, tune.patterns)
            while rest:
                w = rest.pop(0)
                if w == "echo":
                    line.echo = rows_of(rest.pop(0))
                elif w[0] == "@":
                    line.ins = w[1:]
                elif re.fullmatch(r"v\d+", w):
                    line.volume = int(w[1:])
                else:
                    m = re.fullmatch(r"(\w+?)([+-]\d+)?(?:\*(\d+))?", w)
                    if not m or m[1] not in tune.patterns:
                        raise ScoreError(f"{w}: no such pattern")
                    line.cells += [(m[1], int(m[2] or 0))] * int(m[3] or 1)
        else:
            raise ScoreError("a line with nothing over it")


def read(path):
    score = Score()
    score.read(path)
    return score


# ---------------------------------------------------------------------------
# The data
# ---------------------------------------------------------------------------

REST, HOLD, GLIDE, INS, VOLUME, CHORD, CALL, RETURN, JUMP, TEMPO = range(96, 106)
ENV, ENV_OFF, ENV_SLIDE, NOISE, SLIDE, PORTA, PLACE, GATE, ARP = range(106, 115)
PHRASE, PHRASE_END, TICKS = range(115, 118)
ARGUMENTS = {INS: 1, VOLUME: 1, CHORD: 1, CALL: 3, JUMP: 2, TEMPO: 2, ENV: 3, ENV_SLIDE: 3, NOISE: 1, SLIDE: 3,
             PORTA: 3, PLACE: 2, GATE: 2, ARP: 1, PHRASE: 2, TICKS: 1}
LONGEST = 64            # events in a phrase


class Bytes:
    """Data with offsets to places that are not known yet."""

    def __init__(self):
        self.data = bytearray()
        self.places = {}
        self.wanted = []

    def mark(self, name):
        self.places[name] = len(self.data)

    def word(self, value):
        self.data += value.to_bytes(2, "little")

    def offset(self, name):
        self.wanted.append((len(self.data), name))
        self.data += b"\0\0"

    def finish(self):
        for at, name in self.wanted:
            self.data[at:at + 2] = self.places[name].to_bytes(2, "little")
        return bytes(self.data)


def events_of(tune, line, rows):
    """The events of a line, with the transposition done and the echo's delay in front."""
    out, at = [], line.echo
    if line.echo:
        out.append(("rest", line.echo, None, None, ()))
    for name, shift in line.cells:
        for what, n, note, chord, changes in tune.patterns[name].events:
            n = min(n, rows - at)
            if n <= 0:
                return out
            out.append((what, n, None if note is None else note + shift, chord, changes))
            at += n
    return out


class Compiler:
    def __init__(self, score):
        self.score = score
        self.out = Bytes()
        self.low = Tuning("", LOWEST)
        self.low.periods = LOW_PERIODS
        self.ins = {n: i for i, n in enumerate(score.instruments)}
        self.chords = {n: i + 1 for i, n in enumerate(score.chords)}

    def change(self, kind, value):
        if kind == "ins":
            if value not in self.ins:
                raise ScoreError(f"no instrument {value}")
            self.out.data += bytes([INS, self.ins[value]])
        elif kind == "volume":
            self.out.data += bytes([VOLUME, 15 - value])
        elif kind == "env":
            self.out.data += bytes([ENV, value[0]])
            self.out.word(value[1])
        elif kind == "env_off":
            self.out.data += bytes([ENV_OFF])
        elif kind in ("env_slide", "slide", "porta"):
            self.out.data += bytes([{"env_slide": ENV_SLIDE, "slide": SLIDE, "porta": PORTA}[kind]])
            self.out.word(value[0] & 0xFFFF)
            self.out.data.append(value[1])
        elif kind == "noise":
            self.out.data += bytes([NOISE, value])
        elif kind in ("place", "gate"):
            self.out.data += bytes([PLACE if kind == "place" else GATE, *value])
        elif kind == "arp":
            self.out.data += bytes([ARP, self.chords[value] if value else 0])
        else:
            self.out.data += bytes([TEMPO])
            self.out.word(round(value * 256))

    def reach(self, note, chord, name, tune):
        """Stops when a note, alone or with its chord and the pitches of its instrument, leaves the tune's periods.
        A tune with a note from A0 to B0 gets the tuning that has them."""
        steps = [step[2] for step in self.score.instruments[name].steps]
        for n in [note] + [note + x + y for x in (self.score.chords[chord] if chord else [0]) for y in steps]:
            if not tune.tuning and LOWEST <= n < 0:
                tune.tuning = self.low
            first = tune.tuning.first if tune.tuning else 0
            if not first <= n < first + 96:
                raise ScoreError(f"{note_name(note)} with {name} leaves {note_name(first)} to {note_name(first + 95)}")

    def write_events(self, events, shift=0):
        out = self.out.data
        length, chord = None, "?"         # not known at the start of a pattern
        for what, rows, note, name, changes in events:
            for c in changes:
                self.change(*c)
                if c[0] == "arp":
                    chord = c[1]
            if what in ("note", "glide") and name != chord:
                out += bytes([CHORD, self.chords[name] if name else 0])
                chord = name
            code = {"rest": REST, "hold": HOLD}.get(what)
            if code is None:
                code = note + shift
                if not 0 <= code < 96:
                    raise ScoreError("a note is out of range")
            while rows:
                n = min(rows, 128)
                if n != length:
                    out.append(127 + n)
                    length = n
                if what == "glide":
                    out.append(GLIDE)
                    what = "note"
                out.append(code)
                code = HOLD if code != REST else REST
                rows -= n

    def tune(self, tune):
        out = self.out
        use = {}
        for s in tune.sections:
            for l in s.lines.values():
                if not l.echo:
                    for name, _ in l.cells:
                        use[name] = use.get(name, 0) + 1
        key = lambda *w: (tune.name,) + w
        out.mark(key("head"))
        out.data.append(tune.chips | (0x80 if tune.tuning else 0))
        for c in CHANNELS:
            out.offset(key("channel", c))
        if tune.tuning:
            out.offset(("tuning", tune.tuning))
        first_note = tune.tuning.first if tune.tuning else 0
        first = CHANNELS[9 - 3 * tune.chips]
        start = len(out.data)
        for c in CHANNELS:
            out.mark(key("channel", c))
            if CHANNELS.index(c) < CHANNELS.index(first):
                continue
            for s in tune.sections:
                if s.loop:
                    out.mark(key("loop", c))
                if c == first and s.tempo:
                    self.change("tempo", s.tempo)
                line = s.lines.get(c)
                if not line:
                    self.write_events([("rest", s.rows, None, None, ())])
                    continue
                self.change("ins", line.ins)
                self.change("volume", line.volume)
                if line.echo:
                    self.write_events(events_of(tune, line, s.rows), -first_note)
                    continue
                for name, shift in line.cells:
                    if use[name] == 1 or len(tune.patterns[name].events) < 3:
                        self.write_events(tune.patterns[name].events, shift - first_note)
                    else:
                        out.data.append(CALL)
                        out.offset(key("pattern", name))
                        out.data.append(shift & 0xFF)
            out.data.append(JUMP)
            out.offset(key("loop", c))
        for name in tune.patterns:
            if use.get(name, 0) > 1 and len(tune.patterns[name].events) >= 3:
                out.mark(key("pattern", name))
                self.write_events(tune.patterns[name].events, -first_note)
                out.data.append(RETURN)
        if tune.pack:
            self.pack(start)

    def pack(self, start):
        """Writes the events from offset start on again, with a phrase in place of each
        run of events that is there more than once."""
        out = self.out
        data, wanted, places = out.data[start:], dict(out.wanted), {}
        for name, at in out.places.items():
            if at >= start:
                places.setdefault(at - start, []).append(name)
        out.wanted = [w for w in out.wanted if w[0] < start]
        del out.data[start:]
        events, at = [], 0          # [bytes, the name of its offset or None, the names of this place]
        while at < len(data):
            size = 1 + ARGUMENTS.get(data[at], 0)
            code = bytes(data[at:at + size])
            if code[0] == TEMPO and not code[1]:
                code = bytes([TICKS, code[2]])
            events.append([code, wanted.get(start + at + 1) if code[0] in (CALL, JUMP) else None, places.get(at, [])])
            at += size
        phrases = []
        for length in range(LONGEST, 1, -1):
            groups, run = {}, 0
            for i, (code, _, names) in enumerate(events):
                if code[0] in (CALL, RETURN, JUMP, PHRASE):
                    run = 0
                    continue
                run = 1 if names else run + 1
                if run >= length:
                    first = i - length + 1
                    groups.setdefault(b"".join(e[0] for e in events[first:i + 1]), []).append(first)
            taken = {}              # event: the phrase that has it, or None after the first event of one
            for code, firsts in groups.items():
                use, free = [], 0
                for first in firsts:
                    if first >= free and first not in taken and first + length - 1 not in taken:
                        use.append(first)
                        free = first + length
                if len(use) * (len(code) - 3) > len(code) + 1:
                    name = ("phrase", start, len(phrases))
                    phrases.append((name, code))
                    for first in use:
                        taken.update(dict.fromkeys(range(first + 1, first + length)))
                        taken[first] = name
            if taken:
                events = [[bytes([PHRASE, 0, 0]), taken[i], e[2]] if taken.get(i) else e
                          for i, e in enumerate(events) if taken.get(i, True)]
        for code, name, names in events:
            for n in names:
                out.mark(n)
            if name:
                out.wanted.append((len(out.data) + 1, name))
            out.data += code
        for name, code in phrases:
            out.mark(name)
            out.data += code + bytes([PHRASE_END])

    def run(self):
        out, score = self.out, self.score
        out.offset("instruments")
        out.offset("chords")
        for t in score.tunes:
            out.offset((t.name, "head"))
        out.mark("instruments")
        for n in score.instruments:
            out.offset(("ins", n))
        out.mark("chords")
        for n in score.chords:
            out.offset(("chord", n))
        for n, i in score.instruments.items():
            out.mark(("ins", n))
            shape, period = i.envelope
            out.data += bytes([i.release, i.vibrato[0], i.vibrato[1], i.chord, i.detune, shape | i.kind,
                               period & 0xFF, period >> 8])
            starts = []
            for ticks, volume, pitch, noise, tone, env, move, other in i.steps:
                starts.append(len(out.data))
                level = volume | (0 if tone else 0x10) | (0 if noise is None else 0x20) | (0x40 if env else 0)
                out.data += bytes([ticks, level | (0x80 if move else 0), pitch & 0xFF,
                                   (other if noise is None else noise) & 0xFF])
                if move:
                    out.word(move)
            back = len(out.data) - starts[len(i.steps) - 1 if i.loop is None else i.loop]
            out.data += bytes([0, back]) if back < 256 else bytes([0, 0, back & 0xFF, back >> 8])
        for n, c in score.chords.items():
            out.mark(("chord", n))
            loop = score.chord_loops.get(n)
            out.data += bytes([len(c) | (0 if loop is None else 0x80)] + [x & 0xFF for x in c])
            if loop is not None:
                out.data.append(loop)
        for t in score.tunes:
            self.tune(t)
        for tuning in [*score.tunings.values(), self.low]:
            if any(t.tuning is tuning for t in score.tunes):
                if len(out.data) & 1:
                    out.data.append(0)
                out.mark(("tuning", tuning))
                for period in tuning.periods:
                    out.word(period)
        return out.finish()


def check(score):
    """The rules of the player that the format cannot show."""
    for t in score.tunes:
        if sum(s.loop for s in t.sections) != 1:
            raise ScoreError(f"tune {t.name}: one section has the word loop")
        for s in t.sections:
            for c, l in s.lines.items():
                if CHANNELS.index(c) < 9 - 3 * t.chips:
                    raise ScoreError(f"tune {t.name}, section {s.name}: {c} is not on its chips")
                if not l.ins:
                    raise ScoreError(f"tune {t.name}, section {s.name}, {c}: no @instrument")
                if c[1] == "0" and any(k[:3] == "env" for p, _ in l.cells for e in t.patterns[p].events for k, v in e[4]):
                    raise ScoreError(f"tune {t.name}, section {s.name}, {c}: a pattern sets the envelope, and an "
                                     "effect on the first chip cannot give it back")
                used = {l.ins} | {v for p, _ in l.cells for e in t.patterns[p].events for k, v in e[4] if k == "ins"}
                for i in used:
                    if i not in score.instruments:
                        raise ScoreError(f"section {s.name}: no instrument {i}")
                    if c[1] == "0" and score.instruments[i].uses_envelope():
                        raise ScoreError(f"tune {t.name}, section {s.name}, {c}: {i} uses the envelope, and an "
                                            "effect on the first chip cannot give it back")


def check_range(compiler, score):
    """Stops when a note leaves the periods of its tune. During a glide with g the
    chord plays from the note before it, so that one has to be in range too."""
    for t in score.tunes:
        again = [s.loop for s in t.sections].index(True)
        for _ in range(2):          # twice, because the first note under C1 changes the range
            for c in CHANNELS:
                notes, chord, playing = None, None, None        # what the channel can be at
                for s in t.sections + t.sections[again:]:
                    line = s.lines.get(c)
                    if not line:
                        continue
                    ins = line.ins
                    for what, _, note, name, changes in events_of(t, line, s.rows):
                        changes = dict(changes)
                        ins = changes.get("ins", ins)
                        if note is not None:
                            before = notes or {t.tuning.first if t.tuning else 0}
                            notes, chord = {note}, name
                            if "porta" in changes:
                                notes |= before
                            playing = {ins} | (playing or set() if what == "glide" else set())
                        elif notes and what == "hold" and ("arp" in changes or "place" in changes):
                            chord = changes.get("arp", chord)
                            if "place" in changes:
                                playing = {ins}
                        else:
                            continue
                        try:
                            for n in notes:
                                for i in playing:
                                    compiler.reach(n, chord, i, t)
                        except ScoreError as e:
                            raise ScoreError(f"tune {t.name}, section {s.name}, {c}: {e}") from None


def compile_song(path):
    """The Score of the file, and its data."""
    score = read(path)
    if not score.tunes:
        raise ScoreError(f"{path}: no tune")
    check(score)
    compiler = Compiler(score)
    check_range(compiler, score)
    try:
        data = compiler.run()
    except (OverflowError, ValueError):
        raise ScoreError("a number in an instrument or a chord does not fit in its byte, "
                         "or the data is over 64K") from None
    if len(data) > BANK:
        raise ScoreError(f"the data is {len(data)} bytes, and a bank holds {BANK}")
    return score, data


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

def cmd_compile(args, out):
    if os.path.realpath(args.song) == os.path.realpath(args.out):
        raise ScoreError(f"the output {args.out} is the song; give another --out")
    score, data = compile_song(args.song)
    with open(args.out, "wb") as f:
        f.write(data)
    out.append(f"wrote {args.out}: {len(data)} bytes")
    for n, t in enumerate(score.tunes, 1):
        out.append(f"tune {n}: {t.name}, {t.chips} chip{'' if t.chips == 1 else 's'}")


def build_parser(prog):
    parser = argparse.ArgumentParser(prog=prog, description="Compiles songs for the tracker folder's player "
                                     "(docs/tracker.md).")
    sub = parser.add_subparsers(metavar="COMMAND")
    p = sub.add_parser("compile", help="write the player's data from a song",
                       description="Writes the data of all the tunes in SONG. The tunes get their numbers from "
                       "their order in the song, 1 for the first.")
    p.add_argument("song", metavar="SONG", help="the song, a .spm file")
    p.add_argument("--out", required=True, metavar="FILE", help="output file")
    p.set_defaults(handler=cmd_compile)
    return parser


def main(argv=None, prog="sp.py trk"):
    """Run one command. Returns 0 on success, 1 on an error, 2 on a usage error."""
    parser = build_parser(prog)
    try:
        args = parser.parse_args(argv)
    except SystemExit as e:              # --help, or a usage error
        return e.code if isinstance(e.code, int) else 0
    if not getattr(args, "handler", None):
        parser.print_help()
        return 2
    out = []
    try:
        args.handler(args, out)
    except (ScoreError, OSError, UnicodeDecodeError) as e:
        print(f"{prog}: error: {e}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print(f"{prog}: stopped", file=sys.stderr)
        return 130
    for line in out:
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], prog=os.path.basename(sys.argv[0])))
