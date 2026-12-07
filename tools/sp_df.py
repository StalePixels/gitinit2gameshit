#!/usr/bin/env python3
"""sp_df.py: builds the data file that a program appends to its NEX.

The data file is a container: a directory of numbered entries, each a text
table, a binary blob or a record table. The reader in src/df/ reads it from the NEX file.
Read docs/tools.md ("sp_df.py") for the commands and the input folder, and
docs/df.md for the file format.

    sp_df.py build DIR         write the container and the C header named in DIR/df.json
    sp_df.py check DIR         run every check, write nothing
    sp_df.py dump DAT [ENTRY]  list the entries of a container, or decode one

Python 3.9 or later, standard library only. Packing (blobs.txt packing
"pack", record tables with "pack": true, and text tables with "pack") runs
z88dk-zx7 in the z88dk Docker image.
"""

import argparse
import fnmatch
import json
import os
import re
import shutil
import struct
import subprocess
import sys

MAGIC = b"SPDF"
VERSION = 1
HEADER_SIZE = 16
DIR_ENTRY_SIZE = 16
KIND_TEXT = 1
KIND_BLOB = 2
KIND_RECORD = 3
KIND_NAMES = {KIND_TEXT: "text", KIND_BLOB: "blob", KIND_RECORD: "record"}
FLAG_ZX7 = 1           # bit 0: the entry data is zx7 packed
FLAG_CONTINUES = 2     # bit 1: the text table goes on in the next entry
FLAG_CP437 = 4         # bit 2: CP437 text with positional slots
MAX_ENTRY = 65535      # stored and unpacked size of one entry
STAGE_SIZE = 8192      # the reader's stage page: the largest packed entry
MAX_OFFSET = 1 << 24   # the reader keeps an entry offset in 3 bytes
DIR_PAGE_ENTRIES = 1024
MAX_LINE_RECORD = 255
MAX_BLOCK_RECORD = 2048
MAX_CHUNK = 4096       # the reader's chunk cache holds two unpacked chunks of this size
MAX_RECORDS = 65535    # records of one text table, all its parts together
POOL_WORDS = 4096      # the reader's POOL page: a packed part's two lists must fit
NUM_SIZES = {"u8": 1, "u16": 2, "u32": 4}
BLOB_TYPES = {"other": 0, "layer2": 1, "tilemap": 2, "tiles": 3, "palette": 4, "sprites": 5}
BLOB_TYPE_NAMES = {v: k for k, v in BLOB_TYPES.items()}
CHARSETS = ("cp437", "ascii7")
CONFIG_KEYS = ("charset", "charmap", "max_record", "chunk", "dat", "header")

# charset ascii7
A7_SLOT_BASE = 0x80
A7_POUND = 0x60
# charset cp437
SLOT_ESCAPE = 0x01
SLOT_FIRST = 0x20
SLOT_COUNT = 8
CP437_HOUSE = 0x7F     # U+2302, the house sign, is CP437 code 127

PACK_DIR = "sp_df-pack"
DEFAULT_IMAGE = "z88dk/z88dk:latest"
NAME_RE = r"[a-z0-9][a-z0-9._-]*"


class Errors:
    """Every error of one run, as "WHERE: message", in the order found."""

    def __init__(self):
        self.list = []

    def __call__(self, where, msg):
        self.list.append("%s: %s" % (where, msg))

    def __bool__(self):
        return bool(self.list)


def ident(name):
    return re.sub(r"[^A-Za-z0-9]", "_", name).upper()


def is_comment(line):
    """A comment is # followed by a space, a tab or the end of the line. A line
    that starts with # and a word is text (a hashtag)."""
    return line.startswith("#") and (len(line) == 1 or line[1] in " \t")


def read_lines(path):
    with open(path, encoding="utf-8") as f:
        return f.read().split("\n")


# ---------------------------------------------------------------- df.json

class Config:
    pass


def load_config(folder, err):
    """DIR/df.json. Returns a Config, or None when it cannot be used at all."""
    path = os.path.join(folder, "df.json")
    try:
        with open(path, encoding="utf-8") as f:
            raw = json.load(f)
    except FileNotFoundError:
        err("df.json", "not found in %s" % folder)
        return None
    except (ValueError, UnicodeDecodeError) as e:
        err("df.json", "not valid JSON: %s" % e)
        return None
    if not isinstance(raw, dict):
        err("df.json", "must be a JSON object")
        return None
    c = Config()
    ok = True
    for k in sorted(set(raw) - set(CONFIG_KEYS)):
        err("df.json", "unknown key %r (known: %s)" % (k, ", ".join(CONFIG_KEYS)))
        ok = False
    c.charset = raw.get("charset")
    if c.charset not in CHARSETS:
        err("df.json", '"charset" must be "cp437" or "ascii7"')
        ok = False
    for key in ("dat", "header"):
        v = raw.get(key)
        if not isinstance(v, str) or not v:
            err("df.json", '"%s" must be a path, relative to the data folder' % key)
            ok = False
        else:
            setattr(c, key, os.path.normpath(os.path.join(folder, v)))
    c.charmap = raw.get("charmap")
    if c.charmap is not None:
        if not isinstance(c.charmap, str) or not c.charmap:
            err("df.json", '"charmap" must be a path, relative to the data folder')
            ok = False
        elif c.charset == "ascii7":
            err("df.json", '"charmap" is for charset cp437 only')
            ok = False
    for key in ("max_record", "chunk"):
        v = raw.get(key)
        if v is not None and (not isinstance(v, int) or isinstance(v, bool) or v < 1):
            err("df.json", '"%s" must be a whole number above 0' % key)
            ok = False
        setattr(c, key, v)
    if c.chunk is None:
        c.chunk = MAX_CHUNK
    elif isinstance(c.chunk, int) and c.chunk > MAX_CHUNK:
        err("df.json", '"chunk" is at most %d, the size of a chunk in the reader\'s cache' % MAX_CHUNK)
        ok = False
    return c if ok else None


# ---------------------------------------------------------------- text encoding

def load_charmap(folder, name, err):
    """charmap.txt: `U+2014 241` lines. Returns {character: code}."""
    out = {}
    codes = {}
    path = os.path.join(folder, name)
    try:
        lines = read_lines(path)
    except OSError:
        err(name, "not found")
        return out
    for n, line in enumerate(lines, 1):
        where = "%s:%d" % (name, n)
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        f = line.split()
        m = re.fullmatch(r"U\+([0-9A-Fa-f]{4,6})", f[0]) if len(f) == 2 else None
        if not m or not f[1].isdigit():
            err(where, "expected: U+XXXX code")
            continue
        cp, code = int(m.group(1), 16), int(f[1])
        if cp > 0x10FFFF:
            err(where, "U+%X is not a character" % cp)
            continue
        ch = chr(cp)
        if not 128 <= code <= 255:
            err(where, "code %d is outside 128 to 255" % code)
        elif 0x20 <= cp <= 0x7E or ch == "\n":
            err(where, "U+%04X is ASCII and is always its own code" % cp)
        elif ch in out:
            err(where, "U+%04X is listed twice" % cp)
        elif code in codes:
            err(where, "code %d is listed twice (also U+%04X)" % (code, ord(codes[code])))
        else:
            out[ch] = code
            codes[code] = ch
    return out


def cp437_code(ch):
    """The CP437 code of a character in 0x80-0xFF, from Python's codec, or None."""
    try:
        b = ch.encode("cp437")
    except UnicodeEncodeError:
        return None
    return b[0] if len(b) == 1 and b[0] >= 0x80 else None


