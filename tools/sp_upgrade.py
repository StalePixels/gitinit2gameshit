#!/usr/bin/env python3
"""sp_upgrade.py: upgrades a project made with sp.py to this framework's version.

A project's framework version is the marker line in its Makefile: sp.py new
writes it, and this tool writes it again after an upgrade. A Makefile without
the line is at 0.1.0. The tool runs every upgrade step after the project's
version, up to the framework's VERSION, in order. It shows each file it would
change as a diff, and writes nothing without a yes. Run "sp_upgrade.py --help",
or read docs/tools.md.

Python 3.9 or later, standard library only. The Makefile merge needs git.

To add a step: write a function that takes an Upgrade and decorate it with
@step("VERSION", "what changed"). See "Upgrade steps" at the end of the file.
"""

import argparse
import difflib
import fnmatch
import os
import re
import shutil
import subprocess
import sys
import tempfile

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TOOLS_DIR)

import sp  # noqa: E402
from sp import SpError  # noqa: E402

PROG = "sp_upgrade.py"
FIRST_VERSION = "0.1.0"          # the version of a Makefile with no marker line
MARKER = re.compile(r"^# gitinit2gameshit (\d+\.\d+\.\d+):.*$", re.M)
MARKER_LINE = re.compile(r"^# gitinit2gameshit \d+\.\d+\.\d+:.*(?:\n|\Z)", re.M)
VERSION_TEXT = re.compile(r"^\d+\.\d+\.\d+$")
# The marker of an upgrade written with its conflicts: the project stays at its
# old version until the conflicts are fixed and the tool runs again.
PENDING = re.compile(r"^# gitinit2gameshit \d+\.\d+\.\d+:.* Upgrading to (\d+\.\d+\.\d+):", re.M)
CONFLICT_START, CONFLICT_MID, CONFLICT_END = "<<<<<<< ", "=======", ">>>>>>> "

# Never searched or changed: build output at any depth, git, and vendored trees.
# lib/ is skipped at the project's top only; so is any folder that is a git
# checkout of its own (a submodule) or a project of its own (it has banks.mk).
SKIP_DIRS = {"build", ".git", "node_modules", "__pycache__", ".venv", "venv"}
SKIP_TOP_DIRS = {"lib"}
MAX_FILE_SIZE = 1 << 20          # bigger files are data, not sources


def current_version():
    """The version the tool upgrades to: the framework's VERSION."""
    return sp.framework_version()


def version_key(version):
    return tuple(int(x) for x in version.split("."))


# ---------------------------------------------------------------------------
# Makefile templates: the merge bases
# ---------------------------------------------------------------------------
#
# A Makefile merge takes the template of the project's version as its base and
# the template of the step's version as theirs, and the project's Makefile as
# ours. The newest template is sp.py's own (sp.makefile_text), introduced at
# sp.MAKEFILE_TEMPLATE. OLD_TEMPLATES keeps every older one, by the version
# that introduced it. A template function takes (name, build type, version).
#
# Before sp.py's template changes: copy its MAKEFILE_COMMON, MAKEFILE_NEX and
# MAKEFILE_DOTN here as MAKEFILE_<version>_*, for the version in
# sp.MAKEFILE_TEMPLATE, with a function that formats them as sp.makefile_text
# does, and add that function to OLD_TEMPLATES. Then change the template and
# MAKEFILE_TEMPLATE in sp.py, and add a step that calls merge_makefile().

MAKEFILE_0_1_0_COMMON = r"""# Makefile for {name}. This file is yours to edit; sp.py never changes it.
# sp.py keeps banks.mk: the framework's path and the banks with their build rules.

NAME := {name}
BUILD_DIR := build
TMP_DIR := $(BUILD_DIR)/tmp

# A file list and every file it names. Paths in a .lst are relative to the .lst.
# Defined before banks.mk: make expands a rule's prerequisites when it reads the rule.
sp_lst_files = $(1) $(addprefix $(dir $(1)),$(shell cat $(1)))

# A change to a header (the project's or the framework's), the pragmas or the build
# files compiles everything again. SP_LIB is set in banks.mk, so DEPS uses =, not :=.
DEPS = $(wildcard src/*.h src/*/*.h $(SP_LIB)/src/*/*.h) zpragma.inc banks.mk Makefile

# banks.mk has rules of its own, so name the default target first.
.DEFAULT_GOAL := all
include banks.mk

# z88dk runs in its Docker image. The project, and the framework when it is
# outside the project, are mounted at the same paths as on the host.
Z88DK_IMAGE ?= z88dk/z88dk:latest
SP_LIB_ABS := $(abspath $(SP_LIB))
SP_LIB_MOUNT := $(if $(filter $(CURDIR)/%,$(SP_LIB_ABS)),,-v $(SP_LIB_ABS):$(SP_LIB_ABS))
Z88DK_RUN = docker run --rm --user $(shell id -u):$(shell id -g) -e HOME=/tmp \
	-v $(CURDIR):$(CURDIR) $(SP_LIB_MOUNT) -w $(1) $(Z88DK_IMAGE)

# make prints one short line per step; make V=1 prints the full commands.
ifeq ($(V),1)
Q :=
SAY := @true
else
Q := @
SAY := @echo
endif

CC = $(call Z88DK_RUN,$(CURDIR)) zcc
# OPT_FLAGS is empty in every build except make release, which sets the deeper
# register allocator search. That search makes compiling much slower.
OPT_FLAGS ?=
CFLAGS = +zxn -vn {startup} -clib=sdcc_iy -SO3 --opt-code-size $(OPT_FLAGS) \
	-I$(SP_LIB_ABS)/src -pragma-include:$(CURDIR)/zpragma.inc $(SP_PRAGMAS){defines}

.PHONY: all release dirs clean
all: {target}

# A release build compiles everything again, with the deeper allocator search.
release:
	$(Q)$(MAKE) clean
	$(Q)$(MAKE) all OPT_FLAGS=--max-allocs-per-node200000

dirs:
	$(Q)mkdir -p $(TMP_DIR)

$(TMP_DIR)/main.o: $(call sp_lst_files,src/main.lst) $(SP_ASSETS_main) $(DEPS) | dirs
	$(SAY) "  CC    main memory (src/main.lst)"
	$(Q)$(CC) $(CFLAGS) -c @src/main.lst -o$@

"""

