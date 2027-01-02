"""Tests for sp_upgrade.py. Run "python3 -m unittest" in the tools folder.

Each test writes a small project whose Makefile is the one an older sp.py new
made, then runs the upgrade and reads the files back. Nothing is compiled.
The target version is set by the test, so the tests do not depend on VERSION.
"""

import builtins
import contextlib
import io
import os
import sys
import tempfile
import unittest
from unittest import mock

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp  # noqa: E402
import sp_upgrade  # noqa: E402

FRAMEWORK = os.path.dirname(TOOLS)
NEW = sp.MAKEFILE_TEMPLATE          # the version that introduced sp.py's template


class TtyOut(io.StringIO):
    def isatty(self):
        return True


class UpgradeTests(unittest.TestCase):
    def make(self, build_type="nex", name="keys", makefile=None, folder=None):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = os.path.join(self.tmp.name, folder or name)
        if makefile is None:
            makefile = sp_upgrade.makefile_0_1_0(name, build_type, "0.1.0")
        self.write("banks.mk", "SP_TYPE := %s\nSP_LIB := %s\nSP_BANK_NAMES :=\nSP_PAGE_NAMES :=\n"
                   % (build_type, FRAMEWORK))
        self.write("src/main.lst", "main.c\n")
        self.write("src/main.c", "int main(void)\n{\n    return 0;\n}\n")
        self.write("Makefile", makefile)

    def write(self, rel, text):
        path = os.path.join(self.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "w") as f:
            f.write(text)

    def read(self, rel):
        with open(os.path.join(self.root, rel)) as f:
            return f.read()

    def run_tool(self, *argv, target=NEW, out=None, answer=None):
        out = out if out is not None else io.StringIO()
        patches = [mock.patch.object(sp_upgrade, "current_version", lambda: target)]
        if answer is not None:
            patches.append(mock.patch.object(builtins, "input", lambda prompt: answer))
        with contextlib.ExitStack() as stack:
            for p in patches:
                stack.enter_context(p)
            stack.enter_context(contextlib.redirect_stdout(out))
            stack.enter_context(contextlib.redirect_stderr(out))
            status = sp_upgrade.main(["-C", self.root] + list(argv))
        return status, out.getvalue()

    # -- the 0.3.0 step -------------------------------------------------------

    def upgrade_from_0_2_0(self, agents, main="int main(void)\n{\n    return 0;\n}\n"):
        self.make(makefile=sp.makefile_text("keys", "nex", "0.2.0"))
        self.write("AGENTS.md", agents)
        self.write("src/main.c", main)
        status, text = self.run_tool("--yes", target="0.3.0")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("Makefile"), sp.makefile_text("keys", "nex", "0.3.0"))
        self.assertEqual(self.read("src/main.c"), main)
        return text

    def test_0_3_0_adds_the_commands_to_agents_md(self):
        check = "- `sp.py check` compiles every framework file.\n"
        self.upgrade_from_0_2_0("# keys\n\n" + check + "\nMine.\n")
        self.assertEqual(self.read("AGENTS.md"), "# keys\n\n" + check + sp.AGENTS_COMMANDS_0_3_0 + "\nMine.\n")

    def test_0_3_0_leaves_an_edited_agents_md(self):
        for text in ("# keys\nMy own file.\n",
                     "- `sp.py check` compiles every framework file.\n- `sp.py size` is good.\n"):
            self.upgrade_from_0_2_0(text)
            self.assertEqual(self.read("AGENTS.md"), text)

    def test_0_3_0_lists_addresses_cast_to_a_pointer(self):
        text = self.upgrade_from_0_2_0("", "uint8_t *p = (uint8_t *)0x4000;\nuint8_t *q = SP_PTR(0x6000);\n"
                                           "volatile uint16_t *r = (volatile uint16_t *)(0x5C78);\nint n = (n * 2) + 0x10;\n")
        self.assertIn("src/main.c:1:", text)
        self.assertIn("src/main.c:3:", text)
        self.assertNotIn("src/main.c:2:", text)
        self.assertNotIn("src/main.c:4:", text)

    # -- the 0.4.0 step -------------------------------------------------------

    def upgrade_agents_md(self, agents, start, build_type="nex"):
        self.make(build_type, makefile=sp.makefile_text("keys", build_type, start))
        self.write("AGENTS.md", agents)
        status, text = self.run_tool("--yes", target="0.4.0")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("Makefile"), sp.makefile_text("keys", build_type, "0.4.0"))
        return self.read("AGENTS.md")

    def test_0_4_0_adds_the_command_to_agents_md(self):
        for build_type in ("nex", "dotn"):
            before = "# keys\n\n" + sp.AGENTS_COMMANDS_0_3_0
            self.assertEqual(self.upgrade_agents_md(before + "\nMine.\n", "0.3.0", build_type),
                             before + sp.AGENTS_COMMANDS_0_4_0 + "\nMine.\n")

    def test_0_4_0_follows_the_0_3_0_step(self):
        check = "- `sp.py check` compiles every framework file.\n"
        self.assertEqual(self.upgrade_agents_md(check + "\nMine.\n", "0.2.0"),
                         check + sp.AGENTS_COMMANDS_0_3_0 + sp.AGENTS_COMMANDS_0_4_0 + "\nMine.\n")

    def test_0_4_0_leaves_an_edited_agents_md(self):
        for text in ("# keys\nMy own file.\n",
                     sp.AGENTS_COMMANDS_0_3_0 + "- `sp.py say` is good.\n"):
            self.assertEqual(self.upgrade_agents_md(text, "0.3.0"), text)

    def test_0_4_0_writes_the_agents_md_of_a_new_project(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(sp.main(["-C", self.tmp.name, "new", "keys", "--empty", "--lib-path", FRAMEWORK]), 0)
        with open(os.path.join(self.tmp.name, "keys", "AGENTS.md")) as f:
            new = f.read()
        self.assertIn(sp.AGENTS_COMMANDS_0_4_0, new)
        self.assertEqual(self.upgrade_agents_md(new.replace(sp.AGENTS_COMMANDS_0_4_0, ""), "0.3.0"), new)

    # -- the 0.5.0 step -------------------------------------------------------

    def test_0_5_0_adds_the_command_to_agents_md(self):
        for text, want in ((sp.AGENTS_COMMANDS_0_4_0 + "\nMine.\n",
                            sp.AGENTS_COMMANDS_0_4_0 + sp.AGENTS_COMMANDS_0_5_0 + "\nMine.\n"),
                           (sp.AGENTS_COMMANDS_0_4_0 + "Use sp.py add.\n", sp.AGENTS_COMMANDS_0_4_0 + "Use sp.py add.\n"),
                           ("# keys\nMy own file.\n", "# keys\nMy own file.\n")):
            self.make("nex", makefile=sp.makefile_text("keys", "nex", "0.4.0"))
            self.write("AGENTS.md", text)
            status, out = self.run_tool("--yes", target="0.5.0")
            self.assertEqual(status, 0, out)
            self.assertEqual(self.read("AGENTS.md"), want)

    # -- the Makefile ---------------------------------------------------------

    def test_unedited_makefile_becomes_the_new_template(self):
        for build_type, name in (("nex", "keys"), ("dotn", "mytool")):
            self.make(build_type, name)
            status, text = self.run_tool("--yes")
            self.assertEqual(status, 0, text)
            self.assertEqual(self.read("Makefile"), sp.makefile_text(name, build_type, NEW))
            self.assertIn("no conflicts", text)

    def test_makefile_without_marker_already_in_the_new_layout(self):
        # sp.py new wrote the 0.1.1 template without the marker line before the marker existed.
        old = sp_upgrade.makefile_0_1_1("keys", "nex", "0.1.1")
        self.make(makefile=sp_upgrade.MARKER.sub("", old).replace("rules.\n\n\n", "rules.\n\n", 1))
        status, text = self.run_tool("--yes")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("Makefile"), sp.makefile_text("keys", "nex", NEW))

    def test_edits_are_kept(self):
        old = sp_upgrade.makefile_0_1_0("keys", "nex", "0.1.0")
        edited = old.replace("zpragma.inc banks.mk Makefile", "zpragma.inc banks.mk Makefile src/extra.inc")
        edited = edited.replace(".DELETE_ON_ERROR:\n", ".DELETE_ON_ERROR:\n\nrun:\n\t./run.sh\n")
        self.make(makefile=edited)
        status, text = self.run_tool("--yes")
        self.assertEqual(status, 0, text)
        expected = sp.makefile_text("keys", "nex", NEW)
        expected = expected.replace("zpragma.inc banks.mk Makefile", "zpragma.inc banks.mk Makefile src/extra.inc")
        expected = expected.replace(".DELETE_ON_ERROR:\n", ".DELETE_ON_ERROR:\n\nrun:\n\t./run.sh\n")
        self.assertEqual(self.read("Makefile"), expected)

    def test_overlapping_edit_is_a_conflict_that_yes_refuses(self):
        old = sp_upgrade.makefile_0_1_0("keys", "nex", "0.1.0")
        self.make(makefile=old.replace("TMP_DIR := $(BUILD_DIR)/tmp", "TMP_DIR := $(BUILD_DIR)/obj"))
        before = self.read("Makefile")
        status, text = self.run_tool("--yes")
        self.assertEqual(status, 1, text)
        self.assertIn("conflicts at Makefile:", text)
        self.assertIn("Nothing was written", text)
        self.assertEqual(self.read("Makefile"), before)

        status, text = self.run_tool("--yes", "--write-conflicts")
        self.assertEqual(status, 0, text)
        after = self.read("Makefile")
        ranges = sp_upgrade.conflict_ranges(after)
        self.assertEqual(len(ranges), 1)
        self.assertIn("Makefile:%d-%d" % ranges[0], text)
        self.assertIn("<<<<<<< yours\n", after)
        self.assertIn(">>>>>>> framework 0.1.1\n", after)
        self.assertEqual(sp_upgrade.project_version(after), "0.1.0")
        self.assertEqual(sp_upgrade.pending_version(after), "0.1.1")
        self.assertIn("stays at framework 0.1.0", text)

        # Run again with the conflict still there: an error, nothing written.
        status, text = self.run_tool("--yes")
        self.assertEqual(status, 1, text)
        self.assertIn("upgrade to 0.1.1 is not finished", text)
        self.assertIn("Makefile:%d-%d" % ranges[0], text)
        self.assertEqual(self.read("Makefile"), after)

        # Fix the conflict by keeping the framework's lines, then run again: the
        # upgrade records 0.1.1 and runs the later steps to the new version.
        lines, keep, fixed = after.splitlines(True), True, []
        for line in lines:
            if line.startswith("<<<<<<< "):
                keep = False
            elif line.startswith("======="):
                keep = True
            elif not line.startswith(">>>>>>> ") and keep:
                fixed.append(line)
        self.write("Makefile", "".join(fixed))
        status, text = self.run_tool("--yes")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("Makefile"), sp.makefile_text("keys", "nex", NEW))
        self.assertIsNone(sp_upgrade.pending_version(self.read("Makefile")))

    def test_dry_run_writes_nothing(self):
        self.make()
        before = self.read("Makefile")
        status, text = self.run_tool("--dry-run")
        self.assertEqual(status, 0, text)
        self.assertIn("Dry run: an upgrade from 0.1.0 to %s is pending" % NEW, text)
        self.assertIn("+TMP_DIR := $(OUT_DIR)/tmp", text)
        self.assertEqual(self.read("Makefile"), before)
        self.assertEqual(sorted(os.listdir(self.root)), ["Makefile", "banks.mk", "src"])

    def test_already_current(self):
        self.make(makefile=sp.makefile_text("keys", "nex", NEW))
        before = self.read("Makefile")
        status, text = self.run_tool()
        self.assertEqual(status, 0, text)
        self.assertEqual(text.count("\n"), 1, text)
        self.assertIn("is at framework %s" % NEW, text)
        self.assertEqual(self.read("Makefile"), before)

    def test_new_project_is_current_with_the_framework(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(sp.main(["-C", self.tmp.name, "new", "fresh", "--empty", "--lib-path", FRAMEWORK]), 0)
        self.root = os.path.join(self.tmp.name, "fresh")
        status, text = self.run_tool(target=sp.framework_version())
        self.assertEqual(status, 0, text)
        self.assertIn("Nothing to do", text)

    def test_the_examples_are_current_with_the_framework(self):
        folder = os.path.join(FRAMEWORK, "examples")
        for name in sorted(os.listdir(folder)):
            makefile = os.path.join(folder, name, "Makefile")
            if os.path.isfile(makefile):
                with self.subTest(name), open(makefile) as f:
                    self.assertEqual(sp_upgrade.project_version(f.read()), sp.framework_version())

    def test_newer_marker_is_an_error(self):
        self.make(makefile=sp.makefile_text("keys", "nex", "9.0.0"))
        status, text = self.run_tool()
        self.assertEqual(status, 1)
        self.assertIn("newer than this framework", text)

    def test_no_name_is_an_error(self):
        self.make(makefile="all:\n\ttrue\n", folder="1bad")
        status, text = self.run_tool()
        self.assertEqual(status, 1)
        self.assertIn("cannot tell the program name", text)

    # -- the question -----------------------------------------------------------

    def test_no_answer_writes_nothing(self):
        self.make()
        before = self.read("Makefile")
        status, text = self.run_tool(answer="")
        self.assertEqual(status, 1, text)
        self.assertIn("Nothing was written", text)
        self.assertEqual(self.read("Makefile"), before)
        status, text = self.run_tool(answer="y")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("Makefile"), sp.makefile_text("keys", "nex", NEW))

    # -- colour -----------------------------------------------------------------

    def test_colour_only_on_a_terminal_without_no_color(self):
        self.make()
        env = {k: v for k, v in os.environ.items() if k != "NO_COLOR"}
        with mock.patch.dict(os.environ, env, clear=True):
            _, plain = self.run_tool("--dry-run")
            _, tty = self.run_tool("--dry-run", out=TtyOut())
        with mock.patch.dict(os.environ, {"NO_COLOR": "1"}):
            _, no_color = self.run_tool("--dry-run", out=TtyOut())
        self.assertNotIn("\x1b[", plain)
        self.assertNotIn("\x1b[", no_color)
        self.assertIn("\x1b[31m-TMP_DIR := $(BUILD_DIR)/tmp\x1b[0m", tty)
        self.assertIn("\x1b[32m+TMP_DIR := $(OUT_DIR)/tmp\x1b[0m", tty)
        self.assertEqual(plain, no_color)

    # -- the old paths report ---------------------------------------------------

    def test_old_paths_report(self):
        self.make()
        self.write("test/run.sh", "#!/bin/sh\nmame -nex build/keys.nex\ngrep x build/tmp/keys.map\n")
        self.write("docs/notes.md", "Release: build/keys-release.nex\nNew: build/debug/keys.nex\nRides: build/keys.rid\n")
        self.write("tools/extra.mk", "OBJ := $(BUILD_DIR)/tmp-test/a.o\n")
        self.write("build/stale.txt", "build/keys.nex\n")
        self.write("lib/fw/readme.txt", "build/keys.nex\n")
        self.write("sub/banks.mk", "SP_TYPE := nex\n")
        self.write("sub/notes.txt", "build/keys.nex\n")
        before = {rel: self.read(rel) for rel in ("test/run.sh", "docs/notes.md", "tools/extra.mk")}
        status, text = self.run_tool("--yes")
        self.assertEqual(status, 0, text)
        report = text.split("Old build paths", 1)[1]
        self.assertIn("docs/notes.md:1: Release: build/keys-release.nex", report)
        self.assertIn("test/run.sh:2: mame -nex build/keys.nex", report)
        self.assertIn("test/run.sh:3: grep x build/tmp/keys.map", report)
        self.assertIn("tools/extra.mk:1: OBJ := $(BUILD_DIR)/tmp-test/a.o", report)
        for absent in ("docs/notes.md:2", "docs/notes.md:3", "build/", "lib/", "sub/", "Makefile:"):
            self.assertNotIn("\n  " + absent, report)
        for rel, text_before in before.items():
            self.assertEqual(self.read(rel), text_before)