class Cp437:
    """Charset cp437: CP437 codes, charmap.txt codes, positional slots {0}-{7}."""
    flags = FLAG_CP437

    def __init__(self, charmap):
        self.charmap = charmap
        self.owner = {code: ch for ch, code in charmap.items()}

    def encode(self, s, where, err):
        out = bytearray()
        i = 0
        while i < len(s):
            ch = s[i]
            if ch == "{":
                if s[i + 1:i + 2] == "{":
                    out.append(ord("{"))
                    i += 2
                    continue
                m = re.match(r"\{([0-9])\}", s[i:])
                if m and int(m.group(1)) < SLOT_COUNT:
                    out += bytes((SLOT_ESCAPE, SLOT_FIRST + int(m.group(1))))
                    i += 3
                    continue
                err(where, "stray '{' in %r: a slot is {0} to {7}, a brace is {{" % s[:60])
                return bytes(out)
            if ch == "}":
                if s[i + 1:i + 2] == "}":
                    out.append(ord("}"))
                    i += 2
                    continue
                err(where, "stray '}' in %r: a brace is }}" % s[:60])
                return bytes(out)
            if ch == "\n":
                out.append(0x0A)
            elif 0x20 <= ord(ch) <= 0x7E:
                out.append(ord(ch))
            elif ch in self.charmap:
                out.append(self.charmap[ch])
            elif ch == "⌂":
                out.append(CP437_HOUSE)
            else:
                code = cp437_code(ch)
                if code is not None and code in self.owner:
                    err(where, "character %r (U+%04X) has CP437 code %d, which charmap.txt gives to "
                        "U+%04X, in %r" % (ch, ord(ch), code, ord(self.owner[code]), s[:60]))
                elif code is not None:
                    out.append(code)
                elif ord(ch) < 0x20 or ord(ch) == 0x7F:
                    err(where, "control character U+%04X: no code below 32 other than the new line "
                        "is allowed, in %r" % (ord(ch), s[:60]))
                else:
                    err(where, "character %r (U+%04X) has no CP437 code and is not in charmap.txt, in %r"
                        % (ch, ord(ch), s[:60]))
            i += 1
        return bytes(out)


class Ascii7:
    """Charset ascii7: 7-bit text, the pound sign at 0x60, named slots at 0x80 + n."""
    flags = 0

    def __init__(self, slots):
        self.slots = slots

    def encode(self, s, where, err):
        out = bytearray()
        i = 0
        while i < len(s):
            ch = s[i]
            if ch == "{":
                j = s.find("}", i)
                name = s[i + 1:j] if j > 0 else ""
                if j < 0 or not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", name):
                    err(where, "stray '{' in %r" % s[:60])
                    return bytes(out)
                if name not in self.slots:
                    err(where, "unknown slot {%s}" % name)
                else:
                    out.append(A7_SLOT_BASE + self.slots.index(name))
                i = j + 1
                continue
            if ch == "\n":
                out.append(0x0A)
            elif ch == "£":
                out.append(A7_POUND)
            elif 0x20 <= ord(ch) <= 0x7E and ch != "`":
                out.append(ord(ch))
            else:
                err(where, "character %r (U+%04X) is not in the allowed set, in %r" % (ch, ord(ch), s[:60]))
            i += 1
        return bytes(out)


def load_slots(folder, err):
    """text/slots.txt for charset ascii7: `name | what the program puts there`."""
    slots = []
    path = os.path.join(folder, "text", "slots.txt")
    if not os.path.exists(path):
        return slots
    for n, line in enumerate(read_lines(path), 1):
        if not line.strip() or line.startswith("#"):
            continue
        name = line.split("|")[0].strip()
        where = "text/slots.txt:%d" % n
        if not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*", name):
            err(where, "bad slot name %r" % name)
        elif name in slots:
            err(where, "duplicate slot %r" % name)
        else:
            slots.append(name)
    if len(slots) > 128:
        err("text/slots.txt", "more than 128 slots")
    return slots


def unescape_line(s):
    """Line table records: \\n is a new line, \\s a space, \\\\ a backslash."""
    out = []
    i = 0
    while i < len(s):
        if s[i] == "\\" and i + 1 < len(s):
            nxt = s[i + 1]
            if nxt == "n":
                out.append("\n")
            elif nxt == "s":
                out.append(" ")
            elif nxt == "\\":
                out.append("\\")
            else:
                out.append(s[i])
                out.append(nxt)
            i += 2
        else:
            out.append(s[i])
            i += 1
    return "".join(out)


# ---------------------------------------------------------------- text tables

class Table:
    def __init__(self, name, where):
        self.name = name
        self.where = where
        self.block = False
        self.nums = []          # (name, size, scale)
        self.strs = []          # names
        self.max = None
        self.records = []       # (where, text)
        self.data = b""
        self.count = 0
        self.maxlen = 0
        self.given = False      # a companion: each record is a list of strings
        self.pack = False       # stored as zx7 chunks
        self.parts = []         # Part: one container entry each


class Part:
    """One entry of a text table: a run of its records. A packed part keeps its
    unpacked chunks in chunks until pack_all packs them and makes data."""

    def __init__(self, count, data, raw, chunks=None, firsts=None):
        self.count = count
        self.data = data
        self.raw = raw
        self.chunks = chunks
        self.firsts = firsts
        self.packed = None
        self.more = False


def parse_table_header(line, where, err):
    parts = line[len("@table"):].split()
    if not parts:
        err(where, "@table needs a name")
        return None
    t = Table(parts[0], where)
    if not re.fullmatch(NAME_RE, t.name):
        err(where, "bad table name %r" % t.name)
    for p in parts[1:]:
        if p == "block":
            t.block = True
        elif p == "pack":
            t.pack = True
        elif p.startswith("num="):
            for f in p[4:].split(","):
                m = re.fullmatch(r"([a-z0-9_]+):(u8|u16|u32)(x100)?", f)
                if not m:
                    err(where, "bad num field %r" % f)
                    continue
                t.nums.append((m.group(1), NUM_SIZES[m.group(2)], 100 if m.group(3) else 1))
        elif p.startswith("strs="):
            t.strs = p[5:].split(",")
        elif p.startswith("max="):
            if p[4:].isdigit() and int(p[4:]) > 0:
                t.max = int(p[4:])
            else:
                err(where, "bad max %r" % p[4:])
        else:
            err(where, "unknown @table option %r" % p)
    if t.block and (t.nums or t.strs):
        err(where, "a block table cannot have fields")
    if t.nums and not t.strs:
        t.strs = ["text"]
    return t


def read_tables(folder, err):
    tables = []
    tdir = os.path.join(folder, "text")
    if not os.path.isdir(tdir):
        return tables
    if os.path.exists(os.path.join(tdir, "families.txt")):
        err("text/families.txt", "families.txt goes in the data folder, not in text/")
    files = sorted(f for f in os.listdir(tdir)
                   if f.endswith(".txt") and f not in ("slots.txt", "families.txt"))
    for f in files:
        cur = None
        blockbuf = []

        def flush_block():
            nonlocal blockbuf
            if cur is not None and cur.block:
                text = "\n".join(blockbuf).strip("\n")
                if text.strip():
                    cur.records.append((cur.where + " (record %d)" % (len(cur.records) + 1), text))
            blockbuf = []

        for n, line in enumerate(read_lines(os.path.join(tdir, f)), 1):
            where = "text/%s:%d" % (f, n)
            if is_comment(line):
                continue
            if line.startswith("\\#"):
                line = line[1:]
            if line.startswith("@table"):
                flush_block()
                cur = parse_table_header(line, where, err)
                if cur is not None:
                    if any(t.name == cur.name for t in tables):
                        err(where, "duplicate table %r" % cur.name)
                    tables.append(cur)
                continue
            if cur is None:
                if line.strip():
                    err(where, "text before the first @table")
                continue
            if cur.block:
                if line == "%":
                    flush_block()
                else:
                    blockbuf.append(line.rstrip())
            elif line.strip():
                cur.records.append((where, line))
        flush_block()
    return tables


