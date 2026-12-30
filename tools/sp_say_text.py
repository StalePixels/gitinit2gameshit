#!/usr/bin/env python3
"""sp_say_text.py: changes English text into the symbols that the speech folder speaks.

"nice shot" becomes "n(ii)s (sh)ot". Read docs/tools.md ("sp.py say") for the
command and docs/speech.md for the symbols.

A word comes from the developer's own file (--words), or from sp_say_words.txt,
with regular endings added here. A word that is in neither is a guess, and the
tool says so: two known words together, a known word with a less regular
ending, or the letter-to-sound rules in sp_say_rules.txt. sp_say_words.py makes
the two files.

The valid symbols are the ones in sp_say.py.

Python 3.9 or later, standard library only. Use it as "sp.py say ..." or run
it on its own: "python3 sp_say_text.py ...". main(argv) returns the exit status.
"""

import argparse
import os
import re
import sys
import unicodedata

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
if TOOLS_DIR not in sys.path:
    sys.path.insert(0, TOOLS_DIR)
sys.dont_write_bytecode = True      # no __pycache__ folder in the framework's tools/

import sp_say  # noqa: E402

WORDS = os.path.join(TOOLS_DIR, "sp_say_words.txt")
RULES = os.path.join(TOOLS_DIR, "sp_say_rules.txt")

SEGMENTS_MAX = 80               # SP_SAY_SEGMENTS in speech.h, unless the program defines it
LETTERS_MAX = 255               # the most letters sp_say_start takes

DOUBLES = frozenset(n for n, s in sp_say.SAME.items() if n == s * 2)
SYMBOL = re.compile(r"\([^()]*\)|.", re.DOTALL)

# The letters and widths of a rule: how many letters it sees before its own
# letter and after it. A later pair sees more than the pair before it.
CONTEXTS = ((0, 0), (0, 1), (1, 1), (1, 2), (2, 2), (2, 3), (3, 3), (3, 4), (4, 4), (4, 5), (5, 5))

LETTER_NAMES = dict(zip("abcdefghijklmnopqrstuvwxyz", (
    "(ay)", "b(ee)", "s(ee)", "d(ee)", "(ee)", "ef", "j(ee)", "(ay)(ch)", "(ii)", "j(ay)", "k(ay)", "el", "em",
    "en", "(oo)", "p(ee)", "ky(ouu)", "(ar)", "es", "t(ee)", "y(ouu)", "v(ee)", "dubuly(ouu)", "eks", "w(ii)", "zed")))

# A vowel letter that is not weak, and one before an R that is silent.
FULL = {"a": "a", "e": "e", "i": "i", "o": "o", "u": "u"}
FULL_R = {"a": "(ar)", "e": "(err)", "i": "(err)", "o": "(or)", "u": "(err)"}

# These lose the full stop after them.
SHORT = ("dr", "mr", "mrs", "ms", "vs")

ONES = ("zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen "
        "sixteen seventeen eighteen nineteen").split()
TENS = "twenty thirty forty fifty sixty seventy eighty ninety".split()
THOUSANDS = ((10 ** 9, "billion"), (10 ** 6, "million"), (1000, "thousand"))
ORDINALS = {"one": "first", "two": "second", "three": "third", "five": "fifth", "eight": "eighth",
            "nine": "ninth", "twelve": "twelfth"}
SIGNS = {"%": "percent", "&": "and", "+": "plus", "=": "equals", "@": "at"}
PAUSE_OF = {",": ",", ";": ",", ":": ",", "(": ",", ")": ",", ".": ".", "!": ".", "?": ".", "-": "'"}

TOKEN = re.compile(r"""
    (?P<symbols>\{[^{}]*\})
  | (?P<dash>\s+-+\s+|--+)
  | (?P<minus>(?<![\w.])-(?=\d))
  | (?P<number>\d{1,3}(?:,\d{3})+(?!\d)(?:\.\d+)?|\d+(?:\.\d+)?)(?P<nth>(?:st|nd|rd|th)\b)?
  | (?P<word>'?[a-z]+(?:'[a-z]+)*'?)
  | (?P<sign>[%&+=@])
  | (?P<pause>[,;:().!?-])
  | (?P<skip>[\s"'/_]+)
""", re.VERBOSE | re.IGNORECASE)


class SayError(Exception):
    """An error with a message for the user. main() prints it, without a traceback."""


