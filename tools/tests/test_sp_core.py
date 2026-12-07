"""Tests for "sp.py core". Run "python3 -m unittest" in the tools folder.

Each test writes a small project whose framework is this checkout, then sets
or clears its core version and reads banks.mk back. Nothing is compiled.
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

FRAMEWORK = os.path.dirname(TOOLS)


class CoreTests(unittest.TestCase):
    def make(self, build_type):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name
        files = {"banks.mk": "SP_TYPE := %s\nSP_LIB := %s\nSP_BANK_NAMES :=\nSP_PAGE_NAMES :=\n"
                             % (build_type, FRAMEWORK),
                 "src/main.lst": "main.c\n"}
        for rel, text in files.items():
            path = os.path.join(self.root, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w") as f:
                f.write(text)
        self.addCleanup(self.tmp.cleanup)

    def sp(self, *argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = sp.main(["-C", self.root] + list(argv))
        return status, out.getvalue()

    def banks_mk(self, name):
        with open(os.path.join(self.root, "banks.mk")) as f:
            for line in f:
                if line.startswith(name + " :="):
                    return line.split(":=", 1)[1].strip()
        return None

    def test_set_in_a_nex(self):
        self.make("nex")
        status, text = self.sp("core", "set", "3.03.03")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.banks_mk("SP_CORE"), "3.03.03")
        self.assertEqual(self.banks_mk("SP_PRAGMAS"),
                         "-DSP_CORE_REQUIRED=0x030303 -pragma-define:CRT_CORE_VERSION=303003")

    def test_set_in_a_dot_command_has_no_header_field(self):
        self.make("dotn")
        status, text = self.sp("core", "set", "3.1.10")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.banks_mk("SP_CORE"), "3.01.10")
        self.assertEqual(self.banks_mk("SP_PRAGMAS"),
                         "-DSP_CORE_REQUIRED=0x03010A -pragma-define:DOTN_LAST_PAGE=11")

    def test_clear(self):
        self.make("nex")
        self.sp("core", "set", "3.03.03")
        status, text = self.sp("core", "clear")
        self.assertEqual(status, 0, text)
        self.assertIsNone(self.banks_mk("SP_CORE"))
        self.assertEqual(self.banks_mk("SP_PRAGMAS"), "")

    def test_bad_versions_change_nothing(self):
        self.make("nex")
        for bad in ("3.03", "3.16.00", "3.03.256", "v3.03.03"):
            status, text = self.sp("core", "set", bad)
            self.assertEqual(status, 1, bad)
            self.assertIn("core version", text)
            self.assertIsNone(self.banks_mk("SP_CORE"))

    def test_kept_when_a_bank_is_added(self):
        self.make("nex")
        self.sp("core", "set", "3.03.03")
        status, text = self.sp("bank", "add", "gfx", "40")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.banks_mk("SP_CORE"), "3.03.03")


if __name__ == "__main__":
    unittest.main()