def pack_table(t, charset, max_record, err, chunk=MAX_CHUNK):
    """Encode the records of t and make its parts: plain table blocks, or the
    unpacked chunks of a packed table (pack_all makes their blocks)."""
    recs = []
    limit = t.max if t.max else (MAX_BLOCK_RECORD if t.block else MAX_LINE_RECORD)
    for where, text in t.records:
        if t.given:
            strs = [charset.encode(x, where, err) for x in text]
            rec = b"\x00".join(strs)
        elif t.block:
            rec = charset.encode(text, where, err)
        elif t.strs:
            fields = [x.strip() for x in text.split("|")]
            want = len(t.nums) + len(t.strs)
            if len(fields) != want:
                err(where, "expected %d fields, found %d" % (want, len(fields)))
                continue
            pre = bytearray()
            for (fname, size, scale), val in zip(t.nums, fields):
                try:
                    v = int(round(float(val) * scale))
                except (ValueError, OverflowError):
                    err(where, "field %s is not a number: %r" % (fname, val))
                    v = 0
                if v < 0 or v >= 1 << (8 * size):
                    err(where, "field %s = %r does not fit in %d byte(s)" % (fname, val, size))
                    v = 0
                pre += v.to_bytes(size, "little")
            strs = [charset.encode(unescape_line(x), where, err) for x in fields[len(t.nums):]]
            for s in strs:
                if b"\x00" in s:
                    err(where, "string contains a zero byte")
            rec = bytes(pre) + b"\x00".join(strs)
        else:
            rec = charset.encode(unescape_line(text.strip()), where, err)
        if max_record is not None and len(rec) > max_record:
            err(where, "record is %d bytes; max_record in df.json is %d" % (len(rec), max_record))
        elif len(rec) > limit:
            err(where, "record is %d bytes, the limit for table %s is %d" % (len(rec), t.name, limit))
        elif t.pack and len(rec) > chunk - 4:
            err(where, "record is %d bytes; a record of a packed table is at most %d, the chunk "
                "size less its two offsets" % (len(rec), chunk - 4))
        recs.append(rec)
    if not recs:
        err(t.where, "table %s has no records" % t.name)
    if len(recs) > MAX_RECORDS:
        err(t.where, "table %s has %d records; the most is %d" % (t.name, len(recs), MAX_RECORDS))
    t.count = len(recs)
    t.maxlen = max((len(r) for r in recs), default=0)
    t.numbytes = sum(sz for _, sz, _ in t.nums)
    t.parts = packed_parts(t, recs, chunk) if t.pack else plain_parts(t, recs, err)
    if t.parts:
        t.parts[-1].more = False


def offsets_block(recs, start):
    """k + 1 record offsets, from start, then the k records."""
    offs = []
    pos = start + 2 * (len(recs) + 1)
    for r in recs:
        offs.append(pos)
        pos += len(r)
    offs.append(pos)
    return b"".join(struct.pack("<H", o & 0xFFFF) for o in offs) + b"".join(recs)


def runs(items, size, limit):
    """Split items into runs, each as long as it can be while size(run) is at
    most limit. An item that is over limit on its own gets a run of its own."""
    out = []
    cur = []
    for x in items:
        if cur and size(cur + [x]) > limit:
            out.append(cur)
            cur = []
        cur.append(x)
    if cur:
        out.append(cur)
    return out


def plain_parts(t, recs, err):
    """Plain table blocks of at most MAX_ENTRY bytes each."""
    def size(run):
        return 4 + 2 * (len(run) + 1) + sum(len(r) for r in run)
    parts = []
    for run in runs(recs, size, MAX_ENTRY):
        data = struct.pack("<BBH", t.numbytes, max(1, len(t.strs)), max(len(r) for r in run)) \
            + offsets_block(run, 4)
        if len(data) > MAX_ENTRY:
            err(t.where, "table %s has a record of %d bytes; a table block must fit %d bytes"
                % (t.name, len(run[0]), MAX_ENTRY))
        p = Part(len(run), data, len(data))
        p.more = True
        parts.append(p)
    return parts


def packed_parts(t, recs, chunk):
    """Chunks of whole records, at most chunk bytes unpacked, kept in t.cruns
    and t.chunks, then the parts of whole chunks (chunk_parts)."""
    def csize(run):
        return 2 * (len(run) + 1) + sum(len(r) for r in run)
    t.cruns = runs(recs, csize, chunk)
    t.chunks = [offsets_block(run, 0) for run in t.cruns]
    return chunk_parts(t)


def chunk_parts(t, packed=None):
    """The parts of packed table t, each a run of its chunks. A part's unpacked
    size (head, lists and unpacked chunks) is at most MAX_ENTRY, and so is its
    packed block when packed holds the packed chunks. Its two lists fit the
    reader's POOL page."""
    def head(run):
        return 6 + 4 * (len(run) + 1)

    def unpacked(run):
        return head(run) + sum(len(t.chunks[i]) for i in run)

    def psize(run):
        if 2 * (len(run) + 1) > POOL_WORDS:
            return MAX_ENTRY + 1
        if packed is None:
            return unpacked(run)
        return max(unpacked(run), head(run) + sum(len(packed[i]) for i in run))
    parts = []
    for run in runs(range(len(t.chunks)), psize, MAX_ENTRY):
        firsts = [0]
        for i in run:
            firsts.append(firsts[-1] + len(t.cruns[i]))
        p = Part(firsts[-1], None, unpacked(run), [t.chunks[i] for i in run], firsts)
        p.maxlen = max(len(r) for i in run for r in t.cruns[i])
        if packed is not None:
            p.packed = [packed[i] for i in run]
        p.more = True
        parts.append(p)
    if parts:
        parts[-1].more = False
    return parts


def packed_block(t, p, packed):
    """The block of packed part p, from its packed chunks."""
    c = len(packed)
    pos = 6 + 4 * (c + 1)
    offs = []
    for z in packed:
        offs.append(pos)
        pos += len(z)
    offs.append(pos)
    return (struct.pack("<BBHH", t.numbytes, max(1, len(t.strs)), p.maxlen, c)
            + b"".join(struct.pack("<H", x) for x in p.firsts)
            + b"".join(struct.pack("<H", x & 0xFFFF) for x in offs) + b"".join(packed))


def read_families(folder, tables, err):
    """families.txt: `stem | pattern ...`. A pattern is a table name or a shell
    pattern ("stock.*"); a pattern that starts with ! takes tables out. The tables
    must be next to each other: table k of a family is DF_FAM_<stem> + k."""
    fams = []
    path = os.path.join(folder, "families.txt")
    if not os.path.exists(path):
        return fams
    names = [t.name for t in tables]
    for n, line in enumerate(read_lines(path), 1):
        where = "families.txt:%d" % n
        line = line.strip()
        if not line or is_comment(line):
            continue
        f = [x.strip() for x in line.split("|")]
        if len(f) != 2 or not f[1] or not re.fullmatch(NAME_RE, f[0]):
            err(where, "expected: stem | pattern ...")
            continue
        picked = []
        for pat in f[1].split():
            hit = [x for x in names if fnmatch.fnmatchcase(x, pat.lstrip("!"))]
            if not hit:
                err(where, "no table matches %s" % pat)
            elif pat.startswith("!"):
                picked = [x for x in picked if x not in hit]
            else:
                picked += [x for x in names if x in hit and x not in picked]
        idx = sorted(names.index(x) for x in picked)
        if not idx:
            continue
        if idx != list(range(idx[0], idx[0] + len(idx))):
            err(where, "the tables of family %s are not next to each other in the sources" % f[0])
            continue
        if any(x[0] == f[0] for x in fams):
            err(where, "duplicate family %s" % f[0])
            continue
        fams.append((f[0], idx[0], len(idx)))
    return fams


# ---------------------------------------------------------------- zx7

def zx7_unpack(data):
    """Unpack standard zx7 data (what dzx7_standard reads). Returns the bytes, or
    None when the stream is damaged or does not end with the end marker."""
    pos = 0
    mask = 0
    cur = 0
    out = bytearray()

    def byte():
        nonlocal pos
        if pos >= len(data):
            raise IndexError
        pos += 1
        return data[pos - 1]

    def bit():
        nonlocal mask, cur
        mask >>= 1
        if mask == 0:
            mask = 0x80
            cur = byte()
        return 1 if cur & mask else 0

    try:
        out.append(byte())
        while True:
            if not bit():
                out.append(byte())
                continue
            i = 0
            while not bit():
                i += 1
                if i >= 16:
                    return bytes(out)
            length = 1
            while i:
                length = (length << 1) | bit()
                i -= 1
            length += 1
            v = byte()
            if v < 128:
                offset = v + 1
            else:
                hi = 0
                for _ in range(4):
                    hi = (hi << 1) | bit()
                offset = (((v & 127) | (hi << 7)) + 128) + 1
            if offset > len(out):
                return None
            for _ in range(length):
                out.append(out[-offset])
    except IndexError:
        return None


