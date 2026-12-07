"""Tests for sp_df.py. Run "python3 -m unittest" in the tools folder.

Each test builds a small data folder in a temporary directory. Packing is
replaced by small zx7 encoders in Python, so no test runs Docker.
"""

import contextlib
import io
import json
import os
import struct
import sys
import tempfile
import unittest

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp_df  # noqa: E402


def zx7_literals(data):
    """Standard zx7 with every byte a literal: the first byte as it is, then a 0
    bit and the byte for each other byte, then the end marker (a 1 bit and 16
    0 bits). Bits are taken MSB first from flag bytes placed where they are needed."""
    out = bytearray(data[:1])
    state = {"mask": 0, "at": None}

    def bit(v):
        if state["mask"] == 0:
            state["mask"] = 0x80
            state["at"] = len(out)
            out.append(0)
        if v:
            out[state["at"]] |= state["mask"]
        state["mask"] >>= 1

    for b in data[1:]:
        bit(0)
        out.append(b)
    bit(1)
    for _ in range(16):
        bit(0)
    return bytes(out)


def zx7_runs(data):
    """Standard zx7 that codes each run of one repeated byte as a match at
    offset 1, so long runs pack small. Every other byte is a literal."""
    out = bytearray(data[:1])
    state = {"mask": 0, "at": None}

    def bit(v):
        if state["mask"] == 0:
            state["mask"] = 0x80
            state["at"] = len(out)
            out.append(0)
        if v:
            out[state["at"]] |= state["mask"]
        state["mask"] >>= 1

    i = 1
    while i < len(data):
        n = 0
        while i + n < len(data) and data[i + n] == data[i - 1] and n < 65535:
            n += 1
        if n >= 2:
            bit(1)
            v = n - 1
            for _ in range(v.bit_length() - 1):
                bit(0)
            for k in range(v.bit_length() - 1, -1, -1):
                bit((v >> k) & 1)
            out.append(0)
            i += n
        else:
            bit(0)
            out.append(data[i])
            i += 1
    bit(1)
    for _ in range(16):
        bit(0)
    return bytes(out)


CONFIG = {"charset": "cp437", "charmap": "charmap.txt", "max_record": 991, "chunk": 4096,
          "dat": "../build/t.dat", "header": "../src/datafile.h"}


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.root = self.tmp.name
        self.dir = os.path.join(self.root, "data")
        os.makedirs(os.path.join(self.dir, "text"))
        self.packer_calls = []

        def fake_pack(datas, workdir):
            self.packer_calls.append(len(datas))
            return [zx7_literals(d) for d in datas]
        self.orig_pack = sp_df.pack_zx7
        sp_df.pack_zx7 = fake_pack

    def tearDown(self):
        sp_df.pack_zx7 = self.orig_pack
        self.tmp.cleanup()

    def write(self, rel, content, mode="w"):
        path = os.path.join(self.dir, rel)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        if mode == "wb":
            with open(path, "wb") as f:
                f.write(content)
        else:
            with open(path, "w", encoding="utf-8") as f:
                f.write(content)

    def config(self, **kw):
        c = dict(CONFIG)
        c.update(kw)
        for k in [k for k, v in c.items() if v is None]:
            del c[k]
        self.write("df.json", json.dumps(c))

    def run_tool(self, *argv):
        out, errs = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(errs):
            try:
                rc = sp_df.main(list(argv))
            except SystemExit as e:
                rc = e.code
        return rc, out.getvalue(), errs.getvalue()

    def build(self):
        rc, out, errs = self.run_tool("build", self.dir)
        self.assertEqual(rc, 0, errs)
        return self.dat()

    def dat(self):
        with open(os.path.join(self.root, "build", "t.dat"), "rb") as f:
            return f.read()

    def header(self):
        with open(os.path.join(self.root, "src", "datafile.h")) as f:
            return f.read()

    def fails(self, text, cmd="build"):
        rc, out, errs = self.run_tool(cmd, self.dir)
        self.assertEqual(rc, 1, out)
        self.assertIn(text, errs)
        for line in errs.splitlines():
            self.assertTrue(line.startswith("sp_df.py: error: "), line)
        return errs

    def entry(self, dat, n):
        return struct.unpack_from("<BBHIII", dat, 16 + 16 * n)

    def entry_data(self, dat, n):
        _, _, _, off, stored, _ = self.entry(dat, n)
        return dat[off:off + stored]

    def records(self, block, count):
        offs = struct.unpack_from("<%dH" % (count + 1), block, 4)
        return [block[offs[i]:offs[i + 1]] for i in range(count)]


