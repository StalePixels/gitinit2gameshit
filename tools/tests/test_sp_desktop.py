"""Tests for sp_desktop.py: the text it makes for the host compiler. Run
"python3 -m unittest" in the tools folder. Nothing is compiled here.
"""

import os
import sys
import tempfile
import unittest

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp_desktop  # noqa: E402

FRAMEWORK = os.path.dirname(TOOLS)

ROUTINE = """#include "x.h"

/* A comment that says nothing in C.
 *
 * It has a brace: { */
void *f(void *p) __naked __preserves_regs(b,c) __z88dk_fastcall
{
    (void)p;
__asm
    ld a,(hl)       ; not C {
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled.

void *f(void *p) __z88dk_fastcall
{
    return p;       // the same
}
 */
int last;
"""


class ConvertTest(unittest.TestCase):
    def test_c_form_takes_the_place_of_the_assembly(self):
        text = sp_desktop.convert(ROUTINE, "f.c")
        self.assertNotIn("__asm", text)
        self.assertNotIn("ld a", text)
        self.assertEqual(text.count("void *f("), 1)
        self.assertNotIn("/* The same", text)
        self.assertIn("return p;", text)
        self.assertIn("It has a brace", text)

    def test_line_numbers_stay(self):
        text = sp_desktop.convert(ROUTINE, "f.c")
        for want in ("return p;", "int last;"):
            line = [i for i, l in enumerate(ROUTINE.splitlines()) if want in l]
            self.assertEqual([i for i, l in enumerate(text.splitlines()) if want in l], line)

    def test_assembly_with_no_c_form_stops(self):
        with self.assertRaises(sp_desktop.DesktopError):
            sp_desktop.convert(ROUTINE[:ROUTINE.index("/* The same")], "f.c")

    def test_a_file_with_sp_desktop_keeps_its_text(self):
        text = "#ifdef SP_DESKTOP\nint f(void) { return 1; }\n#else\n" + ROUTINE + "#endif\n"
        self.assertEqual(sp_desktop.convert(text, "f.c"), text)

    def test_a_wrapper_for_one_call(self):
        for body in ("__asm\n    push ix\n    call _vt_play ; the tune\n    pop ix\n    ret\n__endasm;\n",
                     '    __asm__("push ix\\n"\n            "call _vt_play\\n"\n            "pop ix\\n"\n            "ret\\n");\n'):
            source = "static void tick(void) __naked\n{\n" + body + "}\nint last;\n"
            text = sp_desktop.convert(source, "x")
            self.assertRegex(text, r"static void tick\(void\) __naked\s*\{ vt_play\(\); \}")
            self.assertEqual(text.count("\n"), source.count("\n"))
        self.assertIn("return 0;", sp_desktop.convert(source.replace("static void", "void *"), "x"))
        with self.assertRaises(sp_desktop.DesktopError):
            sp_desktop.convert(source.replace("push ix", "ld a,1"), "x")

    def test_a_whole_function_in_a_comment(self):
        text = sp_desktop.convert("void *f(void) __naked\n{\n__asm\n    ld hl,2\n    ret\n__endasm;\n}\n"
                                  "/* void *f(void) { return g(2); } */\n", "x")
        self.assertEqual(text.strip(), "void *f(void) { return g(2); }")

    def test_halt(self):
        self.assertIn("intrinsic_halt();", sp_desktop.convert('while (a) __asm__("halt");', "x"))
        with self.assertRaises(sp_desktop.DesktopError):
            sp_desktop.convert('__asm__("di");', "x")

    def test_port_writes(self):
        for source, want in (
                ("IO_AY_REG = 7;", "sp_host_out(SP_PORT_IO_AY_REG, 7);"),
                ("IO_X = (IO_X & 3) | 4;", "sp_host_out(SP_PORT_IO_X, (IO_X & 3) | 4);"),
                ("IO_X |= a;", "sp_host_out(SP_PORT_IO_X, IO_X | (a));"),
                ("while (IO_X == 3);", "while (IO_X == 3);"),
                ("SP_IO_X = 3;", "SP_IO_X = 3;"),
                ("v = IO_X;", "v = IO_X;")):
            self.assertEqual(sp_desktop.convert(source, "x"), want)

    def test_a_port_the_program_names(self):
        text = sp_desktop.convert("__sfr __banked __at 0xfffd ay_reg;\nvoid f(void) { ay_reg = 7; }\n", "x")
        self.assertIn("#define SP_PORT_ay_reg 0xfffd", text)
        self.assertIn("sp_host_out(SP_PORT_ay_reg, 7);", text)

    def test_every_library_file_converts(self):
        files, own = sp_desktop.library_parts(FRAMEWORK)
        self.assertIn("sp_dma_fill", own)
        self.assertNotIn("sp_dma_fill", [os.path.splitext(os.path.basename(f))[0] for f in files])
        self.assertTrue(files)
        for path in files:
            with open(path) as f:
                self.assertNotIn("__endasm", sp_desktop.convert(f.read(), path))

    def test_fixed_addresses(self):
        text = "/* (void *)0x4000 */\na = (void *)0x6000;\nb = (const uint8_t *)(0x4000 | x);\nreturn (void *)1;\nSP_PTR(0x4000);\n"
        self.assertEqual(sp_desktop.fixed_addresses(text), [2, 3])
        text = "#define BUF 0x7C40  /* loads */\n#define SIZE 512\np = (char *)BUF + 1;\nq = (void *)SIZE;\n"
        names = sp_desktop.ADDRESS_NAME.findall(text)
        self.assertEqual(names, ["BUF"])
        self.assertEqual(sp_desktop.fixed_addresses(text, names), [3])


