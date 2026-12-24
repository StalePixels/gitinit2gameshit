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

    def test_the_envelope_stays_off_the_first_chip(self):
        score = "tune t chips 3\nsection s 1q tempo 2 loop\n  %s @buzz shared\n"
        self.assertStops(r"buzz uses the envelope", SOUNDS, score % "B0")
        self.data(SOUNDS, score % "B1")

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