# ---------------------------------------------------------------------------
# Symbols
# ---------------------------------------------------------------------------

def sound(symbol):
    """The name in sp_say.SOUNDS of a symbol, or None. A capital is the same sound."""
    name = symbol.lower()
    if name[:1] == "(":
        name = name[1:-1] if name[-1:] == ")" else ""
    elif len(name) != 1:
        return None
    name = sp_say.SAME.get(name, name)
    return name if name in sp_say.SOUNDS else None


def split(symbols):
    """The symbols one by one, with the pauses. Raises an error for one that the voice does not have."""
    out = SYMBOL.findall(symbols)
    for s in out:
        if s not in sp_say.PAUSES and not sound(s):
            raise SayError("%r in %r is not a symbol of the voice (docs/speech.md)" % (s, symbols))
    return out


def segments(symbols):
    """How many of the voice's segments the symbols take."""
    return sum(1 if s in sp_say.PAUSES else len(sp_say.SOUNDS[sound(s)]) for s in split(symbols))


def is_vowel(symbol):
    """Whether a symbol, or the first one of a few, is a vowel."""
    return (sound(symbol.split(")")[0] + ")" if symbol[:1] == "(" else symbol[:1]) or "x")[0] in "aeiou"


# ---------------------------------------------------------------------------
# Words
# ---------------------------------------------------------------------------

def add_s(base):
    last = sound(split(base)[-1])
    if last in ("s", "z", "sh", "zh", "ch", "j"):
        return base + "iz"
    return base + ("s" if last in ("p", "t", "k", "f", "th") else "z")


def add_d(base):
    last = sound(split(base)[-1])
    if last in ("t", "d"):
        return base + "id"
    return base + ("t" if last in ("p", "k", "f", "th", "s", "sh", "ch") else "d")


def adder(tail):
    """Adds sounds that start with a vowel: the R that the spelling has comes back."""
    def add(base, stem):
        r = stem.rstrip("e").endswith("r") and is_vowel(split(base)[-1])
        return base + ("r" if r else "") + tail
    return add


# Ending, how it sounds, and what is known: True for the endings of every verb and noun.
ENDINGS = (
    ("'s", lambda b, w: add_s(b), True), ("s", lambda b, w: add_s(b), True),
    ("ed", lambda b, w: add_d(b), True), ("ing", adder("i(ng)"), True),
    ("'ll", lambda b, w: b + ("l" if is_vowel(split(b)[-1]) else "(er)l"), True),
    ("'d", lambda b, w: add_d(b), True), ("'ve", lambda b, w: b + ("v" if is_vowel(split(b)[-1]) else "(er)v"), True),
    ("'re", lambda b, w: b + "(er)", True),
    ("er", adder("(er)"), False), ("est", adder("ist"), False), ("y", adder("(ee)"), False),
    ("able", adder("(er)b(er)l"), False), ("ly", lambda b, w: b + "l(ee)", False), ("ness", lambda b, w: b + "n(er)s", False),
    ("less", lambda b, w: b + "l(er)s", False), ("ful", lambda b, w: b + "f(er)l", False),
    ("man", lambda b, w: b + "m(er)n", False),
)


def stems(word, ending):
    """The words that can have this ending in word, the likely one first."""
    stem = word[:-len(ending)]
    if len(stem) < 2 and ending[0] != "'":
        return
    if ending == "s":
        if stem.endswith("ie"):
            yield stem[:-2] + "y"
        if re.search("(s|x|z|ch|sh|o)e$", stem):
            yield stem[:-1]
        if not stem.endswith("s"):
            yield stem
    elif ending in ("ed", "ing", "er", "est", "y", "able"):
        if len(stem) > 2 and stem[-1] == stem[-2]:
            yield stem
            yield stem[:-1]
        else:
            if stem.endswith("i") and ending != "ing":
                yield stem[:-1] + "y"
            yield stem + "e"
            yield stem
    else:
        if stem.endswith("i"):
            yield stem[:-1] + "y"
        yield stem


def with_ending(word, known, regular=True):
    """The symbols of word from a word in known and an ending, or None.
    regular: only the endings that every verb and noun has."""
    for ending, add, is_regular in ENDINGS:
        if is_regular != regular or not word.endswith(ending):
            continue
        for stem in stems(word, ending):
            base = known(stem)
            if not base:
                continue
            if stem == word[:-len(ending) - 1] and stem[-1] == word[-len(ending) - 1]:
                last = split(base)[-1]          # the letter is there twice: put, putting
                if last * 2 in DOUBLES:
                    base = base[:-1] + "(%s)" % (last * 2)
            return add(base, stem)
    return None


