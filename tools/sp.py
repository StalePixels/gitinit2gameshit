#!/usr/bin/env python3
"""sp.py: the helper command line tool for this framework.

It makes new projects and keeps their bank file lists (.lst) and banks.mk up
to date. Run "sp.py --help", or read docs/tools.md.

Python 3.9 or later, standard library only.

To add a command: write a function that takes (args, out) and decorate it with
@command("word", "subword", help=..., args=[...]). The parser is built from the
registry, so nothing else needs to change.
"""

import argparse
import difflib
import os
import re
import shutil
import subprocess
import sys

FRAMEWORK_URL = "https://github.com/StalePixels/gitinit2gameshit.git"
SUBMODULE_PATH = "lib/gitinit2gameshit"
TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))
OWN_FRAMEWORK = os.path.dirname(TOOLS_DIR)

BANKS_MK = "banks.mk"
MAIN_LST = os.path.join("src", "main.lst")
BANKS_MK_HEADER = "# banks.mk: written by sp.py. Do not edit it by hand; run sp.py to change it.\n"

BUILD_TYPES = ("nex", "dotn")
BANK_MIN, BANK_MAX = 0, 111          # z88dk's BANK_0 to BANK_111 sections
PAGE_MIN, PAGE_MAX = 0, 223          # the 8K halves of those banks, BANK_NN_L and BANK_NN_H
MAIN_BANKS = (0, 2, 5)               # 16K banks that hold the main program
DOTN_MIN_LAST_PAGE = 11              # z88dk refuses a smaller DOTN_LAST_PAGE
CORE_VERSION = re.compile(r"^(\d+)\.(\d+)\.(\d+)$")   # a core version: major.minor.sub-minor

# Words in a doc sentence that make it a rule about where code may be linked.
PLACEMENT_WORDS = re.compile(
    r"main memory|not be linked|never link|must be in\b|must not be in\b|never in a bank",
    re.IGNORECASE)


class SpError(Exception):
    """An error with a message for the user. main() prints it, without a traceback."""


# ---------------------------------------------------------------------------
# Command registry
# ---------------------------------------------------------------------------

COMMANDS = []


def command(*words, help="", args=(), add_help=True):
    """Register a command. `args` is a list of (flags, argparse keyword dict).
    add_help=False leaves -h and --help to the command itself."""
    def wrap(fn):
        COMMANDS.append({"words": words, "help": help, "args": args, "fn": fn, "add_help": add_help})
        return fn
    return wrap


def build_parser():
    parser = argparse.ArgumentParser(
        prog="sp.py",
        description="Helper tool for the framework: makes projects and keeps their bank lists. See docs/tools.md.")
    parser.add_argument("-C", dest="directory", metavar="DIR",
                        help="run as if started in DIR (the project directory, or a directory inside it)")
    top = parser.add_subparsers(dest="cmd", metavar="COMMAND")
    groups = {}
    for c in COMMANDS:
        words = c["words"]
        if len(words) == 1:
            p = top.add_parser(words[0], help=c["help"], description=c["help"], add_help=c["add_help"])
        else:
            if words[0] not in groups:
                g = top.add_parser(words[0], help="%s commands" % words[0])
                g.set_defaults(help_parser=g)
                groups[words[0]] = g.add_subparsers(dest="sub", metavar="SUBCOMMAND")
            p = groups[words[0]].add_parser(words[1], help=c["help"], description=c["help"],
                                            add_help=c["add_help"])
        for flags, kw in c["args"]:
            p.add_argument(*flags, **kw)
        p.set_defaults(handler=c["fn"])
    return parser


# ---------------------------------------------------------------------------
# Small helpers
# ---------------------------------------------------------------------------

def write_file(path, text):
    """Write a file through a temporary file, so a failed write leaves the old file."""
    tmp = path + ".sp-tmp"
    with open(tmp, "w") as f:
        f.write(text)
    os.replace(tmp, path)


def read_lines(path):
    with open(path) as f:
        return f.read().splitlines()


def lst_entries(path):
    """The file names in a .lst file, without blank lines."""
    return [l.strip() for l in read_lines(path) if l.strip()]


def append_lst(path, entries):
    lines = lst_entries(path) + list(entries)
    write_file(path, "".join(l + "\n" for l in lines))


def lst_expand(path, files=None, lists=None):
    """Read a .lst as the Makefile does: the files it names, with each line
    @other.lst followed (its path is relative to the list that names it).
    Returns (files, lists): the files as absolute paths, each once, in order,
    and every list reached, the list itself first."""
    files = [] if files is None else files
    lists = [] if lists is None else lists
    path = os.path.normpath(os.path.abspath(path))
    if path in lists:
        return files, lists
    if not os.path.isfile(path):
        raise SpError("the file list %s is missing" % path)
    lists.append(path)
    for e in lst_entries(path):
        if e.startswith("@"):
            lst_expand(os.path.join(os.path.dirname(path), e[1:]), files, lists)
        else:
            f = os.path.normpath(os.path.join(os.path.dirname(path), e))
            if f not in files:
                files.append(f)
    return files, lists


def entry_name(e):
    """The library name a .lst line is for: the file name without @ and extension."""
    return os.path.splitext(os.path.basename(e.lstrip("@")))[0]


# ---------------------------------------------------------------------------
# The framework: its source files and the facts in docs/*.md
# ---------------------------------------------------------------------------

class Framework:
    def __init__(self, root):
        self.root = os.path.realpath(root)
        src = os.path.join(self.root, "src")
        docs = os.path.join(self.root, "docs")
        if not os.path.isdir(src) or not os.path.isdir(docs):
            raise SpError("%s is not a framework checkout: it has no src/ and docs/ folders" % self.root)
        self.files = {}      # function name -> absolute path of its .c or .asm file
        self.lst = {}        # function name -> absolute path of its .lst, for the functions that have one
        for folder in sorted(os.listdir(src)):
            d = os.path.join(src, folder)
            if not os.path.isdir(d):
                continue
            for name in sorted(os.listdir(d)):
                stem, ext = os.path.splitext(name)
                if stem.startswith("sp_") and ext in (".c", ".asm"):
                    self.files[stem] = os.path.join(d, name)
                elif stem.startswith("sp_") and ext == ".lst" and not stem.endswith("_main"):
                    self.lst[stem] = os.path.join(d, name)
        self.calls = {}      # function name -> list of library functions it calls
        self.calls_dotn = {} # function name -> what it calls in a dot command, when that differs
        self.main_only = set()  # functions whose doc section says "**Links in** main memory"
        self.doc_of = {}     # function name -> doc file name
        self.doc_lines = {}  # doc file name -> lines
        self.sections = {}   # function name -> (first line, end line) of its section
        for name in sorted(os.listdir(docs)):
            if name.endswith(".md"):
                self._read_doc(name, read_lines(os.path.join(docs, name)))

    def _read_doc(self, docname, lines):
        self.doc_lines[docname] = lines
        current, start = None, 0
        for i, line in enumerate(lines + ["## end"]):
            m = re.match(r"##\s+(\S+)", line)
            if m:
                if current:
                    self.sections[current] = (start, i)
                current, start = (m.group(1) if m.group(1).startswith("sp_") else None), i
                if current:
                    self.doc_of[current] = docname
                    self.calls.setdefault(current, [])
                continue
            if current and line.startswith("**Calls**"):
                self.calls[current] = parse_calls(line[len("**Calls**"):])
            if current and line.startswith(CALLS_DOTN):
                self.calls_dotn[current] = parse_calls(line[len(CALLS_DOTN):])
            if current and line.startswith("**Links in**") \
                    and line[len("**Links in**"):].strip().lower().startswith("main memory"):
                self.main_only.add(current)

    def require(self, name):
        if name not in self.files:
            close = difflib.get_close_matches(name, list(self.files), n=3)
            hint = (" Did you mean %s?" % ", ".join(close)) if close else ""
            raise SpError("the framework has no function %s.%s" % (name, hint))

    def calls_of(self, name, build_type=None):
        """The library functions that name calls in a build of build_type: its
        "**Calls in a dot command**" line in a dot command, when it has one, and
        its "**Calls**" line otherwise."""
        if build_type == "dotn" and name in self.calls_dotn:
            return self.calls_dotn[name]
        return self.calls.get(name, [])

    def closure(self, name, build_type=None):
        """name, then every library function it calls, directly or not, once each."""
        order, todo = [], [name]
        while todo:
            n = todo.pop(0)
            if n in order:
                continue
            order.append(n)
            for c in self.calls_of(n, build_type):
                if c not in self.files:
                    raise SpError("docs/%s says %s calls %s, but the framework has no file for %s"
                                  % (self.doc_of.get(n, "?"), n, c, c))
                todo.append(c)
        return order

    def main_section(self, name):
        """The main-memory section an assembly file puts itself in (code_user,
        data_user, bss_user or rodata_user), or None. Such a file links in main
        memory whatever list names it."""
        path = self.files.get(name, "")
        if not path.endswith(".asm"):
            return None
        with open(path) as f:
            m = MAIN_SECTION.search(f.read())
        return m.group(1) if m else None

    def main_reason(self, name):
        """Why `name` links in main memory whatever list names it, or None: an
        assembly file in a main-memory section, or a doc section with
        "**Links in** main memory"."""
        section = self.main_section(name)
        if section:
            return "sets SECTION %s, so it links in main memory" % section
        if name in self.main_only:
            return "must link in main memory (docs/%s)" % self.doc_of.get(name, "?")
        return None

    def placement_notes(self, name):
        """Sentences in the library folder docs about where `name` may be linked:
        the sentences that name it, and the placement sentences of its own
        section. A folder's general rules are left to its "Rules for the caller"."""
        own_doc = self.doc_of.get(name)
        notes = []
        folder_docs = set(self.doc_of.values())
        for docname in sorted(folder_docs, key=lambda d: d != own_doc):
            for n in self._notes_in(docname, name, docname == own_doc):
                if n not in notes:
                    notes.append(n)
        return notes

    def _notes_in(self, docname, name, own_doc):
        lines = self.doc_lines[docname]
        own = self.sections.get(name, (0, 0)) if own_doc else (0, 0)
        mention = re.compile(r"`%s(\.c|\.asm)?`" % re.escape(name))
        notes = []
        in_code = False
        list_head = None   # a "...:" line with a placement word, and the bullets under it
        for i, line in enumerate(lines):
            if line.startswith("```"):
                in_code = not in_code
                continue
            if in_code or not line.strip() or line.startswith("**Links in**"):
                continue
            text = re.sub(r"^\s*-\s*", "", line).strip()
            nested = re.match(r"\s{2,}-\s", line) is not None
            if not nested:
                list_head = text if (text.endswith(":") and PLACEMENT_WORDS.search(text)) else None
            elif list_head and mention.search(text):
                notes.append("%s %s" % (list_head, text))
                continue
            inside = own[0] < i < own[1]
            for sentence in split_sentences(text):
                if PLACEMENT_WORDS.search(sentence) and (inside or mention.search(sentence)):
                    if sentence not in notes and not sentence.endswith(":"):
                        notes.append(sentence)
        return ["docs/%s: %s" % (docname, n) for n in notes]


CALLS_DOTN = "**Calls in a dot command**"

MAIN_SECTION = re.compile(r"^\s*SECTION\s+((?:code|data|bss|rodata)_user)\b", re.M)


def parse_calls(text):
    """The library functions named in a **Calls** line. "none ..." means no calls;
    only the first sentence names calls, later sentences are remarks."""
    text = text.strip()
    if text.lower().startswith("none"):
        return []
    first = re.split(r"\.\s", text, maxsplit=1)[0]
    names = []
    for n in re.findall(r"`(sp_\w+)(?:\.c|\.asm)?`", first):
        if n not in names:
            names.append(n)
    return names


def split_sentences(text):
    return [s.strip() for s in re.split(r"(?<=[.;])\s+(?=[A-Z`])", text) if s.strip()]


# ---------------------------------------------------------------------------
# A project: banks.mk is the tool's record of it
# ---------------------------------------------------------------------------

