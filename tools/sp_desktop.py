"""sp_desktop.py: the desktop build of a project (docs/desktop.md).

sp.py desktop build calls build(). The steps:

1. zxn_names.h: z88dk's names for registers, ports and their bits, read from
   the z88dk Docker image, as plain defines.
2. The program's and the library's C files, copied into the build folder in the
   form that a host compiler takes (convert()).
3. The data files that .asm files place in the banks, as C arrays.
4. A compile of each file, an archive of the library, and the link with SDL3.
"""

import concurrent.futures
import hashlib
import os
import re
import shlex
import subprocess
import sys

Z88DK_IMAGE = os.environ.get("Z88DK_IMAGE", "z88dk/z88dk:latest")
Z88DK_HEADERS = ("libsrc/newlib/target/zxn/config_zxn.h",
                 "include/_DEVELOPMENT/common/arch/zxn.h",
                 "include/_DEVELOPMENT/common/arch/zxn/esxdos.h",
                 "include/_DEVELOPMENT/common/input/input_zx.h")

# The library folders and files that the desktop build has.
FOLDERS = ("ay", "clock", "df", "draw", "dma", "input", "irq", "iso3d", "layer2", "mem", "palette", "rand", "sprite", "text", "tilemap",
           "tracker", "zxn")
FILES = ("sp_dir_make_all", "sp_file_line_read", "sp_nex_data_open", "sp_nex_data_read", "sp_nex_data_seek",
         "sp_nex_data_seek_fwd", "sp_nex_data_seek_bwd")
NOT_HERE = ("sp_page_alloc", "sp_page_free", "sp_page_run_reserve", "sp_page_total",    # NextZXOS calls
            "sp_irq_vector_set")                                                          # the model has the frame interrupt only

PLAYER = ("vt_sound.asm", "PT3PROM.asm")       # the PT3 player: desktop/vt_sound.c takes their place

SOURCE_EXT = (".c", ".h", ".inc")


class DesktopError(Exception):
    """An error with a message for the user."""


# ---------------------------------------------------------------------------
# z88dk's names
# ---------------------------------------------------------------------------

def names_header(text):
    """The text of zxn_names.h, from the text of the z88dk headers."""
    out, seen = ["/* Written by sp.py desktop build from z88dk's headers. */"], set()

    def add(name, value):
        if name not in seen:
            seen.add(name)
            out.append("#define %s %s" % (name, value))

    for line in text.splitlines():
        m = re.match(r"\s*__sfr\s+(?:__banked\s+)?__at\s*\(?\s*(\w+)\s*\)?\s+(IO_\w+)\s*;", line)
        if m:
            add("SP_PORT_" + m.group(2), m.group(1))
            add(m.group(2), "sp_host_in(%s)" % m.group(1))
            continue
        m = re.match(r"\s*#\s*define\s+(\w+)[ \t]+(\S.*)$", line)
        if not m or m.group(1).startswith(("ZXN_", "IO_", "z80_", "esx_", "in_", "intrinsic_")):
            continue
        value = re.sub(r"//.*|/\*.*?\*/", "", m.group(2)).strip()
        if value and not value.endswith("\\") and "extern" not in value and "__asm" not in value:
            add(m.group(1), value)
    return "\n".join(out) + "\n"


def write_names(path):
    if os.path.isfile(path):
        return
    cmd = ["docker", "run", "--rm", Z88DK_IMAGE, "sh", "-c",
           "cd /opt/z88dk && cat " + " ".join(Z88DK_HEADERS)]
    try:
        r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except FileNotFoundError:
        raise DesktopError("docker was not found. The desktop build reads z88dk's names from its Docker image.")
    if r.returncode != 0:
        raise DesktopError("could not read the headers in %s: %s" % (Z88DK_IMAGE, r.stderr.decode().strip()))
    write_changed(path, names_header(r.stdout.decode("latin-1")))


# ---------------------------------------------------------------------------
# C for a host compiler
# ---------------------------------------------------------------------------

NAKED = re.compile(r"^(?P<head>[A-Za-z_][^\n;#/{}]*?\b(?P<name>\w+)\s*\([^;{}]*\)[^;{}]*\b__naked\b[^;{}]*)\{"
                   r"(?:[^{}]*?\b__asm\b(?P<asm>.*?)\b__endasm\s*;.*?^\}"
                   r"|\s*__asm__\s*\((?P<text>(?:\s*\"[^\"\n]*\")+)\s*\)\s*;\s*\})",
                   re.MULTILINE | re.DOTALL)
