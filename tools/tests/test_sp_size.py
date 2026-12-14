"""Tests for "sp.py size". Run "python3 -m unittest" in the tools folder.

Each test writes a small project: banks.mk, the file lists and a link map in
the z88dk format, then runs the command on it. Nothing is compiled.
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

BANKS_MK = """SP_TYPE := nex
SP_LIB := lib
SP_BANK_NAMES := gfx
SP_BANK_gfx := 40
SP_PAGE_NAMES := ui
SP_PAGE_ui := 83
"""


def addr(name, value, section, scope="public", src="x.c:1"):
    return "%-30s = $%s ; addr, %s, , x, %s, %s\n" % (name, value, scope, section, src)


def bounds(section, head, tail):
    return ("__%s_head = $%s ; const, public, def, , %s,\n" % (section, head, section)
            + "__%s_tail = $%s ; const, public, def, , %s,\n" % (section, tail, section))


# Bank 40: gfx_draw 0x100 bytes, gfx_tiles 0x40, then a local label inside
# gfx_tiles that is no name of its own. Page 83 (BANK_41_H): ui_box at its
# start, 0x20 bytes. Main memory: 0x10 bytes before the first name, main and
# its public asm alias at one address, and a stub outside its section.
MAP = (bounds("BANK_40", "C000", "C140") + bounds("BANK_41_H", "E000", "E020")
       + bounds("code_compiler", "8000", "8050")
       + addr("_gfx_draw", "C000", "BANK_40", "local", "src/gfx/gfx.c:12")
       + addr("_gfx_tiles", "C100", "BANK_40", "local", "src/gfx/gfx.c:40")
       + addr("l_gfx_tiles_00101", "C120", "BANK_40", "local")
       + addr("_ui_box", "E000", "BANK_41_H", src="src/ui/ui.c:3")
       + addr("_main", "8010", "code_compiler", src="src/main.c:5")
       + addr("asm_main", "8010", "code_compiler", src="src/main.asm:1")
       + addr("_buf", "8040", "code_compiler", src="src/main.c:2")
       + addr("__stub", "7000", "code_compiler"))


class SizeTests(unittest.TestCase):
    def size(self, *args):
        with tempfile.TemporaryDirectory() as root:
            files = {"banks.mk": BANKS_MK, "src/main.lst": "main.c\n", "src/gfx/gfx.lst": "gfx.c\n",
                     "src/ui/ui.lst": "ui.c\n", "build/debug/tmp/prog.map": MAP}
            for rel, text in files.items():
                path = os.path.join(root, rel)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "w") as f:
                    f.write(text)
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                status = sp.main(["-C", root, "size"] + list(args))
            return status, out.getvalue() + err.getvalue()

    def test_summary(self):
        status, text = self.size()
        self.assertEqual(status, 0, text)
        self.assertEqual(text.splitlines(), ["bank gfx (40): 320 bytes, 16064 free",
                                             "page ui (83): 32 bytes, 8160 free"])

    def test_bank_names_largest_first(self):
        status, text = self.size("gfx")
        self.assertEqual(status, 0, text)
        self.assertEqual(text.splitlines(), ["bank gfx (40): 320 bytes, 16064 free",
                                             "    256  gfx_draw  src/gfx/gfx.c",
                                             "     64  gfx_tiles  src/gfx/gfx.c"])

    def test_main_aliases_gap_and_stub(self):
        status, text = self.size("main")
        self.assertEqual(status, 0, text)
        self.assertEqual(text.splitlines(), ["main memory: 80 bytes in sections with names",
                                             "     48  asm_main, main  src/main.c",
                                             "     16  (no name)",
                                             "     16  buf  src/main.c"])

    def test_unknown_name(self):
        status, text = self.size("snd")
        self.assertEqual(status, 1)
        self.assertIn("snd: no bank or page of that name", text)


if __name__ == "__main__":
    unittest.main()