MAKEFILE_0_1_0_NEX = r"""# The link runs inside TMP_DIR, where appmake writes the NEX and the bank files.
$(BUILD_DIR)/$(NAME).nex: $(TMP_DIR)/main.o $(SP_BANK_OBJS)
	$(SAY) "  LINK  $@"
	$(Q)rm -f $(TMP_DIR)/$(NAME)_*.bin
	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m main.o $(notdir $(SP_BANK_OBJS)) \
		-o$(NAME) -create-app -subtype=nex -Cz"--clean --fullsize --main-fence 0xC000"
	$(Q)mv $(TMP_DIR)/$(NAME).nex $@

clean:
	rm -rf $(BUILD_DIR) zcc_opt.def

.DELETE_ON_ERROR:
"""

MAKEFILE_0_1_0_DOTN = r"""# appmake names a dot command from the first 8 characters of -o, in capitals,
# so the link runs inside TMP_DIR. Main memory ends below the stack (zpragma.inc).
$(BUILD_DIR)/$(NAME): $(TMP_DIR)/main.o $(SP_BANK_OBJS)
	$(SAY) "  LINK  $@"
	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m main.o $(notdir $(SP_BANK_OBJS)) \
		-o$(NAME) -create-app -subtype=dotn -Cz"--fullsize --main-fence 0xBBD8"
	$(Q)mv $(TMP_DIR)/$(NAME) $@

clean:
	rm -rf $(BUILD_DIR) zcc_opt.def

.DELETE_ON_ERROR:
"""


def makefile_0_1_0(name, build_type, version):
    """The Makefile that sp.py new wrote at 0.1.0. It had no marker line."""
    nex = build_type == "nex"
    return MAKEFILE_0_1_0_COMMON.format(
        name=name,
        startup="-startup=1" if nex else "-startup=30",
        defines="" if nex else " -Ddotn",
        target="$(BUILD_DIR)/$(NAME).nex" if nex else "$(BUILD_DIR)/$(NAME)") \
        + (MAKEFILE_0_1_0_NEX if nex else MAKEFILE_0_1_0_DOTN)