HALT = re.compile(r"\b__asm__\s*\(\s*\"\s*halt\s*(?:\\n)?\"\s*\)\s*;")
COMMENT = re.compile(r"/\*.*?\*/", re.DOTALL)
PORT_WRITE = r"(?<![\w.>])(%s)\s*([-+|&^]?)=(?!=)\s*([^;]*);"
SFR = re.compile(r"^[ \t]*__sfr\s+(?:__banked\s+)?__at\s*\(?\s*(\w+)\s*\)?\s+(\w+)\s*;", re.MULTILINE)
FIXED = r"\*\s*\)\s*\(?\s*(?:0x[0-9A-Fa-f]{3,4}[uU]?%s)\b"
ADDRESS_NAME = re.compile(r"^[ \t]*#[ \t]*define[ \t]+(\w+)[ \t]+\(?0x[0-9A-Fa-f]{4}[uU]?\)?[ \t]*(?:/[/*].*)?$", re.MULTILINE)


def blank(text):
    """As many line ends as text has, so that line numbers stay the same."""
    return "\n" * text.count("\n")


def is_c_form(comment):
    """Whether a comment holds a routine in C, as the framework's assembly
    routines carry it: its first paragraph says so, and code follows."""
    head, _, body = comment.partition("\n\n")
    return bool(re.search(r"\bin C\b", head)) and "{" in body


def called(asm):
    """The C function that an assembly body calls, when that is all it does:
    register saves, one call and a return. None for any other body."""
    found = None
    for line in asm.splitlines():
        line = line.partition(";")[0].strip()
        m = re.match(r"call\s+_(\w+)$", line)
        if m and not found:
            found = m.group(1)
        elif line and not re.match(r"(?:push|pop)\s+\w+$|ret$", line):
            return None
    return found


def convert(text, name):
    """C source for the host compiler, with the line numbers of the original.
    An assembly routine gives way to the C form in a comment after it, or to
    the call that it makes. A file that has SP_DESKTOP in it chooses its own
    code, and keeps it all."""
    if re.search(r"\b(?:__asm|__asm__)\b", text) and "SP_DESKTOP" not in text:
        routines = {}               # name -> what it calls, or None

        def close_routine(m):
            asm = m.group("asm")
            if asm is None:
                asm = "".join(re.findall(r"\"([^\"]*)\"", m.group("text"))).replace("\\n", "\n")
            routines[m.group("name")] = called(asm)
            return "\0%s\0%s\0%s" % (m.group("name"), m.group("head"), blank(m.group(0)[len(m.group("head")):]))

        def open_comment(m):
            c = m.group(0)
            whole = re.match(r"/\*\s*(?:\w+[\s*]+)+(\w+)\([^;{}]*\)\s*\{.*\}\s*\*/$", c, re.DOTALL)
            if whole and whole.group(1) in routines:        # /* void f(void) { ... } */
                in_c.add(whole.group(1))
                return c[2:-2]
            if not is_c_form(c):
                return c
            head, _, body = c[2:-2].partition("\n\n")
            in_c.update(n for n in routines if re.search(r"\b%s\s*\(" % n, body))
            opened.append(c)
            return blank(head) + "\n\n" + body

        def finish_routine(m):
            routine, head, rest = m.groups()
            if routine in in_c or not routines[routine]:
                return blank(head) + rest
            result = "" if re.match(r"(?:static\s+)?void\s+\w", head) else " return 0;"
            return "%s{ %s();%s }%s" % (head, routines[routine], result, rest)

        in_c, opened = set(), []
        text = HALT.sub("{ void intrinsic_halt(void); intrinsic_halt(); }", text)
        text = COMMENT.sub(open_comment, NAKED.sub(close_routine, text))
        text = re.sub(r"\0(\w+)\0([^\0]*)\0(\n*)", finish_routine, text)
        bare = COMMENT.sub("", text)
        if re.search(r"\b(?:__asm|__asm__)\b", bare) or \
                (not opened and any(n not in in_c and not c for n, c in routines.items())):
            raise DesktopError("%s has assembly with no C form. Put the C in \"#ifdef SP_DESKTOP\" and the "
                               "assembly in its #else (docs/desktop.md, \"Assembly\")" % name)
    ports = "|".join([r"IO_\w+"] + sorted({m.group(2) for m in SFR.finditer(text)}))
    text = SFR.sub(lambda m: "\n#define %s sp_host_in(%s)\n#define SP_PORT_%s %s\n#line %d"
                   % (m.group(2), m.group(1), m.group(2), m.group(1), text.count("\n", 0, m.end()) + 2), text)

    def write(m):
        port, op, value = m.groups()
        if op:
            value = "%s %s (%s)" % (port, op, value)
        return "sp_host_out(SP_PORT_%s, %s);" % (port, value)
    return re.sub(PORT_WRITE % ports, write, text)