class Project:
    def __init__(self, root):
        self.root = root
        self.type = None
        self.lib = None
        self.banks = []      # 16K CODE banks: list of (name, bank number), in the order they were added
        self.pages = []      # 8K CODE pages: list of (name, page number), in the order they were added
        self.core = None     # the core version the project requires, (major, minor, sub-minor), or None

    @staticmethod
    def find(start):
        d = os.path.realpath(start)
        while True:
            if os.path.isfile(os.path.join(d, BANKS_MK)):
                p = Project(d)
                p.load()
                return p
            parent = os.path.dirname(d)
            if parent == d:
                raise SpError("no project here: %s and the directories above it have no %s. "
                              "Run sp.py inside a project, or use -C DIR." % (os.path.abspath(start), BANKS_MK))
            d = parent

    def load(self):
        path = os.path.join(self.root, BANKS_MK)
        values = {}
        for line in read_lines(path):
            m = re.match(r"(SP_\w+)\s*:=\s*(.*)$", line)
            if m:
                values[m.group(1)] = m.group(2).strip()
        self.type = values.get("SP_TYPE")
        self.lib = values.get("SP_LIB")
        if self.type not in BUILD_TYPES or not self.lib:
            raise SpError("%s was not written by sp.py, or was changed by hand: it needs SP_TYPE (nex or dotn) and SP_LIB"
                          % path)
        if values.get("SP_CORE"):
            self.core = parse_core(values["SP_CORE"], "%s: SP_CORE" % path)
        for name in values.get("SP_BANK_NAMES", "").split():
            num = values.get("SP_BANK_" + name)
            if num is None or not num.isdigit():
                raise SpError("%s lists bank %s but gives it no number (SP_BANK_%s)" % (path, name, name))
            self.banks.append((name, int(num)))
        for name in values.get("SP_PAGE_NAMES", "").split():
            num = values.get("SP_PAGE_" + name)
            if num is None or not num.isdigit():
                raise SpError("%s lists page %s but gives it no number (SP_PAGE_%s)" % (path, name, name))
            self.pages.append((name, int(num)))

    def framework(self):
        return Framework(self.lib_abs())

    def lib_abs(self):
        return os.path.normpath(os.path.join(self.root, self.lib))

    def bank_lst(self, name):
        return os.path.join("src", name, name + ".lst")

    def lists(self):
        """Every file list of the project: ("main", path), then one per bank, then one per page."""
        out = [("main", MAIN_LST)]
        out += [(n, self.bank_lst(n)) for n, _ in self.banks]
        out += [(n, self.bank_lst(n)) for n, _ in self.pages]
        return out

    def is_page(self, lname):
        return lname in dict(self.pages)

    def section(self, lname):
        """The z88dk section of a bank or page list. A page is one 8K half of a
        16K bank: BANK_NN_L for an even page, BANK_NN_H for an odd one."""
        if self.is_page(lname):
            p = dict(self.pages)[lname]
            return "BANK_%d_%s" % (p >> 1, "H" if p & 1 else "L")
        return "BANK_%d" % dict(self.banks)[lname]

    def place(self, lname):
        """Where a list's code runs, as read_map names it: "main", ("bank", n) or ("page", p)."""
        if lname == "main":
            return "main"
        if self.is_page(lname):
            return ("page", dict(self.pages)[lname])
        return ("bank", dict(self.banks)[lname])

    def dotn_last_page(self):
        top = max([n * 2 + 1 for _, n in self.banks] + [p for _, p in self.pages], default=0)
        return max(DOTN_MIN_LAST_PAGE, top)

    def pragmas(self):
        """The extra zcc options in SP_PRAGMAS. A page's code runs at 0xC000
        (sp_far8 maps it in MMU6), so its section, BANK_NN_L or BANK_NN_H, is
        linked there. The linker places BANK_NN_H at 0xE000, and both halves
        at an origin with the page number in bits 16-23, where zsdcc's
        (_a)/256 for the high byte of an address in the page makes z80asm
        warn "integer range"."""
        out = []
        if self.core:
            major, minor, sub = self.core
            out.append("-DSP_CORE_REQUIRED=0x%02X%02X%02X" % self.core)
            if self.type == "nex":
                # appmake writes this to the NEX header's required core (decimal MMmmSSS).
                out.append("-pragma-define:CRT_CORE_VERSION=%d" % (major * 100000 + minor * 1000 + sub))
        if self.type == "dotn":
            out.append("-pragma-define:DOTN_LAST_PAGE=%d" % self.dotn_last_page())
        for _, p in sorted(self.pages, key=lambda x: x[1]):
            out.append("-pragma-define:CRT_ORG_BANK_%d_%s=0xC000" % (p >> 1, "H" if p & 1 else "L"))
        return " ".join(out)

    def save(self):
        write_file(os.path.join(self.root, BANKS_MK), self.banks_mk_text())

    def banks_mk_text(self):
        """The text of banks.mk for the project as it is now."""
        out = [BANKS_MK_HEADER, "\n"]
        out.append("# The bank rules use the file list code of the Makefile that sp.py new writes.\n")
        out.append("ifndef sp_lst_srcs\n")
        out.append("$(error banks.mk needs the Makefile of framework %s or later. "
                   "Run tools/sp_upgrade.py of the framework in this folder)\n" % MAKEFILE_TEMPLATE)
        out.append("endif\n\n")
        out.append("SP_TYPE := %s\n" % self.type)
        out.append("SP_LIB := %s\n" % self.lib)
        if self.core:
            out.append("SP_CORE := %s\n" % core_text(self.core))
        out.append("SP_BANK_NAMES := %s\n" % " ".join(n for n, _ in self.banks))
        for n, num in self.banks:
            out.append("SP_BANK_%s := %d\n" % (n, num))
        out.append("SP_PAGE_NAMES := %s\n" % " ".join(n for n, _ in self.pages))
        for n, num in self.pages:
            out.append("SP_PAGE_%s := %d\n" % (n, num))
        out.append("\n")
        if self.type == "dotn":
            out.append("# The dot command's page table covers every page up to the highest page of a bank or page.\n")
        if self.pages:
            out.append("# Each page is linked at 0xC000, where sp_far8 runs it.\n")
        out.append(("SP_PRAGMAS := %s" % self.pragmas()).rstrip() + "\n")
        out.append("\n")
        out.append("# Output settings for the bank rules; the Makefile sets them (make V=1 prints full commands).\n")
        out.append("Q ?= @\n")
        out.append("SAY ?= @echo\n")
        out.append("\n")
        out.append("# Data files placed by sp.py asset add: a change to one compiles its list again.\n")
        for lname, _ in self.lists():
            files = []
            for a in self.assets(lname):
                if a["file"] not in files:
                    files.append(a["file"])
            out.append("SP_ASSETS_%s := %s\n" % (lname, " ".join(files)))
        out.append("\n")
        out.append("# A bank is compiled only when its list has a file that main memory does not.\n")
        out.append("# SP_SRCS_NAME is set in the Makefile, after it includes banks.mk.\n")
        out.append("SP_BANK_OBJS =\n")
        for n, num in self.banks:
            lst = self.bank_lst(n)
            obj = "$(TMP_DIR)/bank_%s.o" % n
            out.append("\n# Bank %s: 16K bank %d, at 0xC000 when mapped.\n" % (n, num))
            out.append("SP_BANK_OBJS += $(if $(strip $(SP_SRCS_%s)),%s)\n" % (n, obj))
            out.append("%s: $(call sp_lst_files,%s) $(SP_ASSETS_%s) $(DEPS) | dirs\n" % (obj, lst, n))
            out.append("\t$(SAY) \"  CC    bank %s (%s)\"\n" % (n, lst))
            out.append("\t$(Q)$(CC) $(CFLAGS) -c \\\n")
            out.append("\t\t--codesegBANK_%d --constsegBANK_%d \\\n" % (num, num))
            out.append("\t\t--datasegBANK_%d --bsssegBANK_%d \\\n" % (num, num))
            out.append("\t\t$(SP_SRCS_%s) -o$@\n" % n)
        for n, p in self.pages:
            lst = self.bank_lst(n)
            obj = "$(TMP_DIR)/page_%s.o" % n
            sec = self.section(n)
            out.append("\n# Page %s: 8K page %d (%s half of 16K bank %d), at 0xC000 to 0xDFFF when mapped.\n"
                       % (n, p, "second" if p & 1 else "first", p >> 1))
            out.append("SP_BANK_OBJS += $(if $(strip $(SP_SRCS_%s)),%s)\n" % (n, obj))
            out.append("%s: $(call sp_lst_files,%s) $(SP_ASSETS_%s) $(DEPS) | dirs\n" % (obj, lst, n))
            out.append("\t$(SAY) \"  CC    page %s (%s)\"\n" % (n, lst))
            out.append("\t$(Q)$(CC) $(CFLAGS) -c \\\n")
            out.append("\t\t--codeseg%s --constseg%s \\\n" % (sec, sec))
            out.append("\t\t--dataseg%s --bssseg%s \\\n" % (sec, sec))
            out.append("\t\t$(SP_SRCS_%s) -o$@\n" % n)
        for n, _ in self.banks:
            rules = os.path.join("src", n, n + ".mk")
            if os.path.isfile(os.path.join(self.root, rules)):
                out.append("\n# The bank's own rules, for files that make writes.\ninclude %s\n" % rules)
        return "".join(out)

    def list_path(self, lname):
        return dict(self.lists())[lname]

    def assets(self, lname):
        """The assets in one list: dicts with asm (project-relative), symbol, file (project-relative)."""
        lst = os.path.join(self.root, self.list_path(lname))
        if not os.path.isfile(lst):
            return []
        found = []
        for e in lst_entries(lst):
            if not e.endswith(".asm"):
                continue
            asm = os.path.normpath(os.path.join(os.path.dirname(lst), e))
            if not os.path.isfile(asm):
                continue
            with open(asm) as f:
                head = [f.readline() for _ in range(2)]
            m1 = re.match(r"; sp\.py asset: (.+)$", head[0].rstrip("\n"))
            m2 = re.match(r"; symbol: (\w+)$", head[1].rstrip("\n"))
            if m1 and m2:
                found.append({"asm": os.path.relpath(asm, self.root), "entry": e,
                              "file": m1.group(1), "symbol": m2.group(1)})
        return found

    def all_assets(self):
        return [(lname, a) for lname, _ in self.lists() for a in self.assets(lname)]

    def sources(self, extra=None):
        """List name -> the files it compiles, as absolute paths, by the
        Makefile's rule: main memory has src/main.lst and every *_main.lst that
        any list reaches; a bank or page has the files of its list that main
        memory does not have. extra: list name -> lines to count as added to
        that list."""
        expanded, reached = {}, []
        for lname, lst in self.lists():
            path = os.path.join(self.root, lst)
            if not os.path.isfile(path):
                raise SpError("%s is missing. banks.mk lists it; make it again (an empty file is enough)" % lst)
            files, lists = lst_expand(path)
            for e in (extra or {}).get(lname, []):
                if e.startswith("@"):
                    lst_expand(os.path.join(os.path.dirname(path), e[1:]), files, lists)
                else:
                    f = os.path.normpath(os.path.join(os.path.dirname(path), e))
                    if f not in files:
                        files.append(f)
            expanded[lname] = files
            reached += [l for l in lists if l not in reached]
        main = list(expanded["main"])
        for l in reached:
            if l.endswith("_main.lst"):
                main += [f for f in lst_expand(l)[0] if f not in main]
        out = {"main": main}
        for lname, files in expanded.items():
            if lname != "main":
                out[lname] = [f for f in files if f not in main]
        return out

    def duplicate(self, sources):
        """(file, list, list) for the first file that two banks or pages both
        compile, or None."""
        names = [n for n, _ in self.lists() if n != "main"]
        for i, a in enumerate(names):
            for b in names[i + 1:]:
                for f in sources[a]:
                    if f in sources[b]:
                        return f, a, b
        return None

    def placed(self, fw):
        """Library function name -> list name, for every library file that a
        list compiles, directly or through @ lines."""
        by_path = {os.path.realpath(p): n for n, p in fw.files.items()}
        where = {}
        for lname, files in self.sources().items():
            for f in files:
                stem = by_path.get(os.path.realpath(f))
                if stem:
                    where.setdefault(stem, lname)
        return where

    def entry_for(self, lst, file_abs):
        """The line for a library file in a .lst: relative to the .lst's folder."""
        lst_dir = os.path.dirname(os.path.join(self.root, lst))
        return os.path.relpath(file_abs, lst_dir)


# ---------------------------------------------------------------------------
# Rules for names and bank numbers
# ---------------------------------------------------------------------------

def parse_core(text, what="core version"):
    """(major, minor, sub-minor) from a core version written as 3.03.03. NextReg 0x01
    holds the major and minor numbers in 4 bits each, NextReg 0x0E the sub-minor in 8."""
    m = CORE_VERSION.match(text.strip())
    if not m:
        raise SpError("%s %r is not a core version. Write it as MAJOR.MINOR.SUB, for example 3.03.03" % (what, text))
    major, minor, sub = (int(g) for g in m.groups())
    if major > 15 or minor > 15 or sub > 255:
        raise SpError("%s %r is out of range: the major and minor numbers are 0 to 15, the sub-minor 0 to 255"
                      % (what, text))
    return (major, minor, sub)


def core_text(core):
    return "%d.%02d.%02d" % core


def check_project_name(name, build_type):
    if not re.match(r"^[A-Za-z][A-Za-z0-9_]*$", name):
        raise SpError("project name %r: use letters, digits and _, starting with a letter" % name)
    if build_type == "dotn" and len(name) > 8:
        raise SpError("project name %r: a dot command name has at most 8 characters" % name)


def check_bank_name(name):
    if not re.match(r"^[a-z][a-z0-9_]*$", name):
        raise SpError("bank name %r: use lower-case letters, digits and _, starting with a letter" % name)
    if name == "main":
        raise SpError("bank name 'main' is the main program's list (src/main.lst); choose another name")


def bank_number_problem(build_type, n):
    """Why bank n cannot be used by this build type, or None. NEX and dotn share
    these rules: z88dk has BANK_0 to BANK_111 for both, and banks 0, 2 and 5 hold
    the main program in both."""
    if n < BANK_MIN or n > BANK_MAX:
        return "bank %d is outside %d to %d, the banks z88dk can place code in" % (n, BANK_MIN, BANK_MAX)
    if n in MAIN_BANKS:
        return "bank %d holds the main program (banks 0, 2 and 5 are main memory in a %s)" % (
            n, "NEX" if build_type == "nex" else "dot command")
    return None


def page_number_problem(build_type, p):
    """Why 8K page p cannot be a CODE page for this build type, or None. A page
    is one half of a 16K bank, so the bank rules apply to its bank."""
    if p < PAGE_MIN or p > PAGE_MAX:
        return "page %d is outside %d to %d, the pages z88dk can place code in" % (p, PAGE_MIN, PAGE_MAX)
    if (p >> 1) in MAIN_BANKS:
        return "page %d is half of bank %d, which holds the main program (banks 0, 2 and 5 are main memory in a %s)" % (
            p, p >> 1, "NEX" if build_type == "nex" else "dot command")
    return None


# ---------------------------------------------------------------------------
# Templates for sp.py new
# ---------------------------------------------------------------------------

# The framework version that last changed the Makefile template. When the
# template changes, keep the old one in sp_upgrade.py first (docs/tools.md).
MAKEFILE_TEMPLATE = "0.2.0"