def by_rules(word, rules):
    """The symbols of any word of the letters a to z, letter by letter."""
    padded = "_" * CONTEXTS[-1][0] + word + "_" * CONTEXTS[-1][1]
    first = CONTEXTS[-1][0]
    out = []
    for i in range(first, first + len(word)):
        for left, right in reversed(CONTEXTS):
            found = rules.get(padded[i - left:i] + padded[i].upper() + padded[i + 1:i + 1 + right])
            if found is not None:
                out.append(found)
                break
    # a word has one vowel at least that is not weak: the first one, when the rules found none
    vowels = [i for i, s in enumerate(out) if is_vowel(s)]
    if vowels and all(out[i].startswith("(er)") for i in vowels):
        i = vowels[0]
        r = word[i + 1:i + 2] == "r" and "r" not in out[i][4:] + out[i + 1]
        full = (FULL_R if r else FULL).get(word[i])
        if full:
            out[i] = full + out[i][4:]
    return "".join(out)


def spell_out(word):
    """The names of the letters."""
    return "'".join(LETTER_NAMES[c] for c in word if c != "'")


def read_pairs(path):
    """The lines of a file of names and values. A line that starts with # is a comment."""
    try:
        with open(path, encoding="utf-8") as f:
            for number, line in enumerate(f, 1):
                line = line.strip()
                if line and line[0] != "#":
                    name, _, value = line.partition(" ")
                    yield number, name, value.strip()
    except (OSError, UnicodeDecodeError) as e:
        raise SayError("cannot read %s: %s" % (path, getattr(e, "strerror", None) or e))


class Speller:
    """The words that the tool knows, and what it did with the ones that it does not."""

    def __init__(self, own=None):
        self.words = {name: value for _, name, value in read_pairs(WORDS)}
        self.rules = {name: "" if value == "-" else value for _, name, value in read_pairs(RULES)}
        self.own = own or {}
        self.guessed = {}       # word: symbols

    def known(self, word):
        return self.own.get(word) or self.words.get(word)

    def regular(self, word):
        return (self.own.get(word) or with_ending(word, self.own.get)
                or self.words.get(word) or with_ending(word, self.known))

    def guess(self, word):
        if len(word) == 1:
            return LETTER_NAMES.get(word)
        if not re.search("[aeiouy]", word):
            return spell_out(word)
        if word.endswith("in'"):
            whole = self.regular(word[:-1] + "g")
            if whole:
                return whole.replace("(ng)", "n")
        found = with_ending(word, self.regular, regular=False)
        if found:
            return found
        for at in sorted(range(3, len(word) - 2), key=lambda n: abs(n * 2 - len(word))):
            a, b = self.regular(word[:at]), self.regular(word[at:])
            if a and b:
                return a + b
        return (with_ending(word, lambda w: len(w) > 2 and w.isalpha() and by_rules(w, self.rules))
                or by_rules(word.replace("'", ""), self.rules) or spell_out(word))

    def word(self, text):
        """The symbols of one word. Keeps it in guessed when they are a guess."""
        word = text.lower()
        found = self.regular(word)
        while not found and (word[0] == "'" or word[-1] == "'"):
            if word.endswith("in'") and self.regular(word[:-1]) is None:
                break
            word = word[1:] if word[0] == "'" else word[:-1]    # a quotation mark
            found = self.regular(word)
        if found:
            return found
        if len(word) == 1:
            return LETTER_NAMES[word]
        if word not in self.guessed:
            self.guessed[word] = self.guess(word)
        return self.guessed[word]


# ---------------------------------------------------------------------------
# Text
# ---------------------------------------------------------------------------

