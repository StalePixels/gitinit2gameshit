"""Tests for sp_gfx.py. Run "python3 -m unittest" in the tools folder.

Every image is built here, with an encoder that does not use sp_gfx.py, and
every output is checked byte by byte against the layouts in docs/gfx.md.
"""

import contextlib
import io
import os
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp_gfx  # noqa: E402

# ---------------------------------------------------------------------------
# Independent PNG and BMP encoders
# ---------------------------------------------------------------------------

CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
ADAM7 = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))


def _chunk(t, body):
    return struct.pack(">I", len(body)) + t + body + struct.pack(">I", zlib.crc32(t + body) & 0xFFFFFFFF)


def _pack_row(samples, depth):
    if depth == 8:
        return bytes(samples)
    if depth == 16:
        return b"".join(struct.pack(">H", s) for s in samples)
    out = bytearray()
    per = 8 // depth
    for i in range(0, len(samples), per):
        b = 0
        for k, s in enumerate(samples[i:i + per]):
            b |= s << (8 - depth * (k + 1))
        out.append(b)
    return bytes(out)


def _paeth(a, b, c):
    p = a + b - c
    pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def _filter(ft, row, prev, bpp):
    out = bytearray()
    for i, v in enumerate(row):
        a = row[i - bpp] if i >= bpp else 0
        b = prev[i]
        c = prev[i - bpp] if i >= bpp else 0
        pred = (0, a, b, (a + b) >> 1, _paeth(a, b, c))[ft]
        out.append((v - pred) & 0xFF)
    return bytes(out)


def make_png(width, height, ctype, depth, sample, plte=None, trns=None, interlace=False, filters=(0,)):
    """`sample(x, y)` gives the tuple of raw samples of one pixel."""
    ch = CHANNELS[ctype]
    bpp = max(1, ch * depth // 8)
    raw = bytearray()
    passes = ADAM7 if interlace else ((0, 0, 1, 1),)
    n = 0
    for x0, y0, dx, dy in passes:
        xs = list(range(x0, width, dx))
        ys = list(range(y0, height, dy))
        if not xs or not ys:
            continue
        prev = None
        for y in ys:
            row = _pack_row([s for x in xs for s in sample(x, y)], depth)
            if prev is None:
                prev = bytes(len(row))
            ft = filters[n % len(filters)]
            n += 1
            raw.append(ft)
            raw += _filter(ft, row, prev, bpp)
            prev = row
    out = b"\x89PNG\r\n\x1a\n"
    out += _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, depth, ctype, 0, 0, 1 if interlace else 0))
    if plte is not None:
        out += _chunk(b"PLTE", b"".join(bytes(c[:3]) for c in plte))
    if trns is not None:
        out += _chunk(b"tRNS", trns)
    out += _chunk(b"IDAT", zlib.compress(bytes(raw)))
    return out + _chunk(b"IEND", b"")


def indexed_png(width, height, index, palette):
    """An 8-bit palette PNG. `index(x, y)` gives the pixel index."""
    pal = list(palette) + [(0, 0, 0)] * (256 - len(palette))
    return make_png(width, height, 3, 8, lambda x, y: (index(x, y),), plte=pal[:max(len(palette), 1 + max(
        index(x, y) for y in range(height) for x in range(width)))])


def rgba_png(width, height, colour):
    """An 8-bit RGBA PNG. `colour(x, y)` gives (r, g, b, a)."""
    return make_png(width, height, 6, 8, colour)


def make_bmp(width, height, bpp, palette, index, top_down=False):
    rowsize = (bpp * width + 31) // 32 * 4
    rows = []
    for y in range(height):
        bits = _pack_row([index(x, y) for x in range(width)], bpp)
        rows.append(bits + bytes(rowsize - len(bits)))
    if not top_down:
        rows.reverse()
    pal = b"".join(bytes((b, g, r, 0)) for r, g, b in palette)
    pixoff = 14 + 40 + len(pal)
    header = struct.pack("<2sIHHI", b"BM", pixoff + rowsize * height, 0, 0, pixoff)
    info = struct.pack("<IiiHHIIiiII", 40, width, -height if top_down else height, 1, bpp, 0,
                       rowsize * height, 2835, 2835, len(palette), 0)
    return header + info + pal + b"".join(rows)


# The hardware view of a tile, written out from the tilemap rule (screen pixel
# (x, y) of a cell): fx = 7-x when X mirror differs from rotate; fy = 7-y when
# Y mirror; rotate off shows source (column fx, row fy), rotate on (column fy, row fx).
def hw_view(tile, xm, ym, rot):
    out = []
    for y in range(8):
        for x in range(8):
            fx = 7 - x if xm != rot else x
            fy = 7 - y if ym else y
            col, row = (fy, fx) if rot else (fx, fy)
            out.append(tile[row * 8 + col])
    return out


# The .tmx flip rule: the diagonal flag swaps x and y first, then the horizontal flag, then the vertical.
def tmx_view(tile, h, v, d):
    t = [tile[c * 8 + r] for r in range(8) for c in range(8)] if d else list(tile)
    if h:
        t = [t[r * 8 + 7 - c] for r in range(8) for c in range(8)]
    if v:
        t = [t[(7 - r) * 8 + c] for r in range(8) for c in range(8)]
    return t


# An 8x8 tile with no symmetry: all 8 hardware views differ.
TILE_T = [(r * 3 + c * 5 + r * c) % 16 for r in range(8) for c in range(8)]
TILE_T[0] = 15

PAL4 = [(0, 0, 0), (255, 0, 0), (0, 255, 0), (0, 0, 255)]
GREY_PAL = [(i, i, i) for i in range(256)]


class Base(unittest.TestCase):
    def setUp(self):
        self._tmp = tempfile.TemporaryDirectory()
        self.dir = self._tmp.name

    def tearDown(self):
        self._tmp.cleanup()

    def path(self, name):
        return os.path.join(self.dir, name)

    def put(self, name, data):
        p = self.path(name)
        with open(p, "wb") as f:
            f.write(data)
        return p

    def get(self, name):
        with open(self.path(name), "rb") as f:
            return f.read()

    def run_cmd(self, *argv):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = sp_gfx.main(list(argv))
        return code, out.getvalue(), err.getvalue()

    def ok(self, *argv):
        code, out, err = self.run_cmd(*argv)
        self.assertEqual(code, 0, "command failed: %s\n%s%s" % (argv, out, err))
        return out

    def fails(self, *argv, code=1):
        got, out, err = self.run_cmd(*argv)
        self.assertEqual(got, code, "expected exit %d: %s\n%s%s" % (code, argv, out, err))
        self.assertNotIn("Traceback", out + err)
        self.assertIn("error:", err)
        return err