class PackError(Exception):
    pass


def pack_zx7(datas, workdir):
    """Pack each bytes object of datas with z88dk-zx7, in one docker run, and
    return the packed bytes in the same order. workdir is made, used and deleted:
    input k is k.bin in it, its output k.bin.zx7. Folders above workdir that
    this makes are deleted too, when they are empty."""
    image = os.environ.get("Z88DK_IMAGE") or DEFAULT_IMAGE
    if os.path.isdir(workdir):
        shutil.rmtree(workdir)
    made = []
    d = os.path.dirname(os.path.abspath(workdir))
    while d and not os.path.exists(d):
        made.append(d)
        d = os.path.dirname(d)
    os.makedirs(workdir)
    try:
        for k, d in enumerate(datas):
            with open(os.path.join(workdir, "%d.bin" % k), "wb") as f:
                f.write(d)
        real = os.path.realpath(workdir)
        cmd = ["docker", "run", "--rm", "--user", "%d:%d" % (os.getuid(), os.getgid()),
               "-e", "HOME=/tmp", "-v", "%s:%s" % (real, real), "-w", real, image,
               "sh", "-c", 'for f in *.bin; do z88dk-zx7 -f "$f" "$f.zx7" || exit 1; done']
        try:
            r = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        except OSError as e:
            raise PackError("cannot run docker: %s" % e)
        if r.returncode != 0:
            raise PackError("z88dk-zx7 in %s failed: %s"
                            % (image, r.stdout.decode("utf-8", "replace").strip()[-400:]))
        out = []
        for k in range(len(datas)):
            try:
                with open(os.path.join(workdir, "%d.bin.zx7" % k), "rb") as f:
                    out.append(f.read())
            except OSError:
                raise PackError("z88dk-zx7 wrote no %d.bin.zx7" % k)
        return out
    finally:
        shutil.rmtree(workdir, ignore_errors=True)
        for d in made:
            try:
                os.rmdir(d)
            except OSError:
                break


# ---------------------------------------------------------------- blobs

class Blob:
    pass


def read_blobs(folder, err):
    blobs = []
    path = os.path.join(folder, "blobs.txt")
    if not os.path.exists(path):
        return blobs
    for n, line in enumerate(read_lines(path), 1):
        where = "blobs.txt:%d" % n
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        f = [x.strip() for x in line.split("|")]
        if len(f) < 3 or len(f) > 5:
            err(where, "expected: name | path | type [| packing [| unpacked size]]")
            continue
        b = Blob()
        b.where = where
        b.name = f[0]
        if not re.fullmatch(NAME_RE, b.name):
            err(where, "bad blob name %r" % b.name)
        if any(x.name == b.name for x in blobs):
            err(where, "duplicate blob %r" % b.name)
        if f[2] not in BLOB_TYPES:
            err(where, "unknown type %r (one of %s)" % (f[2], ", ".join(BLOB_TYPES)))
            continue
        b.type = BLOB_TYPES[f[2]]
        b.packing = f[3] if len(f) > 3 and f[3] else "raw"
        if b.packing not in ("raw", "zx7", "pack"):
            err(where, "unknown packing %r (raw, zx7 or pack)" % b.packing)
            continue
        size_field = f[4] if len(f) > 4 else ""
        if size_field and not size_field.isdigit():
            err(where, "the unpacked size %r is not a number" % size_field)
            continue
        try:
            with open(os.path.join(folder, f[1]), "rb") as fh:
                b.data = fh.read()
        except OSError:
            err(where, "file not found: %s" % f[1])
            continue
        b.path = f[1]
        if b.packing == "raw":
            b.flags = 0
            b.raw = len(b.data)
        elif b.packing == "zx7":
            b.flags = FLAG_ZX7
            if not size_field:
                err(where, "zx7 entries need the unpacked size as the fifth field")
                continue
            b.raw = int(size_field)
            out = zx7_unpack(b.data)
            if out is None:
                err(where, "%s is not valid zx7 data" % f[1])
            elif len(out) != b.raw:
                err(where, "%s unpacks to %d bytes, not the %d given" % (f[1], len(out), b.raw))
        else:
            b.flags = FLAG_ZX7
            b.raw = len(b.data)
            if not b.data:
                err(where, "%s is empty; an empty file cannot be packed" % f[1])
            if size_field and int(size_field) != b.raw:
                err(where, "%s is %d bytes, not the %s given" % (f[1], b.raw, size_field))
        check_blob_sizes(b, err)
        blobs.append(b)
    return blobs


def check_blob_sizes(b, err):
    """Stored and unpacked sizes against the reader's limits. A pack entry is not
    packed yet when this runs first, so its stored size is checked after packing."""
    if b.raw > MAX_ENTRY:
        err(b.where, "%s is %d bytes unpacked; an entry is at most %d. Split it into blobs."
            % (b.path, b.raw, MAX_ENTRY))
    if b.packing == "pack" and b.data is not None and not getattr(b, "packed", False):
        return
    if len(b.data) > MAX_ENTRY:
        err(b.where, "%s is %d bytes stored; an entry is at most %d. Split it into blobs."
            % (b.path, len(b.data), MAX_ENTRY))
    if b.flags & FLAG_ZX7 and len(b.data) > STAGE_SIZE:
        err(b.where, "%s is %d bytes packed; a packed entry is at most %d (the reader's stage page)"
            % (b.path, len(b.data), STAGE_SIZE))


# ---------------------------------------------------------------- record tables

FIELD_TYPES = {"u8": 1, "u16": 2, "u32": 4, "i8": 1, "i16": 2, "i32": 4,
               "flags8": 1, "flags16": 2, "flags32": 4, "enum": 1}
C_TYPES = {(1, False): "uint8_t", (2, False): "uint16_t", (4, False): "uint32_t",
           (1, True): "int8_t", (2, True): "int16_t", (4, True): "int32_t"}
C_NAME_RE = r"[A-Za-z_][A-Za-z0-9_]*"
FIELD_KEYS = {"u8": ("scale",), "u16": ("scale",), "u32": ("scale",),
              "i8": ("scale",), "i16": ("scale",), "i32": ("scale",),
              "flags8": ("bits",), "flags16": ("bits",), "flags32": ("bits",),
              "enum": ("values",), "ref": ("table", "null"), "child": ("table",)}
TABLE_KEYS = ("table", "resident", "pack", "child", "fields", "text", "records")


class RecTable:
    """A record table: its schema from tables/NAME.json, then its records."""

    def __init__(self, where):
        self.where = where
        self.name = None
        self.resident = False
        self.pack = False
        self.child = False
        self.fields = []        # dicts: name, type, and the type's keys
        self.text = []          # string names of the companion
        self.source = []        # (where, dict) of the records in the file
        self.records = []       # (where, dict) after the children are filled in
        self.ids = {}           # id: index
        self.size = 0
        self.raw = b""
        self.data = b""
        self.flags = 0
        self.companion = None   # a Table
        self.firsts = {}        # (record index, child field): index of its first child


def is_number(v):
    return isinstance(v, (int, float)) and not isinstance(v, bool)


def check_names_list(where, what, names, err):
    """A list of names for flags, enum values or strings: strings, not empty,
    each with its own C name."""
    if not isinstance(names, list) or not names:
        err(where, "%s must be a list of names" % what)
        return False
    seen = {}
    for n in names:
        if not isinstance(n, str) or not n:
            err(where, "%s: %r is not a name" % (what, n))
            return False
        if ident(n) in seen:
            err(where, "%s: %r and %r have the same C name" % (what, seen[ident(n)], n))
            return False
        seen[ident(n)] = n
    return True