MAKEFILE_0_1_1_COMMON = r"""# Makefile for {name}. This file is yours to edit; sp.py never changes it.
# sp.py keeps banks.mk: the framework's path and the banks with their build rules.
{marker}

NAME := {name}
BUILD_DIR := build

# Each build type, debug or release, has its own folder in build/, with its
# objects and the link's files in tmp/. A change of type never needs make clean:
# each type builds only what changed in its own folder. make release sets it.
BUILD_TYPE ?= debug
ifeq ($(filter debug release,$(BUILD_TYPE)),)
$(error BUILD_TYPE is debug or release, not $(BUILD_TYPE))
endif
OUT_DIR := $(BUILD_DIR)/$(BUILD_TYPE)
TMP_DIR := $(OUT_DIR)/tmp

# A file list and every file it names. Paths in a .lst are relative to the .lst.
# Defined before banks.mk: make expands a rule's prerequisites when it reads the rule.
sp_lst_files = $(1) $(addprefix $(dir $(1)),$(shell cat $(1)))

# A change to a header (the project's or the framework's), the pragmas or the build
# files compiles everything again. SP_LIB is set in banks.mk, so DEPS uses =, not :=.
DEPS = $(wildcard src/*.h src/*/*.h $(SP_LIB)/src/*/*.h) zpragma.inc banks.mk Makefile

# banks.mk has rules of its own, so name the default target first.
.DEFAULT_GOAL := all
include banks.mk

# z88dk runs in its Docker image. The project, and the framework when it is
# outside the project, are mounted at the same paths as on the host.
Z88DK_IMAGE ?= z88dk/z88dk:latest
SP_LIB_ABS := $(abspath $(SP_LIB))
SP_LIB_MOUNT := $(if $(filter $(CURDIR)/%,$(SP_LIB_ABS)),,-v $(SP_LIB_ABS):$(SP_LIB_ABS))
Z88DK_RUN = docker run --rm --user $(shell id -u):$(shell id -g) -e HOME=/tmp \
	-v $(CURDIR):$(CURDIR) $(SP_LIB_MOUNT) -w $(1) $(Z88DK_IMAGE)

# make prints one short line per step; make V=1 prints the full commands.
ifeq ($(V),1)
Q :=
SAY := @true
else
Q := @
SAY := @echo
endif

CC = $(call Z88DK_RUN,$(CURDIR)) zcc
# The release build sets the deeper register allocator search. That search makes
# compiling much slower.
OPT_FLAGS := $(if $(filter release,$(BUILD_TYPE)),--max-allocs-per-node200000)
CFLAGS = +zxn -vn {startup} -clib=sdcc_iy -SO3 --opt-code-size $(OPT_FLAGS) \
	-I$(SP_LIB_ABS)/src -pragma-include:$(CURDIR)/zpragma.inc $(SP_PRAGMAS){defines}

.PHONY: all release dirs clean
all: {target}

release:
	$(Q)$(MAKE) all BUILD_TYPE=release

dirs:
	$(Q)mkdir -p $(TMP_DIR)

$(TMP_DIR)/main.o: $(call sp_lst_files,src/main.lst) $(SP_ASSETS_main) $(DEPS) | dirs
	$(SAY) "  CC    main memory (src/main.lst)"
	$(Q)$(CC) $(CFLAGS) -c @src/main.lst -o$@

"""

MAKEFILE_0_1_1_NEX = r"""# The link runs inside TMP_DIR, where appmake writes the NEX and the bank files.
$(OUT_DIR)/$(NAME).nex: $(TMP_DIR)/main.o $(SP_BANK_OBJS)
	$(SAY) "  LINK  $@"
	$(Q)rm -f $(TMP_DIR)/$(NAME)_*.bin
	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m main.o $(notdir $(SP_BANK_OBJS)) \
		-o$(NAME) -create-app -subtype=nex -Cz"--clean --fullsize --main-fence 0xC000"
	$(Q)mv $(TMP_DIR)/$(NAME).nex $@

clean:
	rm -rf $(BUILD_DIR) zcc_opt.def

.DELETE_ON_ERROR:
"""

MAKEFILE_0_1_1_DOTN = r"""# appmake names a dot command from the first 8 characters of -o, in capitals,
# so the link runs inside TMP_DIR. Main memory ends below the stack (zpragma.inc).
$(OUT_DIR)/$(NAME): $(TMP_DIR)/main.o $(SP_BANK_OBJS)
	$(SAY) "  LINK  $@"
	$(Q)$(call Z88DK_RUN,$(abspath $(TMP_DIR))) zcc $(CFLAGS) -m main.o $(notdir $(SP_BANK_OBJS)) \
		-o$(NAME) -create-app -subtype=dotn -Cz"--fullsize --main-fence 0xBBD8"
	$(Q)mv $(TMP_DIR)/$(NAME) $@

clean:
	rm -rf $(BUILD_DIR) zcc_opt.def

.DELETE_ON_ERROR:
"""


def makefile_0_1_1(name, build_type, version):
    """The Makefile that sp.py new wrote from 0.1.1."""
    nex = build_type == "nex"
    return MAKEFILE_0_1_1_COMMON.format(
        name=name,
        marker=sp.version_marker(version),
        startup="-startup=1" if nex else "-startup=30",
        defines="" if nex else " -Ddotn",
        target="$(OUT_DIR)/$(NAME).nex" if nex else "$(OUT_DIR)/$(NAME)") \
        + (MAKEFILE_0_1_1_NEX if nex else MAKEFILE_0_1_1_DOTN)


OLD_TEMPLATES = {
    "0.1.0": makefile_0_1_0,
    "0.1.1": makefile_0_1_1,
}


def template_at(version):
    """The Makefile template that sp.py new used at framework `version`."""
    templates = dict(OLD_TEMPLATES)
    templates[sp.MAKEFILE_TEMPLATE] = sp.makefile_text
    found = None
    for v in sorted(templates, key=version_key):
        if version_key(v) <= version_key(version):
            found = templates[v]
    if found is None:
        raise SpError("no Makefile template is known for version %s" % version)
    return found


# ---------------------------------------------------------------------------
# The upgrade: the steps' view of the project, and their edits
# ---------------------------------------------------------------------------

STEPS = []