def number_words(n):
    """A whole number in words: 105 is one hundred and five."""
    if n < 20:
        return [ONES[n]]
    if n < 100:
        return [TENS[n // 10 - 2]] + ([ONES[n % 10]] if n % 10 else [])
    if n < 1000:
        return [ONES[n // 100], "hundred"] + (["and"] + number_words(n % 100) if n % 100 else [])
    for size, name in THOUSANDS:
        if n >= size:
            rest = n % size
            return (number_words(n // size) + [name] + (["and"] if 0 < rest < 100 else [])
                    + (number_words(rest) if rest else []))


def say_number(text, nth):
    """The words of digits, with a point and with st, nd, rd or th."""
    whole, _, part = text.replace(",", "").partition(".")
    if len(whole) > 12 or (whole[0] == "0" and len(whole) > 1):
        words = [ONES[int(c)] for c in whole]           # 007
    else:
        words = number_words(int(whole))
    if part:
        words += ["point"] + [ONES[int(c)] for c in part]
    if nth:
        last = words[-1]
        words[-1] = ORDINALS.get(last) or (last[:-1] + "ieth" if last.endswith("y") else last + "th")
    return words


def plain(text):
    """The text with ASCII letters and marks where it has others."""
    for a, b in (("\u2018", "'"), ("\u2019", "'"), ("\u201c", '"'), ("\u201d", '"'), ("\u2013", " - "),
                 ("\u2014", " - "), ("\u2026", ".")):
        text = text.replace(a, b)
    return "".join(c for c in unicodedata.normalize("NFKD", text) if not unicodedata.combining(c))


def convert(text, speller):
    """(the symbols of a text, the characters that it left out)"""
    out = []                    # sounds and pauses, one after the other
    left_out = []
    the = []                    # where "the" is in out

    def add(symbols):
        if out and out[-1] not in sp_say.PAUSES:
            out.append(" ")
        out.append(symbols)

    def pause(sign):
        if not out:
            return
        if out[-1] not in sp_say.PAUSES:
            out.append(sign)
        elif sp_say.PAUSES[sign] > sp_say.PAUSES[out[-1]]:
            out[-1] = sign

    text = plain(text)
    at = 0
    while at < len(text):
        m = TOKEN.match(text, at)
        if not m:
            left_out.append(text[at])
            at += 1
            continue
        at = m.end()
        kind = m.lastgroup
        if kind == "symbols":
            symbols = m.group()[1:-1].strip()
            split(symbols)
            if symbols:
                add(symbols)
        elif kind == "dash":
            pause(",")
        elif kind == "minus":
            add(speller.word("minus"))
        elif kind in ("number", "nth"):
            for w in say_number(m.group("number"), m.group("nth")):
                add(speller.word(w))
        elif kind == "word":
            word = m.group()
            add(speller.word(word))
            if word.lower() == "the" and "the" not in speller.own:
                the.append(len(out) - 1)
            if word.lower() in SHORT and text[at:at + 1] == ".":
                at += 1
        elif kind == "sign":
            add(speller.word(SIGNS[m.group()]))
        elif kind == "pause":
            if m.group() == ":" and re.match(r"\d:\d", text[at - 2:at + 1] if at > 1 else ""):
                continue
            pause(PAUSE_OF[m.group()])
    for n in the:
        if out[n + 1:n + 2] == [" "] and is_vowel(split(out[n + 2])[0]):
            out[n] = "(dth)(ee)"
    while out and out[-1] in sp_say.PAUSES:
        out.pop()
    symbols = "".join(out)
    split(symbols)
    return symbols, left_out


def read_own(path):
    """The developer's file: a word and its symbols on each line."""
    own = {}
    for number, name, value in read_pairs(path):
        where = "%s line %d" % (path, number)
        name = plain(name).lower()
        if not re.fullmatch(r"'?[a-z]+(?:'[a-z]+)*'?", name):
            raise SayError("%s: %r is not a word" % (where, name))
        if not value:
            raise SayError("%s: %r has no symbols" % (where, name))
        if name in own:
            raise SayError("%s: %r is there twice" % (where, name))
        try:
            split(value)
        except SayError as e:
            raise SayError("%s: %s" % (where, e))
        own[name] = value
    return own


def read_phrases(path):
    """[(line, name or None, text)] of a file with a phrase on each line."""
    try:
        with open(path, encoding="utf-8") as f:
            lines = f.read().splitlines()
    except (OSError, UnicodeDecodeError) as e:
        raise SayError("cannot read %s: %s" % (path, getattr(e, "strerror", None) or e))
    out = []
    for number, line in enumerate(lines, 1):
        line = line.strip()
        if not line or line[0] == "#":
            continue
        m = re.match(r"([A-Z_][A-Z0-9_]*)\s*=\s*(.+)", line)
        out.append((number, m.group(1), m.group(2)) if m else (number, None, line))
    return out


def header_text(phrases, source, path):
    """A C header with a #define for each (line, name, text, symbols)."""
    names = {}
    lines = []
    for number, name, text, symbols in phrases:
        name = name or "SAY_" + re.sub("[^A-Z0-9]+", "_", plain(text).upper().replace("'", "")).strip("_")
        if name in names:
            raise SayError("%s line %d: the name %s is on line %d too: start one line with NAME ="
                           % (source, number, name, names[name]))
        names[name] = number
        lines.append('#define %s "%s"\n' % (name, symbols))
    guard = "SP_SAY_" + re.sub("[^A-Z0-9]", "_", os.path.basename(path).upper())
    return ("/* Written by sp.py say from %s. */\n#ifndef %s\n#define %s\n\n%s\n#endif\n"
            % (os.path.basename(source), guard, guard, "".join(lines)))


# ---------------------------------------------------------------------------
# The command
# ---------------------------------------------------------------------------

def run(args, out, notes):
    speller = Speller(read_own(args.words) if args.words else None)
    if args.file:
        phrases, source = read_phrases(args.file), args.file
    else:
        phrases, source = [(None, None, " ".join(args.text))], "the command line"
    done = []
    for number, name, text in phrases:
        where = "%s line %d: " % (source, number) if number else ""
        try:
            symbols, left_out = convert(text, speller)
        except SayError as e:
            raise SayError("%s%s" % (where, e))
        if not symbols:
            raise SayError("%sno words in %r" % (where, text))
        if left_out:
            notes.append("%sleft out: %s" % (where, " ".join(left_out)))
        count = segments(symbols)
        if count > SEGMENTS_MAX:
            notes.append("%s%d segments, more than SP_SAY_SEGMENTS (%d): %s" % (where, count, SEGMENTS_MAX, text))
        if len(symbols) > LETTERS_MAX:
            notes.append("%s%d letters, more than the %d that sp_say_start takes: %s"
                         % (where, len(symbols), LETTERS_MAX, text))
        done.append((number, name, text, symbols))
    notes[:] = ["warning: " + n for n in notes]
    notes += ["guessed: %s %s" % pair for pair in speller.guessed.items()]
    if args.out:
        if args.file and os.path.realpath(args.out) == os.path.realpath(args.file):
            raise SayError("the output %s is the input file; give another --out" % args.out)
        data = header_text(done, source, args.out) if args.out.endswith(".h") else "".join(d[3] + "\n" for d in done)
        try:
            with open(args.out, "w", encoding="ascii") as f:
                f.write(data)
        except OSError as e:
            raise SayError("cannot write %s: %s" % (args.out, e.strerror or e))
        out.append("wrote %s: %d phrase%s" % (args.out, len(done), "" if len(done) == 1 else "s"))
    else:
        out += [d[3] for d in done]


def build_parser(prog):
    p = argparse.ArgumentParser(prog=prog, description="Changes English text into the symbols of the speech folder "
                                "(docs/speech.md). Prints the words that it had to guess on the error output.")
    p.add_argument("text", nargs="*", metavar="TEXT", help="the text; symbols go in it in braces, as in \"hi {bob}\"")
    p.add_argument("--file", metavar="FILE", help="read the phrases from FILE, one on each line, in place of TEXT")
    p.add_argument("--words", metavar="FILE", help="your own sounds: a word and its symbols on each line of FILE")
    p.add_argument("--out", metavar="FILE", help="write FILE: a C header when it ends in .h, else a line for each phrase")
    return p


def main(argv=None, prog="sp.py say"):
    """Returns 0 on success, 1 on an error, 2 on a usage error."""
    parser = build_parser(prog)
    try:
        args = parser.parse_args(argv)
        if bool(args.text) == bool(args.file):
            parser.error("give a TEXT or a --file")
    except SystemExit as e:              # --help, or a usage error
        return e.code if isinstance(e.code, int) else 0
    out, notes = [], []
    try:
        run(args, out, notes)
    except (SayError, OSError) as e:
        print("%s: error: %s" % (prog, e), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("%s: stopped" % prog, file=sys.stderr)
        return 130
    for line in out:
        print(line)
    sys.stdout.flush()
    for line in notes:
        print("%s: %s" % (prog, line), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], prog=os.path.basename(sys.argv[0])))
