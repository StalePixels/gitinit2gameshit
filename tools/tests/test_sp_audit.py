"""Tests for "sp.py audit". Run "python3 -m unittest" in the tools folder.

Each test writes a small project: banks.mk, the file lists, the C files and a
link map in the z88dk format, then runs the audit on it. Nothing is compiled.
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
SP_BANK_NAMES := gfx snd
SP_BANK_gfx := 40
SP_BANK_snd := 41
"""

# gfx_draw is code in bank 40, snd_play code in bank 41, tiles_bin and tiles_bin_size
# data in bank 42, which no list compiles code for. Everything else is in main memory.
MAP = [("gfx_draw", "C000", "BANK_40"), ("snd_play", "C000", "BANK_41"),
       ("tiles_bin", "C000", "BANK_42"), ("tiles_bin_size", "D000", "BANK_42"),
       ("main", "8000", "code_compiler"), ("upload", "8100", "code_compiler"),
       ("buf", "9000", "bss_compiler"), ("sp_far16", "8200", "code_compiler"),
       ("sp_data16", "8300", "code_compiler"), ("sp_data8", "8400", "code_compiler"),
       ("sp_poke", "8500", "code_compiler")]

HEADER = """#include <stdint.h>
#include "mem/mem.h"
extern const uint8_t tiles_bin[];
extern const uint16_t tiles_bin_size;
extern void *gfx_draw(void);
extern void *snd_play(void);
extern void upload(const uint8_t *src);
extern uint8_t buf[4];
"""


