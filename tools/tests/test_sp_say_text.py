"""Tests for sp_say_text.py, sp_say_words.py and "sp.py say". Run "python3 -m
unittest" in the tools folder.
"""

import contextlib
import io
import os
import re
import sys
import tempfile
import unittest

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp  # noqa: E402
import sp_say  # noqa: E402
import sp_say_text  # noqa: E402
import sp_say_words  # noqa: E402


class TextTests(unittest.TestCase):
    def say(self, text, own=None):
        self.speller = sp_say_text.Speller(own)
        symbols, self.left_out = sp_say_text.convert(text, self.speller)
        return symbols

    def assertSays(self, pairs):
        for text, symbols in pairs.items():
            with self.subTest(text):
                self.assertEqual(self.say(text), symbols)

    def test_words(self):
        self.assertSays({"hello": "he(ll)(oo)", "nice shot": "n(ii)s (sh)ot", "HELLO Hello": "he(ll)(oo) he(ll)(oo)"})
        self.assertEqual(self.speller.guessed, {})

    def test_british_vowels(self):
        self.assertSays({"car": "k(ar)", "card": "k(ar)d", "hot": "hot", "bath": "b(ar)(th)", "father": "f(ar)(dth)(er)",
                         "bird": "b(err)d", "door": "d(or)", "near": "n(ear)", "chair": "(ch)(aer)", "carry": "ka(rr)(ee)",
                         "new": "ny(ouu)", "missile": "mis(ii)l", "colour": "kul(er)", "aftermath": "(ar)ft(er)ma(th)"})

    def test_endings(self):
        self.assertSays({"cats dogs boxes": "kats dogz boksiz", "stopped": "stopt", "waited": "w(ay)tid",
                         "scoring": "sk(or)ri(ng)", "the player's": "(dth)(er) pl(ay)(er)z"})
        self.assertEqual(self.speller.guessed, {})

    def test_the_before_a_vowel(self):
        self.assertSays({"the end": "(dth)(ee) end", "the car": "(dth)(er) k(ar)", "the {ar}": "(dth)(ee) ar"})

    def test_contractions_and_quotes(self):
        self.assertSays({"I can't": "(ii) k(ar)nt", "it\u2019s": "its", "'hello'": "he(ll)(oo)", "gettin' on": "ge(tt)in on",
                         "\u201chot\u201d": "hot"})

    def test_pauses(self):
        self.assertSays({"hot, hot": "hot,hot", "hot. Hot!": "hot.hot", "hot-hot": "hot'hot", "hot - hot": "hot,hot",
                         "hot \u2014 hot": "hot,hot", "hot... hot?": "hot.hot", "hot (hot)": "hot,hot", ", hot": "hot",
                         "Mr. Hot": "mist(er) hot"})

    def test_numbers(self):
        words = {"0": "zero", "15": "fifteen", "42": "forty two", "105": "one hundred and five",
                 "1,250": "one thousand two hundred and fifty", "1005": "one thousand and five",
                 "2000000": "two million", "3.05": "three point zero five", "-5": "minus five", "007": "zero zero seven",
                 "1st": "first", "20th": "twentieth", "22nd": "twenty second", "50%": "fifty percent",
                 "10:30": "ten thirty", "x2": "x two"}
        self.assertSays({number: self.say(text) for number, text in words.items()})

    def test_guesses_are_kept(self):
        self.assertEqual(self.say("hot moonbase blorp"), "hot m(ouu)nb(ay)s bl(or)p")
        self.assertEqual(self.speller.guessed, {"moonbase": "m(ouu)nb(ay)s", "blorp": "bl(or)p"})

    def test_no_vowel_is_spelled(self):
        self.assertEqual(self.say("NPC"), "en'p(ee)'s(ee)")

    def test_a_guess_has_a_strong_vowel(self):
        self.assertEqual(self.say("Zelda"), "zeld(er)")
        rules = {"E": "(er)", "R": "", "T": "t", "B": "b"}
        self.assertEqual(sp_say_text.by_rules("bert", rules), "b(err)t")
        self.assertEqual(sp_say_text.by_rules("bet", rules), "bet")

    def test_own_words(self):
        own = {"zorg": "z(or)g", "hot": "h(oo)t"}
        self.assertEqual(self.say("Zorg's hot", own), "z(or)gz h(oo)t")
        self.assertEqual(self.speller.guessed, {})

    def test_symbols_in_the_text(self):
        self.assertEqual(self.say("hot {krAmp, z(OR)g} hot"), "hot krAmp, z(OR)g hot")
        for text in ("{q}", "{(xx)}", "{(or}", "{hot!}"):
            with self.subTest(text), self.assertRaises(sp_say_text.SayError):
                self.say(text)

    def test_characters_left_out(self):
        self.assertEqual(self.say("caf\u00e9 $\u4e00"), "kaf(ay)")
        self.assertEqual(self.left_out, ["$", "\u4e00"])

    def test_every_letter_has_sounds(self):
        letters = "abcdefghijklmnopqrstuvwxyz"
        speller = sp_say_text.Speller()
        for a in letters:
            for b in letters:
                for text in (a, a + b, a + b + "e" + a, b + "o" + a + a + b):
                    self.assertGreater(sp_say_text.segments(sp_say_text.convert(text, speller)[0]), 0, text)

    def test_the_voice_has_every_symbol_of_the_files(self):
        speller = sp_say_text.Speller()
        for table in (speller.words, speller.rules, sp_say_text.LETTER_NAMES):
            for name, symbols in table.items():
                for s in sp_say_text.split(symbols):
                    self.assertNotIn(s, sp_say.PAUSES, name)
        for letter in "abcdefghijklmnopqrstuvwxyz":
            self.assertIn(letter.upper(), speller.rules)

    def test_segments(self):
        self.assertEqual(sp_say_text.segments("a, (oo)"), 5)
        self.assertEqual(sp_say_text.segments("p(CH)"), 5)


class CommandTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = tmp.name

    def file(self, name, text=None):
        path = os.path.join(self.dir, name)
        if text is not None:
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)
        return path

    def run_tool(self, *argv, main=sp_say_text.main):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            status = main(list(argv))
        return status, out.getvalue(), err.getvalue()

    def test_text(self):
        self.assertEqual(self.run_tool("nice", "shot"), (0, "n(ii)s (sh)ot\n", ""))
        self.assertEqual(self.run_tool("say", "nice shot", main=sp.main), (0, "n(ii)s (sh)ot\n", ""))

    def test_help(self):
        self.assertIn("--words", self.run_tool("say", "--help", main=sp.main)[1])

    def test_guesses_go_to_the_error_output(self):
        status, out, err = self.run_tool("blorp")
        self.assertEqual((status, out, err), (0, "bl(or)p\n", "sp.py say: guessed: blorp bl(or)p\n"))

    def test_a_header(self):
        phrases = self.file("phrases.txt", "# comment\n\nNice shot!\nHELLO = Hello, Blorp\n")
        words = self.file("words.txt", "# mine\nBlorp bl(ouu)p\n")
        header = self.file("phrases.h")
        status, out, err = self.run_tool("--file", phrases, "--words", words, "--out", header)
        self.assertEqual((status, err), (0, ""))
        with open(header) as f:
            text = f.read()
        self.assertEqual(re.findall("#define (.+)", text), ["SP_SAY_PHRASES_H", 'SAY_NICE_SHOT "n(ii)s (sh)ot"',
                                                           'HELLO "he(ll)(oo),bl(ouu)p"'])

    def test_lines(self):
        phrases = self.file("phrases.txt", "Nice shot!\nHELLO = Hello\n")
        out = self.file("out.txt")
        self.assertEqual(self.run_tool("--file", phrases, "--out", out)[0], 0)
        with open(out) as f:
            self.assertEqual(f.read(), "n(ii)s (sh)ot\nhe(ll)(oo)\n")

    def test_warnings(self):
        status, _, err = self.run_tool(" ".join(["hot"] * 13))
        self.assertEqual((status, err), (0, ""))                # 5 segments for each word, 1 for each space
        status, _, err = self.run_tool(" ".join(["hot"] * 14))
        self.assertEqual(status, 0)
        self.assertIn("83 segments", err)
        self.assertNotIn("letters", err)
        self.assertIn("259 letters", self.run_tool(" ".join(["hot"] * 65))[2])
        self.assertIn("left out: $", self.run_tool("hot $")[2])

    def test_errors(self):
        same = self.file("same.txt", "Hot\nhot!\n")
        self.file("bad.txt", "blorp blqrp\n")
        self.file("twice.txt", "blorp b\nBlorp b\n")
        self.file("empty.txt", "blorp\n")
        for want, argv in (("SAY_HOT is on line 1 too", ["--file", same, "--out", self.file("x.h")]),
                           ("line 1: 'q' in 'blqrp' is not a symbol", ["hot", "--words", self.file("bad.txt")]),
                           ("line 2: 'blorp' is there twice", ["hot", "--words", self.file("twice.txt")]),
                           ("line 1: 'blorp' has no symbols", ["hot", "--words", self.file("empty.txt")]),
                           ("is the input file", ["--file", same, "--out", same]),
                           ("cannot read", ["--file", self.file("none.txt")]), ("no words in", ["..."])):
            with self.subTest(want):
                status, _, err = self.run_tool(*argv)
                self.assertEqual(status, 1)
                self.assertIn(want, err)
                self.assertEqual(err.count("\n"), 1, err)
        self.assertFalse(os.path.exists(self.file("x.h")))
        self.assertEqual(self.run_tool()[0], 2)
        self.assertEqual(self.run_tool("hot", "--file", same)[0], 2)


class WordsTests(unittest.TestCase):
    """The change from CMUdict's sounds to the voice's symbols."""

    WORDS = {"hot": ("HH AA1 T", "hot"), "father": ("F AA1 DH ER0", "f(ar)(dth)(er)"), "hard": ("HH AA1 R D", "h(ar)d"),
             "bath": ("B AE1 TH", "b(ar)(th)"), "bat": ("B AE1 T", "bat"), "hurry": ("HH ER1 IY0", "hu(rr)(ee)"),
             "tune": ("T UW1 N", "ty(ouu)n"), "bitter": ("B IH1 T ER0", "bi(tt)(er)"), "carry": ("K EH1 R IY0", "ka(rr)(ee)"),
             "story": ("S T AO1 R IY0", "st(or)r(ee)"), "dog": ("D AO1 G", "dog"), "nation": ("N EY1 SH AH0 N", "n(ay)(sh)(er)n")}

    def test_british(self):
        cmudict = {w: s.split() for w, (s, _) in self.WORDS.items()}
        for word, letters in sp_say_words.align_all(cmudict).items():
            with self.subTest(word):
                self.assertEqual("".join(sp_say_words.british(word, letters)).replace("(rr)", "r"),
                                 self.WORDS[word][1].replace("(rr)", "r"))

    def test_rules(self):
        words = {"cat": ["k", "a", "t"], "can": ["k", "a", "n"], "ice": ["(ii)", "s", ""], "ace": ["(ay)", "s", ""],
                 "cot": ["k", "o", "t"]}
        rules = sp_say_words.learn(words)
        self.assertEqual(rules["C"], "k")
        self.assertEqual(rules["Ce"], "s")
        self.assertEqual(sp_say_text.by_rules("cace", rules), "kas")


if __name__ == "__main__":
    unittest.main()