def fixed_addresses(text, names=()):
    """The line numbers with a pointer made from a number, or from one of
    names, which are defined as addresses. Comments do not count."""
    fixed = re.compile(FIXED % "".join("|" + n for n in sorted(names)))
    bare = COMMENT.sub(lambda m: blank(m.group(0)), text)
    return [i for i, line in enumerate(bare.splitlines(), 1) if fixed.search(re.sub(r"//.*", "", line))]


# ---------------------------------------------------------------------------
# Data in .asm files
# ---------------------------------------------------------------------------

def asm_number(text):
    text = text.strip()
    m = re.match(r"^(?:0x|\$|#)([0-9A-Fa-f]+)$", text) or re.match(r"^([0-9][0-9A-Fa-f]*)[hH]$", text)
    if m:
        return int(m.group(1), 16)
    if re.match(r"^\d+$", text):
        return int(text)
    if re.match(r"^'.'$", text):
        return ord(text[1])
    return None


def read_asm(path, root):
    """The data of one .asm file: a list of (section, data, labels), labels as
    (name, offset). None when the file has anything other than data."""
    parts, data, labels, section, ends = [], bytearray(), [], None, {}

    def close():
        if data or labels:
            parts.append((section, bytes(data), list(labels)))

    with open(path, encoding="latin-1") as f:
        lines = f.read().splitlines()
    for line in lines:
        line = re.sub(r";(?=(?:[^\"]*\"[^\"]*\")*[^\"]*$).*", "", line).strip()
        m = re.match(r"^(?:\.([A-Za-z_]\w*)|([A-Za-z_]\w*):)\s*(.*)$", line)
        if m:
            label = m.group(1) or m.group(2)
            labels.append((label, len(data)))
            ends[label] = len(data)
            line = m.group(3).strip()
        if not line:
            continue
        word, _, rest = line.partition(" ")
        word, rest = word.lower(), rest.strip()
        if word == "section":
            close()
            data, labels, section = bytearray(), [], rest
        elif word in ("public", "global", "extern"):
            continue
        elif word in ("binary", "incbin"):
            name = rest.strip("\"'")
            found = [p for p in (os.path.join(os.path.dirname(path), name), os.path.join(root, name))
                     if os.path.isfile(p)]
            if not found:
                raise DesktopError("%s needs %s, which is not there. When the project's Makefile makes it, "
                                   "run make first." % (os.path.relpath(path, root), name))
            with open(found[0], "rb") as f:
                data += f.read()
        elif word in ("defb", "db", "defw", "dw", "defs", "ds", "defm", "dm"):
            for item in re.findall(r"\"[^\"]*\"|[^,]+", rest):
                item = item.strip()
                if item.startswith("\""):
                    data += item[1:-1].encode("latin-1")
                    continue
                m = re.match(r"^(\w+)\s*-\s*(\w+)$", item)
                n = asm_number(item)
                if n is None and m and m.group(1) in ends and m.group(2) in ends:
                    n = ends[m.group(1)] - ends[m.group(2)]
                if n is None:
                    return None
                if word in ("defs", "ds"):
                    data += bytes(n)
                    break
                data += (n & 0xFFFF).to_bytes(2, "little") if word in ("defw", "dw") else bytes([n & 0xFF])
        else:
            return None
    close()
    return parts


def bank_place(section):
    """(8K page, offset) of the start of a BANK_NN section, or None for main memory."""
    m = re.match(r"^BANK_(\d+)(?:_([LH]))?$", section or "")
    if not m:
        return None
    return int(m.group(1)) * 2 + (1 if m.group(2) == "H" else 0)


