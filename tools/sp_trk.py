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
CHANNELS = ["A0", "B0", "C0", "A1", "B1", "C1", "A2", "B2", "C2"]


class ScoreError(Exception):
    """An error with a message for the user. main() prints it, without a traceback."""


def note_number(text):
    """C1 is 0."""
    m = re.fullmatch(r"([A-G])(#|b)?(\d)", text)
    if not m:
        raise ScoreError(f"{text}: not a note")
    n = NAMES[m[1]] + {"#": 1, "b": -1, None: 0}[m[2]] + 12 * (int(m[3]) - 1)
    if not 0 <= n < 96:
        raise ScoreError(f"{text}: the notes go from C1 to B8")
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


class Instrument:
    def __init__(self, name):
        self.name = name
        self.steps = []         # (ticks, volume, pitch, noise or None, tone, envelope)
        self.loop = None
        self.release = 1
        self.vibrato = (0, 0)
        self.chord = 1
        self.detune = 0
        self.envelope = (0, 0)

    def read_steps(self, words):
        for w in words:
            if w == "/":
                self.loop = len(self.steps)
                continue
            m = re.fullmatch(r"(\d+)([+-]\d+)?(?:n(\d+))?(x)?(e)?(?:\*(\d+))?", w)
            if not m or int(m[1]) > 15 or int(m[3] or 0) > 31 or not 1 <= int(m[6] or 1) <= 255:
                raise ScoreError(f"{w}: not a step")
            self.steps.append((int(m[6] or 1), int(m[1]), int(m[2] or 0),
                               None if m[3] is None else int(m[3]), not m[4], bool(m[5])))


class Pattern:
    """events: (what, rows, note, chord, changes); what is note, glide, rest or hold.
    changes: the @instrument, volume and tempo set just before the event."""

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
            head, _, length = w.partition(":")
            if length:
                self.length = rows_of(length)
            what, note, chord = "note", None, None
            if head == "r":
                what = "rest"
            elif head == "-":
                what = "hold"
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


class Tune:
    def __init__(self, name, chips, shared):
        self.name, self.chips = name, chips
        self.patterns, self.sections = dict(shared), []


class Score:
    def __init__(self):
        self.instruments, self.chords, self.tunes = {}, {}, []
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
        wrong = []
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
            self.chords[name] = [int(w) for w in words[2:]]
            return None, tune
        if kind == "instrument":
            now = self.instruments[name] = Instrument(name)
            return now, tune
        if kind == "tune":
            if words[2] != "chips" or words[3] not in ("1", "2", "3"):
                raise ScoreError("a tune has chips 1, 2 or 3")
            tune = Tune(name, int(words[3]), self.shared)
            self.tunes.append(tune)
            return None, tune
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
            elif key in ("vibrato", "envelope"):
                setattr(now, key, (int(values[0]), int(values[1])))
            else:
                raise ScoreError(f"{key}: not known")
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
        self.ins = {n: i for i, n in enumerate(score.instruments)}
        self.chords = {n: i + 1 for i, n in enumerate(score.chords)}

    def change(self, kind, value):
        if kind == "ins":
            if value not in self.ins:
                raise ScoreError(f"no instrument {value}")
            self.out.data += bytes([INS, self.ins[value]])
        elif kind == "volume":
            self.out.data += bytes([VOLUME, 15 - value])
        else:
            self.out.data += bytes([TEMPO])
            self.out.word(round(value * 256))

    def reach(self, note, chord, name):
        """Stops when a note, with its chord and the pitches of its instrument, leaves the period table."""
        for x in self.score.chords[chord] if chord else [0]:
            for step in self.score.instruments[name].steps:
                if not 0 <= note + x + step[2] < 96:
                    raise ScoreError(f"{note_name(note)} with {name} leaves C1 to B8")

    def write_events(self, events, shift=0):
        out = self.out.data
        length, chord = None, "?"         # not known at the start of a pattern
        for what, rows, note, name, changes in events:
            for c in changes:
                self.change(*c)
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
        out.data.append(tune.chips)
        for c in CHANNELS:
            out.offset(key("channel", c))
        first = CHANNELS[9 - 3 * tune.chips]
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
                    self.write_events(events_of(tune, line, s.rows))
                    continue
                for name, shift in line.cells:
                    if use[name] == 1 or len(tune.patterns[name].events) < 3:
                        self.write_events(tune.patterns[name].events, shift)
                    else:
                        out.data.append(CALL)
                        out.offset(key("pattern", name))
                        out.data.append(shift & 0xFF)
            out.data.append(JUMP)
            out.offset(key("loop", c))
        for name in tune.patterns:
            if use.get(name, 0) > 1 and len(tune.patterns[name].events) >= 3:
                out.mark(key("pattern", name))
                self.write_events(tune.patterns[name].events)
                out.data.append(RETURN)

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
            out.data += bytes([i.release, i.vibrato[0], i.vibrato[1], i.chord, i.detune, shape, period & 0xFF, period >> 8])
            for ticks, volume, pitch, noise, tone, env in i.steps:
                level = volume | (0 if tone else 0x10) | (0 if noise is None else 0x20) | (0x40 if env else 0)
                out.data += bytes([ticks, level, pitch & 0xFF, noise or 0])
            loop = len(i.steps) - 1 if i.loop is None else i.loop
            out.data += bytes([0, 4 * (len(i.steps) - loop)])
        for n, c in score.chords.items():
            out.mark(("chord", n))
            out.data += bytes([len(c)] + [x & 0xFF for x in c])
        for t in score.tunes:
            self.tune(t)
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
                used = {l.ins} | {v for p, _ in l.cells for e in t.patterns[p].events for k, v in e[4] if k == "ins"}
                for i in used:
                    if i not in score.instruments:
                        raise ScoreError(f"section {s.name}: no instrument {i}")
                    if c[1] == "0" and any(x[5] for x in score.instruments[i].steps):
                        raise ScoreError(f"tune {t.name}, section {s.name}, {c}: {i} uses the envelope, and an "
                                            "effect on the first chip cannot give it back")


def check_range(compiler, score):
    for t in score.tunes:
        for s in t.sections:
            for l in s.lines.values():
                ins = l.ins
                for what, n, note, chord, changes in events_of(t, l, s.rows):
                    ins = dict(changes).get("ins", ins)
                    if note is not None:
                        try:
                            compiler.reach(note, chord, ins)
                        except ScoreError as e:
                            raise ScoreError(f"tune {t.name}, section {s.name}: {e}") from None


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