MAKEFILE_COMMON = r"""# Makefile for {name}. This file is yours to edit; sp.py never changes it.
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

# File lists. A .lst names one file per line, with its path relative to the
# .lst. A line @other.lst takes in another list, with its path relative to the
# list that names it. The framework has a list for each library function: its
# file and the lists of everything it calls. A list called NAME_main.lst holds
# code that must link in main memory: main memory takes every one that any
# list reaches. A bank or page leaves out every file that main memory has, and
# calls the copy in main memory.
# Defined before banks.mk: make expands a rule's prerequisites when it reads the rule.
#   sp_lst_read:   the lines of a list, read once; make stops when it is missing.
#   sp_lst_expand: the files of a list and of the lists it takes in, as absolute paths.
#   sp_lst_lists:  a list and every list it takes in, as absolute paths.
#   sp_lst_srcs:   the files of a list, each once, relative to the project when inside it.
#   sp_lst_files:  what a list's object depends on: its lists and its files.
sp_lst_cat = $(if $(wildcard $(1)),$(shell cat $(1)),$(error the file list $(1) is missing))
sp_lst_read = $(if $(filter undefined,$(origin sp_lst_cache_$(abspath $(1)))),$(eval sp_lst_cache_$(abspath $(1)) := $(call sp_lst_cat,$(1))))$(sp_lst_cache_$(abspath $(1)))
sp_lst_expand = $(foreach l,$(call sp_lst_read,$(1)),$(if $(filter @%,$(l)),$(call sp_lst_expand,$(dir $(1))$(patsubst @%,%,$(l))),$(abspath $(dir $(1))$(l))))
sp_lst_lists = $(abspath $(1)) $(foreach l,$(call sp_lst_read,$(1)),$(if $(filter @%,$(l)),$(call sp_lst_lists,$(dir $(1))$(patsubst @%,%,$(l)))))
sp_uniq = $(if $(1),$(firstword $(1)) $(call sp_uniq,$(filter-out $(firstword $(1)),$(1))))
sp_rel = $(patsubst $(CURDIR)/%,%,$(1))
sp_lst_srcs = $(call sp_rel,$(call sp_uniq,$(call sp_lst_expand,$(1))))
sp_lst_files = $(call sp_rel,$(call sp_lst_lists,$(1))) $(call sp_lst_srcs,$(1))

# A change to a header (the project's or the framework's), the pragmas or the build
# files compiles everything again. SP_LIB is set in banks.mk, so DEPS uses =, not :=.
DEPS = $(wildcard src/*.h src/*/*.h $(SP_LIB)/src/*/*.h) zpragma.inc banks.mk Makefile

# banks.mk has rules of its own, so name the default target first.
.DEFAULT_GOAL := all
include banks.mk

# The files that each list compiles: SP_SRCS_main, and SP_SRCS_NAME for each
# bank and page. Main memory has src/main.lst and every *_main.lst that any
# list reaches. A file can be in one bank or page only: in two, the link finds
# it twice, and code in a bank cannot call into another bank.
SP_LIST_NAMES := main $(SP_BANK_NAMES) $(SP_PAGE_NAMES)
sp_lst_of = $(if $(filter main,$(1)),src/main.lst,src/$(1)/$(1).lst)
SP_MAIN_LISTS := $(filter %_main.lst,$(call sp_uniq,$(foreach n,$(SP_LIST_NAMES),$(call sp_lst_lists,$(call sp_lst_of,$(n))))))
SP_SRCS_main := $(call sp_rel,$(call sp_uniq,$(call sp_lst_expand,src/main.lst) $(foreach m,$(SP_MAIN_LISTS),$(call sp_lst_expand,$(m)))))
$(foreach n,$(SP_BANK_NAMES) $(SP_PAGE_NAMES),$(eval SP_SRCS_$(n) := $(filter-out $(SP_SRCS_main),$(call sp_lst_srcs,$(call sp_lst_of,$(n))))))
sp_dup = $(firstword $(filter $(SP_SRCS_$(1)),$(SP_SRCS_$(2))))
$(foreach a,$(SP_BANK_NAMES) $(SP_PAGE_NAMES),$(foreach b,$(SP_BANK_NAMES) $(SP_PAGE_NAMES),$(if $(filter-out $(a),$(b)),$(if $(call sp_dup,$(a),$(b)),$(error $(call sp_dup,$(a),$(b)) is in two lists, $(call sp_lst_of,$(a)) and $(call sp_lst_of,$(b)), directly or through their @ lines. Code in one bank or page cannot call into another. Put the function that brings it in main memory, or put both functions in the same bank or page)))))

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

$(TMP_DIR)/main.o: $(call sp_lst_files,src/main.lst) $(call sp_rel,$(SP_MAIN_LISTS)) $(SP_SRCS_main) $(SP_ASSETS_main) $(DEPS) | dirs
	$(SAY) "  CC    main memory (src/main.lst)"
	$(Q)$(CC) $(CFLAGS) -c $(SP_SRCS_main) -o$@

"""

MAKEFILE_NEX = r"""# The link runs inside TMP_DIR, where appmake writes the NEX and the bank files.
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

MAKEFILE_DOTN = r"""# appmake names a dot command from the first 8 characters of -o, in capitals,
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

ZPRAGMA_NEX = """// The stack is at the top of main memory, below the banks at 0xC000.
#pragma output REGISTER_SP = 0xBFE0
#pragma output CLIB_MALLOC_HEAP_SIZE = 0
#pragma output CLIB_STDIO_HEAP_SIZE = 0
#pragma output CLIB_EXIT_STACK_SIZE = 1
"""

ZPRAGMA_DOTN = """// Main memory is 0x8000 up to the stack; banks run at 0xC000.
// The Makefile's --main-fence (0xBBD8) keeps 1K for the stack.
#pragma output REGISTER_SP = 0xBFD8
#pragma output CLIB_EXIT_STACK_SIZE = 1
// sp.py sets DOTN_LAST_PAGE in banks.mk (SP_PRAGMAS).
"""

MAIN_C = r"""/* {name}: a first program. It draws on Layer 2 with the framework's functions.
 * {exit_note}
 */
#include <stdint.h>

#include "layer2/layer2.h"
#include "draw/draw.h"
#include "input/input.h"

/* With the default palette a colour byte is RRRGGGBB. */
static const uint8_t colours[] = {{ 0xFF, 0xFC, 0xE0, 0x1C }};

int main(void)
{{
    uint8_t i;

    /* 256x192, 8 bits per pixel. */
    sp_l2_mode_set(SP_L2_MODE_256, 0);
    sp_l2_256_clear(0x03);
    for (i = 0; i < 8; ++i)
        sp_draw_rect(16 + i * 8, 16 + i * 6, 224 - i * 16, 160 - i * 12,
                     colours[i & 3], sp_l2_256_pixel_put);
    sp_l2_show();
{ending}}}
"""

MAIN_C_EMPTY_NEX = r"""/* {name} */

int main(void)
{{
    /* A NEX has nothing to return to: it runs until the machine is reset. */
    for (;;) {{
    }}
}}
"""

MAIN_C_EMPTY_DOTN = r"""/* {name} */

int main(void)
{{
    /* Put back what the program changed before it returns (docs/getting-started.md). */
    return 0;
}}
"""

MAIN_END_NEX = """
    for (;;) {
    }
"""

MAIN_END_DOTN = """
    sp_key_wait_one_of(" ");
    sp_l2_hide();
    return 0;
"""

MAIN_LIBS = {
    "nex": ["sp_l2_mode_set", "sp_l2_256_clear", "sp_draw_rect", "sp_l2_256_pixel_put", "sp_l2_show"],
    "dotn": ["sp_l2_mode_set", "sp_l2_256_clear", "sp_draw_rect", "sp_l2_256_pixel_put", "sp_l2_show",
             "sp_key_wait_one_of", "sp_l2_hide"],
}

GITIGNORE = """/build/
zcc_opt.def
*.sp-tmp
"""

# What the project's AGENTS.md says about the commands of 0.3.0. sp_upgrade.py
# adds it to an older project.
AGENTS_COMMANDS_0_3_0 = """- `sp.py size` lists the bytes that each bank and page uses and has free, after
  a build. With a bank or page name, or `main`, it lists what is in it.
- `sp.py trk compile SONG.spm --out FILE` compiles a song for the music player,
  the framework's `tracker` folder (`docs/tracker.md`).
"""

# The same for the command of 0.4.0.
AGENTS_COMMANDS_0_4_0 = """- `sp.py say "TEXT"` changes English into the symbols that the framework's
  `speech` folder speaks (`docs/speech.md`).
"""

# The same for the command of 0.5.0.
AGENTS_COMMANDS_0_5_0 = """- `sp.py add --iso3d` adds the isometric engine and a small start for it
  (`docs/iso3d.md`).
"""

AGENTS_MD = """# {name}

A {kind} for the ZX Spectrum Next, written in C for z88dk with zsdcc. It uses
the framework at `{lib}` (the `sp_` functions).

## Where to read

- The framework's `README.md`, then `docs/tools.md` and `docs/getting-started.md`.
- One doc per library folder in the framework's `docs/`. Read a folder's doc
  before you call its functions: it gives each function's arguments, the MMU
  slots and registers it changes, the library functions it calls, and where it
  may be linked.

## How this project is built

- `Makefile` is the hand-written build. It includes `banks.mk`.
- `banks.mk` belongs to `sp.py`. Do not edit it; run `sp.py` to change it.
- `src/main.lst` lists the files compiled into main memory. Each bank has
  `src/<bank>/<bank>.lst`. Paths in a `.lst` are relative to the `.lst`.
  A line `@path.lst` takes in another list; `sp.py lib add` writes one for a
  library function with a list of its own (the framework's docs/tools.md).
- `make` builds `build/debug/{output}`. `make release` builds `build/release/{output}`,
  with zsdcc's slower, deeper register allocator search. Each type builds only
  what changed in its own folder: change type without `make clean`.

## Use sp.py, not hand edits

`sp.py` is `{lib}/tools/sp.py`. Run it from this directory.

- `sp.py bank add NAME NUMBER` makes a 16K bank and adds it to `banks.mk`.
  `sp.py bank add NAME PAGE --page` makes an 8K page instead.
- `sp.py bank list` shows main memory and the banks, with their files.
- `sp.py lib add FUNCTION BANK` adds a library function, and every library
  function it calls, to a list. `BANK` is a bank name, a bank number, a page
  name, or `main`. Read its warnings: they quote the doc rules about where the
  function may be linked.
- `sp.py core set VERSION` states the core version the project requires, for
  example 3.03.03. A framework folder that needs a newer core stops the build.
- `sp.py check` compiles every framework file.
{commands}
Your own `.c` files go in the `.lst` of the bank, or of main memory, where they
belong. Code in a bank runs at 0xC000; call it from main memory with `sp_far16`
or `sp_far16_ptr`. Code in a page runs at 0xC000 too; call it with `sp_far8` or
`sp_far8_ptr` (see the framework's `docs/mem.md`).
"""


def framework_version():
    """The framework's version, from its VERSION file."""
    with open(os.path.join(OWN_FRAMEWORK, "VERSION")) as f:
        return f.read().strip()


def version_marker(version):
    """The Makefile line that records the framework version the project is current
    with. sp_upgrade.py reads it, and writes it again after an upgrade."""
    return "# gitinit2gameshit %s: the framework version of this project (tools/sp_upgrade.py)." % version


def makefile_text(name, build_type, version=None):
    """The Makefile that sp.py new writes. version is the framework version for
    the marker line; the default is this framework's."""
    return MAKEFILE_COMMON.format(
        name=name,
        marker=version_marker(version or framework_version()),
        startup="-startup=1" if build_type == "nex" else "-startup=30",
        defines="" if build_type == "nex" else " -Ddotn",
        target="$(OUT_DIR)/$(NAME).nex" if build_type == "nex" else "$(OUT_DIR)/$(NAME)") \
        + (MAKEFILE_NEX if build_type == "nex" else MAKEFILE_DOTN)


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

@command("new", help="make a new project directory",
         args=[(("name",), {"metavar": "NAME", "help": "project name; also the directory and the program name"}),
               (("--dotn",), {"action": "store_true", "help": "build a dot command instead of a NEX"}),
               (("--empty",), {"action": "store_true",
                               "help": "an empty main() and no library files, instead of the first program"}),
               (("--iso3d",), {"action": "store_true",
                               "help": "an isometric room with a walker, instead of the first program (docs/iso3d.md)"}),
               (("--scroll",), {"action": "store_true", "help": "with --iso3d: a map that scrolls, instead of the room"}),
               (("--lib-path",), {"metavar": "PATH",
                                   "help": "use this framework checkout instead of adding the framework as a git submodule"}),
               (("--no-git",), {"action": "store_true",
                                "help": "run no git command: copy this framework into lib/gitinit2gameshit"})])