def assets_text(parts):
    """C for the data: an array for each label, and sp_host_assets, which puts
    each bank's data in its pages, where a program reads it through a window."""
    out = ["/* Written by sp.py desktop build. */", "#include <stdint.h>", "#include <string.h>", ""]
    calls, used = [], {}
    for n, (section, data, labels) in enumerate(parts):
        def array(name, content):
            content = content or b"\0"
            out.append("_Alignas(2) const uint8_t %s[%d] = {" % (name, len(content)))
            for i in range(0, len(content), 24):
                out.append("".join("%d," % b for b in content[i:i + 24]))
            out.append("};")
        for label, at in labels:
            if label.startswith("_"):
                later = [o for _, o in labels if o > at]
                array(label[1:], data[at:min(later) if later else len(data)])
        page = bank_place(section)
        if page is not None and data:
            array("sp_host_part_%d" % n, data)
            at = used.get(page, 0)
            calls.append("    sp_host_bank_data(%d, %d, sp_host_part_%d, %d);" % (page, at, n, len(data)))
            used[page] = at + len(data)
    out += ["", "void sp_host_bank_data(uint8_t page, uint32_t at, const uint8_t *data, uint32_t size);",
            "void sp_host_assets(void)", "{"] + calls + ["}", ""]
    return "\n".join(out)


# ---------------------------------------------------------------------------
# The build
# ---------------------------------------------------------------------------

def write_changed(path, text):
    """Write text, unless the file has it already: then its time stays."""
    try:
        with open(path, encoding="latin-1", newline="") as f:
            if f.read() == text:
                return
    except FileNotFoundError:
        os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="latin-1", newline="") as f:
        f.write(text)


def convert_tree(src, dst, compiled, out, told):
    """convert() every C file and header under src into dst. compiled(path)
    says which .c files the build compiles; another one can still be included
    by them, so it goes too when it converts. told: whether to name the fixed
    addresses in the compiled files and headers."""
    addresses = set()
    for folder, _, names in os.walk(src) if told else ():
        for name in names:
            if name.endswith(SOURCE_EXT):
                with open(os.path.join(folder, name), encoding="latin-1") as f:
                    addresses.update(ADDRESS_NAME.findall(f.read()))
    for folder, folders, names in os.walk(src):
        folders.sort()
        for name in sorted(names):
            path = os.path.join(folder, name)
            if not name.endswith(SOURCE_EXT):
                continue
            spare = name.endswith(".c") and not compiled(path)
            with open(path, encoding="latin-1") as f:
                text = f.read()
            try:
                converted = convert(text, os.path.relpath(path))
            except DesktopError:
                if spare:
                    continue
                raise
            if told and not spare and "SP_DESKTOP" not in text:
                for line in fixed_addresses(text, addresses):
                    out.append("%s:%d: a fixed address. Use SP_PTR, or the desktop build stops there when it runs."
                               % (os.path.relpath(path), line))
            write_changed(os.path.join(dst, os.path.relpath(path, src)),
                          "#line 1 \"%s\"\n%s" % (path, converted))


# Apple's linker warns of each pointer in a packed table. They are meant: a Next has no padding.
PACKED_WARNING = re.compile(r"^ld: warning: (?:pointer not aligned in |alignment \(\d+\) of atom .*unaligned pointers).*\n?",
                            re.MULTILINE)