class AuditTests(unittest.TestCase):
    def audit(self, main_c, gfx_c="void *gfx_draw(void) { return 0; }\n", args=()):
        """Exit status and output of the audit on a project with these two files."""
        with tempfile.TemporaryDirectory() as root:
            files = {"banks.mk": BANKS_MK,
                     "src/main.lst": "main.c\n", "src/main.c": HEADER + main_c,
                     "src/gfx/gfx.lst": "gfx.c\n", "src/gfx/gfx.c": HEADER + gfx_c,
                     "src/snd/snd.lst": "",
                     "build/debug/tmp/prog.map": "".join(
                         "_%-30s = $%s ; addr, public, , x, %s, x.c:1\n" % m for m in MAP)}
            for rel, text in files.items():
                path = os.path.join(root, rel)
                os.makedirs(os.path.dirname(path), exist_ok=True)
                with open(path, "w") as f:
                    f.write(text)
            out, err = io.StringIO(), io.StringIO()
            with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
                status = sp.main(["-C", root, "audit"] + [a.replace("ROOT", root) for a in args])
            return status, out.getvalue() + err.getvalue()

    def assertPasses(self, main_c, gfx_c=None):
        status, text = self.audit(main_c) if gfx_c is None else self.audit(main_c, gfx_c)
        self.assertEqual(status, 0, text)
        self.assertIn("no use of a name in another bank", text)

    def assertReports(self, main_c, *findings, gfx_c=None):
        status, text = self.audit(main_c) if gfx_c is None else self.audit(main_c, gfx_c)
        self.assertEqual(status, 1, text)
        for finding in findings:
            self.assertIn(finding, text)
        self.assertEqual(text.count(": main memory uses ") + text.count(": bank gfx (40) uses "),
                         len(findings), text)

    # Uses that the docs recommend

    def test_far_call(self):
        self.assertPasses("void main(void) { sp_far16(gfx_draw, SP_BANK16(40)); }\n")

    def test_effects_function_of_the_tracker(self):
        self.assertPasses("void main(void) { sp_trk_init(SP_BANK16(40), gfx_draw); }\n")

    def test_data16_fn_reads_bank_data(self):
        self.assertPasses("static void *copy(void)\n{\n    buf[0] = tiles_bin[3];\n"
                          "    buf[1] = tiles_bin_size;\n    return 0;\n}\n"
                          "void main(void) { sp_data16((sp_data16_fn_t)copy, SP_BANK16(42)); }\n")

    def test_data16_ptr_fn_and_page_arguments(self):
        self.assertPasses("static void *draw(void *arg) { upload(tiles_bin + *(uint8_t *)arg); return 0; }\n"
                          "void main(void) { sp_data16_ptr((sp_data16_ptr_fn_t)draw, buf, SP_BANK16(42)); }\n")

    def test_array_address_passed_on(self):
        self.assertPasses("static const uint8_t *const parts[] = { tiles_bin, tiles_bin + 256 };\n"
                          "void main(void) { upload(tiles_bin); upload(parts[1]); }\n")

    def test_peek_poke_offset(self):
        self.assertPasses("void main(void) { sp_poke(SP_DATA_OFS(tiles_bin) + 3, 1, SP_BANK16(42)); }\n")

    # Misuse

    def test_main_calls_bank_function(self):
        self.assertReports("void main(void)\n{\n    gfx_draw();\n}\n",
                           "src/main.c:11: main memory uses gfx_draw, which is in bank 40")

    def test_main_reads_bank_data(self):
        self.assertReports("void main(void)\n{\n    buf[0] = tiles_bin[3];\n    buf[1] = *tiles_bin;\n"
                           "    buf[2] = tiles_bin_size;\n}\n",
                           "src/main.c:11: main memory uses tiles_bin, which is in bank 42",
                           "src/main.c:12: main memory uses tiles_bin, which is in bank 42",
                           "src/main.c:13: main memory uses tiles_bin_size, which is in bank 42")

    def test_data16_fn_calls_bank_function(self):
        self.assertReports("static void *copy(void)\n{\n    gfx_draw();\n    return 0;\n}\n"
                           "void main(void) { sp_data16((sp_data16_fn_t)copy, SP_BANK16(42)); }\n",
                           "src/main.c:11: main memory uses gfx_draw, which is in bank 40")

    def test_data8_fn_reads_data_at_link_address(self):
        self.assertReports("static void *copy(void)\n{\n    buf[0] = tiles_bin[3];\n    return 0;\n}\n"
                           "void main(void) { sp_data8((sp_data8_fn_t)copy, SP_BANK16(42)); }\n",
                           "src/main.c:11: main memory uses tiles_bin, which is in bank 42")

    def test_bank_calls_other_bank(self):
        self.assertReports("void main(void) { sp_far16(gfx_draw, SP_BANK16(40)); }\n",
                           "src/gfx/gfx.c:9: bank gfx (40) uses snd_play, which is in bank 41",
                           gfx_c="void *gfx_draw(void) { snd_play(); return 0; }\n")

    def test_macro_of_the_same_name(self):
        self.assertPasses("#define snd_play(x)  sp_far16(snd_play_far, SP_BANK16(41))\n"
                          "void main(void) { snd_play(1); }\n")

    def test_macro_from_included_header(self):
        status, text = self.audit_with_header(
            "#define gfx_draw()  sp_far16(gfx_draw, SP_BANK16(40))\n",
            '#include "gfx_api.h"\nvoid main(void) { gfx_draw(); }\n')
        self.assertEqual(status, 0, text)

    def test_far_macro_argument(self):
        self.assertPasses("#define call40(fn_)  sp_far16(fn_, SP_BANK16(40))\n"
                          "void main(void) { call40(gfx_draw); }\n")

    def test_other_macro_argument_is_a_use(self):
        self.assertReports("#define twice(x_)  ((x_) + (x_))\n"
                           "void main(void) { twice((int)gfx_draw()); }\n",
                           "src/main.c:10: main memory uses gfx_draw, which is in bank 40")

    def test_file_local_function(self):
        self.assertPasses("static void snd_play(void) { }\nvoid main(void) { snd_play(); }\n")

    def test_macro_name_called_through_parentheses(self):
        self.assertReports("#define gfx_draw()  sp_far16(gfx_draw, SP_BANK16(40))\n"
                           "void main(void) { (gfx_draw)(); }\n",
                           "src/main.c:10: main memory uses gfx_draw, which is in bank 40")

    def test_macro_name_after_undef(self):
        self.assertReports("#define gfx_draw()  sp_far16(gfx_draw, SP_BANK16(40))\n"
                           "#undef gfx_draw\n"
                           "void main(void) { gfx_draw(); }\n",
                           "src/main.c:11: main memory uses gfx_draw, which is in bank 40")

    def test_macro_name_address_taken(self):
        self.assertReports("#define gfx_draw()  sp_far16(gfx_draw, SP_BANK16(40))\n"
                           "void *p;\nvoid main(void) { p = (void *)gfx_draw; }\n",
                           "src/main.c:11: main memory uses gfx_draw, which is in bank 40")

    def test_static_shadow_stays_in_its_file(self):
        # gfx.c's static snd_play hides nothing in main.c, which calls bank 41's
        status, text = self.audit("void main(void) { snd_play(); }\n",
                                  "static void *snd_play(void) { return 0; }\n"
                                  "void *gfx_draw(void) { snd_play(); return 0; }\n")
        self.assertEqual(status, 1, text)
        self.assertIn("src/main.c:9: main memory uses snd_play, which is in bank 41", text)
        self.assertNotIn("src/gfx/gfx.c", text)

    def test_far_macro_does_not_hide_a_direct_call(self):
        self.assertReports("#define call40(fn_)  sp_far16(fn_, SP_BANK16(40))\n"
                           "void main(void) { call40(gfx_draw); gfx_draw(); }\n",
                           "src/main.c:10: main memory uses gfx_draw, which is in bank 40")

    def test_struct_member_of_the_same_name(self):
        status, text = self.audit_with_header(
            "struct s { int gfx_draw; };\n",
            '#include "gfx_api.h"\nstruct s v, *q;\nvoid main(void) { v.gfx_draw = 1; q->gfx_draw = 2; }\n')
        self.assertEqual(status, 0, text)

    # The preprocessor's conditionals: a macro that the compiler would not define hides nothing

    GFX_MACRO = "#define gfx_draw()  sp_far16(gfx_draw_far, SP_BANK16(40))\n"
    CALL = "void main(void) { gfx_draw(); }\n"
    FINDING = "main memory uses gfx_draw, which is in bank 40"

    def assertHeaderReports(self, header, main_c, line, args=()):
        status, text = self.audit_with_header(header, main_c, args)
        self.assertEqual(status, 1, text)
        self.assertIn("src/main.c:%d: %s" % (line, self.FINDING), text)

    def assertHeaderPasses(self, header, main_c, args=()):
        status, text = self.audit_with_header(header, main_c, args)
        self.assertEqual(status, 0, text)

    def test_macro_under_if_0(self):
        self.assertHeaderReports("#if 0\n" + self.GFX_MACRO + "#endif\n",
                                 '#include "gfx_api.h"\n' + self.CALL, 10)

    def test_macro_under_ifndef_that_the_file_defines(self):
        self.assertHeaderReports("#ifndef IN_GFX\n" + self.GFX_MACRO + "#endif\n",
                                 '#define IN_GFX\n#include "gfx_api.h"\n' + self.CALL, 11)

    def test_macro_under_ifndef_that_the_file_does_not_define(self):
        self.assertHeaderPasses("#ifndef IN_GFX\n" + self.GFX_MACRO + "#endif\n",
                                '#include "gfx_api.h"\n' + self.CALL)

    def test_include_under_if_0(self):
        self.assertHeaderReports(self.GFX_MACRO, '#if 0\n#include "gfx_api.h"\n#endif\n' + self.CALL, 12)

    def test_macro_under_ifdef_of_a_command_line_define(self):
        header = "#ifdef GAME_TEST\n" + self.GFX_MACRO + "#endif\n"
        main_c = '#include "gfx_api.h"\n' + self.CALL
        self.assertHeaderReports(header, main_c, 10)
        self.assertHeaderPasses(header, main_c, ["-D", "GAME_TEST"])

    def test_if_expression_with_a_define_value(self):
        header = "#if BANK_gfx == 40 && !defined(NO_FAR)\n" + self.GFX_MACRO + "#endif\n"
        main_c = '#include "gfx_api.h"\n' + self.CALL
        self.assertHeaderPasses(header, main_c, ["-DBANK_gfx=40"])
        self.assertHeaderReports(header, main_c, 10, ["-DBANK_gfx=41"])
        self.assertHeaderReports(header, main_c, 10, ["-DBANK_gfx=40", "-DNO_FAR"])

    def test_elif_and_else(self):
        main_c = '#include "gfx_api.h"\n' + self.CALL
        self.assertHeaderPasses("#if 0\n#elif 1\n" + self.GFX_MACRO + "#else\n#endif\n", main_c)
        self.assertHeaderReports("#if 1\n#elif 1\n" + self.GFX_MACRO + "#endif\n", main_c, 10)
        self.assertHeaderReports("#if 1\n#else\n" + self.GFX_MACRO + "#endif\n", main_c, 10)
        self.assertHeaderReports("#if 0\n#if 1\n" + self.GFX_MACRO + "#endif\n#endif\n", main_c, 10)

    def test_macro_defined_after_the_call(self):
        self.assertReports(self.CALL + self.GFX_MACRO, "src/main.c:9: " + self.FINDING)

    def test_macro_undefined_in_a_header(self):
        self.assertHeaderReports(self.GFX_MACRO + "#undef gfx_draw\n", '#include "gfx_api.h"\n' + self.CALL, 10)

    def test_condition_the_audit_cannot_evaluate(self):
        status, text = self.audit_with_header("#define F(x) x\n#if F(1)\n#endif\n",
                                              '#include "gfx_api.h"\n' + self.CALL)
        self.assertEqual(status, 1, text)
        self.assertIn("cannot evaluate a function-like macro in #if", text)

    def test_map_option(self):
        status, text = self.audit(self.CALL, args=["--map", "ROOT/build/debug/tmp/prog.map"])
        self.assertEqual(status, 1, text)
        self.assertIn("src/main.c:9: " + self.FINDING, text)
        status, text = self.audit(self.CALL, args=["--map", "ROOT/build/debug/tmp/none.map"])
        self.assertEqual(status, 1, text)
        self.assertIn("--map", text)

    def audit_with_header(self, header, main_c, args=()):
        """The audit on a project whose src/gfx_api.h holds header."""
        with tempfile.TemporaryDirectory() as root:
            os.makedirs(os.path.join(root, "src"))
            with open(os.path.join(root, "src", "gfx_api.h"), "w") as f:
                f.write(header)
            saved = tempfile.TemporaryDirectory
            try:
                tempfile.TemporaryDirectory = lambda: _Fixed(root)
                return self.audit(main_c, args=args)
            finally:
                tempfile.TemporaryDirectory = saved


class _Fixed:
    """A TemporaryDirectory stand-in that hands out a directory that exists already."""
    def __init__(self, path):
        self.path = path

    def __enter__(self):
        return self.path

    def __exit__(self, *exc):
        return False


if __name__ == "__main__":
    unittest.main()