def step(version, title):
    """Register an upgrade step: the changes that framework `version` needs in a
    project. The function takes an Upgrade and proposes its edits through it."""
    def wrap(fn):
        STEPS.append({"version": version, "title": title, "fn": fn})
        STEPS.sort(key=lambda s: version_key(s["version"]))
        return fn
    return wrap


class Upgrade:
    """One upgrade of a project, from `start` to `target`. Steps read files and
    propose new texts through it; nothing reaches the disk until write().

    For a step:
      name, type        the program name and the build type (nex or dotn)
      version           the project's version before this step
      step              this step's version
      files(globs)      the project's own text files, as paths relative to its root
      read(path)        a file's text, with the edits of earlier steps
      propose(path, t)  a new text for a file
      merge_makefile()  merge the Makefile templates of `version` and `step`
                        into the project's Makefile
      rewrite(...)      replace a pattern in the project's files
      find(...)         report the lines that match patterns, change nothing
    """

    def __init__(self, root, name, build_type, start, target):
        self.root = root
        self.name = name
        self.type = build_type
        self.start = start
        self.target = target
        self.version = start
        self.step = start
        self.steps = []
        self.original = {}     # path -> text on disk
        self.text = {}         # path -> text with the proposed edits
        self.reports = []      # (title, note, [(path, line number, line)])
        self._files = None

    # -- reading ------------------------------------------------------------

    def files(self, globs=None):
        """The project's own text files, sorted, as paths relative to its root:
        no build output, no lib/, no git checkout or project inside it, no
        binary file, nothing over MAX_FILE_SIZE. globs filter the file name,
        for example ("*.c", "*.h")."""
        if self._files is None:
            self._files = sorted(self._walk())
        return [f for f in self._files
                if not globs or any(fnmatch.fnmatch(os.path.basename(f), g) for g in globs)]

    def _walk(self):
        for d, dirs, names in os.walk(self.root):
            top = d == self.root
            keep = []
            for x in dirs:
                p = os.path.join(d, x)
                if x in SKIP_DIRS or (top and x in SKIP_TOP_DIRS) or os.path.islink(p) \
                        or os.path.exists(os.path.join(p, ".git")) \
                        or os.path.isfile(os.path.join(p, sp.BANKS_MK)):
                    continue
                keep.append(x)
            dirs[:] = keep
            for n in names:
                p = os.path.join(d, n)
                if n.endswith(".sp-tmp") or os.path.islink(p) or os.path.getsize(p) > MAX_FILE_SIZE:
                    continue
                rel = os.path.relpath(p, self.root)
                if self._load(rel):
                    yield rel

    def _load(self, rel):
        """Read a file into the cache. False for a binary or non-UTF-8 file."""
        if rel in self.text:
            return True
        try:
            with open(os.path.join(self.root, rel), "rb") as f:
                data = f.read()
        except OSError:
            return False
        if b"\0" in data[:8192]:
            return False
        try:
            text = data.decode("utf-8")
        except UnicodeDecodeError:
            return False
        self.original[rel] = self.text[rel] = text
        return True

    def read(self, rel):
        if not self._load(rel):
            raise SpError("%s cannot be read as a text file" % rel)
        return self.text[rel]

    # -- proposing edits ----------------------------------------------------

    def propose(self, rel, text):
        self.read(rel)
        self.text[rel] = text

    def merge_makefile(self):
        """Three-way merge with git merge-file: base is the template of the
        project's version, ours the project's Makefile, theirs the template of
        this step. Edits that overlap give conflict markers. The marker line
        takes no part in the merge: run() puts it back at the end of the
        comment block at the top."""
        base = strip_marker(template_at(self.version)(self.name, self.type, self.step))
        ours = strip_marker(self.read("Makefile"))
        theirs = strip_marker(template_at(self.step)(self.name, self.type, self.step))
        self.propose("Makefile", merge_file(ours, base, theirs, "yours", "framework " + self.step))

    def rewrite(self, pattern, replacement, globs=None, certain=True):
        """Replace `pattern` with `replacement` (as re.sub takes them) in the
        project's files that `globs` select. With certain=False, an edit is not
        made outright: each changed line is put between conflict markers, the
        project's line first and the new one second, for the user to choose.
        Returns the paths changed."""
        rx = re.compile(pattern) if isinstance(pattern, str) else pattern
        changed = []
        for rel in self.files(globs):
            text = self.read(rel)
            if not rx.search(text):
                continue
            new = rx.sub(replacement, text) if certain else self._marked(rx, replacement, text)
            if new != text:
                self.propose(rel, new)
                changed.append(rel)
        return changed

    def _marked(self, rx, replacement, text):
        spans = []                                  # whole lines that hold a match
        for m in rx.finditer(text):
            start = text.rfind("\n", 0, m.start()) + 1
            end = text.find("\n", max(m.end() - 1, m.start()))
            end = len(text) if end < 0 else end + 1
            if spans and start < spans[-1][1]:
                spans[-1] = (spans[-1][0], max(end, spans[-1][1]))
            else:
                spans.append((start, end))
        out, pos = [], 0
        for start, end in spans:
            old = text[start:end]
            new = rx.sub(replacement, old)
            out.append(text[pos:start])
            if new == old:
                out.append(old)
            else:
                out.append("%syours\n%s%s\n%s%sframework %s\n"
                           % (CONFLICT_START, with_newline(old), CONFLICT_MID, with_newline(new),
                              CONFLICT_END, self.step))
            pos = end
        out.append(text[pos:])
        return "".join(out)

    def find(self, patterns, title, note="", globs=None, skip=()):
        """Report every line of the project's files that matches one of
        `patterns`, under `title`. Nothing is changed."""
        rxs = [re.compile(p) if isinstance(p, str) else p for p in patterns]
        hits = []
        for rel in self.files(globs):
            if rel in skip:
                continue
            for i, line in enumerate(self.read(rel).splitlines(), 1):
                if any(r.search(line) for r in rxs):
                    hits.append((rel, i, line.strip()))
        self.reports.append((title, note, hits))
        return hits

    # -- the result ---------------------------------------------------------

    def run(self):
        for s in STEPS:
            if version_key(self.start) < version_key(s["version"]) <= version_key(self.target):
                self.step = s["version"]
                s["fn"](self)
                self.steps.append(s)
                self.version = s["version"]
                # A later step merges into the files that this one wrote, so
                # its conflicts are fixed first: the upgrade stops at this step.
                if any(self.conflicts(rel) for rel in self.changed()):
                    self.target = s["version"]
                    break
        self.step = self.target
        marker = sp.version_marker(self.target)
        if any(self.conflicts(rel) for rel in self.changed()):
            marker = pending_marker(self.start, self.target)
        self.propose("Makefile", set_marker(self.read("Makefile"), marker))

    def changed(self):
        """The paths whose text changes, the Makefile first."""
        paths = sorted(p for p in self.text if self.text[p] != self.original[p])
        return sorted(paths, key=lambda p: p != "Makefile")

    def conflicts(self, rel):
        return conflict_ranges(self.text[rel])

    def write(self):
        for rel in self.changed():
            write_text(os.path.join(self.root, rel), self.text[rel])


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def with_newline(text):
    return text if text.endswith("\n") else text + "\n"