def read_rec_schema(where, raw, err):
    """The schema of one tables/*.json file. Returns a RecTable, or None."""
    if not isinstance(raw, dict):
        err(where, "must be a JSON object")
        return None
    t = RecTable(where)
    ok = True
    for k in sorted(set(raw) - set(TABLE_KEYS)):
        err(where, "unknown key %r (known: %s)" % (k, ", ".join(TABLE_KEYS)))
        ok = False
    t.name = raw.get("table")
    if not isinstance(t.name, str) or not re.fullmatch(NAME_RE, t.name):
        err(where, '"table" must be a table name')
        ok = False
    for key in ("resident", "pack", "child"):
        v = raw.get(key, False)
        if not isinstance(v, bool):
            err(where, '"%s" must be true or false' % key)
            ok = False
        setattr(t, key, v is True)
    if t.pack and not t.resident:
        err(where, 'only a table with "resident": true may set "pack"')
        ok = False
    fields = raw.get("fields")
    if not isinstance(fields, list):
        err(where, '"fields" must be a list')
        return None
    members = {}
    for k, f in enumerate(fields, 1):
        fw = "%s: field %d" % (where, k)
        if not isinstance(f, dict) or not isinstance(f.get("name"), str):
            err(fw, "a field is an object with a name")
            ok = False
            continue
        name, typ = f["name"], f.get("type")
        fw = "%s: field %s" % (where, name)
        if not re.fullmatch(C_NAME_RE, name) or name == "id":
            err(fw, "a field name is a C name: a letter or _, then letters, digits and _, and not id")
            ok = False
            continue
        if typ not in FIELD_KEYS:
            err(fw, "unknown type %r (one of %s)" % (typ, ", ".join(FIELD_KEYS)))
            ok = False
            continue
        for x in sorted(set(f) - {"name", "type"} - set(FIELD_KEYS[typ])):
            err(fw, "unknown key %r for type %s" % (x, typ))
            ok = False
        if "scale" in f and (not is_number(f["scale"]) or f["scale"] <= 0):
            err(fw, '"scale" must be a number above 0')
            ok = False
        if typ.startswith("flags"):
            if not check_names_list(fw, '"bits"', f.get("bits"), err):
                ok = False
            elif len(f["bits"]) > 8 * FIELD_TYPES[typ]:
                err(fw, "%d bits do not fit in %s" % (len(f["bits"]), typ))
                ok = False
        if typ == "enum":
            if not check_names_list(fw, '"values"', f.get("values"), err):
                ok = False
            elif len(f["values"]) > 256:
                err(fw, "%d values do not fit in a u8" % len(f["values"]))
                ok = False
        if typ in ("ref", "child") and not isinstance(f.get("table"), str):
            err(fw, '"table" must name a record table')
            ok = False
        if "null" in f and not isinstance(f["null"], bool):
            err(fw, '"null" must be true or false')
            ok = False
        for m in ([name + "_first", name + "_count"] if typ == "child" else [name]):
            if m in members:
                err(fw, "the struct member %s is there twice" % m)
                ok = False
            members[m] = True
        t.fields.append(f)
    text = raw.get("text", [])
    if text != [] and not check_names_list(where, '"text"', text, err):
        ok = False
    else:
        t.text = text
        for s in t.text:
            if s == "id" or any(f["name"] == s for f in t.fields):
                err(where, "%r is a text name and a field name" % s)
                ok = False
    recs = raw.get("records")
    if not isinstance(recs, list):
        err(where, '"records" must be a list')
        return None
    if t.child and recs:
        err(where, "a child table has an empty records list; the builder fills it from its parents")
        ok = False
    t.source = [("%s: record %d" % (where, k), r) for k, r in enumerate(recs)]
    return t if ok else None


def read_rec_tables(folder, err):
    """Every tables/*.json, in the order of the file names by character code."""
    tdir = os.path.join(folder, "tables")
    if not os.path.isdir(tdir):
        return []
    out = []
    for f in sorted(x for x in os.listdir(tdir) if x.endswith(".json")):
        where = "tables/" + f
        try:
            with open(os.path.join(tdir, f), encoding="utf-8") as fh:
                raw = json.load(fh)
        except (ValueError, UnicodeDecodeError) as e:
            err(where, "not valid JSON: %s" % e)
            continue
        t = read_rec_schema(where, raw, err)
        if t is None:
            continue
        if any(x.name == t.name for x in out):
            err(where, "duplicate record table %r" % t.name)
            continue
        out.append(t)
    return out


def fill_children(rts, err):
    """Check the table links, then put each table's records in place: the
    tables in the file, then each child table from its parents, parents
    first and in parent order. Returns False when the links are wrong."""
    by = {t.name: t for t in rts}
    ok = True
    parents = {t.name: [] for t in rts}
    for t in rts:
        for f in t.fields:
            if f["type"] not in ("ref", "child"):
                continue
            target = by.get(f["table"])
            fw = "%s: field %s" % (t.where, f["name"])
            if target is None:
                err(fw, "no record table %r" % f["table"])
                ok = False
            elif f["type"] == "child":
                if not target.child:
                    err(fw, 'table %s is not a child table ("child": true)' % target.name)
                    ok = False
                elif t.name not in parents[target.name]:
                    parents[target.name].append(t.name)
    if not ok:
        return False
    for t in rts:
        if t.child and not parents[t.name]:
            err(t.where, "child table %s has no parent table" % t.name)
            ok = False
    order = []
    left = list(rts)
    while left:
        ready = [t for t in left if all(p in [o.name for o in order] for p in parents[t.name])]
        if not ready:
            err(left[0].where, "the child tables of %s make a loop" % ", ".join(t.name for t in left))
            return False
        order.append(ready[0])
        left.remove(ready[0])
    for t in rts:
        if not t.child:
            t.records = list(t.source)
    for t in order:
        for i, (where, r) in enumerate(t.records):
            if not isinstance(r, dict):
                continue
            for f in t.fields:
                if f["type"] != "child" or f["name"] not in r:
                    continue
                kids = r[f["name"]]
                if not isinstance(kids, list):
                    continue
                target = by[f["table"]]
                t.firsts[(i, f["name"])] = len(target.records)
                for k, kid in enumerate(kids):
                    target.records.append(("%s, %s %d" % (where, f["name"], k), kid))
    return ok


def scaled(v, f, fw, err):
    """A number field's value: round(value * scale). Without a scale the value
    must be a whole number."""
    if not is_number(v):
        err(fw, "%r is not a number" % (v,))
        return None
    scale = f.get("scale", 1)
    if "scale" not in f and v != int(v):
        err(fw, "%r is not a whole number and the field has no scale" % v)
        return None
    return int(round(v * scale))


def encode_record(t, index, where, r, by, err):
    """One record: (bytes, [strings]) or None."""
    if not isinstance(r, dict):
        err(where, "a record is a JSON object")
        return None
    names = {f["name"] for f in t.fields} | set(t.text) | {"id"}
    for k in sorted(set(r) - names):
        err(where, "unknown field %r" % k)
    out = bytearray()
    for f in t.fields:
        name, typ = f["name"], f["type"]
        fw = "%s: %s" % (where, name)
        if name not in r:
            err(where, "missing field %r" % name)
            continue
        v = r[name]
        if typ == "child":
            kids = v if isinstance(v, list) else None
            if kids is None:
                err(fw, "a child field is a list of records")
                continue
            first = t.firsts.get((index, name), 0)
            if len(kids) > 255:
                err(fw, "%d children do not fit in %s_count, a u8" % (len(kids), name))
                continue
            if first > 0xFFFF:
                err(fw, "the first child, %d, does not fit in %s_first, a u16" % (first, name))
                continue
            out += struct.pack("<HB", first, len(kids))
            continue
        if typ == "ref":
            target = by[f["table"]]
            size = 1 if len(target.records) <= 255 else 2
            if v is None:
                if not f.get("null"):
                    err(fw, 'null, but the field has no "null": true')
                    continue
                n = (1 << (8 * size)) - 1
            elif isinstance(v, str) and v in target.ids:
                n = target.ids[v]
            else:
                err(fw, "no record with id %r in table %s" % (v, target.name))
                continue
            out += n.to_bytes(size, "little")
            continue
        size = FIELD_TYPES[typ]
        if typ.startswith("flags"):
            bits = f["bits"]
            if not isinstance(v, list) or not all(isinstance(x, str) for x in v):
                err(fw, "a flags field is a list of names")
                continue
            bad = [x for x in v if x not in bits]
            if bad:
                err(fw, "unknown bit %r (known: %s)" % (bad[0], ", ".join(bits)))
                continue
            n = sum(1 << bits.index(x) for x in set(v))
        elif typ == "enum":
            if v not in f["values"]:
                err(fw, "%r is not one of %s" % (v, ", ".join(f["values"])))
                continue
            n = f["values"].index(v)
        else:
            n = scaled(v, f, fw, err)
            if n is None:
                continue
            lo, hi = (-(1 << (8 * size - 1)), (1 << (8 * size - 1)) - 1) if typ[0] == "i" else (0, (1 << (8 * size)) - 1)
            if not lo <= n <= hi:
                err(fw, "%r does not fit in %s" % (v, typ))
                continue
            n &= (1 << (8 * size)) - 1
        out += n.to_bytes(size, "little")
    strs = []
    for s in t.text:
        if s not in r:
            err(where, "missing field %r" % s)
        elif not isinstance(r[s], str):
            err("%s: %s" % (where, s), "a text field is a string")
        else:
            strs.append(r[s])
    return bytes(out), strs