# ---------------------------------------------------------------------------

class ColourTests(Base):
    def test_levels(self):
        self.assertEqual(sp_gfx.LEVELS, tuple(round(i * 255 / 7) for i in range(8)))

    def test_rounding_methods(self):
        self.assertEqual(sp_gfx.rgb_to_333((164, 237, 128), "nearest"), (4, 6, 4))
        self.assertEqual(sp_gfx.rgb_to_333((164, 237, 128), "round"), (5, 7, 4))
        self.assertEqual(sp_gfx.rgb_to_333((35, 37, 255), "floor"), (0, 1, 7))
        self.assertEqual(sp_gfx.rgb_to_333((1, 36, 0), "ceil"), (1, 1, 0))

    def test_entry_bytes(self):
        cases = [((0, 0, 255), "round", b"\x03\x01"), ((0, 0, 255), "nearest", b"\x03\x01"),
                 ((164, 164, 164), "round", b"\xb6\x01"), ((164, 164, 164), "nearest", b"\x92\x00"),
                 ((255, 255, 255), "round", b"\xff\x01"), ((128, 0, 0), "round", b"\x80\x00")]
        for rgb, method, want in cases:
            self.assertEqual(sp_gfx.entry_bytes(sp_gfx.rgb_to_333(rgb, method)), want, (rgb, method))
        self.assertEqual(sp_gfx.entry_bytes((7, 7, 7), priority=True), b"\xff\x81")

    def test_std_index(self):
        self.assertEqual(sp_gfx.std_index((164, 164, 164)), 0x92)
        self.assertEqual(sp_gfx.std_index((255, 0, 255)), 0xE3)
        for i in range(256):
            self.assertEqual(sp_gfx.std_index(sp_gfx.c333_to_rgb(sp_gfx.std_colour(i))), i)