def cmd_new(args, out):
    build_type = "dotn" if args.dotn else "nex"
    name = os.path.basename(os.path.normpath(args.name))
    check_project_name(name, build_type)
    if args.scroll and not args.iso3d:
        raise SpError("--scroll goes with --iso3d")
    if args.iso3d and (args.dotn or args.empty):
        raise SpError("--iso3d makes a NEX with a program: it does not go with --dotn or --empty")
    root = os.path.join(os.path.realpath(os.path.dirname(os.path.abspath(args.name))), name)
    if os.path.exists(os.path.join(root, BANKS_MK)):
        raise SpError("%s is already a project (it has %s). Nothing was changed." % (root, BANKS_MK))
    if os.path.exists(root) and os.listdir(root):
        raise SpError("%s exists and is not empty. Choose a new directory. Nothing was changed." % root)

    if args.lib_path:
        lib_abs = os.path.realpath(args.lib_path)
        Framework(lib_abs)                                  # fails now if it is not a framework
        if not os.path.isfile(os.path.join(lib_abs, "Makefile")):
            raise SpError("%s has no Makefile, so it is not a framework checkout" % lib_abs)
    if args.no_git and not args.lib_path:
        fw_root = os.path.realpath(os.path.dirname(TOOLS_DIR))
        if root == fw_root or root.startswith(fw_root + os.sep):
            raise SpError("%s is inside the framework at %s, so --no-git cannot copy the framework into it. "
                          "Use --lib-path. Nothing was changed." % (root, fw_root))
    if not args.lib_path and not args.no_git and not have_git():
        raise SpError("git is needed to add the framework as a submodule. Install git, or use --lib-path or --no-git.")

    os.makedirs(os.path.join(root, "src"), exist_ok=True)
    if args.lib_path:
        lib = os.path.relpath(lib_abs, root)
    elif args.no_git:
        shutil.copytree(os.path.dirname(TOOLS_DIR), os.path.join(root, SUBMODULE_PATH),
                        ignore=shutil.ignore_patterns(".git", ".gitmodules", ".gitignore", "build", "__pycache__"))
        lib = SUBMODULE_PATH
    else:
        run_git(["init", "-q"], root)
        run_git(["submodule", "add", FRAMEWORK_URL, SUBMODULE_PATH], root)
        lib = SUBMODULE_PATH

    project = Project(root)
    project.type = build_type
    project.lib = lib
    fw = project.framework()

    output = name + (".nex" if build_type == "nex" else "")
    files = {
        "Makefile": makefile_text(name, build_type),
        "zpragma.inc": ZPRAGMA_NEX if build_type == "nex" else ZPRAGMA_DOTN,
        "AGENTS.md": AGENTS_MD.format(name=name, lib=lib, output=output,
                                      commands=AGENTS_COMMANDS_0_3_0 + AGENTS_COMMANDS_0_4_0 + AGENTS_COMMANDS_0_5_0,
                                      kind="NEX program" if build_type == "nex" else "dot command"),
        os.path.join("src", "main.c"): (MAIN_C_EMPTY_NEX if build_type == "nex" else MAIN_C_EMPTY_DOTN).format(name=name)
        if args.empty else MAIN_C.format(
            name=name,
            exit_note="It runs until the machine is reset." if build_type == "nex"
            else "It waits for SPACE, hides Layer 2 and returns to NextZXOS.",
            ending=MAIN_END_NEX if build_type == "nex" else MAIN_END_DOTN),
        MAIN_LST: "main.c\n",
    }
    if args.iso3d:
        with open(os.path.join(TOOLS_DIR, "iso3d", "both", "main.c")) as f:
            files[os.path.join("src", "main.c")] = f.read().replace("{name}", name)
    if not args.no_git:
        files[".gitignore"] = GITIGNORE
    for rel, text in files.items():
        write_file(os.path.join(root, rel), text)
    project.save()

    if args.iso3d:
        add_iso3d(project, fw, args.scroll, ISO3D_BANK, ISO3D_LAYER2, ISO3D_DATA, not args.no_git, out)
    for f in ([] if args.empty or args.iso3d else MAIN_LIBS[build_type]):
        add_library(project, fw, f, "main", out, quiet_warnings=True)

    out.append("Made %s project %s in %s" % ("NEX" if build_type == "nex" else "dot command", name, root))
    out.append("Framework: %s%s" % (lib, " (copy)" if args.no_git and not args.lib_path
                                     else "" if args.lib_path else " (git submodule)"))
    out.append("Next: cd %s && make" % args.name)


# ---------------------------------------------------------------------------
# The isometric start: tools/iso3d has its files
# ---------------------------------------------------------------------------

ISO3D_NAME = "iso"              # the bank, and its folder in src/
ISO3D_ART, ISO3D_MAP = "isoart", "isomap"       # the pages of the pictures and of the map
ISO3D_BANK = 19                 # 16K bank of the code
ISO3D_LAYER2_A = 9              # 16K bank, with the two after it: where a NEX starts with Layer 2
ISO3D_LAYER2 = 16               # the same for the second Layer 2 picture
ISO3D_DATA = 24                 # 8K page of the tables. The pictures and the map have the two after it

ISO3D_LINES = """Add these lines to your main program. The handler is for a program that has none:
in your own handler, call sp_clock_frame() and sp_iso_show() once in each frame.

    #include "iso/iso.h"

    sp_clock_start(iso_interrupt);
    iso_start();
    for (;;)
        iso_frame();
"""


def iso3d_files(project, fw, scroll, bank, layer2, data, git):
    """Project-relative path -> bytes, for every file of the isometric start. In the text
    files of tools/iso3d, {word} stands for what is in `words`."""
    name = os.path.basename(project.root)
    folder = os.path.join("src", ISO3D_NAME)
    words = {"name": name, "bank": bank, "layer2_a": ISO3D_LAYER2_A, "layer2_b": layer2,
             "work": data, "art": data + 1, "map": data + 2,
             "lib": os.path.relpath(fw.root, os.path.join(project.root, folder)),
             "follow": "void iso_follow(void);                  /* the window goes to the walker */\n" if scroll else "",
             "follow_call": "    iso_follow();\n" if scroll else "",
             "index": " --index" if scroll else "", "idx_target": " build/map/%.idx" if scroll else ""}
    files = {}

    def take(part, file, to):
        with open(os.path.join(TOOLS_DIR, "iso3d", part, file), "rb") as f:
            data = f.read()
        if not file.endswith(".png"):
            for word, value in words.items():
                data = data.replace(b"{%s}" % word.encode(), str(value).encode())
        files[to] = data

    for part in ("both", "scroll" if scroll else "fixed"):
        for file in sorted(os.listdir(os.path.join(TOOLS_DIR, "iso3d", part))):
            if file.startswith("iso"):
                take(part, file, os.path.join(folder, file))
    take("scroll" if scroll else "fixed", "world.tmx", os.path.join("art", "map", "world.tmx"))
    for file in ("blocks.tsx", "blocks.png"):
        take("art", file, os.path.join("art", "map", file))
    take("art", "NAME.tiled-project", os.path.join("art", "map", name + ".tiled-project"))
    take("art", "walker.png", os.path.join("art", "walker.png"))
    if git:
        files[os.path.join("art", "map", ".gitignore")] = b"*.tiled-session\n"
    for lname, page, assets in (
            (ISO3D_ART, data + 1, (("iso_blocks_pixels", "build/art/blocks.spr"), ("iso_walker_pixels", "build/art/walker.spr"),
                                   ("iso_walker_colours", "build/art/walker.nxp"))),
            (ISO3D_MAP, data + 2, (("iso_map_blocks", "build/map/world.blk"),)
             + ((("iso_map_index", "build/map/world.idx"),) if scroll else ()))):
        section = "BANK_%d_%s" % (page >> 1, "H" if page & 1 else "L")
        for symbol, file in assets:
            files[os.path.join("src", lname, "asset_%s.asm" % symbol)] = ASSET_ASM_NO_SIZE.format(
                file=file, symbol=symbol, lname=lname, section=section, binary="../../" + file).encode()
        files[os.path.join("src", lname, lname + ".lst")] = \
            "".join("asset_%s.asm\n" % symbol for symbol, _ in assets).encode()
    return files


def iso3d_check(project, fw, files, bank, layer2, data):
    """Raises SpError when the isometric start cannot go in the project."""
    if project.type != "nex":
        raise SpError("iso3d works in a NEX only, and this project is a dot command. Nothing was changed.")
    if "sp_iso_start" not in fw.files:
        raise SpError("the framework at %s has no iso3d folder: it is older than this sp.py. Nothing was changed." % fw.root)
    placed = project.placed(fw)
    there = sorted(f for f in placed if f.startswith("sp_iso_"))
    if there:
        raise SpError("the isometric engine is already in this project (%s is in %s). Nothing was changed."
                      % (there[0], placed[there[0]]))

    # banks.mk does not have the RAM of the Layer 2 pictures and of the tables.
    plan = [("the engine's code (--bank)", range(bank * 2, bank * 2 + 2)),
            ("the first Layer 2 picture", range(ISO3D_LAYER2_A * 2, ISO3D_LAYER2_A * 2 + 6)),
            ("the second Layer 2 picture (--layer2)", range(layer2 * 2, layer2 * 2 + 6)),
            ("the tables, the pictures and the map (--data)", range(data, data + 3))]
    used = {p: "bank %s" % n for n, b in project.banks for p in (b * 2, b * 2 + 1)}
    used.update({p: "page %s" % n for n, p in project.pages})
    for what, pages in plan:
        for p in pages:
            problem = page_number_problem(project.type, p)
            if problem:
                raise SpError("%s: %s. Nothing was changed." % (what, problem))
            if p in used:
                raise SpError("page %d is for %s, and %s has it. Nothing was changed." % (p, what, used[p]))
            used[p] = what

    for name, number, page in ((ISO3D_NAME, bank, False), (ISO3D_ART, data + 1, True), (ISO3D_MAP, data + 2, True)):
        check_bank_folder(fw, name)
        try:
            check_bank_free(project, name, number, page)
        except SpError as e:
            raise SpError("%s. Nothing was changed." % e)
        if os.path.exists(os.path.join(project.root, "src", name)):
            raise SpError("src/%s exists. The isometric files go in a new folder of that name. Nothing was changed." % name)
    for rel in files:
        if os.path.exists(os.path.join(project.root, rel)):
            raise SpError("%s exists. Nothing was changed." % rel)

    by_path = {os.path.realpath(p): n for n, p in fw.files.items()}
    folder = os.path.join(project.root, "src", ISO3D_NAME)
    elsewhere = []
    for name in (ISO3D_NAME + ".lst", ISO3D_NAME + "_main.lst"):
        for e in files[os.path.join("src", ISO3D_NAME, name)].decode().split():
            path = os.path.normpath(os.path.join(folder, e.lstrip("@")))
            if os.path.dirname(path) == folder:
                continue
            for f in (lst_expand(path)[0] if e.startswith("@") else [path]):
                function = by_path.get(os.path.realpath(f))
                if placed.get(function, "main") != "main" and function not in elsewhere:
                    elsewhere.append(function)
    if elsewhere:
        raise SpError("the isometric engine needs %s. Code in bank %s cannot call into another bank. "
                      "Put %s in main memory instead (move its line to %s). Nothing was changed."
                      % (", ".join("%s, which is in %s" % (f, placed[f]) for f in elsewhere), ISO3D_NAME,
                         "it" if len(elsewhere) == 1 else "each", MAIN_LST))