def run_all(jobs):
    """Run each (name, command); the output of those that fail, or None."""
    def one(job):
        r = subprocess.run(job[1], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        return job[0], r.returncode, r.stdout.decode(errors="replace")
    failed = False
    with concurrent.futures.ThreadPoolExecutor(os.cpu_count() or 4) as pool:
        for name, code, text in pool.map(one, jobs):
            text = PACKED_WARNING.sub("", text)
            if text:
                sys.stderr.write(text)
            failed = failed or code != 0
    return not failed


def tool_output(cmd, missing):
    try:
        r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    except FileNotFoundError:
        raise DesktopError(missing)
    if r.returncode != 0:
        raise DesktopError(missing)
    return shlex.split(r.stdout.decode())


def program_name(root):
    try:
        with open(os.path.join(root, "Makefile")) as f:
            m = re.search(r"^NAME\s*:?=\s*(\S+)", f.read(), re.MULTILINE)
    except FileNotFoundError:
        m = None
    return m.group(1) if m else os.path.basename(root)


def library_parts(framework):
    """The library .c files that the desktop build compiles: absolute paths.
    The functions in desktop/library.c are not among them."""
    with open(os.path.join(framework, "desktop", "library.c")) as f:
        own = set(re.findall(r"^[a-z]\w*[\w *]*?\b(sp_\w+)\([^;]*\)$", f.read(), re.MULTILINE))
    found = []
    for folder in sorted(os.listdir(os.path.join(framework, "src"))):
        d = os.path.join(framework, "src", folder)
        for name in sorted(os.listdir(d)) if os.path.isdir(d) else ():
            stem, ext = os.path.splitext(name)
            if ext == ".c" and stem not in own and stem not in NOT_HERE and (folder in FOLDERS or stem in FILES):
                found.append(os.path.join(d, name))
    return found, own


def build(project, framework, out_dir, defines, includes, sanitize, data_file, out):
    root = project.root
    build_dir = os.path.abspath(out_dir) if out_dir else os.path.join(root, "build", "desktop")
    gen = os.path.join(build_dir, "gen")
    gen_app, gen_lib = os.path.join(gen, "app"), os.path.join(gen, "lib")
    obj = os.path.join(build_dir, "obj")
    desktop = os.path.join(framework, "desktop")
    os.makedirs(obj, exist_ok=True)

    sources, lib_root = project.sources(), os.path.join(os.path.realpath(project.lib_abs()), "src")
    app_c, data, library = [], [], []
    lib_files, own = library_parts(framework)
    have = {os.path.splitext(os.path.basename(f))[0] for f in lib_files} | own | {"sp_irq_isr", "sp_nex_fd"}
    for files in sources.values():
        for f in files:
            if os.path.realpath(f).startswith(lib_root + os.sep):
                library.append(os.path.splitext(os.path.basename(f))[0])
            elif f.endswith(".c"):
                app_c.append(f)
            elif f.endswith(".asm"):
                if os.path.basename(f) in PLAYER:
                    continue
                parts = read_asm(f, root)
                if parts is None:
                    out.append("%s has code: the desktop build leaves it out" % os.path.relpath(f))
                else:
                    data += parts
    missing = sorted(set(library) - have)
    if missing:
        raise DesktopError("the desktop build does not have: %s (docs/desktop.md, \"What it has\")" % ", ".join(missing))
    extra = os.path.join(root, "src", "desktop.lst")
    if os.path.isfile(extra):
        with open(extra) as f:
            app_c += [os.path.normpath(os.path.join(root, "src", l.strip())) for l in f if l.strip()]
    src = os.path.join(root, "src")
    outside = [f for f in app_c if not f.startswith(src + os.sep)]      # C that the Makefile writes
    for f in outside:
        if not f.startswith(root + os.sep):
            raise DesktopError("%s is outside the project" % os.path.relpath(f))
        if not os.path.isfile(f):
            raise DesktopError("%s is not there. When the project's Makefile makes it, run make first."
                               % os.path.relpath(f))

    write_names(os.path.join(gen, "names", "zxn_names.h"))
    wanted = set(app_c)
    convert_tree(src, os.path.join(gen_app, "src"), lambda p: p in wanted, out, True)
    for d in sorted({os.path.dirname(f) for f in outside}):
        convert_tree(d, os.path.join(gen_app, os.path.relpath(d, root)), lambda p: p in wanted, out, True)
    lib_set = set(lib_files)
    convert_tree(os.path.join(framework, "src"), gen_lib, lambda p: p in lib_set, out, False)
    write_changed(os.path.join(gen, "assets.c"), assets_text(data))

    sdl_missing = "SDL3 was not found (pkg-config sdl3). Install SDL3 and pkg-config."
    sdl_flags = tool_output(["pkg-config", "--cflags", "sdl3"], sdl_missing)
    sdl_libs = tool_output(["pkg-config", "--libs", "sdl3"], sdl_missing)
    cc = shlex.split(os.environ.get("CC", "cc"))
    clang = "clang" in " ".join(tool_output(cc + ["--version"], "no C compiler: %s does not run" % cc[0]))
    base = ["-std=gnu11", "-pthread", "-O2", "-g", "-Wall"] + (
        ["-fsanitize=undefined", "-fno-sanitize=alignment,shift-base"] if sanitize
        else [])        # packed data is not aligned; zsdcc shifts negative numbers left
    next_like = base + ["-funsigned-char", "-fpack-struct", "-DSP_DESKTOP", "-DSP_L2_IRQ_ON",
                        "-DSP_HOST_BORDER=%d" % (7 if project.type == "dotn" else 0),    # as .nexload or NextZXOS leaves it
                        "-Werror=implicit-function-declaration",
                        "-I" + os.path.join(desktop, "include"), "-I" + os.path.join(gen, "names"), "-I" + gen_lib,
                        "-include", "arch/zxn.h"]
    if clang:       # a void * can carry a small number, as the result of sp_far16 does
        next_like += ["-Werror=pointer-to-int-cast", "-Werror=int-to-pointer-cast",
                      "-Wno-void-pointer-to-int-cast", "-Wno-int-to-void-pointer-cast"]
    if project.core:
        next_like.append("-DSP_CORE_REQUIRED=0x%02X%02X%02X" % project.core)
    next_like += ["-D" + d for d in defines] + ["-I" + os.path.join(root, d) for d in includes]
    name = program_name(root)

    units = []                          # (object, source, flags)
    for f in app_c:
        rel = os.path.relpath(f, root)
        units.append(("app_" + rel, os.path.join(gen_app, rel), next_like + ["-I" + os.path.join(gen_app, "src"), "-I" + src, "-Dmain=sp_program_main"]))
    for f in lib_files:
        rel = os.path.relpath(f, os.path.join(framework, "src"))
        units.append(("lib_" + rel, os.path.join(gen_lib, rel), next_like))
    for f in ("machine.c", "video.c", "ay.c", "files.c", "library.c"):
        units.append(("host_" + f, os.path.join(desktop, f), next_like))
    units.append(("lib_vt_sound.c", os.path.join(desktop, "vt_sound.c"), next_like))     # linked when it is used
    units.append(("host_window.c", os.path.join(desktop, "window.c"),
                  base + sdl_flags + ["-DSP_HOST_TITLE=\"%s\"" % name]))
    units.append(("host_assets.c", os.path.join(gen, "assets.c"), base))

    # A change to any header compiles everything again.
    headers = hashlib.sha256()
    for d in (gen_app, gen_lib, os.path.join(gen, "names"), desktop):
        for folder, folders, names in os.walk(d):
            folders.sort()
            for n in sorted(names):
                if not n.endswith(".c"):
                    with open(os.path.join(folder, n), "rb") as f:
                        headers.update(n.encode() + f.read())
    jobs, objects, keys = [], [], []
    for oname, path, flags in units:
        o = os.path.join(obj, re.sub(r"[/\\]", "_", oname)[:-2] + ".o")
        cmd = cc + flags + ["-c", path, "-o", o]
        with open(path, "rb") as f:
            key = hashlib.sha256(repr(cmd).encode() + headers.digest() + f.read()).hexdigest()
        objects.append(o)
        try:
            with open(o + ".key") as f:
                current = f.read() == key and os.path.isfile(o)
        except FileNotFoundError:
            current = False
        if not current:
            jobs.append((oname, cmd))
            keys.append((o, key))
    if not run_all(jobs):
        raise DesktopError("the compiler stopped. The messages are above.")
    for o, key in keys:
        with open(o + ".key", "w") as f:
            f.write(key)

    # Packed tables with pointers in them: Apple's linker takes those only without chained fixups.
    packed = ["-Wl,-no_fixup_chains"] if sys.platform == "darwin" else []
    archive = os.path.join(build_dir, "library.a")
    if os.path.exists(archive):
        os.remove(archive)
    lib_objects = [o for o, u in zip(objects, units) if u[0].startswith("lib_")]
    own_objects = [o for o, u in zip(objects, units) if not u[0].startswith("lib_")]
    program = os.path.join(build_dir, name)
    if not run_all([("archive", ["ar", "rcs", archive] + lib_objects)]) or not run_all(
            [("link", cc + base + own_objects + [archive] + sdl_libs + packed + ["-lm", "-o", program])]):
        raise DesktopError("the link stopped. A name it did not find is a function that only assembly has "
                           "(docs/desktop.md, \"Assembly\").")
    beside = program + ".data"
    if data_file:                       # the same trailer as sp.py nex append, with the data at offset 0
        with open(data_file, "rb") as f:
            content = f.read()
        with open(beside, "wb") as f:
            f.write(content + bytes(4) + b"NXAD")
    elif os.path.exists(beside):
        os.remove(beside)
    return program