class StepTests(unittest.TestCase):
    """The step machinery, with a step for a made-up version after NEW."""

    LATER = "%s.%d" % (NEW.rsplit(".", 1)[0], int(NEW.rsplit(".", 1)[1]) + 1)

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = os.path.join(self.tmp.name, "keys")
        files = {"banks.mk": "SP_TYPE := nex\nSP_LIB := %s\nSP_BANK_NAMES :=\nSP_PAGE_NAMES :=\n" % FRAMEWORK,
                 "Makefile": sp_upgrade.makefile_0_1_0("keys", "nex", "0.1.0"),
                 "src/main.c": "void f(void)\n{\n    sp_old(1);\n    sp_maybe(2);\n}\n",
                 "src/gfx/draw.h": "void sp_old(int);\n",
                 "test/run.sh": "#!/bin/sh\necho sp_old\n",
                 "lib/gitinit2gameshit/src/x.c": "sp_old(1);\n",
                 "build/debug/tmp/main.c": "sp_old(1);\n"}
        for rel, text in files.items():
            path = os.path.join(self.root, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w") as f:
                f.write(text)
        os.chmod(os.path.join(self.root, "test/run.sh"), 0o755)
        self.order = []

        def later(up):
            self.order.append((up.version, up.step))
            up.rewrite(r"\bsp_old\b", "sp_new", globs=("*.c", "*.h"))
            up.rewrite(r"sp_maybe\((\w+)\)", r"sp_maybe(\1, 0)", globs=("*.c",), certain=False)
            up.find([r"\bsp_old\b"], "Names to change by hand:")

        def first(up):
            self.order.append((up.version, up.step))
            sp_upgrade.step_0_1_1(up)

        steps = [{"version": NEW, "title": "the Makefile", "fn": first},
                 {"version": self.LATER, "title": "sp_old is now sp_new", "fn": later}]
        patcher = mock.patch.object(sp_upgrade, "STEPS", steps)
        patcher.start()
        self.addCleanup(patcher.stop)

    def read(self, rel):
        with open(os.path.join(self.root, rel)) as f:
            return f.read()

    def run_tool(self, *argv, target=None):
        out = io.StringIO()
        with mock.patch.object(sp_upgrade, "current_version", lambda: target or self.LATER), \
                contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
            status = sp_upgrade.main(["-C", self.root] + list(argv))
        return status, out.getvalue()

    def test_steps_run_in_order_and_edits_go_through_the_same_checks(self):
        before = self.read("src/main.c")
        status, text = self.run_tool("--dry-run")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.order, [("0.1.0", NEW), (NEW, self.LATER)])
        for rel in ("Makefile", "src/main.c", "src/gfx/draw.h"):
            self.assertIn("--- %s\n" % rel, text)
        self.assertNotIn("--- lib/", text)
        self.assertNotIn("--- build/", text)
        self.assertNotIn("--- test/run.sh", text)
        self.assertIn("test/run.sh:2: echo sp_old", text)
        self.assertEqual(self.read("src/main.c"), before)

        status, text = self.run_tool("--yes")
        self.assertEqual(status, 1, text)
        self.assertIn("conflicts at src/main.c:4-8", text)
        self.assertEqual(self.read("src/main.c"), before)
        self.assertEqual(sp_upgrade.project_version(self.read("Makefile")), "0.1.0")

        status, text = self.run_tool("--yes", "--write-conflicts")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("src/main.c"),
                         "void f(void)\n{\n    sp_new(1);\n<<<<<<< yours\n    sp_maybe(2);\n=======\n"
                         "    sp_maybe(2, 0);\n>>>>>>> framework %s\n}\n" % self.LATER)
        self.assertEqual(self.read("src/gfx/draw.h"), "void sp_new(int);\n")
        self.assertEqual(self.read("lib/gitinit2gameshit/src/x.c"), "sp_old(1);\n")
        self.assertEqual(self.read("build/debug/tmp/main.c"), "sp_old(1);\n")
        self.assertEqual(sp_upgrade.project_version(self.read("Makefile")), "0.1.0")
        self.assertEqual(sp_upgrade.pending_version(self.read("Makefile")), self.LATER)

    def test_only_steps_after_the_project_version_run(self):
        with open(os.path.join(self.root, "Makefile"), "w") as f:
            f.write(sp.makefile_text("keys", "nex", NEW))
        status, text = self.run_tool("--dry-run")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.order, [(NEW, self.LATER)])

    def test_a_version_without_steps_only_moves_the_marker(self):
        with open(os.path.join(self.root, "Makefile"), "w") as f:
            f.write(sp.makefile_text("keys", "nex", self.LATER))
        later = "%s.%d" % (self.LATER.rsplit(".", 1)[0], int(self.LATER.rsplit(".", 1)[1]) + 1)
        status, text = self.run_tool("--yes", target=later)
        self.assertEqual(status, 0, text)
        self.assertEqual(self.order, [])
        self.assertEqual(self.read("Makefile"), sp.makefile_text("keys", "nex", later))

    def test_a_written_script_keeps_its_mode(self):
        def edit_script(up):
            up.rewrite(r"echo sp_old", "echo sp_new", globs=("*.sh",))
        with mock.patch.object(sp_upgrade, "STEPS", [{"version": self.LATER, "title": "t", "fn": edit_script}]):
            with open(os.path.join(self.root, "Makefile"), "w") as f:
                f.write(sp.makefile_text("keys", "nex", NEW))
            status, text = self.run_tool("--yes")
        self.assertEqual(status, 0, text)
        self.assertEqual(self.read("test/run.sh"), "#!/bin/sh\necho sp_new\n")
        self.assertTrue(os.access(os.path.join(self.root, "test/run.sh"), os.X_OK))


if __name__ == "__main__":
    unittest.main()