class NamesTest(unittest.TestCase):
    def test_names(self):
        text = sp_desktop.names_header(
            "#define REG_MMU2 82 // slot 2\n#define ZXN_READ_REG(a) f(a)\n#define GUARD\n"
            "__sfr __banked __at 0x123b IO_123B;\n__sfr __at __IO_DMA IO_DMA;\n#define REG_MMU2 82\n")
        self.assertEqual(text.count("REG_MMU2"), 1)
        self.assertIn("#define REG_MMU2 82\n", text)
        self.assertIn("#define IO_123B sp_host_in(0x123b)", text)
        self.assertIn("#define SP_PORT_IO_DMA __IO_DMA", text)
        self.assertNotIn("GUARD", text)
        self.assertNotIn("ZXN_", text)


class DataTest(unittest.TestCase):
    def read(self, text):
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, "a.bin"), "wb") as f:
                f.write(b"\1\2\3")
            with open(os.path.join(d, "a.asm"), "w") as f:
                f.write(text)
            return sp_desktop.read_asm(os.path.join(d, "a.asm"), d)

    def test_data(self):
        parts = self.read("; note\nSECTION BANK_20\nPUBLIC _a\n_a:\n    BINARY \"a.bin\"\n_a_end:\n"
                          "_n:\n    defw _a_end - _a\n_t: defb \"x;y\", $1F, 2 ; more\n")
        self.assertEqual(parts, [("BANK_20", b"\1\2\3\3\0x;y\x1f\2", [("_a", 0), ("_a_end", 3), ("_n", 3), ("_t", 5)])])
        text = sp_desktop.assets_text(parts)
        self.assertIn("a[3] = {\n1,2,3,\n}", text)
        self.assertIn("n[2] = {\n3,0,\n}", text)
        self.assertIn("sp_host_bank_data(40, 0, sp_host_part_0, 10);", text)

    def test_code_is_not_data(self):
        self.assertIsNone(self.read("SECTION code_user\n_f:\n    ld a,1\n    ret\n"))

    def test_a_file_that_is_not_there(self):
        with self.assertRaises(sp_desktop.DesktopError):
            self.read("_a: INCBIN \"b.bin\"\n")

    def test_places(self):
        self.assertEqual(sp_desktop.bank_place("BANK_20"), 40)
        self.assertEqual(sp_desktop.bank_place("BANK_20_H"), 41)
        self.assertIsNone(sp_desktop.bank_place("rodata_user"))


if __name__ == "__main__":
    unittest.main()