class PngTests(Base):
    def check(self, data, want_pixels, indexed=None):
        pic = sp_gfx.read_png(data, "t.png")
        if indexed is not None:
            self.assertTrue(pic.indexed)
            self.assertEqual(pic.pixels, indexed)
        self.assertEqual(pic.rgba(), want_pixels)
        return pic

    def test_palette_depths(self):
        for depth in (1, 2, 4, 8):
            n = 1 << depth
            pal = [(i * 7 % 256, i * 13 % 256, i * 29 % 256) for i in range(n)]
            w, h = 13, 5
            idx = [(x * 3 + y) % n for y in range(h) for x in range(w)]
            data = make_png(w, h, 3, depth, lambda x, y: (idx[y * w + x],), plte=pal)
            self.check(data, [pal[i] + (255,) for i in idx], idx)

    def test_grey_depths(self):
        for depth in (1, 2, 4, 8, 16):
            top = (1 << depth) - 1
            w, h = 11, 3
            vals = [(x * 4099 + y * 77) % (top + 1) for y in range(h) for x in range(w)]
            data = make_png(w, h, 0, depth, lambda x, y: (vals[y * w + x],))
            if depth == 16:
                want = [((v * 255 + 32767) // 65535,) * 3 + (255,) for v in vals]
            else:
                want = [(v * 255 // top,) * 3 + (255,) for v in vals]
            self.check(data, want)

    def test_truecolour_types(self):
        w, h = 7, 4
        for ctype, depth in ((2, 8), (2, 16), (4, 8), (4, 16), (6, 8), (6, 16)):
            top = (1 << depth) - 1
            ch = CHANNELS[ctype]

            def s(x, y):
                return tuple((x * 1237 + y * 4567 + k * 911) % (top + 1) for k in range(ch))

            def to8(v):
                return v if depth == 8 else (v * 255 + 32767) // 65535
            want = []
            for y in range(h):
                for x in range(w):
                    v = [to8(c) for c in s(x, y)]
                    if ctype == 2:
                        want.append((v[0], v[1], v[2], 255))
                    elif ctype == 4:
                        want.append((v[0], v[0], v[0], v[1]))
                    else:
                        want.append(tuple(v))
            self.check(make_png(w, h, ctype, depth, s), want)

    def test_every_filter(self):
        w, h = 9, 10
        pal = [(i, 255 - i, i // 2) for i in range(256)]
        for depth, ctype in ((8, 2), (1, 3), (8, 3), (16, 6)):
            ch = CHANNELS[ctype]
            top = (1 << depth) - 1

            def s(x, y):
                return tuple((x * 31 + y * 17 + k * 101 + x * y) % (top + 1) for k in range(ch))
            plain = sp_gfx.read_png(make_png(w, h, ctype, depth, s, plte=pal if ctype == 3 else None), "a")
            filt = sp_gfx.read_png(make_png(w, h, ctype, depth, s, plte=pal if ctype == 3 else None,
                                            filters=(0, 1, 2, 3, 4)), "b")
            self.assertEqual(plain.pixels, filt.pixels, (depth, ctype))

    def test_adam7(self):
        pal = [(i, i, 255 - i) for i in range(16)]
        for w, h in ((1, 1), (3, 5), (11, 9), (17, 13)):
            for ctype, depth in ((3, 4), (6, 16), (0, 1), (2, 8)):
                ch = CHANNELS[ctype]
                top = (1 << depth) - 1 if ctype != 3 else 15

                def s(x, y):
                    return tuple((x * 5 + y * 3 + k * 7 + x * y) % (top + 1) for k in range(ch))
                kw = {"plte": pal} if ctype == 3 else {}
                a = sp_gfx.read_png(make_png(w, h, ctype, depth, s, **kw), "a")
                b = sp_gfx.read_png(make_png(w, h, ctype, depth, s, interlace=True, filters=(1, 4, 2, 3, 0), **kw),
                                    "b")
                self.assertEqual(a.pixels, b.pixels, (w, h, ctype, depth))
                self.assertIn("interlaced", b.kind)

    def test_trns(self):
        pal = [(1, 2, 3), (4, 5, 6), (7, 8, 9)]
        pic = sp_gfx.read_png(make_png(3, 1, 3, 8, lambda x, y: (x,), plte=pal, trns=b"\x00\x80"), "t")
        self.assertEqual(pic.palette, [(1, 2, 3, 0), (4, 5, 6, 128), (7, 8, 9, 255)])
        pic = sp_gfx.read_png(make_png(2, 1, 0, 8, lambda x, y: (x * 9,), trns=b"\x00\x09"), "t")
        self.assertEqual([p[3] for p in pic.pixels], [255, 0])
        pic = sp_gfx.read_png(make_png(2, 1, 2, 8, lambda x, y: (x, 2, 3), trns=b"\x00\x01\x00\x02\x00\x03"), "t")
        self.assertEqual([p[3] for p in pic.pixels], [255, 0])

    def test_damaged(self):
        data = bytearray(make_png(2, 2, 3, 8, lambda x, y: (0,), plte=[(0, 0, 0)]))
        data[20] ^= 1
        with self.assertRaises(sp_gfx.GfxError) as e:
            sp_gfx.read_png(bytes(data), "bad.png")
        self.assertIn("CRC", str(e.exception))
        with self.assertRaises(sp_gfx.GfxError):
            sp_gfx.read_png(b"\x89PNG\r\n\x1a\n", "short.png")


class BmpTests(Base):
    def test_variants(self):
        pal16 = [(i * 16, 255 - i * 16, i) for i in range(16)]
        pal256 = [(i, i // 2, 255 - i) for i in range(256)]
        pal2 = [(0, 0, 0), (255, 255, 255)]
        for bpp, w, pal in ((8, 5, pal256), (8, 4, pal256), (4, 5, pal16), (4, 9, pal16), (4, 3, pal16),
                            (1, 11, pal2), (1, 33, pal2)):
            for top_down in (False, True):
                h = 3
                n = len(pal)
                idx = [(x * 7 + y * 3) % n for y in range(h) for x in range(w)]
                data = make_bmp(w, h, bpp, pal, lambda x, y: idx[y * w + x], top_down)
                pic = sp_gfx.read_bmp(data, "t.bmp")
                self.assertEqual((pic.width, pic.height), (w, h))
                self.assertEqual(pic.pixels, idx, (bpp, w, top_down))
                self.assertEqual(pic.palette[:n], [c + (255,) for c in pal])

    def test_refused(self):
        data = bytearray(make_bmp(4, 2, 8, GREY_PAL, lambda x, y: x))
        data[28] = 24
        with self.assertRaises(sp_gfx.GfxError) as e:
            sp_gfx.read_bmp(bytes(data), "t.bmp")
        self.assertIn("24 bits", str(e.exception))
        data[28] = 8
        data[30] = 1
        with self.assertRaises(sp_gfx.GfxError) as e:
            sp_gfx.read_bmp(bytes(data), "t.bmp")
        self.assertIn("compressed", str(e.exception))


class Layer2Tests(Base):
    def test_256x192(self):
        def pix(x, y):
            return (x * 7 + y * 3) & 255
        img = self.put("a.png", indexed_png(256, 192, pix, GREY_PAL))
        self.ok("layer2", img, "--mode", "256x192")
        data = self.get("a.nxi")
        self.assertEqual(len(data), 49152)
        for y in range(192):
            for x in range(256):
                self.assertEqual(data[y * 256 + x], pix(x, y))
        pal = self.get("a.nxp")
        self.assertEqual(len(pal), 512)
        self.assertEqual(pal[2 * 200:2 * 200 + 2], sp_gfx.entry_bytes(sp_gfx.rgb_to_333((200, 200, 200))))

    def test_320x256(self):
        def pix(x, y):
            return (x * 5 + y * 11) & 255
        img = self.put("b.png", indexed_png(320, 256, pix, GREY_PAL))
        self.ok("layer2", img, "--mode", "320x256")
        data = self.get("b.nxi")
        self.assertEqual(len(data), 81920)
        for x in range(320):
            for y in range(256):
                self.assertEqual(data[x * 256 + y], pix(x, y))

    def test_640x256(self):
        def pix(x, y):
            return (x * 3 + y) & 15
        img = self.put("c.png", indexed_png(640, 256, pix, GREY_PAL[:16]))
        self.ok("layer2", img, "--mode", "640x256")
        data = self.get("c.nxi")
        self.assertEqual(len(data), 81920)
        for x in range(640):
            for y in range(256):
                b = data[(x // 2) * 256 + y]
                self.assertEqual(b >> 4 if x % 2 == 0 else b & 15, pix(x, y))
        self.assertEqual(len(self.get("c.nxp")), 32)

    def test_palette_placement(self):
        img = self.put("d.png", indexed_png(256, 192, lambda x, y: x & 3, PAL4))
        self.ok("layer2", img, "--mode", "256x192")
        sep_img, sep_pal = self.get("d.nxi"), self.get("d.nxp")
        self.ok("layer2", img, "--mode", "256x192", "--palette", "embed", "--out", self.path("e.nxi"))
        self.assertEqual(self.get("e.nxi"), sep_pal + sep_img)
        self.ok("layer2", img, "--mode", "256x192", "--palette", "embed", "--format", "sl2")
        self.assertEqual(self.get("d.sl2"), sep_img + sep_pal)
        self.ok("layer2", img, "--mode", "256x192", "--palette", "none", "--out", self.path("f.nxi"))
        self.assertFalse(os.path.exists(self.path("f.nxp")))
        self.assertEqual(sep_pal[:8], b"\x00\x00\xe0\x00\x1c\x00\x03\x01")

    def test_priority(self):
        img = self.put("p.png", indexed_png(256, 192, lambda x, y: x & 7, PAL4 * 2))
        self.ok("layer2", img, "--mode", "256x192", "--priority-indexes", "1,3-4")
        pal = self.get("p.nxp")
        self.assertEqual([i for i in range(256) if pal[2 * i + 1] & 0x80], [1, 3, 4])
        self.assertEqual(pal[3], 0x80)
        self.assertEqual(pal[7], 0x81)

    def test_split(self):
        img = self.put("s.png", indexed_png(320, 256, lambda x, y: (x + y) & 255, GREY_PAL))
        self.ok("layer2", img, "--mode", "320x256", "--palette", "none")
        whole = self.get("s.nxi")
        self.ok("layer2", img, "--mode", "320x256", "--split", "--out", self.path("t.nxi"))
        parts = [self.get("t_%d.nxi" % k) for k in range(5)]
        self.assertTrue(all(len(p) == 16384 for p in parts))
        self.assertEqual(b"".join(parts), whole)
        self.assertFalse(os.path.exists(self.path("t_5.nxi")))

    def test_errors(self):
        img = self.put("w.png", indexed_png(255, 192, lambda x, y: 0, PAL4))
        self.assertIn("needs exactly 256x192", self.fails("layer2", img, "--mode", "256x192"))
        img = self.put("h.png", indexed_png(640, 256, lambda x, y: 16 if (x, y) == (5, 6) else 0, GREY_PAL))
        self.assertIn("pixel (5, 6) uses index 16", self.fails("layer2", img, "--mode", "640x256"))
        self.fails("layer2", img, code=2)


class SpriteTests(Base):
    def test_8bit(self):
        def pix(x, y):
            return (x * 5 + y * 11) & 255
        img = self.put("s.png", indexed_png(32, 32, pix, GREY_PAL))
        self.ok("sprites", img)
        data = self.get("s.spr")
        self.assertEqual(len(data), 4 * 256)
        for k in range(4):
            cx, cy = k % 2, k // 2
            for r in range(16):
                for c in range(16):
                    self.assertEqual(data[k * 256 + r * 16 + c], pix(cx * 16 + c, cy * 16 + r))
        self.assertEqual(len(self.get("s.nxp")), 512)

    def test_4bit(self):
        img = self.put("f.png", indexed_png(16, 16, lambda x, y: x if y == 0 else (y + x) & 15, GREY_PAL[:16]))
        self.ok("sprites", img, "--bits", "4")
        data = self.get("f.spr")
        self.assertEqual(len(data), 128)
        self.assertEqual(data[:8], bytes.fromhex("0123456789abcdef"))
        self.assertEqual(data[8], (((1 + 0) & 15) << 4) | ((1 + 1) & 15))
        self.assertEqual(len(self.get("f.nxp")), 32)

    def test_4bit_8x8_cells(self):
        def pix(x, y):
            return (x // 8) + 2 * (y // 8) + (4 if (x + y) % 2 else 0)
        img = self.put("c.png", indexed_png(16, 16, pix, GREY_PAL[:16]))
        self.ok("sprites", img, "--bits", "4", "--cell", "8x8")
        data = self.get("c.spr")
        self.assertEqual(len(data), 128)
        for k in range(4):
            cx, cy = k % 2, k // 2
            for r in range(8):
                for b in range(4):
                    want = (pix(cx * 8 + 2 * b, cy * 8 + r) << 4) | pix(cx * 8 + 2 * b + 1, cy * 8 + r)
                    self.assertEqual(data[k * 32 + r * 4 + b], want)

    def test_skip_empty_and_embed(self):
        img = self.put("e.png", indexed_png(48, 16, lambda x, y: 0xE3 if 16 <= x < 32 else x & 15, GREY_PAL))
        out = self.ok("sprites", img, "--skip-empty", "--palette", "embed")
        data = self.get("e.spr")
        self.assertEqual(len(data), 512 + 2 * 256)
        self.assertEqual(data[512 + 256:512 + 257], bytes([32 & 15]))
        self.assertIn("(1, 0)", out)
        self.fails("sprites", img, "--bits", "4", "--skip-empty")

    def test_remap_transparent(self):
        pal = [(10, 20, 30)] + [(255, 255, 255)] * 2
        img = self.put("r.png", indexed_png(16, 16, lambda x, y: 0 if x < 8 else 1, pal))
        self.ok("sprites", img, "--remap-transparent", "0=227")
        data = self.get("r.spr")
        self.assertEqual(data[:16], bytes([227] * 8 + [1] * 8))
        pal_bytes = self.get("r.nxp")
        self.assertEqual(pal_bytes[2 * 227:2 * 227 + 2], sp_gfx.entry_bytes(sp_gfx.rgb_to_333((10, 20, 30))))

    def test_errors(self):
        img = self.put("x.png", indexed_png(16, 16, lambda x, y: 20 if x == 3 else 0, GREY_PAL))
        self.assertIn("index 20", self.fails("sprites", img, "--bits", "4"))
        self.assertIn("0 to 15", self.fails("sprites", img, "--bits", "4", "--transparent-index", "0xE3"))
        img = self.put("y.png", indexed_png(24, 16, lambda x, y: 0, PAL4))
        self.assertIn("not a whole number", self.fails("sprites", img))


class TileTests(Base):
    def tile_image(self, name, tiles, palette=GREY_PAL[:16]):
        w = 8 * len(tiles)
        return self.put(name, indexed_png(w, 8, lambda x, y: tiles[x // 8][y * 8 + x % 8], palette))

    def test_4bit_layout(self):
        row = [1, 4, 7, 3, 6, 2, 5, 1]
        img = self.tile_image("t.png", [row * 8])
        self.ok("tiles", img)
        self.assertEqual(self.get("t.nxt")[:4], bytes.fromhex("14736251"))
        self.assertEqual(len(self.get("t.nxt")), 32)
        self.assertEqual(self.get("t.nxm"), b"\x00\x00")
        self.assertEqual(len(self.get("t.nxp")), 32)

    def test_definition_bytes(self):
        img = self.tile_image("d.png", [TILE_T])
        self.ok("tiles", img)
        nxt = self.get("d.nxt")
        for r in range(8):
            for b in range(4):
                self.assertEqual(nxt[r * 4 + b], (TILE_T[r * 8 + 2 * b] << 4) | TILE_T[r * 8 + 2 * b + 1])

    def test_flag_table(self):
        views = [hw_view(TILE_T, xm, ym, rot) for rot in (0, 1) for ym in (0, 1) for xm in (0, 1)]
        self.assertEqual(len(set(tuple(v) for v in views)), 8)
        cells = [TILE_T, hw_view(TILE_T, 1, 0, 0), hw_view(TILE_T, 0, 1, 0), hw_view(TILE_T, 0, 0, 1), TILE_T]
        img = self.tile_image("f.png", cells)
        self.ok("tiles", img, "--dedupe", "rotate")
        self.assertEqual(self.get("f.nxm"), bytes.fromhex("0000" "0008" "0004" "0002" "0000"))
        self.assertEqual(len(self.get("f.nxt")), 32)
        self.ok("tiles", img, "--dedupe", "mirror")
        self.assertEqual(self.get("f.nxm"), bytes.fromhex("0000" "0008" "0004" "0100" "0000"))
        self.assertEqual(len(self.get("f.nxt")), 64)
        self.ok("tiles", img, "--dedupe", "repeat")
        self.assertEqual(self.get("f.nxm"), bytes.fromhex("0000" "0100" "0200" "0300" "0000"))
        self.ok("tiles", img)
        self.assertEqual(self.get("f.nxm"), bytes.fromhex("0000" "0100" "0200" "0300" "0400"))

    def test_all_eight_views(self):
        combos = [(xm, ym, rot) for rot in (0, 1) for ym in (0, 1) for xm in (0, 1)]
        img = self.tile_image("v.png", [TILE_T] + [hw_view(TILE_T, *c) for c in combos])
        self.ok("tiles", img, "--dedupe", "rotate")
        m = self.get("v.nxm")
        for k, (xm, ym, rot) in enumerate(combos):
            self.assertEqual(m[2 * (k + 1)], 0)
            self.assertEqual(m[2 * (k + 1) + 1], (8 if xm else 0) | (4 if ym else 0) | (2 if rot else 0))

    def test_palette_offset_entry(self):
        tiles = [[k] * 64 for k in range(5)] + [TILE_T, hw_view(TILE_T, 1, 0, 0)]
        img = self.tile_image("o.png", tiles)
        self.ok("tiles", img, "--dedupe", "mirror", "--pal-offset", "3")
        m = self.get("o.nxm")
        self.assertEqual(m[10:14], bytes.fromhex("0530" "0538"))

    def test_tile_offset_and_bit8(self):
        img = self.tile_image("n.png", [[k % 16] * 64 for k in range(3)])
        self.ok("tiles", img, "--tile-offset", "10")
        self.assertEqual(self.get("n.nxm"), bytes.fromhex("0a00" "0b00" "0c00"))
        self.ok("tiles", img, "--tile-offset", "255")
        self.assertEqual(self.get("n.nxm"), bytes.fromhex("ff00" "0001" "0101"))
        self.ok("tiles", img, "--map-entry", "1", "--tile-offset", "7")
        self.assertEqual(self.get("n.nxm"), bytes.fromhex("070809"))
        self.fails("tiles", img, "--map-entry", "1", "--tile-offset", "254")

    def test_pal_from_index(self):
        a = [0x30 + (i % 16) for i in range(64)]
        b = [0x50 + (i % 16) for i in range(64)]
        img = self.tile_image("p.png", [a, b], GREY_PAL)
        self.ok("tiles", img, "--pal-from-index", "--dedupe", "repeat")
        self.assertEqual(self.get("p.nxm"), bytes.fromhex("0030" "0050"))
        self.assertEqual(self.get("p.nxt"), bytes.fromhex("0123456789abcdef") * 4)
        self.assertEqual(len(self.get("p.nxp")), 512)
        mixed = list(a)
        mixed[9] = 0x41
        img = self.tile_image("q.png", [mixed], GREY_PAL)
        self.assertIn("mixes palette offsets 3, 4", self.fails("tiles", img, "--pal-from-index"))

    def test_text_mode(self):
        diag = [1 if r == c else 0 for r in range(8) for c in range(8)]
        img = self.tile_image("x.png", [diag, diag])
        self.ok("tiles", img, "--bits", "1", "--dedupe", "repeat", "--pal-offset", "5")
        self.assertEqual(self.get("x.nxt"), bytes.fromhex("8040201008040201"))
        self.assertEqual(self.get("x.nxm"), bytes.fromhex("000a" "000a"))
        self.ok("tiles", img, "--text-mode", "--pal-from-index", "--out", self.path("y"))
        self.assertEqual(self.get("y.nxm"), bytes.fromhex("0000" "0100"))
        seven = [7 if v else 6 for v in diag]
        img = self.tile_image("z.png", [seven])
        self.ok("tiles", img, "--text-mode", "--pal-from-index")
        self.assertEqual(self.get("z.nxt"), bytes.fromhex("8040201008040201"))
        self.assertEqual(self.get("z.nxm"), bytes.fromhex("0006"))
        self.fails("tiles", img, "--text-mode", "--dedupe", "mirror")

    def test_refusals(self):
        img = self.tile_image("r.png", [TILE_T])
        self.assertIn("2-byte", self.fails("tiles", img, "--map-entry", "1", "--dedupe", "mirror"))
        self.assertIn("NextReg 0x6C", self.fails("tiles", img, "--map-entry", "1", "--pal-offset", "2"))
        img = self.tile_image("s.png", [[17] * 64], GREY_PAL)
        self.assertIn("index 17", self.fails("tiles", img))


class TilemapTests(Base):
    def tmx(self, name, w, h, cells, encoding="csv"):
        text = ('<?xml version="1.0" encoding="UTF-8"?>\n<map version="1.10" orientation="orthogonal" '
                'width="%d" height="%d" tilewidth="8" tileheight="8">\n'
                ' <tileset firstgid="1" source="t.tsx"/>\n'
                ' <layer id="1" name="L" width="%d" height="%d">\n  <data encoding="%s">\n%s\n</data>\n'
                ' </layer>\n</map>\n' % (w, h, w, h, encoding, ",\n".join(str(c) for c in cells)))
        return self.put(name, text.encode())

    def test_flags_match_hardware(self):
        H, V, D = 0x80000000, 0x40000000, 0x20000000
        combos = [0, H, V, H | V, D, D | H, D | V, D | H | V]
        path = self.tmx("m.tmx", 8, 1, [3 | f for f in combos])
        self.ok("tilemap", path)
        m = self.get("m.nxm")
        self.assertEqual(len(m), 16)
        for k, f in enumerate(combos):
            self.assertEqual(m[2 * k], 2)
            attr = m[2 * k + 1]
            want = tmx_view(TILE_T, bool(f & H), bool(f & V), bool(f & D))
            got = hw_view(TILE_T, bool(attr & 8), bool(attr & 4), bool(attr & 2))
            self.assertEqual(got, want, hex(f))
        self.assertEqual(m[1::2], bytes([0x00, 0x08, 0x04, 0x0C, 0x0A, 0x02, 0x0E, 0x06]))

    def test_blank_and_sizes(self):
        path = self.tmx("b.tmx", 2, 2, [0, 1, 300, 2])
        self.ok("tilemap", path, "--blank", "7")
        self.assertEqual(self.get("b.nxm"), bytes.fromhex("0700" "0000" "2b01" "0100"))
        path = self.tmx("c.tmx", 3, 1, [1, 2, 0])
        self.ok("tilemap", path, "--map-entry", "1", "--out", self.path("c.bin"))
        self.assertEqual(self.get("c.bin"), b"\x00\x01\x00")

    def test_errors(self):
        path = self.tmx("e.tmx", 2, 1, [1, 0x80000002])
        self.assertIn("column 1, row 0", self.fails("tilemap", path, "--map-entry", "1"))
        path = self.tmx("f.tmx", 1, 1, ["eJxjYGAAAAAEAAE="], encoding="base64")
        self.assertIn("CSV", self.fails("tilemap", path))
        path = self.put("g.tmx", b"<map><layer")
        self.assertIn("XML", self.fails("tilemap", path))


class ScrTests(Base):
    def test_offset_rule(self):
        self.assertEqual(sp_gfx.scr_offset(0, 0), 0)
        self.assertEqual(sp_gfx.scr_offset(0, 1), 256)
        self.assertEqual(sp_gfx.scr_offset(0, 8), 32)
        self.assertEqual(sp_gfx.scr_offset(0, 64), 2048)
        self.assertEqual(sp_gfx.scr_offset(8, 0), 1)
        self.assertEqual(sp_gfx.scr_offset(255, 191), 6143)
        # The whole map is a permutation of the 6144 bytes, eight pixels per byte.
        seen = {sp_gfx.scr_offset(x, y) for y in range(192) for x in range(0, 256, 8)}
        self.assertEqual(seen, set(range(6144)))

    def test_single_pixels(self):
        pal = [(0, 0, 0), (205, 205, 205)]
        points = [(0, 0), (9, 1), (100, 70), (255, 191), (17, 130)]
        img = self.put("p.png", indexed_png(256, 192, lambda x, y: 1 if (x, y) in points else 0, pal))
        self.ok("scr", img)
        data = self.get("p.scr")
        self.assertEqual(len(data), 6912)
        for x, y in points:
            y_line = ((y & 7) << 8) | ((y & 0x38) << 2) | ((y & 0xC0) << 5)
            self.assertEqual(data[y_line + x // 8], 0x80 >> (x & 7), (x, y))
            self.assertEqual(data[6144 + (y // 8) * 32 + x // 8], 0x07)
        self.assertEqual(sum(bin(b).count("1") for b in data[:6144]), len(points))

    def test_cell_rules(self):
        # cell 0: normal white first, then bright red; cell 1: blue only; cell 2: three colours
        def colour(x, y):
            cx = x // 8
            if y >= 8:
                return (0, 0, 0)
            if cx == 0:
                return (255, 0, 0) if x == 3 else (215, 215, 215)
            if cx == 1:
                return (0, 0, 205)
            return (0, 0, 0)
        img = self.put("c.png", rgba_png(256, 192, lambda x, y: colour(x, y) + (255,)))
        out = self.ok("scr", img)
        data = self.get("c.scr")
        self.assertEqual(data[6144], 0x7A)                     # paper white, ink red, bright: not swapped
        self.assertEqual(data[0], 0x80 >> 3)                   # red pixel set (ink)
        self.assertEqual(data[6145], 0x01)                     # paper black, ink blue, all set
        self.assertEqual(data[1], 0xFF)
        self.assertIn("mix bright and normal", out)
        self.ok("scr", img, "--attrs", "no", "--out", self.path("n.scr"))
        self.assertEqual(self.get("n.scr"), data[:6144])

    def test_swap_on_attribute_fields(self):
        # (first colour, second colour, attribute, swapped). The first colour fills the cell
        # except pixel (3, 0), which has the second colour.
        W, BW, R, BR, B = (215, 215, 215), (255, 255, 255), (215, 0, 0), (255, 0, 0), (0, 0, 215)
        cases = [(W, R, 0x17, True), (W, BR, 0x7A, False), (BR, W, 0x7A, True), (BW, B, 0x4F, True)]
        for first, second, attr, swapped in cases:
            img = self.put("w.png", rgba_png(256, 192, lambda x, y: (second if (x, y) == (3, 0) else
                                                                     first if x < 8 and y < 8 else
                                                                     (0, 0, 0)) + (255,)))
            self.ok("scr", img)
            data = self.get("w.scr")
            self.assertEqual(data[6144], attr, (first, second))
            row0 = 0xFF ^ (0x80 >> 3) if swapped else 0x80 >> 3
            self.assertEqual(data[0], row0, (first, second))
            for y in range(1, 8):
                self.assertEqual(data[y * 256], 0xFF if swapped else 0x00, (first, second, y))

    def test_reuse_uses_stored_pair(self):
        # previous cell: blue (left half, first) and green or bright green; then a blue-only cell
        for green, prev_attr, prev_byte, attr, byte in (((0, 215, 0), 0x21, 0xF0, 0x01, 0xFF),
                                                        ((0, 255, 0), 0x4C, 0x0F, 0x4C, 0x00)):
            def colour(x, y):
                if x < 8:
                    return (0, 0, 215) if x < 4 else green
                return (0, 0, 215) if x < 16 else (0, 0, 0)
            img = self.put("u.png", rgba_png(256, 192, lambda x, y: colour(x, y) + (255,)))
            self.ok("scr", img)
            data = self.get("u.scr")
            self.assertEqual((data[6144], data[6145]), (prev_attr, attr), green)
            for y in range(8):
                self.assertEqual((data[y * 256], data[y * 256 + 1]), (prev_byte, byte), (green, y))

    def test_single_colour_reuses_previous_pair(self):
        def colour(x, y):
            if x < 8:
                return (0, 205, 0) if x == 0 else (0, 0, 205)   # blue paper first, green ink
            if x < 16:
                return (0, 0, 205)                              # blue only
            return (0, 0, 0)
        img = self.put("r.png", rgba_png(256, 192, lambda x, y: colour(x, y) + (255,)))
        self.ok("scr", img)
        data = self.get("r.scr")
        self.assertEqual(data[6144], (1 << 3) | 4)
        # blue only: reuses ink green; paper field 0x08 > ink field 0x04, so the pair swaps
        self.assertEqual(data[6145], (4 << 3) | 1)
        self.assertEqual(data[1], 0xFF)

    def test_families_and_errors(self):
        for rgb, want in (((205, 0, 0), (2, False)), ((215, 215, 215), (7, False)),
                          ((255, 255, 0), (6, True)), ((200, 10, 190), (3, False))):
            n, bright, _ = sp_gfx.ula_colour(rgb)
            self.assertEqual((n, bright), want, rgb)
        img = self.put("t.png", rgba_png(256, 192, lambda x, y: ((205, 0, 0, 255) if x == 9 and y == 2 else
                                                                 (0, 205, 0, 255) if x == 10 else
                                                                 (0, 0, 0, 255))))
        self.assertIn("column 1, row 0", self.fails("scr", img))
        img = self.put("s.png", rgba_png(8, 8, lambda x, y: (0, 0, 0, 255)))
        self.assertIn("256x192", self.fails("scr", img))


class FontTests(Base):
    def test_font(self):
        img = self.put("f.png", indexed_png(16, 8, lambda x, y: 1 if (x % 8) == y or (x >= 8 and y == 0) else 0,
                                            PAL4))
        self.ok("font", img)
        self.assertEqual(self.get("f.fnt"), bytes.fromhex("8040201008040201" "ff40201008040201"))

    def test_threshold(self):
        img = self.put("g.png", rgba_png(8, 8, lambda x, y: (100, 100, 100, 255) if x == 0 else
                                         (200, 200, 200, 255) if x == 1 else (255, 255, 255, 0)))
        self.ok("font", img)
        self.assertEqual(self.get("g.fnt"), bytes([0x40] * 8))
        self.ok("font", img, "--threshold", "90")
        self.assertEqual(self.get("g.fnt"), bytes([0xC0] * 8))


class PaletteTests(Base):
    def test_formats(self):
        img = self.put("a.png", indexed_png(4, 1, lambda x, y: x, PAL4))
        self.ok("palette", img)
        self.assertEqual(self.get("a.nxp"), bytes.fromhex("0000" "e000" "1c00" "0301") + bytes(504))
        self.ok("palette", img, "--format", "rgb332")
        self.assertEqual(self.get("a.rgb332"), bytes.fromhex("00e01c03") + bytes(252))
        self.ok("palette", img, "--format", "act")
        self.assertEqual(self.get("a.act"), bytes.fromhex("000000" "ff0000" "00ff00" "0000ff") + bytes(756))
        self.ok("palette", img, "--bits", "4", "--out", self.path("b.nxp"))
        self.assertEqual(self.get("b.nxp"), bytes.fromhex("0000" "e000" "1c00" "0301") + bytes(24))
        self.ok("palette", img, "--priority-indexes", "2", "--out", self.path("c.nxp"))
        self.assertEqual(self.get("c.nxp")[4:6], b"\x1c\x80")

    def test_std(self):
        out = self.path("std.nxp")
        self.ok("palette", "--std", "--out", out)
        data = self.get("std.nxp")
        self.assertEqual(len(data), 512)
        self.assertEqual(data[2:4], b"\x01\x01")
        self.assertEqual(data[8:10], b"\x04\x00")
        for i in range(256):
            self.assertEqual(data[2 * i], i)
            self.assertEqual(data[2 * i + 1], 1 if i & 3 else 0)
        img = self.put("g.png", indexed_png(256, 192, lambda x, y: x & 1, [(164, 164, 164), (255, 0, 255)]))
        self.ok("layer2", img, "--mode", "256x192", "--std", "--palette", "none")
        self.assertEqual(self.get("g.nxi")[:4], bytes([0x92, 0xE3, 0x92, 0xE3]))
        self.fails("palette", "--std", "--bits", "4", "--out", out)

    def test_min(self):
        pal = [(255, 255, 255), (0, 0, 0), (255, 0, 0), (0, 0, 0), (9, 9, 9)]
        img = self.put("m.png", indexed_png(4, 1, lambda x, y: (0, 1, 2, 3)[x], pal))
        out = self.ok("palette", img, "--min", "--bits", "4")
        self.assertIn("3 different colours", out)
        self.assertEqual(self.get("m.nxp"), bytes.fromhex("0000" "e000" "ff01") + bytes(26))
        img16 = self.put("n.png", indexed_png(16, 16, lambda x, y: (0, 1, 2, 3)[x % 4], pal))
        self.ok("sprites", img16, "--bits", "4", "--min")
        self.assertEqual(self.get("n.spr")[:2], bytes([0x20, 0x10]))


class ReduceTests(Base):
    def read_out(self, name):
        return sp_gfx.read_png(self.get(name), name)

    def test_few_colours_exact(self):
        cols = [(250, 0, 0), (0, 250, 0), (0, 0, 250), (164, 164, 164)]
        img = self.put("a.png", rgba_png(4, 4, lambda x, y: cols[(x + y) % 4] + (255,)))
        self.ok("reduce", img, "--colors", "16")
        pic = self.read_out("a_reduced.png")
        self.assertEqual(len(pic.palette), 4)
        for y in range(4):
            for x in range(4):
                c = pic.palette[pic.pixels[y * 4 + x]][:3]
                self.assertEqual(c, sp_gfx.c333_to_rgb(sp_gfx.rgb_to_333(cols[(x + y) % 4])))

    def test_median_cut_and_dither(self):
        def grad(x, y):
            return (x * 8, y * 8, (x * y) & 255, 255)
        img = self.put("g.png", rgba_png(32, 32, grad))
        for dither in ("none", "fs", "bayer4", "bayer8"):
            self.ok("reduce", img, "--colors", "16", "--dither", dither, "--out", self.path("g_%s.png" % dither))
            pic = self.read_out("g_%s.png" % dither)
            self.assertLessEqual(len(pic.palette), 16)
            self.assertTrue(all(p < len(pic.palette) for p in pic.pixels))
            for c in pic.palette:
                self.assertTrue(all(v in sp_gfx.LEVELS for v in c[:3]))
            self.ok("reduce", img, "--colors", "16", "--dither", dither, "--out", self.path("h.png"))
            self.assertEqual(self.get("h.png"), self.get("g_%s.png" % dither))

    def test_transparency(self):
        img = self.put("t.png", rgba_png(4, 1, lambda x, y: (255, 255, 255, 0) if x == 0 else (0, 0, 255, 255)))
        self.assertIn("--transparent-index", self.fails("reduce", img, "--colors", "16"))
        self.ok("reduce", img, "--colors", "16", "--transparent-index", "0")
        pic = self.read_out("t_reduced.png")
        self.assertEqual(pic.pixels, [0, 1, 1, 1])
        self.assertEqual(pic.palette[0], (255, 0, 255, 0))
        self.ok("reduce", img, "--out", self.path("u.png"))
        pic = self.read_out("u.png")
        self.assertEqual(pic.pixels[0], 0xE3)
        self.ok("sprites", self.put("v.png", rgba_png(16, 16, lambda x, y: (0, 0, 0, 0) if x else (255, 0, 0, 255))))
        self.assertEqual(self.get("v.spr")[:2], bytes([0, 0xE3]))

    def test_fixed_palettes(self):
        img = self.put("s.png", rgba_png(2, 1, lambda x, y: (164, 164, 164, 255) if x == 0 else (0, 0, 0, 255)))
        self.ok("reduce", img, "--std")
        self.assertEqual(self.read_out("s_reduced.png").pixels, [0x92, 0])
        nxp = self.put("p.nxp", bytes.fromhex("0000" "e000" "9200"))
        self.ok("reduce", img, "--palette-from", nxp, "--out", self.path("q.png"))
        self.assertEqual(self.read_out("q.png").pixels, [2, 0])
        textpal = self.put("p.pal", b"JASC-PAL\r\n0100\r\n2\r\n255 255 255\r\n146 146 146\r\n")
        self.ok("reduce", img, "--palette-from", textpal, "--out", self.path("r.png"))
        self.assertEqual(self.read_out("r.png").pixels, [1, 1])
        self.fails("reduce", img, "--std", "--colors", "8")


class ScaleTests(Base):
    def raw_rows(self, name):
        """IHDR fields and the unfiltered rows of a PNG written with filter 0."""
        data = self.get(name)
        w, h, depth, ctype = struct.unpack(">IIBB", data[16:26])
        idat = b""
        pos = 8
        while pos < len(data):
            n, t = struct.unpack(">I4s", data[pos:pos + 8])
            if t == b"IDAT":
                idat += data[pos + 8:pos + 8 + n]
            pos += 12 + n
        raw = zlib.decompress(idat)
        stride = w * (4 if ctype == 6 else 3)
        rows = [raw[y * (stride + 1):(y + 1) * (stride + 1)] for y in range(h)]
        self.assertTrue(all(r[0] == 0 for r in rows))
        return (w, h, depth, ctype), [r[1:] for r in rows]

    def test_rgb_from_palette(self):
        pal = [(1, 2, 3), (4, 5, 6), (7, 8, 9)]
        img = self.put("p.png", indexed_png(3, 2, lambda x, y: (x + y) % 3, pal))
        self.ok("scale", img, self.path("o.png"), "--x", "2", "--y", "3")
        head, rows = self.raw_rows("o.png")
        self.assertEqual(head, (6, 6, 8, 2))
        want = []
        for y in range(2):
            row = b"".join(bytes(pal[(x + y) % 3]) * 2 for x in range(3))
            want += [row] * 3
        self.assertEqual(rows, want)

    def test_rgba_and_y_only(self):
        cols = [(10, 20, 30, 255), (40, 50, 60, 0)]
        img = self.put("a.png", make_png(2, 2, 6, 16, lambda x, y: tuple(v * 257 for v in cols[(x + y) % 2])))
        self.ok("scale", img, self.path("b.png"), "--y", "2")
        head, rows = self.raw_rows("b.png")
        self.assertEqual(head, (2, 4, 8, 6))
        r0 = bytes(cols[0]) + bytes(cols[1])
        r1 = bytes(cols[1]) + bytes(cols[0])
        self.assertEqual(rows, [r0, r0, r1, r1])
        self.assertEqual(sp_gfx.read_png(self.get("b.png"), "b").pixels,
                         [cols[0], cols[1], cols[0], cols[1], cols[1], cols[0], cols[1], cols[0]])

    def test_errors(self):
        img = self.put("c.png", rgba_png(2, 2, lambda x, y: (0, 0, 0, 255)))
        self.assertIn("is the input file", self.fails("scale", img, img, "--y", "2"))
        self.fails("scale", img, self.path("d.png"), "--x", "0", code=2)


class InspectTests(Base):
    def test_inspect(self):
        img = self.put("i.png", indexed_png(256, 192, lambda x, y: x & 15, GREY_PAL[:16]))
        self.ok("layer2", img, "--mode", "256x192", "--palette", "embed")
        self.assertIn("Layer 2 256x192, with a 512-byte palette first", self.ok("inspect", self.path("i.nxi")))
        self.ok("sprites", img)
        self.assertIn("192 8-bit patterns", self.ok("inspect", self.path("i.spr")))
        self.assertIn("256 entries", self.ok("inspect", self.path("i.nxp")))
        self.assertIn("image 256x192", self.ok("inspect", img))
        self.ok("tiles", img, "--dedupe", "repeat")
        self.assertIn("4-bit tiles", self.ok("inspect", self.path("i.nxt")))
        self.ok("inspect", self.path("i.nxm"))
        self.fails("inspect", self.put("z.xyz", b"1"))


class CliTests(Base):
    def test_errors_are_messages(self):
        err = self.fails("layer2", self.path("missing.png"), "--mode", "256x192")
        self.assertIn("no such file", err)
        err = self.fails("sprites", self.put("n.png", b"hello"))
        self.assertIn("not a PNG or BMP", err)
        self.fails("layer2", "--bogus", code=2)
        self.fails("nonsense", code=2)

    def test_standalone(self):
        r = subprocess.run([sys.executable, os.path.join(TOOLS, "sp_gfx.py"), "--help"],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
        self.assertEqual(r.returncode, 0)
        self.assertIn("layer2", r.stdout)
        r = subprocess.run([sys.executable, os.path.join(TOOLS, "sp_gfx.py"), "scr", self.path("none.png")],
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE, universal_newlines=True)
        self.assertEqual(r.returncode, 1)
        self.assertTrue(r.stderr.startswith("sp_gfx.py: error:"))

    def test_bmp_input(self):
        pal = [(i, i, i) for i in range(16)]
        img = self.put("b.bmp", make_bmp(16, 16, 4, pal, lambda x, y: x))
        self.ok("sprites", img, "--bits", "4")
        self.assertEqual(self.get("b.spr")[:8], bytes.fromhex("0123456789abcdef"))


if __name__ == "__main__":
    unittest.main()