def field_size(f, by):
    if f["type"] == "child":
        return 3
    if f["type"] == "ref":
        return 1 if len(by[f["table"]].records) <= 255 else 2
    return FIELD_TYPES[f["type"]]


def build_rec_tables(rts, charset, max_record, err):
    """Fill the children, give each id its index, encode every record and
    make each companion text table."""
    if not fill_children(rts, err):
        return
    by = {t.name: t for t in rts}
    for t in rts:
        if not t.records:
            err(t.where, "record table %s has no records" % t.name)
        if len(t.records) > 0xFFFF:
            err(t.where, "record table %s has %d records; the most is 65535" % (t.name, len(t.records)))
        seen = {}
        for k, (where, r) in enumerate(t.records):
            if not isinstance(r, dict) or "id" not in r:
                continue
            rid = r["id"]
            if not isinstance(rid, str) or not rid:
                err(where, "an id is a name")
            elif rid in t.ids:
                err(where, "duplicate id %r" % rid)
            elif ident(rid) in seen:
                err(where, "id %r has the same C name as %r" % (rid, seen[ident(rid)]))
            else:
                t.ids[rid] = k
                seen[ident(rid)] = rid
    for t in rts:
        t.size = sum(field_size(f, by) for f in t.fields)
        recs = []
        strs = []
        for index, (where, r) in enumerate(t.records):
            got = encode_record(t, index, where, r, by, err)
            if got is not None:
                recs.append(got[0])
                strs.append((where, got[1]))
        t.raw = b"".join(recs)
        if len(t.raw) > MAX_ENTRY:
            err(t.where, "record table %s is %d bytes; an entry is at most %d"
                % (t.name, len(t.raw), MAX_ENTRY))
        t.data = t.raw
        t.flags = 0
        if t.pack and t.records and not t.raw:
            err(t.where, "record table %s has no bytes to pack" % t.name)
        if t.text:
            c = Table(t.name + ".text", t.where)
            c.strs = list(t.text)
            c.max = max_record
            c.records = strs
            c.given = True
            pack_table(c, charset, max_record, err)
            t.companion = c


# ---------------------------------------------------------------- output

def text_ids(tables):
    """The entry id of the first part of each text table, and the number of
    text table entries."""
    ids = []
    n = 0
    for t in tables:
        ids.append(n)
        n += len(t.parts)
    return ids, n


def entry_list(tables, blobs, rts):
    """(kind, flags, aux, data, unpacked size, where, name) of every entry, in
    container order: text tables, one entry for each part, blobs, record
    tables. A text table's flags here leave out the charset bit."""
    return ([(KIND_TEXT, (FLAG_ZX7 if t.pack else 0) | (FLAG_CONTINUES if p.more else 0),
              p.count, p.data, p.raw, t.where, t.name) for t in tables for p in t.parts]
            + [(KIND_BLOB, b.flags, b.type, b.data, b.raw, b.where, b.name) for b in blobs]
            + [(KIND_RECORD, t.flags, len(t.records), t.data, len(t.raw), t.where, t.name) for t in rts])


def container(tables, blobs, rts, charset):
    ents = entry_list(tables, blobs, rts)
    pos = HEADER_SIZE + DIR_ENTRY_SIZE * len(ents)
    entries = []
    body = bytearray()
    for kind, flags, aux, data, raw, _, _ in ents:
        if kind == KIND_TEXT:
            flags |= charset.flags
        entries.append(struct.pack("<BBHIII", kind, flags, aux, pos, len(data), raw))
        body += data
        pos += len(data)
    return (MAGIC + struct.pack("<BBHII", VERSION, 0, len(ents), HEADER_SIZE, pos)
            + b"".join(entries) + bytes(body))


def check_offsets(tables, blobs, rts, err):
    ents = entry_list(tables, blobs, rts)
    pos = HEADER_SIZE + DIR_ENTRY_SIZE * len(ents)
    for _, _, _, data, _, where, name in ents:
        size = len(data)
        if pos >= MAX_OFFSET:
            err(where, "%s starts at offset %d; an entry must start below %d (24 bits)"
                % (name, pos, MAX_OFFSET))
            return
        pos += size


def rec_header(t, by):
    """The header lines of record table t."""
    T = ident(t.name)
    L = ["/* Record table %s: %d records of %d bytes. */" % (t.name, len(t.records), t.size),
         "#define DF_COUNT_%s %d" % (T, len(t.records)),
         "#define DF_SIZE_%s %d" % (T, t.size)]
    off = 0
    members = []
    for f in t.fields:
        F = ident(f["name"])
        typ = f["type"]
        if typ == "child":
            L.append("#define DF_F_%s_%s_FIRST %d" % (T, F, off))
            L.append("#define DF_F_%s_%s_COUNT %d" % (T, F, off + 2))
            members += ["uint16_t %s_first;" % f["name"], "uint8_t %s_count;" % f["name"]]
            off += 3
            continue
        size = field_size(f, by)
        L.append("#define DF_F_%s_%s %d" % (T, F, off))
        members.append("%s %s;" % (C_TYPES[(size, typ[0] == "i")], f["name"]))
        if typ.startswith("flags"):
            L += ["#define DF_FLAG_%s_%s_%s 0x%0*X" % (T, F, ident(b), 2 * size, 1 << k)
                  for k, b in enumerate(f["bits"])]
        elif typ == "enum":
            L += ["#define DF_ENUM_%s_%s_%s %d" % (T, F, ident(v), k) for k, v in enumerate(f["values"])]
        off += size
    L += ["#define DF_S_%s_%s %d" % (T, ident(x), k) for k, x in enumerate(t.text)]
    L += ["#define DF_ID_%s_%s %d" % (T, ident(i), k) for i, k in t.ids.items()]
    if members:
        L.append("typedef struct {")
        L += ["    " + m for m in members]
        L.append("} df_%s_t;" % T.lower())
    L.append("")
    return L


