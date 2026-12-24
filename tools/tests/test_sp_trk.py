"""Tests for sp_trk.py and "sp.py trk". Run "python3 -m unittest" in the tools
folder.

Each test compiles a small song in a temporary folder and reads the data back
as docs/tracker.md describes it.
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
import sp_trk  # noqa: E402

FRAMEWORK = os.path.dirname(TOOLS)

SOUNDS = """; shared by every tune
chord M 0 4 7
instrument beep
  steps 15 12*2 / 10+12n6 8x*3
  release 2
  vibrato 10 7
instrument buzz
  steps 15e
  envelope 8 300
pattern shared
  C4:q
"""

TUNE = """tune one chips 1
section intro 1q tempo 2.5
  A2 @beep v14 shared
section main 1q loop
  A2 @beep v15 shared+2
"""


class TrkTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.out = os.path.join(self.tmp.name, "tunes.bin")

    def tearDown(self):
        self.tmp.cleanup()

    def run_tool(self, *parts, main=sp_trk.main, before=()):
        path = os.path.join(self.tmp.name, "song.spm")
        with open(path, "w") as f:
            f.write("".join(parts))
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = main(list(before) + ["compile"] + [path, "--out", self.out])
        return status, out.getvalue()

    def data(self, *parts):
        status, text = self.run_tool(*parts)
        self.assertEqual(status, 0, text)
        with open(self.out, "rb") as f:
            return f.read()

    def word(self, data, at):
        return data[at] | data[at + 1] << 8

    def events(self, data, tune, channel):
        """The start of the events of a channel, 0 for A0."""
        return self.word(data, self.word(data, 2 + 2 * tune) + 1 + 2 * channel)

    def assertStops(self, want, *parts):
        if os.path.exists(self.out):
            os.remove(self.out)
        status, text = self.run_tool(*parts)
        self.assertEqual(status, 1, text)
        self.assertRegex(text, want)
        self.assertEqual(text.count("\n"), 1, text)
        self.assertFalse(os.path.exists(self.out))

    def test_instrument(self):
        data = self.data(SOUNDS, TUNE)
        at = self.word(data, self.word(data, 0))
        self.assertEqual(list(data[at:at + 8]), [2, 10, 7, 1, 0, 0, 0, 0])
        self.assertEqual(list(data[at + 8:at + 26]),
                         [1, 15, 0, 0, 2, 12, 0, 0, 1, 10 | 0x20, 12, 6, 3, 8 | 0x10, 0, 0, 0, 8])
        at = self.word(data, self.word(data, 0) + 2)
        self.assertEqual(list(data[at + 5:at + 10]), [8, 300 & 255, 300 >> 8, 1, 15 | 0x40])

    def test_chord(self):
        data = self.data(SOUNDS, TUNE)
        at = self.word(data, self.word(data, 2))
        self.assertEqual(list(data[at:at + 4]), [3, 0, 4, 7])

    def test_events(self):
        data = self.data(SOUNDS, TUNE)
        self.assertEqual(data[self.word(data, 4)], 1)
        at = self.events(data, 1, 6)
        self.assertEqual(list(data[at:at + 9]), [105, 0x80, 2, 99, 0, 100, 1, 101, 0])
        self.assertEqual(list(data[at + 9:at + 11]), [127 + 12, 36])        # a quarter, C4
        loop = at + 11
        self.assertEqual(list(data[loop:loop + 8]), [99, 0, 100, 0, 101, 0, 127 + 12, 38])
        self.assertEqual(data[loop + 8], 104)
        self.assertEqual(self.word(data, loop + 9), loop)

    def test_a_pattern_used_twice_is_called(self):
        data = self.data(SOUNDS, "tune t chips 1\npattern long\n  C4:q E4 G4 r\n"
                                 "section s 2w tempo 2 loop\n  A2 @beep long long-3\n")
        at = self.events(data, 1, 6) + 7
        self.assertEqual([data[at], data[at + 3], data[at + 4], data[at + 7]], [102, 0, 102, 253])
        body = self.word(data, at + 1)
        self.assertEqual(self.word(data, at + 5), body)
        self.assertEqual(list(data[body:body + 8]), [101, 0, 139, 36, 40, 43, 96, 103])

    def test_tunes_follow_the_order_in_the_song(self):
        two = TUNE.replace("one chips 1", "two chips 2")
        status, text = self.run_tool(SOUNDS, two, TUNE)
        self.assertEqual(status, 0, text)
        self.assertIn("tune 1: two, 2 chips\ntune 2: one, 1 chip\n", text)
        with open(self.out, "rb") as f:
            data = f.read()
        self.assertEqual([data[self.word(data, 4)], data[self.word(data, 6)]], [2, 1])
        self.assertIn("%d bytes" % len(data), text)

    def test_chord_cells(self):
        cells = sp_trk.chord_cells("{pad C Am*2 G7} x".split(), {"padM": 0, "padm": 0, "pad7": 0})
        self.assertEqual(cells, ["padM+0", "padm-3*2", "pad7-5", "x"])

    def test_the_head_does_not_change_the_data(self):
        head = "spm 1\ntitle A Song\nby Some One\ncredit Quotes a tune\ncredit And another\n"
        self.assertEqual(self.data(head, SOUNDS, TUNE), self.data(SOUNDS, TUNE))
        os.remove(self.out)
        self.assertStops(r"song\.spm:1: this is version 2", "spm 2\n", SOUNDS, TUNE)

    def test_errors(self):
        self.assertStops(r"song\.spm:14: nothing: no such pattern", SOUNDS, TUNE.replace("shared\n", "nothing\n", 1))
        self.assertStops(r"section intro, A2: 12 rows, not 24", SOUNDS, TUNE.replace("intro 1q", "intro 1h"))
        self.assertStops(r"one section has the word loop", SOUNDS, TUNE.replace(" loop", ""))
        self.assertStops(r"A1 is not on its chips", SOUNDS, TUNE.replace("  A2", "  A1"))
        self.assertStops(r"no instrument nobody", SOUNDS, TUNE.replace("@beep", "@nobody"))
        self.assertStops(r"leaves C1 to B8", SOUNDS, TUNE.replace("shared+2", "shared+50"))
        self.assertStops(r"chips 1, 2 or 3", SOUNDS, TUNE.replace("chips 1", "chips 4"))
        self.assertStops(r"song\.spm:12: tune: something is missing", SOUNDS, "tune\n")
        self.assertStops(r"song\.spm:13: not understood: release fast", SOUNDS, "instrument bad\n  release fast\n")
        self.assertStops(r"does not fit in its byte", SOUNDS.replace("release 2", "release 300"), TUNE)
        self.assertStops(r"no tune", SOUNDS)

    def test_envelope_words_stay_off_the_first_chip(self):
        song = "tune t chips 3\npattern p\n  e8,40 C4:q\nsection s 1q tempo 2 loop\n  %s @beep p\n"
        self.assertStops(r"a pattern sets the envelope", SOUNDS, song % "A0")
        self.data(SOUNDS, song % "A1")

    def test_the_envelope_stays_off_the_first_chip(self):
        score = "tune t chips 3\nsection s 1q tempo 2 loop\n  %s @buzz shared\n"
        self.assertStops(r"buzz uses the envelope", SOUNDS, score % "B0")
        self.data(SOUNDS, score % "B1")

    def steps(self, line, *more):
        """The bytes of an instrument with these steps, from its head on."""
        data = self.data("instrument i\n  steps %s\n%s" % (line, "".join("  %s\n" % m for m in more)),
                         "tune t chips 1\npattern p\n  C4:q\nsection s 1q tempo 2 loop\n  A2 @i p\n")
        at = self.word(data, self.word(data, 0))
        return list(data[at:self.word(data, 4)])

    def one(self, words, tune="tune t chips 1", head=SOUNDS):
        """The bytes of the events of a pattern, after the instrument and the volume."""
        rows = sp_trk.Pattern("x", 0)
        rows.read(words.split(), {"M": 0})
        data = self.data(head, "%s\npattern p\n  %s\nsection s %d tempo 2 loop\n  A2 @beep p\n" % (tune, words, rows.rows))
        at = self.events(data, 1, 6)
        return list(data[at + 7:data.index(104, at + 7)])

    def test_long_steps(self):
        self.assertEqual(self.steps("15s-3n+2*4 9>P-2")[8:],
                         [4, 15 | 0xA0, 0, 2, 0xFD, 0x3F, 1, 9 | 0x80, 0, 254, 0, 0x80, 0, 6])
        self.assertEqual(self.steps("15<p+5")[5], 0x80)
        self.assertEqual(self.steps("15eP+2")[8:12], [1, 15 | 0x40, 0, 2])
        self.assertStops("not a step", "instrument i\n  steps 15n4P+1\n")
        self.assertStops("from -2048 to 2047", "instrument i\n  steps 15p+2048\n")

    def test_a_way_back_of_two_bytes(self):
        data = self.steps("1 / " + "2 3 " * 35)
        self.assertEqual(data[-4:], [0, 0, 280 & 255, 280 >> 8])

    def test_the_envelope_of_an_instrument(self):
        self.assertEqual(self.steps("15e", "buzz 12")[5:8], [12 | 0x20, 128, 3])
        self.assertEqual(self.steps("15e", "buzz 10 2:1")[5:8], [10 | 0x20, 128, 5])
        self.assertEqual(self.steps("15e", "buzz 12 3:2", "scale")[5:8], [12 | 0x30, 171, 4])
        self.assertEqual(self.steps("15e", "envelope notes")[5], 0x40)
        self.assertStops("too far from the note", "instrument i\n  steps 15e\n  buzz 12 1:9\n")
        self.assertStops("no envelope line", "instrument i\n  steps 15e\n  buzz 12\n  envelope 8 20\n", SOUNDS, TUNE)

    def test_pattern_words(self):
        self.assertEqual(self.one("e10,300 e+3/2 n6 C4:q"), [106, 10, 44, 1, 108, 3, 0, 2, 109, 6, 101, 0, 139, 36])
        self.assertEqual(self.one("s-5 C4:q s0 -"), [110, 251, 255, 1, 101, 0, 139, 36, 110, 0, 0, 0, 97])
        self.assertEqual(self.one("g5/2 C4:q g5! -"), [111, 5, 0, 2, 101, 0, 139, 36, 111, 5, 128, 1, 97])
        self.assertEqual(self.one("o12 C4:q o.3 x3/2 - e- -"), [112, 12, 255, 101, 0, 139, 36, 112, 255, 3, 113, 3, 2, 97, 107, 97])
        self.assertEqual(self.one("C4:q -.M C4.M -."), [101, 0, 139, 36, 114, 1, 97, 36, 114, 0, 97])
        self.assertStops("a number from 1 to 15", SOUNDS, "tune t chips 1\npattern p\n  e16,3 C4\n")

    def test_a_chord_that_goes_back_to_a_later_note(self):
        data = self.data("chord run 0 4 / -1 7\n", SOUNDS, TUNE)
        at = self.word(data, self.word(data, 2))
        self.assertEqual(list(data[at:at + 6]), [0x84, 0, 4, 255, 7, 2])
        self.assertStops("a chord with /", "chord run 0 4 /\n")

    def test_notes_under_c1_and_tunings(self):
        self.assertEqual(self.one("A0:q C1 A1"), [101, 0, 139, 0, 3, 12])
        self.assertStops("from A0 to B8", SOUNDS, "tune t chips 1\npattern p\n  Ab0\n")
        periods = "tuning old\n" + "  100 200 300 400\n" * 24
        data = self.data(periods, SOUNDS, TUNE.replace("chips 1", "chips 1 tuning old"))
        at = self.word(data, 4)
        self.assertEqual(data[at], 0x81)
        self.assertEqual([self.word(data, self.word(data, at + 19) + 2 * i) for i in (0, 1, 95)], [100, 200, 400])
        self.assertEqual(self.word(data, at + 19) & 1, 0)
        self.assertStops("4 periods, not 96", "tuning old\n  1 2 3 4\n", SOUNDS, TUNE)

    def test_the_note_that_a_glide_comes_from_is_in_range(self):
        song = "chord low 0 -12\ntune t chips 1\npattern p\n  %s\nsection s 1h tempo 2 loop\n  A2 @beep p\n"
        self.assertStops("leaves", SOUNDS, song % "C1:q g5 C3.low")
        self.data(SOUNDS, song % "C1:q C3.low")

    def test_a_hold_with_a_chord_and_a_place_is_checked_with_its_instrument(self):
        high = "chord up 0 12\ninstrument high\n  steps 15+50\ntune t chips 1\npattern p\n  C4:q %s\n" \
               "section s 1h tempo 2 loop\n  A2 @beep p\n"
        self.assertStops("C4 with high leaves", SOUNDS, high % "@high o0 -.up")
        self.data(SOUNDS, high % "@high -.up")
        self.data(SOUNDS, high % "@high o0 -.")

    def test_a_note_out_of_range_stops_with_steps_that_bring_it_back(self):
        song = "instrument down\n  steps 15-12\ntune t chips 1\npattern p\n  B8:q\nsection s 1q tempo 2 loop\n  A2 @down p%s\n"
        self.assertStops("with down leaves", SOUNDS, song % "+1")
        self.data(SOUNDS, song % "")

    def test_pack(self):
        song = "tune t chips 1%s\npattern p\n  ( @beep C4:e v9 @buzz E4 v15 G4 )*4 ( @beep C4:e v9 @buzz E4 v15 G4 )*2 r\n" \
               "section s 114 tempo 2 loop\n  A2 @beep p\n"
        plain, packed = self.data(SOUNDS, song % ""), self.data(SOUNDS, song % " pack")
        self.assertLess(len(packed), len(plain))

        def played(data):
            sizes, out, at, back = sp_trk.ARGUMENTS, [], self.events(data, 1, 6), 0
            while data[at] != 104:
                size = 1 + sizes.get(data[at], 0)
                if data[at] == 115:
                    back, at = at + 3, self.word(data, at + 1)
                elif data[at] == 116:
                    at = back
                else:
                    out.append([105, 0, data[at + 1]] if data[at] == 117 else list(data[at:at + size]))
                    at += size
            return out
        self.assertEqual(played(packed), played(plain))

    def test_lines_for_editors_do_not_change_the_data(self):
        marked = TUNE.replace("chips 1\n", "chips 1\n  key D minor\n  job A2 bass\n")
        self.assertEqual(self.data(SOUNDS, marked), self.data(SOUNDS, TUNE))
        self.assertStops("a key is a note", SOUNDS, TUNE.replace("chips 1\n", "chips 1\n  key H minor\n"))
        self.assertStops("a job has a channel", SOUNDS, TUNE.replace("chips 1\n", "chips 1\n  job A1 bass\n"))

    def test_a_missing_file(self):
        out = io.StringIO()
        with contextlib.redirect_stderr(out):
            self.assertEqual(sp_trk.main(["compile", os.path.join(self.tmp.name, "no.spm"), "--out", self.out]), 1)
        self.assertIn("no.spm", out.getvalue())

    def test_sp_py_hands_over(self):
        status, text = self.run_tool(SOUNDS, TUNE, main=sp.main, before=["trk"])
        self.assertEqual(status, 0, text)
        self.assertIn("tune 1: one, 1 chip", text)
        status, text = self.run_tool(SOUNDS, "tune\n", main=sp.main, before=["trk"])
        self.assertEqual(status, 1, text)
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            self.assertEqual(sp.main(["trk", "compile", "a.spm"]), 2)

    def test_the_example_songs_compile(self):
        folder = os.path.join(FRAMEWORK, "examples", "songs")
        songs = [f for f in sorted(os.listdir(folder)) if f.endswith(".spm")]
        self.assertTrue(songs)
        for song in songs:
            with self.subTest(song):
                self.assertTrue(sp_trk.compile_song(os.path.join(folder, song))[1])

    def test_the_song_in_the_doc_compiles(self):
        with open(os.path.join(FRAMEWORK, "docs", "tracker.md")) as f:
            score = re.search(r"This is a complete song:\n\n```\n(.*?)```", f.read(), re.DOTALL).group(1)
        data = self.data(score)
        self.assertEqual(data[self.word(data, 4)], 1)


class ListTests(unittest.TestCase):
    """Where "sp.py lib add" puts the folder's functions."""

    def test_the_player_goes_in_the_bank_and_its_state_in_main_memory(self):
        with tempfile.TemporaryDirectory() as root:
            files = {"banks.mk": "SP_TYPE := nex\nSP_LIB := %s\nSP_BANK_NAMES := music\nSP_BANK_music := 40\n"
                                 "SP_PAGE_NAMES :=\n" % FRAMEWORK,
                     "src/main.lst": "main.c\n", "src/music/music.lst": ""}
            for rel, text in files.items():
                path = os.path.join(root, rel)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "w") as f:
                    f.write(text)
            out = io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
                for argv in (["sp_trk_frame", "main"], ["sp_trk_init", "main"], ["sp_trk_tick", "music"]):
                    self.assertEqual(sp.main(["-C", root, "lib", "add"] + argv), 0, out.getvalue())
            lists = {}
            for lst in ("src/main.lst", "src/music/music.lst"):
                with open(os.path.join(root, lst)) as f:
                    lists[lst] = [os.path.basename(line.strip()) for line in f if line.strip()]
            self.assertEqual(lists["src/main.lst"], ["main.c", "sp_trk_frame.lst", "sp_trk_init.lst"])
            self.assertEqual(lists["src/music/music.lst"], ["sp_trk_tick.lst"])
            self.assertRegex(out.getvalue(), r"sp_trk_state\b.*\bmain")



if __name__ == "__main__":
    unittest.main()