class ContainerTest(Base):
    def test_header_directory_and_block(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table hello\nHi\nThere\n")
        self.write("pic.bin", b"\x01\x02\x03", "wb")
        self.write("blobs.txt", "pic | pic.bin | tiles\n")
        dat = self.build()
        self.assertEqual(dat[:16], b"SPDF" + struct.pack("<BBHII", 1, 0, 2, 16, len(dat)))
        block = b"\x00\x01\x05\x00" + struct.pack("<3H", 10, 12, 17) + b"HiThere"
        self.assertEqual(self.entry(dat, 0), (1, 4, 2, 48, len(block), len(block)))
        self.assertEqual(self.entry_data(dat, 0), block)
        self.assertEqual(self.entry(dat, 1), (2, 0, 3, 48 + len(block), 3, 3))
        self.assertEqual(self.entry_data(dat, 1), b"\x01\x02\x03")
        self.assertEqual(len(dat), 48 + len(block) + 3)

    def test_header_file(self):
        self.config(charmap=None, header="../src/my-data.h")
        self.write("text/a.txt", "@table app.words\nx\n@table app.more\ny\n")
        self.write("families.txt", "app | app.*\n")
        self.write("p.bin", b"\0", "wb")
        self.write("blobs.txt", "font.main | p.bin | other\n")
        self.build()
        with open(os.path.join(self.root, "src", "my-data.h")) as f:
            h = f.read()
        self.assertTrue(h.startswith("/* Generated by sp_df.py"))
        for line in ("#ifndef MY_DATA_H", "#define MY_DATA_H", "#define DF_VERSION 1",
                     "#define DF_ENTRY_COUNT 3", "#define DF_DIR_PAGES 1",
                     "#define DF_T_APP_WORDS 0", "#define DF_T_APP_MORE 1", "#define DF_B_FONT_MAIN 2",
                     "#define DF_FAM_APP 0", "#define DF_FAMN_APP 2"):
            self.assertIn(line + "\n", h)
        self.assertNotIn("DF_N_", h)
        self.assertNotIn("DF_SLOT_", h)

    def test_header_rewritten_only_on_change(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\nabc\n")
        self.build()
        path = os.path.join(self.root, "src", "datafile.h")
        os.utime(path, (1000000, 1000000))
        self.write("text/a.txt", "@table t\nabcdef\n")
        self.build()
        self.assertEqual(os.stat(path).st_mtime, 1000000)
        self.assertIn(b"abcdef", self.dat())
        self.write("text/a.txt", "@table t\nabc\n@table u\nx\n")
        rc, out, _ = self.run_tool("build", self.dir)
        self.assertEqual(rc, 0)
        self.assertNotEqual(os.stat(path).st_mtime, 1000000)
        self.assertIn("DF_T_U 1", self.header())

    def test_check_writes_nothing(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\nabc\n")
        rc, out, _ = self.run_tool("check", self.dir)
        self.assertEqual(rc, 0)
        self.assertFalse(os.path.exists(os.path.join(self.root, "build")))
        self.assertFalse(os.path.exists(os.path.join(self.root, "src")))


class Cp437Test(Base):
    def test_encoding(self):
        self.config()
        self.write("charmap.txt", "# fonts\n\nU+2014 241\nU+25CF 246\n")
        self.write("text/a.txt", "@table t\nA — é ● ⌂ ░ {0}{7} {{x}} \\n!\n")
        dat = self.build()
        rec = self.records(self.entry_data(dat, 0), 1)[0]
        self.assertEqual(rec, b"A \xf1 \x82 \xf6 \x7f \xb0 \x01\x20\x01\x27 {x} \n!")

    def test_bad_character(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\nsnow \u2603\n")
        self.fails("text/a.txt:2: character")

    def test_control_character(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\ntab\there\n")
        self.fails("control character U+0009")

    def test_charmap_clash(self):
        self.config()
        self.write("charmap.txt", "U+2014 241\n")
        self.write("text/a.txt", "@table t\n\u00b1 5\n")  # plus-minus is CP437 241
        self.fails("which charmap.txt gives to U+2014")

    def test_charmap_errors(self):
        self.config()
        self.write("charmap.txt", "U+2014 241\nU+2014 242\nU+2015 241\nU+2016 100\nU+0041 200\nnonsense\n")
        self.write("text/a.txt", "@table t\nx\n")
        errs = self.fails("charmap.txt:2: U+2014 is listed twice")
        self.assertIn("charmap.txt:3: code 241 is listed twice", errs)
        self.assertIn("charmap.txt:4: code 100 is outside 128 to 255", errs)
        self.assertIn("charmap.txt:5: U+0041 is ASCII", errs)
        self.assertIn("charmap.txt:6: expected", errs)

    def test_bad_slots_and_braces(self):
        self.config(charmap=None)
        for text in ("{8}", "{a}", "{0", "x } y", "{"):
            self.write("text/a.txt", "@table t\n%s\n" % text)
            self.fails("stray")

    def test_slots_txt_with_cp437(self):
        self.config(charmap=None)
        self.write("text/slots.txt", "name | x\n")
        self.write("text/a.txt", "@table t\nx\n")
        self.fails("text/slots.txt: slots.txt is for charset ascii7")


class TableTest(Base):
    def test_max_record(self):
        self.config(charmap=None, max_record=5)
        self.write("text/a.txt", "@table t max=500\n123456\n")
        self.fails("record is 6 bytes; max_record in df.json is 5")

    def test_table_max(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t max=3\n1234\n")
        self.fails("the limit for table t is 3")

    def test_table_over_65535_splits(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\n" + "".join("%03d" % i + "x" * 247 + "\n" for i in range(263))
                   + "@table u\nlast\n")
        self.write("p.bin", b"\0", "wb")
        self.write("blobs.txt", "p | p.bin | other\n")
        dat = self.build()
        # 4 + 2 * (k + 1) + 250 * k <= 65535 holds up to k = 260
        e0, e1, e2 = self.entry(dat, 0), self.entry(dat, 1), self.entry(dat, 2)
        self.assertEqual((e0[0], e0[1], e0[2]), (1, 0x06, 260))
        self.assertEqual((e1[0], e1[1], e1[2]), (1, 0x04, 3))
        self.assertEqual(e0[4], 4 + 2 * 261 + 250 * 260)
        self.assertEqual(self.records(self.entry_data(dat, 1), 3)[0][:3], b"260")
        self.assertEqual(self.records(self.entry_data(dat, 2), 1), [b"last"])
        h = self.header()
        for line in ("DF_ENTRY_COUNT 4", "DF_T_T 0", "DF_T_U 2", "DF_B_P 3"):
            self.assertIn("#define " + line + "\n", h)

    def test_split_record_over_block(self):
        self.config(charmap=None, max_record=None)
        self.write("text/a.txt", "@table t max=70000\n" + "x" * 65532 + "\n")
        self.fails("table t has a record of 65532 bytes; a table block must fit 65535 bytes")

    def test_families_and_split(self):
        self.config(charmap=None)
        big = "".join("x" * 250 + "\n" for _ in range(263))
        self.write("text/a.txt", "@table m.a\n" + big + "@table m.b\nx\n")
        self.write("families.txt", "m | m.*\n")
        self.fails("table m.a of family m is split into 2 entries; only the last table of a family may be split")
        self.write("text/a.txt", "@table m.a\nx\n@table m.b\n" + big + "@table n\ny\n")
        self.build()
        h = self.header()
        self.assertIn("#define DF_FAM_M 0\n#define DF_FAMN_M 2\n", h)
        self.assertIn("#define DF_T_N 3\n", h)

    def test_space_escape(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\n  Transp:\\s \n\\s12/24\na\\sb \\x\n"
                                 "@table f num=n:u8 strs=s\n1 | \\sx\\s \n")
        dat = self.build()
        self.assertEqual(self.records(self.entry_data(dat, 0), 3), [b"Transp: ", b" 12/24", b"a b \\x"])
        self.assertEqual(self.records(self.entry_data(dat, 1), 1), [b"\x01 x "])

    def test_block_table(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table b block\n# comment\none\n\ntwo\n%\nthree\n")
        dat = self.build()
        self.assertEqual(self.records(self.entry_data(dat, 0), 2), [b"one\n\ntwo", b"three"])

    def test_fielded(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table shop num=price:u16x100,kind:u8 strs=name,desc\n"
                                 "1.50 | 3 | Tea | Hot {0}\n")
        dat = self.build()
        block = self.entry_data(dat, 0)
        self.assertEqual(block[:2], b"\x03\x02")
        rec = self.records(block, 1)[0]
        self.assertEqual(rec, struct.pack("<HB", 150, 3) + b"Tea\x00Hot \x01\x20")
        h = self.header()
        for line in ("DF_F_SHOP_PRICE 0", "DF_F_SHOP_KIND 2", "DF_S_SHOP_NAME 0", "DF_S_SHOP_DESC 1"):
            self.assertIn("#define " + line + "\n", h)

    def test_fielded_errors(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table s num=n:u8\n300 | x\n1 | 2 | 3\n")
        errs = self.fails("does not fit in 1 byte")
        self.assertIn("expected 2 fields, found 3", errs)

    def test_families(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table m.a\nx\n@table other\nx\n@table m.b\nx\n")
        self.write("families.txt", "m | m.*\n")
        self.fails("families.txt:1: the tables of family m are not next to each other")
        self.write("families.txt", "m | m.* !m.b\n")
        self.build()
        self.assertIn("#define DF_FAM_M 0\n#define DF_FAMN_M 1\n", self.header())

    def test_families_in_text_folder(self):
        self.config(charmap=None)
        self.write("text/families.txt", "m | t\n")
        self.write("text/a.txt", "@table t\nx\n")
        self.fails("families.txt goes in the data folder")

    def test_ascii7_charset(self):
        self.config(charset="ascii7", charmap=None)
        self.write("text/slots.txt", "name | a name\ncount | a number\n")
        self.write("text/a.txt", "@table t\n{name} has £{count}\n")
        dat = self.build()
        self.assertEqual(self.entry(dat, 0)[1], 0)
        rec = self.records(self.entry_data(dat, 0), 1)[0]
        self.assertEqual(rec, b"\x80 has \x60\x81")
        h = self.header()
        self.assertIn("#define DF_SLOT_NAME 0x80\n", h)
        self.assertIn("#define DF_SLOT_COUNT 0x81\n", h)
        self.write("text/a.txt", "@table t\n{nope} `\n")
        errs = self.fails("unknown slot {nope}")
        self.assertIn("is not in the allowed set", errs)



class PackedTextTest(Base):
    def unpack_part(self, block):
        c = struct.unpack_from("<H", block, 4)[0]
        firsts = struct.unpack_from("<%dH" % (c + 1), block, 6)
        offs = struct.unpack_from("<%dH" % (c + 1), block, 6 + 2 * (c + 1))
        chunks = [sp_df.zx7_unpack(block[offs[i]:offs[i + 1]]) for i in range(c)]
        return c, firsts, offs, chunks

    def test_block(self):
        self.config(charmap=None, chunk=16)
        self.write("text/a.txt", "@table t pack\nabc\ndefgh\nij\nklmnopqrstu\nv\n")
        dat = self.build()
        kind, flags, aux, _, stored, raw = self.entry(dat, 0)
        self.assertEqual((kind, flags, aux), (1, 0x05, 5))
        block = self.entry_data(dat, 0)
        # chunk = 2 * (k + 1) + bytes <= 16: [abc defgh] 14, [ij] 6, [klmnopqrstu] 15, [v] 5
        self.assertEqual(block[:6], struct.pack("<BBHH", 0, 1, 11, 4))
        c, firsts, offs, chunks = self.unpack_part(block)
        self.assertEqual(firsts, (0, 2, 3, 4, 5))
        self.assertEqual(offs[0], 6 + 4 * 5)
        self.assertEqual(offs[-1], stored)
        self.assertEqual(chunks[0], struct.pack("<3H", 6, 9, 14) + b"abcdefgh")
        self.assertEqual(chunks[3], struct.pack("<2H", 4, 5) + b"v")
        self.assertEqual(raw, 6 + 4 * 5 + sum(len(x) for x in chunks))
        self.assertEqual(self.packer_calls, [4])

    def test_record_over_chunk(self):
        self.config(charmap=None, chunk=16)
        self.write("text/a.txt", "@table t pack\n" + "x" * 13 + "\n")
        self.fails("record is 13 bytes; a record of a packed table is at most 12")
        self.write("text/a.txt", "@table t pack\n" + "x" * 12 + "\n")
        self.build()

    def test_chunk_over_reader(self):
        self.config(charmap=None, chunk=4097)
        self.write("text/a.txt", "@table t pack\nx\n")
        self.fails('"chunk" is at most 4096')

    def test_check_packs(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t pack\nx\n")
        rc, out, errs = self.run_tool("check", self.dir)
        self.assertEqual(rc, 0, errs)
        self.assertEqual(self.packer_calls, [1])
        self.assertFalse(os.path.exists(os.path.join(self.root, "build")))
        self.assertFalse(os.path.exists(os.path.join(self.root, "src")))

    def test_check_runs_real_packer_and_leaves_no_folder(self):
        sp_df.pack_zx7 = self.orig_pack
        calls = []

        def fake_run(cmd, **kw):
            work = cmd[cmd.index("-w") + 1]
            calls.append(work)
            for name in os.listdir(work):
                with open(os.path.join(work, name), "rb") as f:
                    data = f.read()
                with open(os.path.join(work, name + ".zx7"), "wb") as f:
                    f.write(zx7_literals(data))
            return sp_df.subprocess.CompletedProcess(cmd, 0, b"")
        orig_run = sp_df.subprocess.run
        sp_df.subprocess.run = fake_run
        try:
            self.config(charmap=None, dat="../build/deep/t.dat")
            self.write("text/a.txt", "@table t pack\nx\n")
            rc, out, errs = self.run_tool("check", self.dir)
        finally:
            sp_df.subprocess.run = orig_run
        self.assertEqual(rc, 0, errs)
        self.assertEqual(len(calls), 1)
        self.assertFalse(os.path.exists(os.path.join(self.root, "build")))

    def test_packed_parts_split_by_packed_size(self):
        # Literals only: each chunk grows by about 1/8 when packed, so parts
        # made by unpacked size alone would be over 65,535 bytes packed.
        self.config(charmap=None)
        recs = ["%04d" % i + "x" * 196 for i in range(640)]
        self.write("text/a.txt", "@table t pack\n" + "\n".join(recs) + "\n@table u\nz\n")
        dat = self.build()
        got = []
        n = 0
        while True:
            e = self.entry(dat, n)
            self.assertLessEqual(e[4], 65535)
            self.assertLessEqual(e[5], 65535)
            c, firsts, offs, chunks = self.unpack_part(self.entry_data(dat, n))
            for k, ch in enumerate(chunks):
                cnt = firsts[k + 1] - firsts[k]
                o = struct.unpack_from("<%dH" % (cnt + 1), ch)
                got += [ch[o[j]:o[j + 1]].decode() for j in range(cnt)]
            n += 1
            if not e[1] & 0x02:
                break
        self.assertEqual(got, recs)
        self.assertEqual(n, 3)
        self.assertIn("#define DF_T_U 3\n", self.header())

    def test_bad_pack(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t pack\nx\n")
        sp_df.pack_zx7 = lambda datas, workdir: [zx7_literals(b"other") for _ in datas]
        self.fails("a packed chunk of table t does not unpack to its records")

    def test_packed_split(self):
        sp_df.pack_zx7 = lambda datas, workdir: [zx7_runs(d) for d in datas]
        self.config(charmap=None)
        recs = ["%04d" % i + "x" * 196 for i in range(400)]
        self.write("text/a.txt", "@table t pack\n" + "\n".join(recs) + "\n@table u\nz\n")
        dat = self.build()
        e0, e1 = self.entry(dat, 0), self.entry(dat, 1)
        # 20 records of 200 bytes and 21 offsets fill a 4096-byte chunk (4042)
        self.assertEqual((e0[1], e1[1]), (0x07, 0x05))
        self.assertEqual(e0[2] + e1[2], 400)
        self.assertTrue(e0[5] <= 65535 and e0[5] + 4042 > 65535 - 8)
        got = []
        for n in (0, 1):
            c, firsts, offs, chunks = self.unpack_part(self.entry_data(dat, n))
            self.assertEqual(firsts[-1], self.entry(dat, n)[2])
            for k, ch in enumerate(chunks):
                cnt = firsts[k + 1] - firsts[k]
                o = struct.unpack_from("<%dH" % (cnt + 1), ch)
                got += [ch[o[j]:o[j + 1]].decode() for j in range(cnt)]
        self.assertEqual(got, recs)
        self.assertIn("#define DF_T_U 2\n", self.header())
        rc, out, _ = self.run_tool("dump", os.path.join(self.root, "build", "t.dat"), "0")
        self.assertEqual(rc, 0)
        self.assertIn("packed in", out)
        self.assertIn("goes on in entry 1", out)
        self.assertIn("0: 0000xxx", out)
        rc, out, _ = self.run_tool("dump", os.path.join(self.root, "build", "t.dat"), "1")
        self.assertIn("0: %04dxxx" % e0[2], out)
        self.assertNotIn("goes on", out)


class RecordTest(Base):
    def table(self, name, fields, records, **kw):
        t = {"table": name, "fields": fields, "records": records}
        t.update(kw)
        self.write("tables/%s.json" % name, json.dumps(t))

    def weapons(self):
        self.table("cartridge", [{"name": "size", "type": "u8"}],
                   [{"id": "C9", "size": 9}, {"id": "C45", "size": 45}])
        self.table("weapon_attack", [{"name": "priority", "type": "u8"},
                                     {"name": "hits", "type": "child", "table": "hit"}], [], child=True)
        self.table("hit", [{"name": "dmg", "type": "i16"}], [], child=True)
        self.table("weapon", [
            {"name": "price", "type": "u16"},
            {"name": "fence", "type": "u16", "scale": 100},
            {"name": "init", "type": "i8"},
            {"name": "big", "type": "i32"},
            {"name": "flags", "type": "flags16", "bits": ["suspicious", "hostages", "x-ray"]},
            {"name": "skill", "type": "enum", "values": ["hand", "knife", "smg"]},
            {"name": "ammo", "type": "ref", "table": "cartridge", "null": True},
            {"name": "attacks", "type": "child", "table": "weapon_attack"}],
            [{"id": "WEAPON_MP5", "price": 1200, "fence": 3.5, "init": -2, "big": -70000,
              "flags": ["suspicious", "x-ray"], "skill": "smg", "ammo": "C9",
              "attacks": [{"priority": 1, "hits": [{"dmg": -5}, {"dmg": 6}]},
                          {"priority": 2, "hits": []}],
              "name": "MP5", "short": "Él"},
             {"price": 0, "fence": 0, "init": 127, "big": 1, "flags": [], "skill": "hand",
              "ammo": None, "attacks": [{"priority": 3, "hits": [{"dmg": 7}]}],
              "id": "FIST", "name": "Fist", "short": "{0}"}],
            text=["name", "short"])

    def test_records(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t\nx\n")
        self.weapons()
        dat = self.build()
        # entries: t, weapon.text, then cartridge, hit, weapon, weapon_attack
        self.assertEqual(self.entry(dat, 2)[:3], (3, 0, 2))
        self.assertEqual(self.entry_data(dat, 2), b"\x09\x2d")
        self.assertEqual(self.entry(dat, 3)[:3], (3, 0, 3))
        self.assertEqual(self.entry_data(dat, 3), struct.pack("<3h", -5, 6, 7))
        self.assertEqual(self.entry(dat, 5)[2], 3)
        self.assertEqual(self.entry_data(dat, 5), bytes([1, 0, 0, 2, 2, 2, 0, 0, 3, 2, 0, 1]))
        size = 2 + 2 + 1 + 4 + 2 + 1 + 1 + 3
        e = self.entry(dat, 4)
        self.assertEqual((e[0], e[1], e[2], e[4], e[5]), (3, 0, 2, 2 * size, 2 * size))
        self.assertEqual(self.entry_data(dat, 4),
                         struct.pack("<HHbiHBBHB", 1200, 350, -2, -70000, 5, 2, 0, 0, 2)
                         + struct.pack("<HHbiHBBHB", 0, 0, 127, 1, 0, 0, 0xFF, 2, 1))
        comp = self.entry_data(dat, 1)
        self.assertEqual(self.entry(dat, 1)[:3], (1, 4, 2))
        self.assertEqual(comp[:2], b"\x00\x02")
        self.assertEqual(self.records(comp, 2), [b"MP5\x00\x90l", b"Fist\x00\x01\x20"])

    def test_header(self):
        self.config(charmap=None)
        self.weapons()
        self.build()
        h = self.header()
        self.assertIn("#include <stdint.h>\n", h)
        for line in ("DF_T_WEAPON_TEXT 0", "DF_R_CARTRIDGE 1", "DF_R_HIT 2", "DF_R_WEAPON 3",
                     "DF_R_WEAPON_ATTACK 4", "DF_ENTRY_COUNT 5",
                     "DF_COUNT_WEAPON 2", "DF_SIZE_WEAPON 16", "DF_F_WEAPON_PRICE 0",
                     "DF_F_WEAPON_FENCE 2", "DF_F_WEAPON_INIT 4", "DF_F_WEAPON_BIG 5",
                     "DF_F_WEAPON_FLAGS 9", "DF_F_WEAPON_SKILL 11", "DF_F_WEAPON_AMMO 12",
                     "DF_F_WEAPON_ATTACKS_FIRST 13", "DF_F_WEAPON_ATTACKS_COUNT 15",
                     "DF_FLAG_WEAPON_FLAGS_SUSPICIOUS 0x0001", "DF_FLAG_WEAPON_FLAGS_X_RAY 0x0004",
                     "DF_ENUM_WEAPON_SKILL_SMG 2", "DF_S_WEAPON_NAME 0", "DF_S_WEAPON_SHORT 1",
                     "DF_ID_WEAPON_WEAPON_MP5 0", "DF_ID_WEAPON_FIST 1", "DF_ID_CARTRIDGE_C45 1"):
            self.assertIn("#define " + line + "\n", h)
        self.assertIn("typedef struct {\n    uint16_t price;\n    uint16_t fence;\n    int8_t init;\n"
                      "    int32_t big;\n    uint16_t flags;\n    uint8_t skill;\n    uint8_t ammo;\n"
                      "    uint16_t attacks_first;\n    uint8_t attacks_count;\n} df_weapon_t;\n", h)
        self.assertIn("    int16_t dmg;\n} df_hit_t;\n", h)
        self.assertNotIn("DF_S_WEAPON_TEXT", h)

    def test_ref_u16(self):
        self.config(charmap=None)
        self.table("many", [{"name": "v", "type": "u8"}],
                   [{"v": 0, "id": "N%d" % k} for k in range(256)])
        self.table("user", [{"name": "m", "type": "ref", "table": "many", "null": True}],
                   [{"m": "N255"}, {"m": None}])
        dat = self.build()
        self.assertEqual(self.entry_data(dat, 1), struct.pack("<2H", 255, 0xFFFF))
        self.assertIn("    uint16_t m;\n} df_user_t;", self.header())

    def test_two_parents_share_a_child(self):
        self.config(charmap=None)
        self.table("kid", [{"name": "v", "type": "u8"}], [], child=True)
        self.table("a", [{"name": "k", "type": "child", "table": "kid"}], [{"k": [{"v": 1}]}])
        self.table("b", [{"name": "k", "type": "child", "table": "kid"}], [{"k": [{"v": 2}, {"v": 3}]}])
        dat = self.build()
        self.assertEqual(self.entry_data(dat, 0), struct.pack("<HB", 0, 1))
        self.assertEqual(self.entry_data(dat, 1), struct.pack("<HB", 1, 2))
        self.assertEqual(self.entry_data(dat, 2), b"\x01\x02\x03")

    def test_packed_resident(self):
        self.config(charmap=None)
        self.table("p", [{"name": "v", "type": "u16"}], [{"v": k} for k in range(50)],
                   resident=True, pack=True)
        dat = self.build()
        raw = b"".join(struct.pack("<H", k) for k in range(50))
        self.assertEqual(self.packer_calls, [1])
        self.assertEqual(self.entry(dat, 0)[:3], (3, 1, 50))
        self.assertEqual(self.entry(dat, 0)[5], 100)
        self.assertEqual(self.entry_data(dat, 0), b"\x64\x00" + zx7_literals(raw))
        path = os.path.join(self.root, "build", "t.dat")
        rc, out, _ = self.run_tool("dump", path, "0")
        self.assertEqual(rc, 0)
        self.assertIn("record table, 50 records of 2 bytes, zx7", out)
        self.assertIn("49: 31 00", out)

    def test_packed_over_stage(self):
        self.config(charmap=None)
        self.table("p", [{"name": "v", "type": "u32"}], [{"v": 0}] * 2000, resident=True, pack=True)
        self.fails("a packed entry is at most 8192")

    def test_pack_needs_resident(self):
        self.config(charmap=None)
        self.table("p", [{"name": "v", "type": "u8"}], [{"v": 0}], pack=True)
        self.fails('only a table with "resident": true may set "pack"')

    def test_record_errors(self):
        self.config(charmap=None)
        self.table("c", [{"name": "v", "type": "u8"}], [{"id": "A", "v": 1}, {"id": "A", "v": 2}])
        self.table("r", [{"name": "u", "type": "u8"}, {"name": "s", "type": "i8"},
                         {"name": "f", "type": "flags8", "bits": ["a"]},
                         {"name": "e", "type": "enum", "values": ["x"]},
                         {"name": "c", "type": "ref", "table": "c"}],
                   [{"u": 256, "s": -129, "f": ["b"], "e": "y", "c": "B"},
                    {"u": 1.5, "s": 0, "f": [], "e": "x", "c": None, "extra": 1},
                    {"s": 0, "f": [], "e": "x", "c": "A"}])
        self.table("e", [{"name": "v", "type": "u8"}], [])
        errs = self.fails("tables/c.json: record 1: duplicate id 'A'")
        for text in ("tables/r.json: record 0: u: 256 does not fit in u8",
                     "record 0: s: -129 does not fit in i8",
                     "record 0: f: unknown bit 'b'",
                     "record 0: e: 'y' is not one of x",
                     "record 0: c: no record with id 'B' in table c",
                     "record 1: u: 1.5 is not a whole number",
                     "record 1: c: null, but the field has no \"null\": true",
                     "record 1: unknown field 'extra'",
                     "record 2: missing field 'u'",
                     "tables/e.json: record table e has no records"):
            self.assertIn(text, errs)

    def test_link_errors(self):
        self.config(charmap=None)
        self.table("p", [{"name": "k", "type": "child", "table": "q"},
                         {"name": "r", "type": "ref", "table": "nope"}], [{"k": [], "r": None}])
        self.table("q", [{"name": "v", "type": "u8"}], [{"v": 1}])
        errs = self.fails("field k: table q is not a child table")
        self.assertIn("field r: no record table 'nope'", errs)
        self.table("q", [{"name": "v", "type": "u8"}], [{"v": 1}], child=True)
        self.fails("a child table has an empty records list")

    def test_child_errors(self):
        self.config(charmap=None)
        self.table("kid", [{"name": "v", "type": "u8"}], [], child=True)
        self.table("p", [{"name": "k", "type": "child", "table": "kid"}], [{"k": [{"v": 1}] * 256}])
        self.fails("256 children do not fit in k_count, a u8")
        self.table("p", [{"name": "k", "type": "child", "table": "kid"}], [{"k": []}])
        self.fails("record table kid has no records")

    def test_text_errors(self):
        self.config(charmap=None, max_record=5)
        self.table("t", [{"name": "v", "type": "u8"}], [{"v": 1, "name": "toolong"}, {"v": 1, "name": "\u2603"}],
                   text=["name"])
        errs = self.fails("record is 7 bytes; max_record in df.json is 5")
        self.assertIn("record 1: character", errs)

    def test_schema_errors(self):
        self.config(charmap=None)
        self.table("s", [{"name": "1x", "type": "u8"}, {"name": "a", "type": "u64"},
                         {"name": "b", "type": "flags8", "bits": list("abcdefghi")},
                         {"name": "c", "type": "u8", "bits": ["x"]}], [{}], colour=1)
        errs = self.fails("tables/s.json: unknown key 'colour'")
        for text in ("field 1x: a field name is a C name", "field a: unknown type 'u64'",
                     "field b: 9 bits do not fit in flags8", "field c: unknown key 'bits' for type u8"):
            self.assertIn(text, errs)

    def test_name_clash(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table w.text\nx\n")
        self.table("w", [{"name": "v", "type": "u8"}], [{"v": 1, "n": "a"}], text=["n"])
        self.fails("tables/w.json: the companion text table w.text has the name of a text table")
        self.write("text/a.txt", "@table w num=v:u8\n1 | x\n")
        self.fails("two names make the macro DF_F_W_V")

    def test_dump_raw(self):
        self.config(charmap=None)
        self.table("r", [{"name": "v", "type": "u16"}], [{"v": 0x1234}, {"v": 5}])
        self.build()
        rc, out, _ = self.run_tool("dump", os.path.join(self.root, "build", "t.dat"), "0")
        self.assertIn("record table, 2 records of 2 bytes, raw", out)
        self.assertIn("0: 34 12\n1: 05 00\n", out)


class ConfigTest(Base):
    def test_unknown_key(self):
        self.config(charmap=None, colour="red")
        self.fails("df.json: unknown key 'colour'")

    def test_bad_values(self):
        self.write("df.json", json.dumps({"charset": "ascii", "chunk": 0, "max_record": True}))
        errs = self.fails('"charset" must be')
        self.assertIn('"chunk" must be a whole number', errs)
        self.assertIn('"max_record" must be a whole number', errs)
        self.assertIn('"dat" must be a path', errs)

    def test_missing(self):
        self.fails("df.json: not found")


class BlobTest(Base):
    def test_zx7(self):
        self.config(charmap=None)
        raw = bytes(range(40))
        self.write("p.zx7", zx7_literals(raw), "wb")
        self.write("blobs.txt", "p | p.zx7 | sprites | zx7 | 40\n")
        dat = self.build()
        self.assertEqual(self.entry(dat, 0)[:3], (2, 1, 5))
        self.assertEqual(self.entry(dat, 0)[5], 40)
        self.assertEqual(sp_df.zx7_unpack(self.entry_data(dat, 0)), raw)

    def test_zx7_wrong_size(self):
        self.config(charmap=None)
        self.write("p.zx7", zx7_literals(bytes(40)), "wb")
        self.write("blobs.txt", "p | p.zx7 | other | zx7 | 41\n")
        self.fails("unpacks to 40 bytes, not the 41 given")

    def test_zx7_damaged(self):
        self.config(charmap=None)
        self.write("p.zx7", zx7_literals(bytes(40))[:-2], "wb")
        self.write("blobs.txt", "p | p.zx7 | other | zx7 | 40\n")
        self.fails("is not valid zx7 data")

    def test_pack(self):
        self.config(charmap=None)
        raw = bytes(range(100))
        self.write("p.bin", raw, "wb")
        self.write("q.bin", b"abc", "wb")
        self.write("blobs.txt", "p | p.bin | layer2 | pack\nq | q.bin | palette | pack\n")
        dat = self.build()
        self.assertEqual(self.packer_calls, [2])
        self.assertEqual(self.entry(dat, 0)[:3], (2, 1, 1))
        self.assertEqual(self.entry(dat, 0)[5], 100)
        self.assertEqual(self.entry_data(dat, 0), zx7_literals(raw))
        self.assertEqual(self.entry_data(dat, 1), zx7_literals(b"abc"))

    def test_check_packs(self):
        self.config(charmap=None)
        self.write("p.bin", bytes(100), "wb")
        self.write("blobs.txt", "p | p.bin | other | pack\n")
        rc, _, errs = self.run_tool("check", self.dir)
        self.assertEqual(rc, 0, errs)
        self.assertEqual(self.packer_calls, [1])
        self.assertFalse(os.path.exists(os.path.join(self.root, "build")))

    def test_pack_bad_result(self):
        self.config(charmap=None)
        sp_df.pack_zx7 = lambda datas, workdir: [zx7_literals(b"other") for _ in datas]
        self.write("p.bin", b"abc", "wb")
        self.write("blobs.txt", "p | p.bin | other | pack\n")
        self.fails("blobs.txt:1: the packed p.bin does not unpack to the file")

    def test_packed_over_stage(self):
        self.config(charmap=None)
        self.write("p.bin", bytes(8000), "wb")  # literals only: about 9,000 bytes packed
        self.write("blobs.txt", "p | p.bin | other | pack\n")
        self.fails("a packed entry is at most 8192")
        self.fails("a packed entry is at most 8192", "check")
        self.write("p.zx7", zx7_literals(bytes(8000)), "wb")
        self.write("blobs.txt", "p | p.zx7 | other | zx7 | 8000\n")
        self.fails("a packed entry is at most 8192", "check")

    def test_entry_over_65535(self):
        self.config(charmap=None)
        self.write("p.bin", bytes(65536), "wb")
        self.write("blobs.txt", "p | p.bin | other\nq | p.bin | other | pack\n")
        errs = self.fails("blobs.txt:1: p.bin is 65536 bytes stored")
        self.assertIn("blobs.txt:2: p.bin is 65536 bytes unpacked", errs)

    def test_blob_line_errors(self):
        self.config(charmap=None)
        self.write("p.bin", b"x", "wb")
        self.write("blobs.txt", "p | p.bin | nope\nq | missing.bin | other\nr | p.bin | other | lz4\n"
                                "s | p.bin | other | zx7\n")
        errs = self.fails("unknown type 'nope'")
        self.assertIn("file not found: missing.bin", errs)
        self.assertIn("unknown packing 'lz4'", errs)
        self.assertIn("need the unpacked size", errs)


class ZX7Test(unittest.TestCase):
    def test_match(self):
        # "abcabcabc": 3 literals, then a match of 6 at offset 3, then the end marker.
        # bits: 0 0 (literals b, c), 1, gamma(5) = 0 0 1 0 1, offset byte 2, then 1 + 16 zeros.
        bits = [0, 0, 1, 0, 0, 1, 0, 1, 1] + [0] * 16
        flags = []
        for i in range(0, len(bits), 8):
            chunk = bits[i:i + 8] + [0] * (8 - len(bits[i:i + 8]))
            flags.append(int("".join(map(str, chunk)), 2))
        data = bytes([ord("a"), flags[0], ord("b"), ord("c"), 2, flags[1], flags[2], flags[3]])
        self.assertEqual(sp_df.zx7_unpack(data), b"abcabcabc")


class DumpTest(Base):
    def test_dump(self):
        self.config(charmap=None)
        self.write("text/a.txt", "@table t num=n:u8\n7 | Café {1} {{}}\n")
        self.write("p.bin", bytes(range(20)), "wb")
        self.write("blobs.txt", "p | p.bin | tiles\n")
        self.build()
        path = os.path.join(self.root, "build", "t.dat")
        rc, out, _ = self.run_tool("dump", path)
        self.assertEqual(rc, 0)
        lines = out.splitlines()
        self.assertTrue(lines[0].startswith("SPDF version 1, 2 entries"))
        self.assertEqual(lines[2].split()[:3], ["0", "text", "0x04"])
        self.assertEqual(lines[3].split(), ["1", "blob", "0x00", "3", str(self.entry(self.dat(), 1)[3]), "20", "20"])
        rc, out, _ = self.run_tool("dump", path, "0")
        self.assertIn("0: 07 | Café {1} {{}}", out)
        rc, out, _ = self.run_tool("dump", path, "1")
        self.assertIn("blob, type 3 (tiles), raw, 20 bytes stored", out)
        self.assertIn("0000: 00 01 02", out)
        rc, _, errs = self.run_tool("dump", path, "2")
        self.assertEqual(rc, 1)
        self.assertIn("no entry 2", errs)

    def test_usage(self):
        rc, _, _ = self.run_tool("dump")
        self.assertEqual(rc, 2)


if __name__ == "__main__":
    unittest.main()
