"""Tests for "sp.py dotn append". Run "python3 -m unittest" in the tools folder.

Each test writes a small dot command and a data file in a temporary folder,
appends the data and reads the output back. Nothing is compiled.
"""

import contextlib
import io
import os
import sys
import tempfile
import unittest

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp  # noqa: E402


class DotnAppendTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.dot = self.write("PROG", bytes(range(256)) * 32)
        self.data = self.write("data.bin", b"appended data")
        self.out = os.path.join(self.tmp.name, "PROG.out")

    def write(self, name, content):
        path = os.path.join(self.tmp.name, name)
        with open(path, "wb") as f:
            f.write(content)
        return path

    def sp(self, *argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = sp.main(list(argv))
        return status, out.getvalue()

    def test_appends_data_and_trailer(self):
        status, text = self.sp("dotn", "append", self.dot, self.data, self.out)
        self.assertEqual(status, 0, text)
        with open(self.dot, "rb") as f:
            dot = f.read()
        with open(self.out, "rb") as f:
            out = f.read()
        self.assertEqual(out, dot + b"appended data" + len(dot).to_bytes(4, "little") + b"NXAD")
        self.assertIn("data at offset %d" % len(dot), text)

    def test_refuses_a_nex(self):
        nex = self.write("PROG.nex", b"NextV1.2" + bytes(504))
        status, text = self.sp("dotn", "append", nex, self.data, self.out)
        self.assertNotEqual(status, 0)
        self.assertIn("nex append", text)
        self.assertFalse(os.path.exists(self.out))

    def test_refuses_appended_data(self):
        self.assertEqual(self.sp("dotn", "append", self.dot, self.data, self.out)[0], 0)
        again = os.path.join(self.tmp.name, "PROG.again")
        status, text = self.sp("dotn", "append", self.out, self.data, again)
        self.assertNotEqual(status, 0)
        self.assertIn("already has appended data", text)
        self.assertFalse(os.path.exists(again))

    def test_refuses_an_empty_file(self):
        empty = self.write("EMPTY", b"")
        status, text = self.sp("dotn", "append", empty, self.data, self.out)
        self.assertNotEqual(status, 0)
        self.assertIn("is empty", text)

    def test_refuses_output_over_an_input(self):
        for target in (self.dot, self.data):
            status, text = self.sp("dotn", "append", self.dot, self.data, target)
            self.assertNotEqual(status, 0)
            self.assertIn("different file", text)


if __name__ == "__main__":
    unittest.main()
