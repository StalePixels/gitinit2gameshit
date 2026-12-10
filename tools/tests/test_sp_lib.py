"""Tests for "sp.py lib add". Run "python3 -m unittest" in the tools folder.

Each test writes a small project whose framework is this checkout, then adds
library functions to its lists. Nothing is compiled.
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


class LibAddTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name
        files = {"banks.mk": "SP_TYPE := nex\nSP_LIB := %s\nSP_BANK_NAMES := gfx\nSP_BANK_gfx := 40\n"
                             "SP_PAGE_NAMES := reader\nSP_PAGE_reader := 90\n" % FRAMEWORK,
                 "src/main.lst": "main.c\n", "src/gfx/gfx.lst": "", "src/reader/reader.lst": ""}
        for rel, text in files.items():
            path = os.path.join(self.root, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w") as f:
                f.write(text)

    def tearDown(self):
        self.tmp.cleanup()

    def sp(self, *argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = sp.main(["-C", self.root] + list(argv))
        return status, out.getvalue()

    def names(self, lst):
        with open(os.path.join(self.root, lst)) as f:
            return [os.path.splitext(os.path.basename(l.strip()))[0] for l in f if l.strip()]

    def test_links_in_main_memory_from_a_page(self):
        status, text = self.sp("lib", "add", "sp_df_dispatch", "reader")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.names("src/reader/reader.lst"),
                         ["sp_df_dispatch", "sp_nex_data_open", "sp_nex_data_seek", "sp_nex_data_read"])
        self.assertEqual(self.names("src/main.lst"), ["main", "sp_df_req", "sp_nex_fd"])
        self.assertIn("sp_df_req must link in main memory (docs/df.md): added to src/main.lst", text)
        status, text = self.sp("lib", "add", "sp_df_text", "main")
        self.assertEqual(status, 0, text)

    def test_callees_of_a_main_memory_function_follow_it(self):
        status, text = self.sp("lib", "add", "sp_df_text", "gfx")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.names("src/gfx/gfx.lst"), ["sp_df_text", "sp_df_buf_bad"])
        self.assertEqual(self.names("src/main.lst"), ["main", "sp_df_req", "sp_df_call", "sp_far8"])
        self.assertIn("sp_far8 is called by sp_df_call, which links in main memory", text)


    def test_a_dot_command_takes_the_dot_calls(self):
        with open(os.path.join(self.root, "banks.mk")) as f:
            text = f.read()
        with open(os.path.join(self.root, "banks.mk"), "w") as f:
            f.write(text.replace("SP_TYPE := nex", "SP_TYPE := dotn"))
        status, text = self.sp("lib", "add", "sp_df_dispatch", "reader")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.names("src/reader/reader.lst"),
                         ["sp_df_dispatch", "sp_dot_data_open", "sp_dot_data_seek", "sp_dot_data_read"])
        self.assertEqual(self.names("src/main.lst"), ["main", "sp_df_req", "sp_dot_data_state"])
        status, text = self.sp("lib", "add", "sp_df_open_at", "main")
        self.assertEqual(status, 0, text)
        self.assertNotIn("sp_nex_fd", self.names("src/main.lst"))


if __name__ == "__main__":
    unittest.main()