def strip_marker(text):
    return MARKER_LINE.sub("", text, count=1)


def set_marker(text, marker):
    """`text` with its marker line replaced by `marker`. With no marker line,
    the marker goes at the end of the comment block at the top."""
    if MARKER.search(text):
        return MARKER.sub(lambda m: marker, text, count=1)
    lines = text.splitlines(True)
    i = 0
    while i < len(lines) and lines[i].startswith("#"):
        i += 1
    return "".join(lines[:i] + [marker + "\n"] + lines[i:])


def pending_marker(version, target):
    """The marker of a project at `version` with an upgrade to `target` written
    with its conflicts."""
    return "%s Upgrading to %s: fix the conflicts, then run %s again." % (sp.version_marker(version), target, PROG)


def pending_version(makefile_text):
    """The version of an upgrade written with its conflicts, or None."""
    m = PENDING.search(makefile_text)
    return m.group(1) if m else None


def project_version(makefile_text):
    m = MARKER.search(makefile_text)
    return m.group(1) if m else FIRST_VERSION


def merge_file(ours, base, theirs, ours_label, theirs_label):
    """git merge-file: the merged text. Conflicts are left marked in it."""
    with tempfile.TemporaryDirectory(prefix="sp_upgrade") as d:
        paths = []
        for n, text in (("ours", ours), ("base", base), ("theirs", theirs)):
            paths.append(os.path.join(d, n))
            with open(paths[-1], "w", newline="") as f:
                f.write(text)
        try:
            r = subprocess.run(["git", "merge-file", "-p", "-L", ours_label, "-L", "base", "-L", theirs_label]
                               + paths, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        except OSError:
            raise SpError("git is needed for the Makefile merge (git merge-file). Install git.")
    if r.returncode < 0 or r.returncode >= 128:
        raise SpError("git merge-file failed: %s" % r.stderr.decode("utf-8", "replace").strip())
    return r.stdout.decode("utf-8")


def conflict_ranges(text):
    """(first line, last line) of each block between conflict markers."""
    out, start = [], None
    for i, line in enumerate(text.splitlines(), 1):
        if line.startswith(CONFLICT_START) and start is None:
            start = i
        elif line.startswith(CONFLICT_END) and start is not None:
            out.append((start, i))
            start = None
    return out


def write_text(path, text):
    """Write through a temporary file, so a failed write leaves the old file.
    The file keeps its mode, so a script stays executable."""
    tmp = path + ".sp-tmp"
    with open(tmp, "w", newline="") as f:
        f.write(text)
    if os.path.exists(path):
        shutil.copymode(path, tmp)
    os.replace(tmp, path)


def recover_name(root, makefile, build_type, version):
    """The program name sp.py new formatted the Makefile with: from the header
    line, the NAME line or the folder name, whichever valid one makes the
    template of `version` closest to the Makefile."""
    found = []
    for rx in (r"\A# Makefile for ([A-Za-z]\w*)", r"^NAME\s*:?=\s*(\S+)\s*$"):
        m = re.search(rx, makefile, re.M)
        if m:
            found.append(m.group(1))
    found.append(os.path.basename(root))
    names = []
    for n in found:
        try:
            sp.check_project_name(n, build_type)
        except SpError:
            continue
        if n not in names:
            names.append(n)
    if not names:
        raise SpError("cannot tell the program name: the Makefile has no \"# Makefile for NAME\" header and no "
                      "\"NAME := NAME\" line, and the folder name %r is not a program name. Put the NAME line "
                      "back and run %s again. Nothing was changed." % (os.path.basename(root), PROG))
    template = template_at(version)
    lines = set(makefile.splitlines())
    return min(names, key=lambda n: len(set(template(n, build_type, version).splitlines()) - lines))


def plan(start_dir, target=None):
    """The Upgrade of the project at or above start_dir, already run, or None
    when the project is at the target version."""
    project = sp.Project.find(start_dir)
    path = os.path.join(project.root, "Makefile")
    if not os.path.isfile(path):
        raise SpError("%s has no Makefile. %s upgrades a project made with sp.py new." % (project.root, PROG))
    with open(path, newline="") as f:
        makefile = f.read()
    start = project_version(makefile)
    target = target or current_version()
    if not VERSION_TEXT.match(target):
        raise SpError("the framework's VERSION %r is not MAJOR.MINOR.PATCH" % target)
    if version_key(start) > version_key(target):
        raise SpError("the Makefile says framework %s, which is newer than this framework (%s). "
                      "Use the %s of the framework the project uses." % (start, target, PROG))
    pending = pending_version(makefile)
    if start == target and not pending:
        return project, None
    name = recover_name(project.root, makefile, project.type, start)
    if pending:
        # The steps up to `pending` were written with their conflicts. When they
        # are fixed, the upgrade goes on from there.
        check = Upgrade(project.root, name, project.type, start, pending)
        left = ["%s:%d-%d" % ((rel,) + r) for rel in check.files() if check._load(rel)
                for r in conflict_ranges(check.text[rel])]
        if left:
            raise SpError("the upgrade to %s is not finished. Fix the conflicts at %s, then run %s again."
                          % (pending, ", ".join(left), PROG))
        start = pending
    up = Upgrade(project.root, name, project.type, start, target)
    up.run()
    return project, up


# ---------------------------------------------------------------------------
# Output
# ---------------------------------------------------------------------------

class Paint:
    """ANSI colour, or plain text when it is off."""
    RED, GREEN, DIM, CYAN, BOLD, CONFLICT = "31", "32", "2", "36", "1", "1;30;43"

    def __init__(self, on):
        self.on = on

    def __call__(self, code, text):
        return "\x1b[%sm%s\x1b[0m" % (code, text) if self.on else text


def use_colour(stream):
    return "NO_COLOR" not in os.environ and hasattr(stream, "isatty") and stream.isatty()


def diff_lines(rel, old, new, paint):
    out = []
    for line in difflib.unified_diff(old.splitlines(), new.splitlines(), rel, rel + " (upgraded)", lineterm=""):
        if line.startswith(("---", "+++")):
            out.append(paint(Paint.BOLD, line))
        elif line.startswith("@@"):
            out.append(paint(Paint.CYAN, line))
        elif line.startswith("+") and line[1:].startswith((CONFLICT_START, CONFLICT_MID, CONFLICT_END)):
            out.append(paint(Paint.CONFLICT, line))
        elif line.startswith("+"):
            out.append(paint(Paint.GREEN, line))
        elif line.startswith("-"):
            out.append(paint(Paint.RED, line))
        else:
            out.append(paint(Paint.DIM, line))
    return out


def ranges_text(rel, ranges):
    return ", ".join("%s:%d-%d" % (rel, a, b) for a, b in ranges)


def kind_text(build_type):
    return "NEX program" if build_type == "nex" else "dot command"


def show(up, say, paint):
    say("%s (%s): framework %s -> %s" % (up.name, kind_text(up.type), up.start, up.target))
    for s in up.steps:
        say("  %s  %s" % (s["version"], s["title"]))
    for rel in up.changed():
        say("")
        for line in diff_lines(rel, up.original[rel], up.text[rel], paint):
            say(line)
    say("")
    for rel in up.changed():
        old, new = up.original[rel].splitlines(), up.text[rel].splitlines()
        sm = difflib.SequenceMatcher(None, old, new, autojunk=False)
        added = sum(j2 - j1 for op, i1, i2, j1, j2 in sm.get_opcodes() if op in ("insert", "replace"))
        removed = sum(i2 - i1 for op, i1, i2, j1, j2 in sm.get_opcodes() if op in ("delete", "replace"))
        ranges = up.conflicts(rel)
        state = (paint(Paint.CONFLICT, "%d conflict%s" % (len(ranges), "" if len(ranges) == 1 else "s"))
                 + " at lines " + ", ".join("%d-%d" % r for r in ranges)) if ranges else "no conflicts"
        say("  %s: %s, %s, %s" % (paint(Paint.BOLD, rel), paint(Paint.GREEN, "+%d" % added),
                                  paint(Paint.RED, "-%d" % removed), state))
    for title, note, hits in up.reports:
        say("")
        say(paint(Paint.BOLD, title) + (" " + note if note else ""))
        if not hits:
            say("  none")
        for rel, i, line in hits:
            say("  %s %s" % (paint(Paint.CYAN, "%s:%d:" % (rel, i)), line[:120]))


# ---------------------------------------------------------------------------

EPILOG = """examples:
  sp_upgrade.py                     upgrade the project here, after a y/N question
  sp_upgrade.py -C path/to/project  the same for another project
  sp_upgrade.py --dry-run           show what would change; write nothing
  sp_upgrade.py --yes               write without a question (for scripts and agents)
  sp_upgrade.py --yes --write-conflicts
                                    write even with conflicts, marked for a hand fix

The project's framework version is the "# gitinit2gameshit VERSION:" line in its
Makefile; a Makefile without it is at 0.1.0. See docs/tools.md."""


def build_parser():
    parser = argparse.ArgumentParser(
        prog=PROG, epilog=EPILOG, formatter_class=argparse.RawDescriptionHelpFormatter,
        description="Upgrade a project made with sp.py to this framework's version. Shows every change "
                    "as a diff and asks before it writes.")
    parser.add_argument("-C", dest="directory", metavar="DIR",
                        help="run as if started in DIR (the project directory, or a directory inside it)")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("-n", "--dry-run", action="store_true", help="show the upgrade; write nothing")
    mode.add_argument("-y", "--yes", action="store_true", help="write without asking; refuses conflicts")
    parser.add_argument("--write-conflicts", action="store_true",
                        help="with --yes, write files that have conflicts, with conflict markers")
    return parser


def main(argv=None):
    args = build_parser().parse_args(sys.argv[1:] if argv is None else argv)
    paint = Paint(use_colour(sys.stdout))

    def say(text=""):
        print(text)

    try:
        project, up = plan(args.directory or ".")
        if up is None:
            with open(os.path.join(project.root, "Makefile")) as f:
                version = project_version(f.read())
            say("%s is at framework %s, the framework's version. Nothing to do." % (project.root, version))
            return 0
        show(up, say, paint)
        say("")
        changed = up.changed()
        conflicts = [(rel, up.conflicts(rel)) for rel in changed if up.conflicts(rel)]
        where = "; ".join(ranges_text(rel, r) for rel, r in conflicts)
        files = ", ".join(changed)
        if args.dry_run:
            say("Dry run: an upgrade from %s to %s is pending%s. Nothing was written."
                % (up.start, up.target, " (with conflicts at %s)" % where if conflicts else ""))
            return 0
        if args.yes:
            if conflicts and not args.write_conflicts:
                raise SpError("the upgrade has conflicts at %s. Nothing was written. Run without --yes to see "
                              "them and choose, or add --write-conflicts to write them with conflict markers."
                              % where)
        else:
            if conflicts:
                question = "Write %s with the conflicts marked? The project stays at framework %s until they " \
                           "are fixed. [y/N] " % (files, up.start)
            else:
                question = "Write %s and record framework %s? [y/N] " % (files, up.target)
            try:
                answer = input(question)
            except EOFError:
                answer = ""
                say("")
            if answer.strip().lower() not in ("y", "yes"):
                say("Nothing was written.")
                return 1
        up.write()
        if conflicts:
            say("Wrote %s. The project stays at framework %s until the conflicts are fixed." % (files, up.start))
            say("Fix the conflicts at %s: keep the lines you want, and delete the <<<<<<<, ======= and "
                ">>>>>>> lines. Then run %s again to record framework %s." % (where, PROG, up.target))
        else:
            say("Wrote %s. The project is at framework %s." % (files, up.target))
        return 0
    except (SpError, OSError) as e:
        sys.stdout.flush()
        print("%s: error: %s" % (PROG, e), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("\n%s: stopped. Nothing was written." % PROG, file=sys.stderr)
        return 130


# ---------------------------------------------------------------------------
# Upgrade steps
# ---------------------------------------------------------------------------
#
# One step per framework version that needs changes in a project, decorated
# with @step(VERSION, TITLE). A step proposes its edits through the Upgrade:
# merge_makefile() when the Makefile template changed, rewrite() for a pattern
# in the project's files (certain=False when an edit can be wrong, so the user
# chooses), find() to list lines the user must change by hand. Every edit then
# goes through the same diff, question, --dry-run and --yes.

@step("0.1.1", "one build folder per build type: build/debug/ and build/release/, each with tmp/")
def step_0_1_1(up):
    up.merge_makefile()
    name = re.escape(up.name)
    up.find([r"\bbuild/tmp\b", r"\$\(BUILD_DIR\)/tmp\b",
             r"\bbuild/%s(?:-\w+)?(?:\.(?:nex|map)\b|(?![\w./]))" % name, r"\$\(BUILD_DIR\)/\$\(NAME\)"],
            "Old build paths (%s does not change these files):" % PROG,
            skip=("Makefile",))



@step("0.2.0", "file lists take a library function as one @ line, and the build follows @ lines")
def step_0_2_0(up):
    up.merge_makefile()
    project = sp.Project(up.root)
    project.load()
    fw = project.framework()
    # banks.mk: the bank rules compile the files that the new Makefile works out,
    # and every page, BANK_NN_L or BANK_NN_H, is linked at 0xC000.
    up.propose(sp.BANKS_MK, project.banks_mk_text())
    # A zpragma.inc line that links a page at 0xC000 repeats what banks.mk sets.
    pages = set(p for _, p in project.pages)

    def same_as_banks_mk(m):
        return int(m.group(1)) * 2 + (m.group(2) == "H") in pages

    org = re.compile(r"[ \t]*#pragma[ \t]+(?:define|output)[ \t]+CRT_ORG_BANK_(\d+)_([LH])"
                     r"[ \t]*=[ \t]*(?:0[xX]0*[cC]000|49152)[ \t]*(?:\r?\n|$)", re.M)
    if os.path.isfile(os.path.join(up.root, "zpragma.inc")):
        text = up.read("zpragma.inc")
        up.propose("zpragma.inc", org.sub(lambda m: "" if same_as_banks_mk(m) else m.group(0), text))
    # Each line for the file of a library function that has a list becomes
    # that function's @ line. The list brings everything the function calls.
    by_path = {os.path.realpath(p): n for n, p in fw.files.items()}
    for _, rel in project.lists():
        if not os.path.isfile(os.path.join(up.root, rel)):
            continue
        lst_dir = os.path.dirname(os.path.join(up.root, rel))
        out, seen = [], set()
        for line in up.read(rel).splitlines():
            e = line.strip()
            name = None if not e or e.startswith("@") else \
                by_path.get(os.path.realpath(os.path.join(lst_dir, e)))
            if name in fw.lst:
                line = "@" + os.path.relpath(fw.lst[name], lst_dir)
                if line in seen:
                    continue
                seen.add(line)
            out.append(line)
        up.propose(rel, "".join(l + "\n" for l in out))


@step("0.3.0", "sp.py size and sp.py trk in AGENTS.md, and the addresses that SP_PTR is for")
def step_0_3_0(up):
    # The line that sp.py new wrote last in the list of commands.
    check = "- `sp.py check` compiles every framework file.\n"
    if os.path.isfile(os.path.join(up.root, "AGENTS.md")):
        text = up.read("AGENTS.md")
        if check in text and "sp.py size" not in text and "sp.py trk" not in text:
            up.propose("AGENTS.md", text.replace(check, check + sp.AGENTS_COMMANDS_0_3_0, 1))
    up.find([r"\(\s*(?:(?:const|volatile|unsigned|signed)\s+)*\w+\s*\*\s*\)\s*\(?\s*0[xX][0-9A-Fa-f]+"],
            "Addresses cast to a pointer:",
            "a program for the Next needs no change. SP_PTR (docs/mem.md) gives the same code, and an "
            "experimental desktop build needs it.", globs=("*.c", "*.h"))


@step("0.4.0", "sp.py say in AGENTS.md")
def step_0_4_0(up):
    # The lines that sp.py new or the 0.3.0 step wrote last in the list of commands.
    before = sp.AGENTS_COMMANDS_0_3_0
    if os.path.isfile(os.path.join(up.root, "AGENTS.md")):
        text = up.read("AGENTS.md")
        if before in text and "sp.py say" not in text:
            up.propose("AGENTS.md", text.replace(before, before + sp.AGENTS_COMMANDS_0_4_0, 1))


@step("0.5.0", "sp.py add in AGENTS.md")
def step_0_5_0(up):
    # The lines that sp.py new or the 0.4.0 step wrote last in the list of commands.
    before = sp.AGENTS_COMMANDS_0_4_0
    if os.path.isfile(os.path.join(up.root, "AGENTS.md")):
        text = up.read("AGENTS.md")
        if before in text and "sp.py add" not in text:
            up.propose("AGENTS.md", text.replace(before, before + sp.AGENTS_COMMANDS_0_5_0, 1))


if __name__ == "__main__":
    sys.exit(main())
