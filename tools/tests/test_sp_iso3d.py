"""Tests for "sp.py new --iso3d" and "sp.py add --iso3d". Run "python3 -m unittest" in the tools folder.

Each test makes a small project whose framework is this checkout. The tests
that compile need make and Docker, and are skipped without them.
"""

import contextlib
import io
import os
import shutil
import subprocess
import sys
import tempfile
import unittest

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp  # noqa: E402

FRAMEWORK = os.path.dirname(TOOLS)


def docker():
    """Whether make and a Docker that runs are here."""
    if not shutil.which("make") or not shutil.which("docker"):
        return False
    return subprocess.run(["docker", "info"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0


class Iso3dTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = os.path.join(os.path.realpath(self.tmp.name), "game")

    def sp(self, *argv):
        out = io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = sp.main(list(argv))
        return status, out.getvalue()

    def good(self, *argv):
        status, text = self.sp(*argv)
        self.assertEqual(status, 0, text)
        return text

    def new(self, *argv):
        return self.good("new", self.root, "--lib-path", FRAMEWORK, *argv)

    def files(self):
        """Path -> bytes, and None for a folder."""
        found = {}
        for d, folders, names in os.walk(self.root):
            for n in folders:
                found[os.path.relpath(os.path.join(d, n), self.root)] = None
            for n in names:
                with open(os.path.join(d, n), "rb") as f:
                    found[os.path.relpath(os.path.join(d, n), self.root)] = f.read()
        return found

    def refused(self, *argv, says):
        """The command stops, says why, and leaves every byte of the project."""
        before = self.files()
        status, text = self.sp("-C", self.root, "add", "--iso3d", *argv)
        self.assertEqual(status, 1, text)
        for words in says:
            self.assertIn(words, text)
        self.assertEqual(self.files(), before)

    def read(self, *path):
        with open(os.path.join(self.root, *path)) as f:
            return f.read()

    def build(self):
        r = subprocess.run(["make", "-C", self.root], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
        self.assertEqual(r.returncode, 0, r.stdout)
        self.assertNotIn("warning", r.stdout.lower())
        self.assertTrue(os.path.isfile(os.path.join(self.root, "build", "debug", "game.nex")))
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(sp.main(["-C", self.root, "audit"]), 0)

    # --- what is written ---------------------------------------------------

    def test_new_room(self):
        self.new("--iso3d")
        files = self.files()
        for f in ("src/main.c", "src/iso/iso.h", "src/iso/iso.mk", "src/iso/iso_world.c", "art/walker.png", "art/map/world.tmx",
                  "art/map/blocks.tsx", "art/map/blocks.png", "art/map/game.tiled-project", "art/map/.gitignore"):
            self.assertIn(f, files)
        self.assertIn("SP_BANK_iso := 19\n", self.read("banks.mk"))
        self.assertIn("SP_PAGE_isoart := 25\n", self.read("banks.mk"))
        self.assertIn("SP_PAGE_isomap := 26\n", self.read("banks.mk"))
        self.assertIn("include src/iso/iso.mk\n", self.read("banks.mk"))
        self.assertIn("sp_iso_scene();", self.read("src", "iso", "iso_world.c"))
        for f, text in files.items():
            if f.startswith("src") and text:
                for word in (b"{name}", b"{lib}", b"{bank}", b"{follow", b"{index}", b"{idx"):
                    self.assertNotIn(word, text, f)

    def test_new_scroll(self):
        self.new("--iso3d", "--scroll")
        self.assertIn("sp_iso_scroll();", self.read("src", "iso", "iso_world.c"))
        self.assertIn("iso_follow();", self.read("src", "iso", "iso_rules.c"))
        self.assertIn("--index", self.read("src", "iso", "iso.mk"))

    def test_new_is_empty_and_add(self):
        self.new("--iso3d")
        by_new = self.files()
        shutil.rmtree(self.root)
        self.new("--empty")
        self.good("-C", self.root, "add", "--iso3d")
        by_add = self.files()
        del by_new["src/main.c"], by_add["src/main.c"]
        self.assertEqual(by_new, by_add)

    def test_new_no_git(self):
        self.good("new", self.root, "--iso3d", "--no-git")
        self.assertIn("@../../lib/gitinit2gameshit/src/iso3d/sp_iso_start.lst\n", self.read("src", "iso", "iso.lst"))
        self.assertNotIn("art/map/.gitignore", self.files())

    def test_new_refuses(self):
        for argv, says in ((("--scroll",), "--scroll goes with --iso3d"), (("--iso3d", "--dotn"), "NEX"),
                           (("--iso3d", "--empty"), "--empty")):
            status, text = self.sp("new", self.root, "--lib-path", FRAMEWORK, *argv)
            self.assertEqual(status, 1, text)
            self.assertIn(says, text)
            self.assertFalse(os.path.exists(self.root))

    def own_project(self):
        """A project with code, a bank and a page of its own."""
        self.new()
        self.good("-C", self.root, "bank", "add", "play", "40")
        self.good("-C", self.root, "bank", "add", "menu", "90", "--page")
        with open(os.path.join(self.root, "src", "play", "play.c"), "w") as f:
            f.write("unsigned char play_n;\nvoid play(void) { ++play_n; }\n")
        with open(os.path.join(self.root, "src", "play", "play.lst"), "a") as f:
            f.write("play.c\n")

    def test_add_changes_only_banks_mk(self):
        self.own_project()
        before = self.files()
        text = self.good("-C", self.root, "add", "--iso3d")
        for line in ('#include "iso/iso.h"', "sp_clock_start(iso_interrupt);", "iso_start();", "iso_frame();"):
            self.assertIn(line, text)
        after = self.files()
        changed = [f for f in before if after.get(f, b"gone") != before[f]]
        self.assertEqual(changed, ["banks.mk"])
        self.assertIn("SP_BANK_NAMES := play iso\n", self.read("banks.mk"))
        self.assertIn("SP_PAGE_NAMES := menu isoart isomap\n", self.read("banks.mk"))

    def test_add_in_other_ram(self):
        self.own_project()
        self.good("-C", self.root, "add", "--iso3d", "--bank", "30", "--layer2", "32", "--data", "70")
        text = self.read("src", "iso", "iso_pages.h")
        for name, n in (("ISO_BANK", 30), ("ISO_LAYER2_A", 9), ("ISO_LAYER2_B", 32), ("ISO_WORK_PAGE", 70), ("ISO_ART_PAGE", 71),
                        ("ISO_MAP_PAGE", 72)):
            self.assertRegex(text, r"#define %s +%d\b" % (name, n))
        self.assertIn("SECTION BANK_35_H\n", self.read("src", "isoart", "asset_iso_blocks_pixels.asm"))

    # --- what stops it ------------------------------------------------------

    def test_refuses_a_dot_command(self):
        self.new("--dotn", "--empty")
        self.refused(says=["dot command"])

    def test_refuses_twice(self):
        self.new("--iso3d")
        self.refused("--bank", "40", "--layer2", "42", "--data", "60", says=["already in this project"])

    def test_refuses_ram_in_use(self):
        self.new("--empty")
        self.good("-C", self.root, "bank", "add", "play", "19")
        self.refused(says=["bank play", "--bank"])
        self.good("-C", self.root, "bank", "add", "more", "17")
        self.refused("--bank", "30", says=["bank more", "--layer2"])
        self.good("-C", self.root, "bank", "add", "data", "25", "--page")
        self.refused("--bank", "30", "--layer2", "32", says=["page data", "--data"])
        self.good("-C", self.root, "bank", "add", "shown", "10")
        self.refused("--bank", "30", "--layer2", "32", "--data", "70", says=["bank shown", "first Layer 2 picture"])

    def test_refuses_ram_that_overlaps_or_is_not_there(self):
        self.new("--empty")
        self.refused("--bank", "17", says=["page 34"])
        self.refused("--bank", "5", says=["main program"])
        self.refused("--bank", "112", says=["outside"])
        self.refused("--data", "223", says=["outside"])

    def test_refuses_names_in_use(self):
        for name in ("iso", "isoart", "isomap"):
            self.new("--empty")
            self.good("-C", self.root, "bank", "add", name, "60")
            self.refused(says=[name])
            shutil.rmtree(self.root)

    def test_refuses_files_in_the_way(self):
        for path in ("src/iso/notes.txt", "art/map/world.tmx", "art/map/blocks.tsx", "art/map/game.tiled-project", "art/walker.png",
                     "art/map/.gitignore"):
            self.new("--empty")
            full = os.path.join(self.root, path)
            os.makedirs(os.path.dirname(full))
            with open(full, "w") as f:
                f.write("mine\n")
            self.refused(says=["exists"])
            shutil.rmtree(self.root)

    def test_refuses_a_function_in_another_bank(self):
        self.new("--empty")
        self.good("-C", self.root, "bank", "add", "play", "40")
        self.good("-C", self.root, "lib", "add", "sp_dma_fill", "play")
        self.refused(says=["sp_dma_fill, which is in play", "main memory"])
        self.good("-C", self.root, "lib", "remove", "sp_dma_fill", "play")
        self.good("-C", self.root, "lib", "add", "sp_dma_fill", "main")
        self.good("-C", self.root, "add", "--iso3d")

    # --- it builds -----------------------------------------------------------

    @unittest.skipUnless(docker(), "needs make and Docker")
    def test_room_builds(self):
        self.new("--iso3d")
        self.build()

    @unittest.skipUnless(docker(), "needs make and Docker")
    def test_scroll_builds(self):
        self.new("--iso3d", "--scroll")
        self.build()

    @unittest.skipUnless(docker(), "needs make and Docker")
    def test_add_builds(self):
        self.own_project()
        self.good("-C", self.root, "add", "--iso3d", "--bank", "30")
        with open(os.path.join(self.root, "src", "main.c"), "w") as f:
            f.write('#include "iso/iso.h"\n\nint main(void)\n{\n    sp_clock_start(iso_interrupt);\n    iso_start();\n'
                    '    for (;;)\n        iso_frame();\n}\n')
        self.build()


if __name__ == "__main__":
    unittest.main()