def header_text(folder, cfg, tables, blobs, rts, fams, slots, err):
    """The C header. Two names that make the same macro are an error."""
    tids, nt = text_ids(tables)
    n = nt + len(blobs) + len(rts)
    guard = ident(os.path.basename(cfg.header))
    L = ["/* Generated by sp_df.py from %s/. Do not edit. */" % os.path.basename(os.path.abspath(folder)),
         "#ifndef %s" % guard,
         "#define %s" % guard,
         ""]
    if any(t.fields for t in rts):
        L += ["#include <stdint.h>", ""]
    L += ["#define DF_VERSION %d" % VERSION,
          "#define DF_ENTRY_COUNT %d" % n,
          "#define DF_DIR_PAGES %d" % max(1, -(-n // DIR_PAGE_ENTRIES)),
          ""]
    if tables:
        L.append("/* Text tables: entry ids. */")
        L += ["#define DF_T_%s %d" % (ident(t.name), k) for k, t in zip(tids, tables)]
        L.append("")
    if blobs:
        L.append("/* Blobs: entry ids. */")
        L += ["#define DF_B_%s %d" % (ident(b.name), nt + k) for k, b in enumerate(blobs)]
        L.append("")
    if rts:
        L.append("/* Record tables: entry ids. */")
        L += ["#define DF_R_%s %d" % (ident(t.name), nt + len(blobs) + k) for k, t in enumerate(rts)]
        L.append("")
    if fams:
        L.append("/* Families: table k of a family is DF_FAM_<stem> + k. */")
        for stem, first, cnt in fams:
            L.append("#define DF_FAM_%s %d" % (ident(stem), tids[first]))
            L.append("#define DF_FAMN_%s %d" % (ident(stem), cnt))
        L.append("")
    fields = []
    for t in tables:
        if t.given:
            continue
        off = 0
        for name, sz, _ in t.nums:
            fields.append("#define DF_F_%s_%s %d" % (ident(t.name), ident(name), off))
            off += sz
        for k, name in enumerate(t.strs if (t.nums or len(t.strs) > 1) else []):
            fields.append("#define DF_S_%s_%s %d" % (ident(t.name), ident(name), k))
    if fields:
        L.append("/* Fielded tables: DF_F_ is a byte offset in the record, DF_S_ a string number. */")
        L += fields
        L.append("")
    if rts:
        L.append("/* Record tables: DF_F_ is a byte offset in the record, DF_FLAG_ a bit mask,")
        L.append("   DF_ENUM_ a value, DF_S_ a string number in the companion text table")
        L.append("   (DF_T_<TABLE>_TEXT), DF_ID_ a record index. A ref field with all bits")
        L.append("   set refers to no record. */")
        by = {t.name: t for t in rts}
        for t in rts:
            L += rec_header(t, by)
    if slots:
        L.append("/* Slot byte codes. */")
        L += ["#define DF_SLOT_%s 0x%02X" % (ident(s), A7_SLOT_BASE + k) for k, s in enumerate(slots)]
        L.append("")
    L.append("#endif")
    seen = set()
    for line in L:
        m = re.match(r"#define (\w+) ", line)
        if m:
            if m.group(1) in seen:
                err(os.path.basename(cfg.header), "two names make the macro %s" % m.group(1))
            seen.add(m.group(1))
    return "\n".join(L) + "\n"


def check_names(tables, blobs, rts, fams, err):
    """Two names that make the same C name."""
    for what, items in (("table", [(t.where, t.name) for t in tables]),
                        ("blob", [(b.where, b.name) for b in blobs]),
                        ("record table", [(t.where, t.name) for t in rts]),
                        ("family", [("families.txt", f[0]) for f in fams])):
        seen = {}
        for where, name in items:
            c = ident(name)
            if c in seen and seen[c] != name:
                err(where, "%s %s has the same C name as %s" % (what, name, seen[c]))
            seen.setdefault(c, name)


def load(folder, err):
    """Read and check everything in folder. Returns (cfg, tables, blobs, rts,
    fams, slots, charset); cfg is None when df.json cannot be used. tables
    holds the text tables of text/, then the companions of the record tables."""
    cfg = load_config(folder, err)
    if cfg is None:
        return None, [], [], [], [], [], None
    slots = []
    if cfg.charset == "cp437":
        if os.path.exists(os.path.join(folder, "text", "slots.txt")):
            err("text/slots.txt", "slots.txt is for charset ascii7; cp437 slots are {0} to {7}")
        charset = Cp437(load_charmap(folder, cfg.charmap, err) if cfg.charmap else {})
    else:
        slots = load_slots(folder, err)
        charset = Ascii7(slots)
    tables = read_tables(folder, err)
    for t in tables:
        pack_table(t, charset, cfg.max_record, err, cfg.chunk)
    blobs = read_blobs(folder, err)
    fams = read_families(folder, tables, err)
    check_family_splits(tables, fams, err)
    rts = read_rec_tables(folder, err)
    build_rec_tables(rts, charset, cfg.max_record, err)
    for t in rts:
        if t.companion is not None and any(x.name == t.companion.name for x in tables):
            err(t.where, "the companion text table %s has the name of a text table" % t.companion.name)
    tables = tables + [t.companion for t in rts if t.companion is not None]
    check_names(tables, blobs, rts, fams, err)
    check_entry_count(tables, blobs, rts, err)
    return cfg, tables, blobs, rts, fams, slots, charset


def check_family_splits(tables, fams, err):
    for stem, first, cnt in fams:
        for t in tables[first:first + cnt - 1]:
            if len(t.parts) > 1:
                err("families.txt", "table %s of family %s is split into %d entries; only the last "
                    "table of a family may be split" % (t.name, stem, len(t.parts)))


def check_entry_count(tables, blobs, rts, err):
    n = text_ids(tables)[1] + len(blobs) + len(rts)
    if n > 0xFFFF:
        err("df.json", "%d entries; a container holds at most 65535" % n)


def pack_all(tables, blobs, rts, workdir, err):
    """Pack the chunks of the packed text tables, the blobs with packing "pack"
    and the record tables with "pack": true, in one run of the packer, then
    check each result by unpacking it. A packed record table is its unpacked
    size in 2 bytes, then the stream."""
    ptables = [t for t in tables if t.pack]
    todo = [b for b in blobs if b.packing == "pack"]
    rtodo = [t for t in rts if t.pack]
    chunks = [c for t in ptables for c in t.chunks]
    if not chunks and not todo and not rtodo:
        return
    datas = chunks + [b.data for b in todo] + [t.raw for t in rtodo]
    where = ptables[0].where if ptables else "blobs.txt" if todo else rtodo[0].where
    try:
        packed = pack_zx7(datas, workdir)
    except PackError as e:
        err(where, "packing failed: %s" % e)
        return
    if len(packed) != len(datas):
        err(where, "the packer returned %d results for %d files" % (len(packed), len(datas)))
        return
    k = 0
    for t in ptables:
        zs = packed[k:k + len(t.chunks)]
        k += len(t.chunks)
        if any(zx7_unpack(z) != c for z, c in zip(zs, t.chunks)):
            err(t.where, "a packed chunk of table %s does not unpack to its records" % t.name)
            continue
        if max(len(z) for z in zs) > STAGE_SIZE:
            err(t.where, "a chunk of table %s is over %d bytes packed (the reader's stage page)"
                % (t.name, STAGE_SIZE))
        # zx7 can make a chunk larger, so the parts are made again by both sizes.
        t.parts = chunk_parts(t, zs)
        for p in t.parts:
            p.data = packed_block(t, p, p.packed)
    packed = packed[len(chunks):]
    for b, p in zip(todo, packed):
        if zx7_unpack(p) != b.data:
            err(b.where, "the packed %s does not unpack to the file" % b.path)
            continue
        b.data = p
        b.packed = True
        check_blob_sizes(b, err)
    for t, p in zip(rtodo, packed[len(todo):]):
        if zx7_unpack(p) != t.raw:
            err(t.where, "the packed table %s does not unpack to its records" % t.name)
            continue
        t.data = struct.pack("<H", len(t.raw)) + p
        t.flags = FLAG_ZX7
        if len(t.data) > STAGE_SIZE:
            err(t.where, "record table %s is %d bytes packed; a packed entry is at most %d "
                "(the reader's stage page)" % (t.name, len(t.data), STAGE_SIZE))


def cmd_build(folder, check_only):
    err = Errors()
    cfg, tables, blobs, rts, fams, slots, charset = load(folder, err)
    if not err:
        text = header_text(folder, cfg, tables, blobs, rts, fams, slots, err)
    if not err:
        pack_all(tables, blobs, rts, os.path.join(os.path.dirname(cfg.dat), PACK_DIR), err)
    if not err:
        # Packing can split a table into more parts, which moves the entry ids.
        check_family_splits(tables, fams, err)
        check_entry_count(tables, blobs, rts, err)
    if not err:
        text = header_text(folder, cfg, tables, blobs, rts, fams, slots, err)
        check_offsets(tables, blobs, rts, err)
    if err:
        for e in err.list:
            print("sp_df.py: error: %s" % e, file=sys.stderr)
        return 1
    if check_only:
        print("ok: %d text tables, %d blobs, %d record tables" % (len(tables), len(blobs), len(rts)))
        return 0
    dat = container(tables, blobs, rts, charset)
    os.makedirs(os.path.dirname(cfg.dat) or ".", exist_ok=True)
    with open(cfg.dat, "wb") as f:
        f.write(dat)
    try:
        with open(cfg.header, encoding="utf-8") as f:
            same = f.read() == text
    except OSError:
        same = False
    if not same:
        os.makedirs(os.path.dirname(cfg.header) or ".", exist_ok=True)
        with open(cfg.header, "w", encoding="utf-8") as f:
            f.write(text)
    print("wrote %s (%d bytes, %d text tables, %d blobs, %d record tables); %s %s"
          % (cfg.dat, len(dat), len(tables), len(blobs), len(rts), cfg.header,
             "unchanged" if same else "written"))
    return 0


# ---------------------------------------------------------------- dump

def decode_text(rec, cp437):
    """A text record's bytes as source-like text on one line."""
    out = []
    i = 0
    while i < len(rec):
        c = rec[i]
        if c == 0x0A:
            out.append("\\n")
        elif c == 0x5C:
            out.append("\\\\")
        elif cp437 and c == SLOT_ESCAPE and i + 1 < len(rec):
            i += 1
            out.append("{%d}" % (rec[i] - SLOT_FIRST))
        elif cp437 and c in (0x7B, 0x7D):
            out.append(chr(c) * 2)
        elif cp437 and c == CP437_HOUSE:
            out.append("⌂")
        elif cp437 and c >= 0x80:
            out.append(bytes((c,)).decode("cp437"))
        elif not cp437 and c >= A7_SLOT_BASE:
            out.append("{slot %d}" % (c - A7_SLOT_BASE))
        elif not cp437 and c == A7_POUND:
            out.append("£")
        elif 0x20 <= c <= 0x7E:
            out.append(chr(c))
        else:
            out.append("\\x%02X" % c)
        i += 1
    return "".join(out)


def packed_records(data, count):
    """The records of a packed text table block, or None when its lists or
    chunks are damaged or do not hold count records."""
    try:
        c = struct.unpack_from("<H", data, 4)[0]
        firsts = struct.unpack_from("<%dH" % (c + 1), data, 6)
        offs = struct.unpack_from("<%dH" % (c + 1), data, 6 + 2 * (c + 1))
    except struct.error:
        return None
    if firsts[0] != 0 or firsts[-1] != count:
        return None
    recs = []
    for i in range(c):
        chunk = zx7_unpack(data[offs[i]:offs[i + 1]])
        k = firsts[i + 1] - firsts[i]
        if chunk is None or len(chunk) < 2 * (k + 1):
            return None
        o = struct.unpack_from("<%dH" % (k + 1), chunk)
        if o[0] != 2 * (k + 1) or o[-1] != len(chunk):
            return None
        recs += [chunk[o[j]:o[j + 1]] for j in range(k)]
    return recs


def cmd_dump(path, entry):
    def fail(msg):
        print("sp_df.py: error: %s: %s" % (path, msg), file=sys.stderr)
        return 1
    try:
        with open(path, "rb") as f:
            dat = f.read()
    except OSError as e:
        return fail(e.strerror or str(e))
    if len(dat) < HEADER_SIZE or dat[:4] != MAGIC:
        return fail("not an SPDF container")
    version, _, n, dir_off, total = struct.unpack_from("<BBHII", dat, 4)
    if version != VERSION:
        return fail("version %d; this tool reads version %d" % (version, VERSION))
    if dir_off + DIR_ENTRY_SIZE * n > len(dat):
        return fail("the directory goes past the end of the file")
    ents = [struct.unpack_from("<BBHIII", dat, dir_off + DIR_ENTRY_SIZE * k) for k in range(n)]
    if entry is None:
        print("SPDF version %d, %d entries, %d bytes" % (version, n, total))
        print("%5s  %-6s  %-5s  %5s  %8s  %8s  %8s" % ("entry", "kind", "flags", "aux", "offset", "stored", "unpacked"))
        for k, (kind, flags, aux, off, stored, raw) in enumerate(ents):
            print("%5d  %-6s  0x%02X   %5d  %8d  %8d  %8d"
                  % (k, KIND_NAMES.get(kind, str(kind)), flags, aux, off, stored, raw))
        return 0
    if not 0 <= entry < n:
        return fail("no entry %d; the container has %d" % (entry, n))
    kind, flags, aux, off, stored, raw = ents[entry]
    data = dat[off:off + stored]
    if len(data) != stored:
        return fail("entry %d goes past the end of the file" % entry)
    if kind == KIND_TEXT:
        numbytes, strs, maxlen = struct.unpack_from("<BBH", data, 0)
        if flags & FLAG_ZX7:
            recs = packed_records(data, aux)
            if recs is None:
                return fail("entry %d: the packed chunks do not unpack to %d records" % (entry, aux))
            how = "packed in %d chunks, " % struct.unpack_from("<H", data, 4)[0]
        else:
            offs = struct.unpack_from("<%dH" % (aux + 1), data, 4)
            recs = [data[offs[i]:offs[i + 1]] for i in range(aux)]
            how = ""
        print("entry %d: text table, %d records, %s%s, numbytes %d, strs %d, maxlen %d%s"
              % (entry, aux, how, "cp437" if flags & FLAG_CP437 else "ascii7", numbytes, strs, maxlen,
                 ", goes on in entry %d" % (entry + 1) if flags & FLAG_CONTINUES else ""))
        for i, rec in enumerate(recs):
            parts = []
            if numbytes:
                parts.append(rec[:numbytes].hex(" "))
            parts += [decode_text(s, flags & FLAG_CP437) for s in rec[numbytes:].split(b"\x00")]
            print("%d: %s" % (i, " | ".join(parts)))
        return 0
    if kind == KIND_RECORD:
        rows = data
        if flags & FLAG_ZX7:
            rows = zx7_unpack(data[2:]) if len(data) > 2 else None
            if rows is None or len(rows) != struct.unpack_from("<H", data)[0]:
                return fail("entry %d: the packed records do not unpack to their size" % entry)
        if aux == 0 or len(rows) != raw or raw % aux:
            return fail("entry %d: %d bytes do not make %d records" % (entry, len(rows), aux))
        size = raw // aux
        print("entry %d: record table, %d records of %d bytes, %s, %d bytes stored"
              % (entry, aux, size, "zx7" if flags & FLAG_ZX7 else "raw", stored))
        for i in range(aux):
            print("%d: %s" % (i, rows[i * size:(i + 1) * size].hex(" ")))
        return 0
    if kind == KIND_BLOB:
        desc = "blob, type %d (%s)" % (aux, BLOB_TYPE_NAMES.get(aux, "unknown"))
    else:
        desc = "%s entry" % KIND_NAMES.get(kind, "kind %d" % kind)
    print("entry %d: %s, %s, %d bytes stored, %d unpacked"
          % (entry, desc, "zx7" if flags & FLAG_ZX7 else "raw", stored, raw))
    for i in range(0, min(len(data), 64), 16):
        print("%04X: %s" % (i, data[i:i + 16].hex(" ")))
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(prog="sp_df.py", description="Builds the data file that a program appends to its NEX.")
    sub = ap.add_subparsers(dest="cmd", metavar="COMMAND")
    sub.required = True
    p = sub.add_parser("build", help="write the container and the C header named in DIR/df.json")
    p.add_argument("dir", metavar="DIR", help="the data folder, with df.json")
    p = sub.add_parser("check", help="run every check and write nothing")
    p.add_argument("dir", metavar="DIR", help="the data folder, with df.json")
    p = sub.add_parser("dump", help="list the entries of a container, or decode one")
    p.add_argument("dat", metavar="DAT", help="the container that build wrote")
    p.add_argument("entry", metavar="ENTRY", nargs="?", type=int, help="an entry number")
    a = ap.parse_args(argv)
    if a.cmd == "dump":
        return cmd_dump(a.dat, a.entry)
    return cmd_build(a.dir, a.cmd == "check")


if __name__ == "__main__":
    sys.exit(main())