def add_iso3d(project, fw, scroll, bank, layer2, data, git, out):
    """Adds the isometric start to a project: its bank and pages, its lists, its source files and its art."""
    files = iso3d_files(project, fw, scroll, bank, layer2, data, git)
    iso3d_check(project, fw, files, bank, layer2, data)
    for rel, content in files.items():
        path = os.path.join(project.root, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(content)
    project.banks.append((ISO3D_NAME, bank))
    project.pages += [(ISO3D_ART, data + 1), (ISO3D_MAP, data + 2)]
    project.save()
    out.append("Added the isometric engine, with %s: src/%s, src/%s, src/%s and art/map"
               % ("a map that scrolls" if scroll else "a room", ISO3D_NAME, ISO3D_ART, ISO3D_MAP))
    out.append("RAM: 16K bank %d code; 16K banks %d to %d and %d to %d Layer 2; 8K pages %d tables, %d pictures, "
               "%d map (src/%s/iso_pages.h)" % (bank, ISO3D_LAYER2_A, ISO3D_LAYER2_A + 2, layer2, layer2 + 2,
                                                data, data + 1, data + 2, ISO3D_NAME))


@command("add", help="add the isometric engine and a small start for it to this project (docs/iso3d.md)",
         args=[(("--iso3d",), {"action": "store_true", "required": True, "help": "the isometric engine"}),
               (("--scroll",), {"action": "store_true", "help": "start with a map that scrolls, instead of a room"}),
               (("--bank",), {"type": int, "default": ISO3D_BANK, "metavar": "N",
                              "help": "16K bank for the code; default %d" % ISO3D_BANK}),
               (("--layer2",), {"type": int, "default": ISO3D_LAYER2, "metavar": "N",
                                "help": "first of three 16K banks for the second Layer 2 picture; default %d" % ISO3D_LAYER2}),
               (("--data",), {"type": int, "default": ISO3D_DATA, "metavar": "PAGE",
                              "help": "first of three 8K pages for the tables, the pictures and the map; default %d" % ISO3D_DATA})])
def cmd_add(args, out):
    project = Project.find(args.directory or ".")
    add_iso3d(project, project.framework(), args.scroll, args.bank, args.layer2, args.data, True, out)
    out.append("banks.mk has the bank and the pages. No other file of the project is changed.")
    out.extend(("\n" + ISO3D_LINES).splitlines())


def check_bank_folder(fw, name):
    if os.path.isdir(os.path.join(fw.root, "src", name)):
        raise SpError("bank name %r is also a framework folder (src/%s). src/main.c includes the framework "
                      "header as \"%s/%s.h\", and a file src/%s/%s.h in this project would be found first. "
                      "Choose another name." % (name, name, name, name, name, name))


def check_bank_free(project, name, num, page):
    """Raises SpError when the project cannot have a new bank, or page, of this name and number."""
    for n, b in project.banks:
        if n == name:
            raise SpError("a bank named %s already exists, with number %d" % (name, b))
        if page and b == num >> 1:
            raise SpError("page %d is half of bank %d, which is already used by bank %s" % (num, b, n))
        if not page and b == num:
            raise SpError("bank %d is already used by bank %s" % (b, n))
    for n, p in project.pages:
        if n == name:
            raise SpError("a page named %s already exists, with number %d" % (name, p))
        if (page and p == num) or (not page and p >> 1 == num):
            raise SpError("page %d%s is already used by page %s"
                          % (p, "" if page else " (half of bank %d)" % num, n))
    problem = (page_number_problem if page else bank_number_problem)(project.type, num)
    if problem:
        raise SpError(problem)
    if os.path.exists(os.path.join(project.root, "src", name)) and \
            not os.path.isfile(os.path.join(project.root, project.bank_lst(name))):
        raise SpError("src/%s exists but has no %s.lst; it is not a bank. Choose another name." % (name, name))


@command("bank", "add", help="make a 16K CODE bank, or with --page an 8K CODE page, and add it to banks.mk",
         args=[(("name",), {"metavar": "NAME", "help": "bank name: the directory src/NAME and the list src/NAME/NAME.lst"}),
               (("number",), {"metavar": "NUMBER", "help": "16K bank number, or with --page an 8K page number"}),
               (("--page",), {"action": "store_true",
                              "help": "make an 8K CODE page, called with sp_far8, instead of a 16K CODE bank"})])
def cmd_bank_add(args, out):
    project = Project.find(args.directory or ".")
    name = args.name
    check_bank_name(name)
    fw = project.framework()
    check_bank_folder(fw, name)
    if not args.number.isdigit():
        raise SpError("bank number %r is not a number" % args.number)
    num = int(args.number)
    kind = "page" if args.page else "bank"
    mine = project.pages if args.page else project.banks
    for n, b in mine:
        if n == name and b == num:
            ensure_bank_files(project, name)
            out.append("%s %s (%d) already exists. Nothing to do." % (kind.capitalize(), name, num))
            return
    check_bank_free(project, name, num, args.page)
    ensure_bank_files(project, name)
    mine.append((name, num))
    project.save()
    if args.page:
        out.append("Added page %s: 8K page %d (%s), list %s. Its code runs at 0xC000 to 0xDFFF; "
                   "call it with sp_far8(fn, %d)" % (name, num, project.section(name), project.bank_lst(name), num))
    else:
        out.append("Added bank %s: 16K bank %d, list %s" % (name, num, project.bank_lst(name)))
    if project.type == "dotn":
        out.append("DOTN_LAST_PAGE is now %d" % project.dotn_last_page())


@command("bank", "remove", help="remove a bank or page from banks.mk, and its .lst",
         args=[(("name",), {"metavar": "NAME", "help": "bank or page name"}),
               (("--force",), {"action": "store_true",
                               "help": "remove it even when its .lst lists files; the files stay"})])
def cmd_bank_remove(args, out):
    project = Project.find(args.directory or ".")
    names = [n for n, _ in project.banks + project.pages]
    if args.name not in names:
        raise SpError("no bank %s in this project. Banks and pages: %s" % (args.name, ", ".join(names) or "none"))
    kind = "page" if project.is_page(args.name) else "bank"
    lst_rel = project.bank_lst(args.name)
    lst = os.path.join(project.root, lst_rel)
    bank_dir = os.path.join(project.root, "src", args.name)
    entries = lst_entries(lst) if os.path.isfile(lst) else []
    if entries and not args.force:
        raise SpError("%s still lists %d file%s. Move or remove them first (sp.py lib remove for library "
                      "functions), or use --force. Nothing was changed."
                      % (lst_rel, len(entries), "" if len(entries) == 1 else "s"))
    num = dict(project.banks + project.pages)[args.name]
    project.banks = [(n, b) for n, b in project.banks if n != args.name]
    project.pages = [(n, p) for n, p in project.pages if n != args.name]
    project.save()
    out.append("Removed %s %s (%d) from banks.mk" % (kind, args.name, num))
    if os.path.isfile(lst):
        os.remove(lst)
        out.append("Deleted %s" % lst_rel)
    if os.path.isdir(bank_dir):
        left = sorted(os.listdir(bank_dir))
        if left:
            out.append("Left in src/%s: %s. Delete them yourself if nothing uses them." % (args.name, ", ".join(left)))
        else:
            os.rmdir(bank_dir)
    if project.type == "dotn":
        out.append("DOTN_LAST_PAGE is now %d" % project.dotn_last_page())


def ensure_bank_files(project, name):
    d = os.path.join(project.root, "src", name)
    os.makedirs(d, exist_ok=True)
    lst = os.path.join(project.root, project.bank_lst(name))
    if not os.path.exists(lst):
        write_file(lst, "")


@command("bank", "list", help="show main memory, the banks and the pages, with the files in each list")
def cmd_bank_list(args, out):
    project = Project.find(args.directory or ".")
    out.append("Project %s (%s), framework %s" % (os.path.basename(project.root), project.type, project.lib))
    rows = [("main", "bank", "-", MAIN_LST)] + [(n, "bank", str(b), project.bank_lst(n)) for n, b in project.banks] \
        + [(n, "page", str(p), project.bank_lst(n)) for n, p in project.pages]
    for name, kind, num, lst in rows:
        path = os.path.join(project.root, lst)
        entries = lst_entries(path) if os.path.isfile(path) else None
        state = "MISSING" if entries is None else ("%d file%s" % (len(entries), "" if len(entries) == 1 else "s"))
        out.append("%-12s %s %-4s %-28s %s" % (name, kind, num, lst, state))
        for e in entries or []:
            out.append("    " + e)


@command("lib", "add", help="add a library function, and every library function it calls, to a list",
         args=[(("function",), {"metavar": "FUNCTION", "help": "library function name, for example sp_l2_256_clear"}),
               (("bank",), {"metavar": "BANK", "help": "bank name, bank number, page name, or main"})])
def cmd_lib_add(args, out):
    project = Project.find(args.directory or ".")
    fw = project.framework()
    add_library(project, fw, args.function, args.bank, out)


def resolve_list(project, bank):
    if bank == "main":
        return "main", MAIN_LST
    for n, b in project.banks:
        if bank == n or (bank.isdigit() and int(bank) == b):
            return n, project.bank_lst(n)
    for n, _ in project.pages:
        if bank == n:
            return n, project.bank_lst(n)
    names = ", ".join(["main"] + ["%s (%d)" % (n, b) for n, b in project.banks]
                      + ["%s (page %d)" % (n, p) for n, p in project.pages])
    raise SpError("no bank %s in this project. Lists: %s. Make a bank with: sp.py bank add NAME NUMBER" % (bank, names))


def duplicate_text(project, dup):
    f, a, b = dup
    return ("%s is in two lists, %s and %s, directly or through their @ lines. Code in one bank or page "
            "cannot call into another. Put the function that brings it in main memory, or put both "
            "functions in the same bank or page" % (f, project.list_path(a), project.list_path(b)))


def add_library_list(project, fw, function, target, lst, out, quiet_warnings=False):
    """lib add for a function with a list of its own: one @ line, in main
    memory when the function must link there."""
    reason = fw.main_reason(function)
    dest_name, dest = ("main", MAIN_LST) if reason else (target, lst)
    line = "@" + project.entry_for(dest, fw.lst[function])
    for lname, l in project.lists():
        path = os.path.join(project.root, l)
        if any(e.startswith("@") and entry_name(e) == function for e in lst_entries(path)):
            if lname == dest_name:
                out.append("%s is already in %s" % (function, dest))
                return
            raise SpError("%s is already in %s. Its line can be in only one list. Nothing was changed."
                          % (function, l))
    before = project.placed(fw)
    old_dup = project.duplicate(project.sources())
    dup = project.duplicate(project.sources({dest_name: [line]}))
    if dup and dup != old_dup:
        raise SpError(duplicate_text(project, dup) + ". Nothing was changed.")
    append_lst(os.path.join(project.root, dest), [line])
    out.append("Added %s to %s (%s)" % (function, dest, line))
    if reason and target != "main":
        out.append("%s %s: added to %s, not %s" % (function, reason, MAIN_LST, lst))
    after = project.placed(fw)
    brought = ["%s (%s)" % (n, after[n]) for n in sorted(after) if n != function and n not in before]
    if brought:
        out.append("With it, through its list: %s" % ", ".join(brought))
    if not quiet_warnings:
        for note in fw.placement_notes(function):
            out.append("warning: %s: %s" % (function, note))
        d = fw.doc_of.get(function)
        if d and any(l.startswith("Rules for the caller") for l in fw.doc_lines[d]):
            out.append("note: read \"Rules for the caller\" in docs/%s before you choose where these files go" % d)


def add_library(project, fw, function, bank, out, quiet_warnings=False):
    fw.require(function)
    target, lst = resolve_list(project, bank)
    if function in fw.lst:
        add_library_list(project, fw, function, target, lst, out, quiet_warnings)
        return
    needed = fw.closure(function, project.type)
    placed = project.placed(fw)

    # A function that links in main memory takes every function it calls there
    # with it: code in main memory cannot call into a bank.
    main_why = {}
    for g in needed:
        reason = fw.main_reason(g)
        if reason:
            main_why.setdefault(g, "%s %s" % (g, reason))
            for c in fw.closure(g, project.type)[1:]:
                main_why.setdefault(c, "%s is called by %s, which links in main memory" % (c, g))

    # Check everything first, so an error changes nothing.
    to_add, notes = [], []
    for f in needed:
        where = placed.get(f)
        if f in main_why and where is None and target != "main":
            to_add.append(f)
            notes.append("%s: added to %s, not %s" % (main_why[f], MAIN_LST, lst))
            continue
        if where == target:
            notes.append("%s is already in %s" % (f, target))
        elif where == "main":
            notes.append("%s is already in main memory, which code in every bank can call" % f)
        elif where is not None:
            if f == function:
                raise SpError("%s is already in bank %s. A file can be in only one list, or the link "
                              "finds it twice. Nothing was changed." % (f, where))
            raise SpError("%s needs %s, which is in bank %s. Code in %s cannot call into another bank. "
                          "Put %s in main memory instead (move its line to %s). Nothing was changed."
                          % (needed[0], f, where, target, f, MAIN_LST))
        else:
            to_add.append(f)

    def list_of(f):
        return MAIN_LST if f in main_why else lst

    for dest in [l for l in dict.fromkeys((lst, MAIN_LST)) if any(list_of(f) == l for f in to_add)]:
        append_lst(os.path.join(project.root, dest),
                   [project.entry_for(dest, fw.files[f]) for f in to_add if list_of(f) == dest])
    for f in to_add:
        why = "" if f == function else " (called by %s)" % function
        out.append("Added %s to %s%s" % (f, list_of(f), why))
    out.extend(notes)
    if not quiet_warnings:
        notes_for = {}   # one warning per doc sentence, with every function it is about
        for f in to_add:
            for note in fw.placement_notes(f):
                notes_for.setdefault(note, []).append(f)
        for note, fns in notes_for.items():
            out.append("warning: %s: %s" % (", ".join(fns), note))
        docs = []
        for f in to_add:
            d = fw.doc_of.get(f)
            if d and d not in docs and any(l.startswith("## Rules for the caller") or l.startswith("Rules for the caller")
                                           for l in fw.doc_lines[d]):
                docs.append(d)
        for d in docs:
            out.append("note: read \"Rules for the caller\" in docs/%s before you choose where these files go" % d)


@command("lib", "remove", help="remove a library function from a list; the functions it called stay",
         args=[(("function",), {"metavar": "FUNCTION", "help": "library function name"}),
               (("bank",), {"metavar": "BANK", "help": "bank name, bank number, page name, or main"})])
def cmd_lib_remove(args, out):
    project = Project.find(args.directory or ".")
    fw = project.framework()
    fw.require(args.function)
    target, lst = resolve_list(project, args.bank)
    path = os.path.join(project.root, lst)
    lines = lst_entries(path)
    keep = [l for l in lines if entry_name(l) != args.function]
    if len(keep) == len(lines):
        where = project.placed(fw).get(args.function)
        hint = (" It is in %s." % where) if where else ""
        raise SpError("%s is not in %s. Nothing was changed.%s" % (args.function, lst, hint))
    write_file(path, "".join(l + "\n" for l in keep))
    out.append("Removed %s from %s" % (args.function, lst))

    # What the remaining library entries still need, in every list.
    placed = project.placed(fw)
    needed_by = {}
    for f in placed:
        for c in fw.closure(f, project.type)[1:]:
            needed_by.setdefault(c, []).append(f)
    if args.function in needed_by:
        out.append("warning: %s is still called by %s. Add it back, to main or to their list, or the link fails."
                   % (args.function, ", ".join(sorted(needed_by[args.function]))))
    unused = [c for c in fw.closure(args.function, project.type)[1:] if c in placed and c not in needed_by]
    for c in unused:
        out.append("now unused by the library: %s (in %s). Your own code may still call it; "
                   "if not, remove it with: sp.py lib remove %s %s" % (c, placed[c], c, placed[c]))


ASSET_ASM = """; sp.py asset: {file}
; symbol: {symbol}
; Written by sp.py asset add. Remove it with: sp.py asset remove {symbol} {lname}
; {symbol} is the first byte of {file}; {symbol}_size is its length in bytes.

SECTION {section}

PUBLIC _{symbol}
PUBLIC _{symbol}_size

_{symbol}:
    BINARY "{binary}"
_{symbol}_end:

_{symbol}_size:
    defw _{symbol}_end - _{symbol}
"""

ASSET_ASM_NO_SIZE = """; sp.py asset: {file}
; symbol: {symbol}
; Written by sp.py asset add --no-size. Remove it with: sp.py asset remove {symbol} {lname}
; {symbol} is the first byte of {file}. No length is stored after the data.

SECTION {section}

PUBLIC _{symbol}

_{symbol}:
    BINARY "{binary}"
"""


@command("asset", "add", help="place a data file in a bank, or in main memory, with C symbols for it",
         args=[(("file",), {"metavar": "FILE", "help": "the data file, inside the project directory"}),
               (("bank",), {"metavar": "BANK", "help": "bank name, bank number, page name, or main"}),
               (("--symbol",), {"metavar": "NAME",
                                "help": "C name for the data (default: from the file name, for example ball_spr)"}),
               (("--no-size",), {"action": "store_true",
                                 "help": "store no length after the data and define no NAME_size"})])
def cmd_asset_add(args, out):
    project = Project.find(args.directory or ".")
    lname, lst_rel = resolve_list(project, args.bank)
    path = os.path.realpath(args.file)
    if not os.path.isfile(path):
        raise SpError("no file %s" % args.file)
    if not path.startswith(project.root + os.sep):
        raise SpError("%s is outside the project %s. The build only sees files inside the project; "
                      "copy the file into it first." % (args.file, project.root))
    file_rel = os.path.relpath(path, project.root)
    symbol = args.symbol or re.sub(r"\W", "_", os.path.basename(file_rel)).strip("_").lower()
    if not re.match(r"^[A-Za-z_][A-Za-z0-9_]*$", symbol):
        raise SpError("symbol %r is not a C name. Use --symbol NAME with letters, digits and _" % symbol)
    for other_list, a in project.all_assets():
        if a["file"] == file_rel and other_list == lname and a["symbol"] == symbol:
            with open(os.path.join(project.root, a["asm"])) as f:
                has_size = ("PUBLIC _%s_size" % symbol) in f.read()
            if has_size == args.no_size:
                raise SpError("%s is already in %s as %s, %s a size. Remove it with sp.py asset remove %s %s "
                              "and add it again." % (file_rel, lname, symbol,
                                                     "with" if has_size else "without", symbol, lname))
            out.append("%s is already in %s as %s. Nothing to do." % (file_rel, lname, symbol))
            print_externs(out, symbol, has_size)
            return
        if a["symbol"] == symbol:
            raise SpError("symbol %s is already used for %s in %s. Choose another with --symbol." % (symbol, a["file"], other_list))
    lst = os.path.join(project.root, lst_rel)
    lst_dir = os.path.dirname(lst)
    asm_name = "asset_%s.asm" % symbol
    asm = os.path.join(lst_dir, asm_name)
    if os.path.exists(asm):
        raise SpError("%s exists and was not written for this asset. Nothing was changed." % os.path.relpath(asm, project.root))
    section = "rodata_user" if lname == "main" else project.section(lname)
    template = ASSET_ASM_NO_SIZE if args.no_size else ASSET_ASM
    write_file(asm, template.format(file=file_rel, symbol=symbol, lname=lname, section=section,
                                     binary=os.path.relpath(path, lst_dir)))
    append_lst(lst, [asm_name])
    project.save()
    size = os.path.getsize(path)
    out.append("Added %s (%d bytes) to %s as %s, in %s" % (file_rel, size, lname, symbol, os.path.relpath(asm, project.root)))
    if project.is_page(lname):
        out.append("The data is at 0xC000 to 0xDFFF, so code reads it only while page %s is mapped: "
                   "from code in the page, or after sp_far8 has mapped it." % lname)
    elif lname != "main":
        out.append("The data is at 0xC000 or above, so code reads it only while bank %s is mapped: "
                   "from code in the bank, or after sp_far16 has mapped it." % lname)
    print_externs(out, symbol, not args.no_size)


def print_externs(out, symbol, has_size):
    out.append("C declarations:")
    out.append("    extern const uint8_t %s[];" % symbol)
    if has_size:
        out.append("    extern const uint16_t %s_size;" % symbol)


@command("asset", "remove", help="remove an asset that asset add placed; the data file stays",
         args=[(("name",), {"metavar": "SYMBOL_OR_FILE", "help": "the asset's C symbol, or its file"}),
               (("bank",), {"metavar": "BANK", "help": "bank name, bank number, page name, or main"})])
def cmd_asset_remove(args, out):
    project = Project.find(args.directory or ".")
    lname, lst_rel = resolve_list(project, args.bank)
    file_rel = None
    if os.path.exists(args.name):
        file_rel = os.path.relpath(os.path.realpath(args.name), project.root)
    match = [a for a in project.assets(lname) if a["symbol"] == args.name or a["file"] == file_rel]
    if not match:
        have = ", ".join(a["symbol"] for a in project.assets(lname)) or "none"
        raise SpError("no asset %s in %s. Assets there: %s" % (args.name, lname, have))
    a = match[0]
    lst = os.path.join(project.root, lst_rel)
    write_file(lst, "".join(l + "\n" for l in lst_entries(lst) if l != a["entry"]))
    os.remove(os.path.join(project.root, a["asm"]))
    project.save()
    out.append("Removed asset %s (%s) from %s, and deleted %s. %s is not changed." % (a["symbol"], a["file"], lname, a["asm"], a["file"]))


MAP_LINE = re.compile(r"^_(\w+)\s*=\s*\$([0-9A-Fa-f]+)\s*;\s*addr,\s*public,[^,]*,\s*([^,]*),\s*([^,]*),")
FAR_CALL = re.compile(r"\b(?:sp_far(?:16|8)(?:_ptr|_u8)?|sp_trk_init)\s*\(")
DATA16_CALL = re.compile(r"\bsp_data16(?:_ptr|_u8)?\s*\(")
NEXT_CHAR = re.compile(r"\s*(\S?)")


def read_map(path):
    """C name -> placement, from the public addresses in a z88dk map file:
    "main", ("bank", n) for section BANK_n, or ("page", p) for the 8K half
    BANK_n_L (page 2n) or BANK_n_H (page 2n + 1)."""
    where = {}
    for line in read_lines(path):
        m = MAP_LINE.match(line)
        if not m:
            continue
        b = re.match(r"BANK_(\d+)(?:_([LH]))?$", m.group(4).strip())
        if not b:
            where[m.group(1)] = "main"
        elif b.group(2):
            where[m.group(1)] = ("page", int(b.group(1)) * 2 + (b.group(2) == "H"))
        else:
            where[m.group(1)] = ("bank", int(b.group(1)))
    return where


def place_text(place):
    return "%s %d" % place


def strip_c(text):
    """C source with comments, strings and character constants replaced by spaces; newlines kept."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j])); i = j
        elif text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i)); i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(re.sub(r"[^\n]", " ", text[i:j])); i = j
        else:
            out.append(c); i += 1
    return "".join(out)


def call_spans(code, call):
    """(start, end) of the argument list of each call that the regex call finds."""
    spans = []
    for m in call.finditer(code):
        depth, j = 0, m.end() - 1
        while j < len(code):
            if code[j] == "(":
                depth += 1
            elif code[j] == ")":
                depth -= 1
                if depth == 0:
                    break
            j += 1
        spans.append((m.end(), j))
    return spans


def data16_fns(code):
    """Names of the functions that the file passes as fn to sp_data16, sp_data16_ptr and
    sp_data16_u8: the last name in the first argument, after any cast."""
    fns = set()
    for a, b in call_spans(code, DATA16_CALL):
        depth, j = 0, a
        while j < b and not (depth == 0 and code[j] == ","):
            depth += {"(": 1, ")": -1}.get(code[j], 0)
            j += 1
        names = re.findall(r"[A-Za-z_]\w*", code[a:j])
        if names:
            fns.add(names[-1])
    return fns


def arg_spans(code, macros):
    """(start, end) of each argument of a call of a macro in macros that the macro passes
    as the code to sp_far16 or sp_far8."""
    far = {k: v for k, v in macros.items() if v}
    if not far:
        return []
    spans = []
    for m in re.finditer(r"\b(" + "|".join(sorted(far, key=len, reverse=True)) + r")\s*\(", code):
        idx, depth, j, start = 0, 1, m.end(), m.end()
        while j < len(code) and depth:
            ch = code[j]
            if ch == "(":
                depth += 1
            elif ch == ")":
                depth -= 1
            if depth == 0 or (depth == 1 and ch == ","):
                if idx in far[m.group(1)]:
                    spans.append((start, j))
                idx += 1
                start = j + 1
            j += 1
    return spans


def references(path, macros=None, macro_lines=None):
    """(line, name) for every identifier used inside a brace block of a C file, except:
    extern declarations; the arguments of sp_far16, sp_far8 and their _ptr and _u8 forms;
    in a function that the file passes to sp_data16, sp_data16_ptr or sp_data16_u8, every
    name that is not called; the address of an array that the file declares extern
    with [], that is its name with no [ after it and no * before it; and a call by name
    of a function-like macro on a line that macro_lines (from macro_names) gives it."""
    with open(path, errors="replace") as f:
        raw = strip_c(f.read())
    code = re.sub(r"^[ \t]*#.*$", lambda m: " " * len(m.group(0)), raw, flags=re.M)   # preprocessor lines
    spans = call_spans(code, FAR_CALL) + arg_spans(code, macros or {})
    # a macro counts only where it is called by name, on a line where it is defined
    macro_lines = macro_lines or {}
    windowed = data16_fns(code)
    arrays = set()
    depth, line, refs = 0, 1, []
    statement_extern = False
    candidate = func = None        # the first name before a "(" in a file level statement; the function being read
    for t in re.finditer(r"[A-Za-z_]\w*|[{}\n;=]", code):
        tok = t.group(0)
        after = NEXT_CHAR.match(code, t.end()).group(1)
        i = t.start() - 1
        while i >= 0 and code[i].isspace():
            i -= 1
        before = code[i] if i >= 0 else ""
        if tok == "\n":
            line += 1
        elif tok == "{":
            if depth == 0:
                func = candidate
            depth += 1
        elif tok == "}":
            depth = max(0, depth - 1)
            if depth == 0:
                func = candidate = None
        elif tok in ";=":
            if tok == ";":
                statement_extern = False
            if depth == 0:
                candidate = None
        elif tok == "extern":
            statement_extern = True
        elif statement_extern:
            if after == "[":
                arrays.add(tok)
        elif depth == 0:
            if after == "(" and candidate is None:
                candidate = tok
        elif any(a <= t.start() < b for a, b in spans):
            continue
        elif after != "(" and func in windowed:
            continue
        elif tok in arrays and after != "[" and before != "*":
            continue
        elif after == "(" and any(a < line <= b for a, b in macro_lines.get(tok, ())):
            continue
        elif before == "." or (before == ">" and i > 0 and code[i - 1] == "-"):
            continue        # a struct member
        else:
            refs.append((line, tok))
    defined = set(re.findall(r"^[A-Za-z_][^;{}=()]*?\b([A-Za-z_]\w*)\s*\([^;{}]*\)\s*(?:__\w+\s*)*\{", code, flags=re.M))
    defined |= set(re.findall(r"^static\b[^;(]*?\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*(?:=|;)", code, flags=re.M))
    return [(l, n) for l, n in refs if n not in defined]


def strip_comments(text):
    """C source with comments replaced by spaces; newlines, strings and character constants kept."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("/*", i):
            j = text.find("*/", i + 2)
            j = n if j < 0 else j + 2
            out.append(re.sub(r"[^\n]", " ", text[i:j])); i = j
        elif text.startswith("//", i):
            j = text.find("\n", i)
            j = n if j < 0 else j
            out.append(" " * (j - i)); i = j
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c and text[j] != "\n":
                j += 2 if text[j] == "\\" else 1
            j = min(j + 1, n)
            out.append(text[i:j]); i = j
        else:
            out.append(c); i += 1
    return "".join(out)


def directives(path, cache):
    """The preprocessor lines of a file: (line, word, rest), comments removed and lines
    continued with a backslash joined, line being where the directive starts."""
    if path not in cache:
        with open(path, errors="replace") as fh:
            lines = strip_comments(fh.read()).split("\n")
        found, i = [], 0
        while i < len(lines):
            first, text = i + 1, lines[i]
            while text.endswith("\\") and i + 1 < len(lines):
                i += 1
                text = text[:-1] + " " + lines[i]
            m = re.match(r"[ \t]*#[ \t]*([A-Za-z_]\w*)(.*)", text)
            if m:
                found.append((first, m.group(1), m.group(2).strip()))
            i += 1
        cache[path] = found
    return cache[path]


PP_TOKEN = re.compile(r"\s*(?:(0[xX][0-9a-fA-F]+|[0-9]+)[uUlL]*|([A-Za-z_]\w*)|(<<|>>|<=|>=|==|!=|&&|\|\||[-+*/%<>!~&|^?:(),]))")
PP_BINARY = {"*": 10, "/": 10, "%": 10, "+": 9, "-": 9, "<<": 8, ">>": 8, "<": 7, ">": 7, "<=": 7,
             ">=": 7, "==": 6, "!=": 6, "&": 5, "^": 4, "|": 3, "&&": 2, "||": 1}


def pp_tokens(text, where):
    toks, i = [], 0
    while i < len(text):
        m = PP_TOKEN.match(text, i)
        if not m:
            if text[i:].strip() == "":
                break
            raise SpError("%s: the audit cannot read this #if: %s" % (where, text))
        toks.append(("n", int(m.group(1), 0) if not re.fullmatch(r"0[0-7]+", m.group(1)) else int(m.group(1), 8))
                    if m.group(1) else ("i", m.group(2)) if m.group(2) else ("o", m.group(3)))
        i = m.end()
    return toks


def pp_expand(toks, objs, funcs, where, hidden=frozenset()):
    """toks with defined NAME and defined(NAME) worked out and object-like macros
    replaced by their bodies, as the preprocessor does for #if."""
    out, i = [], 0
    while i < len(toks):
        kind, val = toks[i]
        if kind == "i" and val == "defined":
            if i + 1 < len(toks) and toks[i + 1] == ("o", "("):
                if i + 3 >= len(toks) or toks[i + 2][0] != "i" or toks[i + 3] != ("o", ")"):
                    raise SpError("%s: the audit cannot read this #if" % where)
                name, i = toks[i + 2][1], i + 4
            elif i + 1 < len(toks) and toks[i + 1][0] == "i":
                name, i = toks[i + 1][1], i + 2
            else:
                raise SpError("%s: the audit cannot read this #if" % where)
            out.append(("n", 1 if name in objs or name in funcs else 0))
            continue
        if kind == "i" and val in objs and val not in hidden:
            out.extend(pp_expand(pp_tokens(objs[val], where), objs, funcs, where, hidden | {val}))
        elif kind == "i" and val in funcs and i + 1 < len(toks) and toks[i + 1] == ("o", "("):
            raise SpError("%s: the audit cannot evaluate a function-like macro in #if" % where)
        elif kind == "i":
            out.append(("n", 0))        # a name that is not a macro is 0
        else:
            out.append((kind, val))
        i += 1
    return out


def pp_eval(text, objs, funcs, where):
    """The value of the #if or #elif expression text, as a C preprocessor works it out."""
    toks = pp_expand(pp_tokens(text, where), objs, funcs, where)
    pos = [0]

    def peek():
        return toks[pos[0]] if pos[0] < len(toks) else ("e", None)

    def take(op=None):
        t = peek()
        if op is not None and t != ("o", op):
            raise SpError("%s: the audit cannot read this #if: %s" % (where, text))
        pos[0] += 1
        return t

    def unary():
        kind, val = take()
        if kind == "n":
            return val
        if (kind, val) == ("o", "("):
            v = cond()
            take(")")
            return v
        if kind == "o" and val in "!~-+":
            v = unary()
            return {"!": int(not v), "~": ~v, "-": -v, "+": v}[val]
        raise SpError("%s: the audit cannot read this #if: %s" % (where, text))

    def binary(level):
        left = unary()
        while True:
            kind, op = peek()
            if kind != "o" or PP_BINARY.get(op, 0) < level:
                return left
            take()
            right = binary(PP_BINARY[op] + 1)
            if op in "/%" and right == 0:
                raise SpError("%s: division by 0 in #if" % where)
            if op == "/":
                left = abs(left) // abs(right) * (1 if (left < 0) == (right < 0) else -1)
            elif op == "%":
                left = left - right * (abs(left) // abs(right) * (1 if (left < 0) == (right < 0) else -1))
            else:
                left = {"*": lambda a, b: a * b, "+": lambda a, b: a + b, "-": lambda a, b: a - b,
                        "<<": lambda a, b: a << b, ">>": lambda a, b: a >> b,
                        "<": lambda a, b: int(a < b), ">": lambda a, b: int(a > b),
                        "<=": lambda a, b: int(a <= b), ">=": lambda a, b: int(a >= b),
                        "==": lambda a, b: int(a == b), "!=": lambda a, b: int(a != b),
                        "&": lambda a, b: a & b, "^": lambda a, b: a ^ b, "|": lambda a, b: a | b,
                        "&&": lambda a, b: int(bool(a) and bool(b)),
                        "||": lambda a, b: int(bool(a) or bool(b))}[op](left, right)

    def cond():
        c = binary(1)
        if peek() == ("o", "?"):
            take()
            a = cond()
            take(":")
            b = cond()
            return a if c else b
        return c

    v = cond()
    if pos[0] != len(toks):
        raise SpError("%s: the audit cannot read this #if: %s" % (where, text))
    return v


def parse_defines(items):
    """{name: value} from -D arguments in the compiler's form NAME or NAME=VALUE."""
    defs = {}
    for d in items or []:
        name, _, value = d.partition("=")
        if not re.fullmatch(r"[A-Za-z_]\w*", name):
            raise SpError("-D %s: not a macro name" % d)
        defs[name] = value if "=" in d else "1"
    return defs


def macro_names(path, include_dirs, cache, defines=None):
    """The function-like macros in force in the C file path, as the preprocessor sees them
    with the defines given (as with -D): the file is read in order, and each file it
    includes with #include "..." where the #include is, searched for beside the including
    file, then in include_dirs. #if, #ifdef, #ifndef, #elif and #else are worked out, so a
    #define, #undef or #include that the preprocessor removes does not count. Returns
    ({name: the indexes of the parameters that the macro passes as the code to sp_far16
    or sp_far8}, {name: [(first, last), ...]}), the second being the lines of path where
    the name is a function-like macro."""
    top = os.path.abspath(path)
    objs, funcs = dict(defines or {}), {}
    far_of, spans, opened = {}, {}, {}
    once = set()

    def walk(f, depth, at):
        if depth > 64:
            raise SpError("%s: #include nested more than 64 deep" % f)
        stack = []                  # (parent live, a branch was taken, this branch live)
        live = True
        for line, word, rest in directives(f, cache):
            here = line if f == top else at
            where = "%s:%d" % (f, line)
            if word in ("if", "ifdef", "ifndef"):
                if live:
                    if word == "if":
                        v = bool(pp_eval(rest, objs, funcs, where))
                    else:
                        name = rest.split()[0] if rest.split() else ""
                        v = (name in objs or name in funcs) == (word == "ifdef")
                else:
                    v = False
                stack.append((live, v))
                live = live and v
            elif word == "elif":
                if not stack:
                    continue
                parent, taken = stack[-1]
                v = parent and not taken and bool(pp_eval(rest, objs, funcs, where))
                stack[-1] = (parent, taken or v)
                live = v
            elif word == "else":
                if not stack:
                    continue
                parent, taken = stack[-1]
                live = parent and not taken
                stack[-1] = (parent, True)
            elif word == "endif":
                if stack:
                    live = stack.pop()[0]
            elif not live:
                continue
            elif word == "define":
                m = re.match(r"([A-Za-z_]\w*)(\()?", rest)
                if not m:
                    continue
                name = m.group(1)
                close(name, here)
                if m.group(2):
                    pm = re.match(r"[A-Za-z_]\w*\(([^)]*)\)(.*)", rest)
                    params = [x.strip() for x in pm.group(1).split(",")]
                    far = set()
                    for c in re.finditer(r"\bsp_far(?:16|8)(?:_ptr|_u8)?\s*\(\s*([A-Za-z_]\w*)\s*,", pm.group(2)):
                        if c.group(1) in params:
                            far.add(params.index(c.group(1)))
                    funcs[name] = far
                    objs.pop(name, None)
                    far_of.setdefault(name, set()).update(far)
                    opened[name] = here
                else:
                    objs[name] = rest[m.end():].strip()
            elif word == "undef":
                name = rest.split()[0] if rest.split() else ""
                close(name, here)
                objs.pop(name, None)
            elif word == "pragma" and rest.split()[:1] == ["once"]:
                once.add(f)
            elif word == "include":
                m = re.match(r'"([^"]+)"', rest)
                if not m:
                    continue
                for d in [os.path.dirname(f)] + list(include_dirs):
                    cand = os.path.abspath(os.path.join(d, m.group(1)))
                    if os.path.isfile(cand):
                        if cand not in once:
                            walk(cand, depth + 1, here)
                        break

    def close(name, line):
        if name in funcs:
            del funcs[name]
            spans.setdefault(name, []).append((opened.pop(name), line))

    walk(top, 0, 0)
    for name in list(funcs):
        close(name, float("inf"))
    return far_of, spans


# ---------------------------------------------------------------------------
# core
# ---------------------------------------------------------------------------

@command("core", "set", help="state the core version that the project requires (docs/tools.md)",
         args=[(("version",), {"metavar": "VERSION", "help": "core version, for example 3.03.03"})])
def cmd_core_set(args, out):
    project = Project.find(args.directory or ".")
    project.core = parse_core(args.version)
    project.save()
    out.append("The project requires core %s: SP_CORE_REQUIRED is 0x%02X%02X%02X"
               % ((core_text(project.core),) + project.core))
    if project.type == "nex":
        out.append("The NEX header asks .nexload for core %s or newer" % core_text(project.core))


@command("core", "clear", help="remove the project's core version setting")
def cmd_core_clear(args, out):
    project = Project.find(args.directory or ".")
    if project.core is None:
        out.append("The project states no core version. Nothing to do.")
        return
    project.core = None
    project.save()
    out.append("The project states no core version now")


@command("core", "show", help="show the core version that the project requires")
def cmd_core_show(args, out):
    project = Project.find(args.directory or ".")
    if project.core is None:
        out.append("The project states no core version")
    else:
        out.append("The project requires core %s (SP_CORE_REQUIRED 0x%02X%02X%02X)"
                   % ((core_text(project.core),) + project.core))


# ---------------------------------------------------------------------------
# nex append
# ---------------------------------------------------------------------------

NEX_FILE_HANDLE_ADDR = 140      # NEX header: 16-bit address where .nexload stores the open file's handle
NEX_TRAILER_MAGIC = b"NXAD"


@command("nex", "append",
         help="append a data file to a NEX, so the program can read it from its own open NEX file (docs/file.md)",
         args=[(("nex",), {"metavar": "NEX", "help": "the NEX file that the linker wrote"}),
               (("data",), {"metavar": "DATA", "help": "the file to append"}),
               (("output",), {"metavar": "OUTPUT", "help": "the NEX to write; it can be neither of the other two files"})])
def cmd_nex_append(args, out):
    with open(args.nex, "rb") as f:
        nex = f.read()
    with open(args.data, "rb") as f:
        data = f.read()
    if nex[:4] != b"Next" or len(nex) < 512:
        raise SpError("%s is not a NEX file" % args.nex)
    handle = int.from_bytes(nex[NEX_FILE_HANDLE_ADDR:NEX_FILE_HANDLE_ADDR + 2], "little")
    if nex[4:8] >= b"V1.2" and 0 < handle < 0x4000:
        raise SpError("%s has the file handle address 0x%04X. .nexload puts the handle in register C for an "
                      "address below 0x4000, so the program gets none. The address must be 0x4000 to 0xFFFF" % (args.nex, handle))
    if nex[4:8] < b"V1.2" or nex[NEX_FILE_HANDLE_ADDR:NEX_FILE_HANDLE_ADDR + 2] == b"\0\0":
        raise SpError("%s has no file handle address in its header: .nexload would close the file. "
                      "Link src/file/sp_nex_fd.asm in main memory; it defines __z_fd_nex, the symbol "
                      "that appmake looks for" % args.nex)
    if nex[-4:] == NEX_TRAILER_MAGIC:
        raise SpError("%s already has appended data" % args.nex)
    for other in (args.nex, args.data):
        if os.path.abspath(args.output) == os.path.abspath(other):
            raise SpError("the output must be a different file from %s" % other)
    tmp = args.output + ".sp-tmp"
    with open(tmp, "wb") as f:
        f.write(nex)
        f.write(data)
        f.write(len(nex).to_bytes(4, "little") + NEX_TRAILER_MAGIC)
    os.replace(tmp, args.output)
    out.append("wrote %s: NEX %d bytes, data at offset %d, %d bytes" % (args.output, len(nex), len(nex), len(data)))


# ---------------------------------------------------------------------------
# dotn append
# ---------------------------------------------------------------------------

@command("dotn", "append",
         help="append a data file to a dot command, so the program can read it from its own open file (docs/file.md)",
         args=[(("dot",), {"metavar": "DOT", "help": "the dot command that the linker wrote"}),
               (("data",), {"metavar": "DATA", "help": "the file to append"}),
               (("output",), {"metavar": "OUTPUT", "help": "the dot command to write; it can be neither of the other two files"})])
def cmd_dotn_append(args, out):
    with open(args.dot, "rb") as f:
        dot = f.read()
    with open(args.data, "rb") as f:
        data = f.read()
    if not dot:
        raise SpError("%s is empty" % args.dot)
    if dot[:4] == b"Next":
        raise SpError("%s is a NEX file. Use sp.py nex append for a NEX" % args.dot)
    if dot[-4:] == NEX_TRAILER_MAGIC:
        raise SpError("%s already has appended data" % args.dot)
    for other in (args.dot, args.data):
        if os.path.abspath(args.output) == os.path.abspath(other):
            raise SpError("the output must be a different file from %s" % other)
    tmp = args.output + ".sp-tmp"
    with open(tmp, "wb") as f:
        f.write(dot)
        f.write(data)
        f.write(len(dot).to_bytes(4, "little") + NEX_TRAILER_MAGIC)
    os.replace(tmp, args.output)
    out.append("wrote %s: dot command %d bytes, data at offset %d, %d bytes" % (args.output, len(dot), len(dot), len(data)))


def find_maps(project, given, what):
    """The link maps to read: the files given with --map, or every .map in
    build/TYPE/tmp/, build/tmp/ and build/tmp-*/. `what` ends the error when
    there is none: what the command reads the map for."""
    build = os.path.join(project.root, "build")
    maps = []
    for m in given or []:
        if not os.path.isfile(m):
            raise SpError("--map %s: no such file. Run make first." % m)
        maps.append(m)
    if not given and os.path.isdir(build):
        for d in sorted(os.listdir(build)):
            if d == "tmp" or d.startswith("tmp-"):
                folder = os.path.join(build, d)
            elif os.path.isdir(os.path.join(build, d, "tmp")):
                folder = os.path.join(build, d, "tmp")
            else:
                continue
            maps.extend(os.path.join(folder, f) for f in sorted(os.listdir(folder)) if f.endswith(".map"))
    if not maps:
        raise SpError("no link map in build/debug/tmp/. Run make first: %s." % what)
    return maps


@command("audit", help="report code in one bank that uses a function or data linked in another bank (run make first)",
         args=[(("-D",), {"dest": "defines", "action": "append", "metavar": "NAME[=VALUE]",
                          "help": "a macro that the compiler defines, as with zcc -D; give each one the build passes"}),
               (("--map",), {"dest": "maps", "action": "append", "metavar": "FILE",
                             "help": "the link map to read; default every .map in build/TYPE/tmp/ (each build "
                                     "type's folder), build/tmp/ and build/tmp-*/"})])
def cmd_audit(args, out):
    project = Project.find(args.directory or ".")
    defines = parse_defines(args.defines)
    maps = find_maps(project, args.maps, "the audit reads where the linker placed each name")
    newest_src = 0.0
    findings, files = [], 0
    include_dirs = [os.path.join(project.root, "src"), os.path.join(project.lib_abs(), "src")]
    macro_cache = {}
    done = set()                # lists already audited, with the first map that links them
    sources = project.sources()  # the files each list compiles, with @ lines followed
    for map_path in maps:
        where = read_map(map_path)
        linked = set(where.values())
        for lname, lst_rel in project.lists():
            caller = project.place(lname)
            if lname in done:
                continue
            if caller != "main" and caller not in linked:
                continue        # a bank that this map does not link, such as a debug-only bank
            done.add(lname)
            for path in sources[lname]:
                if not path.endswith(".c") or not os.path.isfile(path):
                    continue
                files += 1
                newest_src = max(newest_src, os.path.getmtime(path))
                seen = set()
                macros, spans = macro_names(path, include_dirs, macro_cache, defines)
                for line, name in references(path, macros, spans):
                    place = where.get(name)
                    if place is None or place == "main" or place == caller or (line, name) in seen:
                        continue
                    seen.add((line, name))
                    findings.append("%s:%d: %s uses %s, which is in %s"
                                    % (os.path.relpath(path, project.root), line,
                                       "main memory" if caller == "main" else "%s %s (%d)" % (caller[0], lname, caller[1]),
                                       name, place_text(place)))
        if os.path.getmtime(map_path) < newest_src:
            out.append("warning: %s is older than a source file. Run make, then audit again." % os.path.relpath(map_path, project.root))
    skipped = [lname for lname, _ in project.lists() if lname not in done]
    out.extend(findings)
    if findings:
        raise SpError("%d use%s of a name in another bank. Call bank code from main memory with sp_far16 or "
                      "sp_far16_ptr, and page code with sp_far8 or sp_far8_ptr. Read bank data in a function "
                      "that sp_data16 calls. Or move the name to main memory or to the caller's bank."
                      % (len(findings), "" if len(findings) == 1 else "s"))
    out.append("audit: %d C files, no use of a name in another bank (maps: %s)"
               % (files, ", ".join(os.path.relpath(m, project.root) for m in maps)))
    if skipped:
        out.append("not audited, linked in no map: %s" % ", ".join(skipped))


SIZE_LINE = re.compile(r"^(\w+)\s*=\s*\$([0-9A-Fa-f]+)\s*;\s*(addr|const),\s*(public|local),[^,]*,\s*[^,]*,"
                       r"\s*([^,]*),\s*(.*)$")
PLACE_BYTES = {"bank": 16384, "page": 8192}


def section_place(section):
    """Where a map section is: "main", ("bank", n) or ("page", p), as read_map names it."""
    b = re.match(r"BANK_(\d+)(?:_([LH]))?$", section)
    if not b:
        return "main"
    if b.group(2):
        return ("page", int(b.group(1)) * 2 + (b.group(2) == "H"))
    return ("bank", int(b.group(1)))


def read_sizes(path):
    """Place -> [used bytes, [(bytes, names, file)]] from a z88dk map file.
    The names of a section are its C names (with a leading _) and its public
    labels; each has the bytes from its address to the next name's, the last
    to the section's tail (__SECTION_tail). Names at one address are one entry.
    Bytes before a section's first name are an entry with no name. A name
    outside its section's head to tail, such as a z88dk stub that is an alias
    of an address elsewhere, is left out, and so is a section with no name left.
    Used bytes are the sections' tail minus head."""
    names, bounds = {}, {}
    for line in read_lines(path):
        m = SIZE_LINE.match(line)
        if not m:
            continue
        name, addr, kind, scope, section, src = m.groups()
        section = section.strip()
        if kind == "const":
            b = re.match(r"__(\w+)_(head|tail)$", name)
            if b:
                bounds.setdefault(b.group(1), {})[b.group(2)] = int(addr, 16)
            continue
        if not section or not (name.startswith("_") or scope == "public"):
            continue
        src = re.sub(r":\d+$", "", src.strip())
        names.setdefault(section, {}).setdefault(int(addr, 16), []).append((name, src))
    places = {}
    for section, by_addr in names.items():
        head, tail = bounds.get(section, {}).get("head"), bounds.get(section, {}).get("tail")
        if head is None or tail is None:
            continue
        addrs = sorted(a for a in by_addr if head <= a < tail)
        if not addrs:
            continue
        place = places.setdefault(section_place(section), [0, []])
        place[0] += tail - head
        if addrs[0] > head:
            place[1].append((addrs[0] - head, [], ""))
        for i, a in enumerate(addrs):
            end = addrs[i + 1] if i + 1 < len(addrs) else tail
            here = by_addr[a]
            shown = sorted(set(n[1:] if n.startswith("_") else n for n, _ in here))
            files = [f for n, f in here if n.startswith("_")] or [f for _, f in here]
            place[1].append((end - a, shown, files[0]))
    return places


@command("size", help="list the bytes each bank and page uses, and with a name every function and data in it "
                      "(run make first)",
         args=[(("places",), {"nargs": "*", "metavar": "NAME",
                              "help": "a bank or page name from banks.mk, or main; lists its names, largest first"}),
               (("--map",), {"dest": "maps", "action": "append", "metavar": "FILE",
                             "help": "the link map to read; default every .map that sp.py audit reads"})])
def cmd_size(args, out):
    project = Project.find(args.directory or ".")
    maps = find_maps(project, args.maps, "the sizes come from where the linker placed each name")
    label = {"main": "main memory"}
    for lname, _ in project.lists():
        place = project.place(lname)
        if place != "main":
            label[place] = "%s %s (%d)" % (place[0], lname, place[1])
    for lname in args.places:
        if lname != "main" and lname not in dict(project.banks) and lname not in dict(project.pages):
            raise SpError("%s: no bank or page of that name in banks.mk, and not main." % lname)
    for map_path in maps:
        if len(maps) > 1:
            out.append("%s:" % os.path.relpath(map_path, project.root))
        places = read_sizes(map_path)
        order = sorted((p for p in places if p != "main"), key=lambda p: (p[0], p[1]))
        if not args.places:
            for place in order:
                used = places[place][0]
                out.append("%s: %d bytes, %d free"
                           % (label.get(place, place_text(place)), used, PLACE_BYTES[place[0]] - used))
            continue
        for lname in args.places:
            place = project.place(lname)
            if place not in places:
                out.append("%s: no names in this map" % label[place])
                continue
            used, entries = places[place]
            if place == "main":
                out.append("%s: %d bytes in sections with names" % (label[place], used))
            else:
                out.append("%s: %d bytes, %d free" % (label[place], used, PLACE_BYTES[place[0]] - used))
            for size, shown, src in sorted(entries, key=lambda e: (-e[0], e[1])):
                out.append("%7d  %s%s" % (size, ", ".join(shown) or "(no name)", "  " + src if src else ""))


@command("check", help="run the framework's make check (compiles every library file)",
         args=[(("folders",), {"nargs": "*", "metavar": "FOLDER",
                               "help": "library folders to check, for example layer2; default all"})])
def cmd_check(args, out):
    try:
        root = Project.find(args.directory or ".").lib_abs()
    except SpError:
        root = OWN_FRAMEWORK
    fw = Framework(root)
    cmd = ["make", "-C", fw.root, "check"]
    if args.folders:
        dirs = []
        for f in args.folders:
            if not os.path.isdir(os.path.join(fw.root, "src", f)):
                raise SpError("the framework has no folder src/%s" % f)
            dirs.append("src/" + f)
        cmd.append("DIRS=" + " ".join(dirs))
    print(" ".join(cmd), flush=True)
    try:
        code = subprocess.call(cmd)
    except FileNotFoundError:
        raise SpError("make was not found. Install make, then run sp.py check again.")
    if code != 0:
        raise SpError("make check failed (exit code %d). The lines starting FAILED name the files." % code)
    out.append("make check passed")


@command("desktop", "build", help="experimental: build the program for this computer, with SDL3 (docs/desktop.md)",
         args=[(("--out",), {"metavar": "DIR", "help": "the build folder; default build/desktop in the project"}),
               (("--define", "-D"), {"dest": "defines", "action": "append", "default": [], "metavar": "NAME[=VALUE]",
                                     "help": "a define for the compiler, as in the program's own CFLAGS"}),
               (("--include", "-I"), {"dest": "includes", "action": "append", "default": [], "metavar": "DIR",
                                      "help": "a folder of headers, relative to the project, for example "
                                              "the one the Makefile writes to"}),
               (("--data",), {"metavar": "FILE", "help": "the data that sp.py nex append puts after the NEX"}),
               (("--sanitize",), {"action": "store_true",
                                  "help": "build with the compiler's undefined behaviour checks"})])
def cmd_desktop_build(args, out):
    if TOOLS_DIR not in sys.path:
        sys.path.insert(0, TOOLS_DIR)
    sys.dont_write_bytecode = True      # no __pycache__ folder in the framework's tools/
    import sp_desktop
    project = Project.find(args.directory or ".")
    try:
        program = sp_desktop.build(project, OWN_FRAMEWORK, args.out, args.defines, args.includes, args.sanitize, args.data, out)
    except sp_desktop.DesktopError as e:
        raise SpError(str(e))
    rel = os.path.relpath(program)
    out.append("Built %s" % (program if rel.startswith("..") else rel))


@command("gfx", help="graphics conversion commands (docs/gfx.md); \"sp.py gfx --help\" lists them",
         args=[(("rest",), {"nargs": argparse.REMAINDER, "metavar": "ARGS"})], add_help=False)
def cmd_gfx(args, out):
    """Hands its arguments to sp_gfx.main(argv), from sp_gfx.py beside sp.py."""
    if not os.path.isfile(os.path.join(TOOLS_DIR, "sp_gfx.py")):
        raise SpError("the gfx commands are not installed: %s has no sp_gfx.py" % TOOLS_DIR)
    if TOOLS_DIR not in sys.path:
        sys.path.insert(0, TOOLS_DIR)
    sys.dont_write_bytecode = True      # no __pycache__ folder in the framework's tools/
    import sp_gfx
    code = sp_gfx.main(list(args.rest))
    if code:
        raise SpGfxExit(code)


@command("snd", help="sample conversion commands (docs/tools.md); \"sp.py snd --help\" lists them",
         args=[(("rest",), {"nargs": argparse.REMAINDER, "metavar": "ARGS"})], add_help=False)
def cmd_snd(args, out):
    """Hands its arguments to sp_snd.main(argv), from sp_snd.py beside sp.py."""
    if not os.path.isfile(os.path.join(TOOLS_DIR, "sp_snd.py")):
        raise SpError("the snd commands are not installed: %s has no sp_snd.py" % TOOLS_DIR)
    if TOOLS_DIR not in sys.path:
        sys.path.insert(0, TOOLS_DIR)
    sys.dont_write_bytecode = True      # no __pycache__ folder in the framework's tools/
    import sp_snd
    code = sp_snd.main(list(args.rest))
    if code:
        raise SpGfxExit(code)


@command("trk", help="song compiler commands (docs/tools.md); \"sp.py trk --help\" lists them",
         args=[(("rest",), {"nargs": argparse.REMAINDER, "metavar": "ARGS"})], add_help=False)
def cmd_trk(args, out):
    """Hands its arguments to sp_trk.main(argv), from sp_trk.py beside sp.py."""
    if not os.path.isfile(os.path.join(TOOLS_DIR, "sp_trk.py")):
        raise SpError("the trk commands are not installed: %s has no sp_trk.py" % TOOLS_DIR)
    if TOOLS_DIR not in sys.path:
        sys.path.insert(0, TOOLS_DIR)
    sys.dont_write_bytecode = True      # no __pycache__ folder in the framework's tools/
    import sp_trk
    code = sp_trk.main(list(args.rest))
    if code:
        raise SpGfxExit(code)


@command("say", help="English text into the speech folder's symbols (docs/tools.md); \"sp.py say --help\" describes it",
         args=[(("rest",), {"nargs": argparse.REMAINDER, "metavar": "ARGS"})], add_help=False)
def cmd_say(args, out):
    """Hands its arguments to sp_say_text.main(argv), from sp_say_text.py beside sp.py."""
    if not os.path.isfile(os.path.join(TOOLS_DIR, "sp_say_text.py")):
        raise SpError("the say command is not installed: %s has no sp_say_text.py" % TOOLS_DIR)
    if TOOLS_DIR not in sys.path:
        sys.path.insert(0, TOOLS_DIR)
    sys.dont_write_bytecode = True      # no __pycache__ folder in the framework's tools/
    import sp_say_text
    code = sp_say_text.main(list(args.rest))
    if code:
        raise SpGfxExit(code)


class SpGfxExit(Exception):
    """sp_gfx.main, sp_snd.main, sp_trk.main or sp_say_text.main returned a non-zero exit code; it has printed its own message."""


# ---------------------------------------------------------------------------
# git
# ---------------------------------------------------------------------------

def have_git():
    try:
        subprocess.run(["git", "--version"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)
        return True
    except (OSError, subprocess.CalledProcessError):
        return False


def run_git(argv, cwd):
    r = subprocess.run(["git"] + argv, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                       universal_newlines=True)
    if r.returncode != 0:
        raise SpError("git %s failed in %s:\n%s" % (" ".join(argv), cwd, r.stdout.strip()))


# ---------------------------------------------------------------------------

def main(argv=None):
    parser = build_parser()
    argv = list(sys.argv[1:] if argv is None else argv)
    # Everything after "gfx" belongs to sp_gfx, after "snd" to sp_snd,
    # after "trk" to sp_trk, and after "say" to sp_say_text, options such as --help included.
    i = 2 if argv[:1] == ["-C"] else 0
    passthrough = None
    if argv[i:i + 1] in (["gfx"], ["snd"], ["trk"], ["say"]):
        argv, passthrough = argv[:i + 1], argv[i + 1:]
    args = parser.parse_args(argv)
    if passthrough is not None:
        args.rest = passthrough
    if not getattr(args, "handler", None):
        getattr(args, "help_parser", parser).print_help()
        return 2
    out = []
    try:
        if args.directory and args.handler is cmd_new:
            args.name = os.path.join(args.directory, args.name)
        args.handler(args, out)
    except SpGfxExit as e:
        for line in out:
            print(line)
        sys.stdout.flush()
        return int(str(e)) if str(e).lstrip("-").isdigit() else 1
    except SpError as e:
        for line in out:
            print(line)
        sys.stdout.flush()
        print("sp.py: error: %s" % e, file=sys.stderr)
        return 1
    except OSError as e:
        for line in out:
            print(line)
        sys.stdout.flush()
        print("sp.py: error: %s" % e, file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("sp.py: stopped", file=sys.stderr)
        return 130
    for line in out:
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
