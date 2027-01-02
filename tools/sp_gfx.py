#!/usr/bin/env python3
"""sp_gfx.py: converts images into ZX Spectrum Next data files.

It writes Layer 2 images, sprite patterns, tile definitions and tilemaps,
palettes, ULA screens, 1-bit fonts and block maps for iso3d, in the byte
layouts that the framework's functions load. Read docs/gfx.md for every command and layout.

Python 3.9 or later, standard library only. The PNG and BMP readers are here.

Use it as "sp.py gfx COMMAND ..." or run it on its own:
"python3 sp_gfx.py COMMAND ...". main(argv) returns the exit status.
"""

import argparse
import json
import math
import os
import re
import struct
import sys
import xml.etree.ElementTree as ET
import zlib


class GfxError(Exception):
    """An error with a message for the user. main() prints it, without a traceback."""


# ---------------------------------------------------------------------------
# Colour
# ---------------------------------------------------------------------------

# The 8-bit value of each 3-bit level: round(level * 255 / 7).
LEVELS = (0, 36, 73, 109, 146, 182, 219, 255)

# NextReg 0x41 widens a 2-bit blue to 3 bits: the low bit is the OR of the two bits.
STD_BLUE = (0, 3, 5, 7)

ROUND_METHODS = ("nearest", "round", "floor", "ceil")

# Layer 2 and sprite default transparency (NextReg 0x14 and 0x4B reset value).
DEFAULT_TRANSPARENT = 0xE3

# A colour whose 1st palette byte is 0xE3 (RRRGGGBB) is transparent in Layer 2
# while NextReg 0x14 holds its reset value.
MAGENTA_333 = (7, 0, 7)


def _to3(c, method):
    if method == "nearest":
        best = 0
        for i, level in enumerate(LEVELS):
            if abs(c - level) < abs(c - LEVELS[best]):
                best = i
        return best
    if method == "round":
        return (c * 14 + 255) // 510          # floor(c * 7 / 255 + 1/2)
    if method == "floor":
        return c * 7 // 255
    if method == "ceil":
        return (c * 7 + 254) // 255
    raise GfxError("unknown rounding method %r" % method)


TO3 = {m: tuple(_to3(c, m) for c in range(256)) for m in ROUND_METHODS}


def rgb_to_333(rgb, method="nearest"):
    """An 8-bit (r, g, b) as three 3-bit levels."""
    t = TO3[method]
    return (t[rgb[0]], t[rgb[1]], t[rgb[2]])


def c333_to_rgb(c):
    return (LEVELS[c[0]], LEVELS[c[1]], LEVELS[c[2]])


def entry_bytes(c, priority=False):
    """The two bytes of a 9-bit palette entry, in the order NextReg 0x44 takes them."""
    r, g, b = c
    return bytes((((r << 5) | (g << 2) | (b >> 1)) & 0xFF, (b & 1) | (0x80 if priority else 0)))


def rgb332_byte(c):
    r, g, b = c
    return ((r << 5) | (g << 2) | (b >> 1)) & 0xFF


def std_colour(i):
    """The colour of index i in the standard palette, as 3-bit levels."""
    return ((i >> 5) & 7, (i >> 2) & 7, STD_BLUE[i & 3])


STD_PALETTE = [std_colour(i) for i in range(256)]


def std_index(rgb, method="nearest"):
    """The standard palette index (RRRGGGBB) of an 8-bit colour."""
    t = TO3[method]
    r3, g3 = t[rgb[0]], t[rgb[1]]
    b = rgb[2]
    if method == "nearest":
        b2 = 0
        for k in range(4):
            if abs(b - LEVELS[STD_BLUE[k]]) < abs(b - LEVELS[STD_BLUE[b2]]):
                b2 = k
    else:
        b2 = t[b] >> 1
    return (r3 << 5) | (g3 << 2) | b2


def palette_bytes(palette, count, priority=()):
    """`count` 2-byte entries. Entries past the end of `palette` are black."""
    out = bytearray()
    for i in range(count):
        c = palette[i] if i < len(palette) else (0, 0, 0)
        out += entry_bytes(c, i in priority)
    return bytes(out)


# ---------------------------------------------------------------------------
# The picture model
# ---------------------------------------------------------------------------

class Picture:
    """A decoded image file.

    Indexed: `pixels` are palette indexes and `palette` is a list of 8-bit
    (r, g, b, a). True colour: `pixels` are 8-bit (r, g, b, a) and `palette`
    is None. Pixels are row by row from the top left.
    """

    def __init__(self, width, height, pixels, palette, kind):
        self.width = width
        self.height = height
        self.pixels = pixels
        self.palette = palette
        self.kind = kind            # a short description, for messages

    @property
    def indexed(self):
        return self.palette is not None

    def rgba(self):
        if not self.indexed:
            return self.pixels
        pal = self.palette
        return [pal[i] for i in self.pixels]


class Indexed:
    """The image as the commands use it: palette indexes and 3-bit colours."""

    def __init__(self, width, height, pixels, palette):
        self.width = width
        self.height = height
        self.pixels = pixels        # list of ints, 0-255
        self.palette = palette      # list of (r3, g3, b3), at most 256

    def used(self):
        return sorted(set(self.pixels))


# ---------------------------------------------------------------------------
# PNG
# ---------------------------------------------------------------------------

PNG_SIG = b"\x89PNG\r\n\x1a\n"
PNG_DEPTHS = {0: (1, 2, 4, 8, 16), 2: (8, 16), 3: (1, 2, 4, 8), 4: (8, 16), 6: (8, 16)}
PNG_CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}
PNG_TYPE_NAMES = {0: "greyscale", 2: "RGB", 3: "palette", 4: "greyscale with alpha", 6: "RGBA"}
# Adam7 passes: first column, first row, column step, row step.
ADAM7 = ((0, 0, 8, 8), (4, 0, 8, 8), (0, 4, 4, 8), (2, 0, 4, 4), (0, 2, 2, 4), (1, 0, 2, 2), (0, 1, 1, 2))


def _unfilter(ftype, line, prev, bpp, name):
    n = len(line)
    if ftype == 0:
        return
    if ftype == 1:
        for i in range(bpp, n):
            line[i] = (line[i] + line[i - bpp]) & 0xFF
    elif ftype == 2:
        for i in range(n):
            line[i] = (line[i] + prev[i]) & 0xFF
    elif ftype == 3:
        for i in range(n):
            left = line[i - bpp] if i >= bpp else 0
            line[i] = (line[i] + ((left + prev[i]) >> 1)) & 0xFF
    elif ftype == 4:
        for i in range(n):
            a = line[i - bpp] if i >= bpp else 0
            b = prev[i]
            c = prev[i - bpp] if i >= bpp else 0
            p = a + b - c
            pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
            if pa <= pb and pa <= pc:
                pred = a
            elif pb <= pc:
                pred = b
            else:
                pred = c
            line[i] = (line[i] + pred) & 0xFF
    else:
        raise GfxError("%s: PNG row filter %d is not valid; the file is damaged" % (name, ftype))


def _unpack(line, count, depth):
    """`count` samples of `depth` bits from a row of bytes, first sample in the high bits."""
    if depth == 8:
        return list(line[:count])
    if depth == 16:
        return [(line[2 * i] << 8) | line[2 * i + 1] for i in range(count)]
    per = 8 // depth
    mask = (1 << depth) - 1
    out = []
    for b in line:
        for s in range(per):
            out.append((b >> (8 - depth * (s + 1))) & mask)
    return out[:count]


def _to8(v, depth):
    if depth == 8:
        return v
    if depth == 16:
        return (v * 255 + 32767) // 65535
    return v * 255 // ((1 << depth) - 1)


def read_png(data, name):
    if data[:8] != PNG_SIG:
        raise GfxError("%s is not a PNG file" % name)
    pos = 8
    ihdr = plte = trns = None
    idat = []
    while True:
        if pos + 8 > len(data):
            raise GfxError("%s: the PNG file ends early (no IEND chunk)" % name)
        length, ctype = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        crc = data[pos + 8 + length:pos + 12 + length]
        if len(body) < length or len(crc) < 4:
            raise GfxError("%s: the PNG file ends early, inside chunk %s" % (name, ctype.decode("latin-1")))
        if zlib.crc32(ctype + body) & 0xFFFFFFFF != struct.unpack(">I", crc)[0]:
            raise GfxError("%s: PNG chunk %s is damaged (its CRC does not match)" % (name, ctype.decode("latin-1")))
        pos += 12 + length
        if ctype == b"IHDR":
            ihdr = body
        elif ctype == b"PLTE":
            plte = body
        elif ctype == b"tRNS":
            trns = body
        elif ctype == b"IDAT":
            idat.append(body)
        elif ctype == b"IEND":
            break
        elif not (ctype[0] & 0x20):
            raise GfxError("%s: the PNG file has a chunk %s that this reader does not know"
                           % (name, ctype.decode("latin-1")))
    if ihdr is None or len(ihdr) != 13:
        raise GfxError("%s: the PNG file has no valid IHDR chunk" % name)
    width, height, depth, ctype, comp, filt, interlace = struct.unpack(">IIBBBBB", ihdr)
    if ctype not in PNG_DEPTHS or depth not in PNG_DEPTHS[ctype]:
        raise GfxError("%s: PNG colour type %d with %d-bit depth is not a valid PNG form" % (name, ctype, depth))
    if comp != 0 or filt != 0 or interlace not in (0, 1):
        raise GfxError("%s: the PNG file uses an unknown compression, filter or interlace method" % name)
    if width == 0 or height == 0:
        raise GfxError("%s: the image has no pixels" % name)
    if not idat:
        raise GfxError("%s: the PNG file has no image data (IDAT)" % name)
    try:
        raw = zlib.decompress(b"".join(idat))
    except zlib.error as e:
        raise GfxError("%s: the PNG image data is damaged (%s)" % (name, e))

    channels = PNG_CHANNELS[ctype]
    bits = channels * depth
    bpp = max(1, bits // 8)
    samples = [None] * (width * height)
    off = 0
    passes = ADAM7 if interlace else ((0, 0, 1, 1),)
    for x0, y0, dx, dy in passes:
        pw = (width - x0 + dx - 1) // dx if width > x0 else 0
        ph = (height - y0 + dy - 1) // dy if height > y0 else 0
        if pw == 0 or ph == 0:
            continue
        stride = (pw * bits + 7) // 8
        prev = bytearray(stride)
        for r in range(ph):
            if off + 1 + stride > len(raw):
                raise GfxError("%s: the PNG image data is too short for a %dx%d image" % (name, width, height))
            ftype = raw[off]
            line = bytearray(raw[off + 1:off + 1 + stride])
            off += 1 + stride
            _unfilter(ftype, line, prev, bpp, name)
            vals = _unpack(line, pw * channels, depth)
            base = (y0 + r * dy) * width + x0
            for i in range(pw):
                samples[base + i * dx] = vals[i * channels:(i + 1) * channels]
            prev = line

    kind = "PNG, %s, %d-bit%s" % (PNG_TYPE_NAMES[ctype], depth, ", interlaced" if interlace else "")
    if ctype == 3:
        if plte is None or len(plte) % 3 or not plte:
            raise GfxError("%s: the palette PNG has no valid PLTE chunk" % name)
        n = len(plte) // 3
        alpha = list(trns or b"")[:n] + [255] * max(0, n - len(trns or b""))
        palette = [(plte[3 * i], plte[3 * i + 1], plte[3 * i + 2], alpha[i]) for i in range(n)]
        pixels = []
        for s in samples:
            if s[0] >= n:
                raise GfxError("%s: a pixel uses palette index %d, but the palette has %d colours" % (name, s[0], n))
            pixels.append(s[0])
        return Picture(width, height, pixels, palette, kind)

    key = None
    if trns is not None:
        if ctype == 0 and len(trns) >= 2:
            key = (struct.unpack(">H", trns[:2])[0],)
        elif ctype == 2 and len(trns) >= 6:
            key = struct.unpack(">HHH", trns[:6])
    pixels = []
    cache = {}
    for s in samples:
        t = tuple(s)
        p = cache.get(t)
        if p is None:
            if ctype == 0:
                v = _to8(s[0], depth)
                p = (v, v, v, 0 if key == t else 255)
            elif ctype == 2:
                p = (_to8(s[0], depth), _to8(s[1], depth), _to8(s[2], depth), 0 if key == t else 255)
            elif ctype == 4:
                v = _to8(s[0], depth)
                p = (v, v, v, _to8(s[1], depth))
            else:
                p = (_to8(s[0], depth), _to8(s[1], depth), _to8(s[2], depth), _to8(s[3], depth))
            cache[t] = p
        pixels.append(p)
    return Picture(width, height, pixels, None, kind)


def _chunk(ctype, body):
    return struct.pack(">I", len(body)) + ctype + body + struct.pack(">I", zlib.crc32(ctype + body) & 0xFFFFFFFF)


def write_png_indexed(width, height, pixels, palette_rgb, transparent=None):
    """An 8-bit palette PNG. `transparent` is an index given alpha 0 in tRNS."""
    out = PNG_SIG + _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 3, 0, 0, 0))
    plte = bytearray()
    for c in palette_rgb:
        plte += bytes(c[:3])
    out += _chunk(b"PLTE", bytes(plte))
    if transparent is not None:
        out += _chunk(b"tRNS", bytes([255] * transparent + [0]))
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        raw += bytes(pixels[y * width:(y + 1) * width])
    out += _chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    return out + _chunk(b"IEND", b"")


# ---------------------------------------------------------------------------
# BMP
# ---------------------------------------------------------------------------

def read_bmp(data, name):
    if data[:2] != b"BM" or len(data) < 54:
        raise GfxError("%s is not a BMP file" % name)
    pixoff, hsize = struct.unpack("<II", data[10:18])
    if hsize < 40:
        raise GfxError("%s: the BMP header is %d bytes; only BMP files with a header of 40 bytes or more "
                       "(BITMAPINFOHEADER) are read" % (name, hsize))
    width, height, planes, bpp, comp = struct.unpack("<iiHHI", data[18:34])
    clrused = struct.unpack("<I", data[46:50])[0]
    if comp != 0:
        raise GfxError("%s: the BMP file is compressed; only uncompressed BMP files are read" % name)
    if bpp not in (1, 4, 8):
        raise GfxError("%s: the BMP file has %d bits per pixel; only 1, 4 and 8-bit palette BMP files are read. "
                       "Save it as PNG, which is read in every form" % (name, bpp))
    if width <= 0 or height == 0:
        raise GfxError("%s: the BMP image has no pixels" % name)
    top_down = height < 0
    height = abs(height)
    ncol = clrused or (1 << bpp)
    if ncol > (1 << bpp):
        raise GfxError("%s: the BMP palette has %d colours, more than %d bits per pixel can use" % (name, ncol, bpp))
    paloff = 14 + hsize
    if paloff + 4 * ncol > len(data):
        raise GfxError("%s: the BMP file ends inside its palette" % name)
    palette = []
    for i in range(ncol):
        b, g, r = data[paloff + 4 * i:paloff + 4 * i + 3]
        palette.append((r, g, b, 255))
    rowsize = (bpp * width + 31) // 32 * 4
    if pixoff + rowsize * height > len(data):
        raise GfxError("%s: the BMP file ends inside its pixel data" % name)
    pixels = [0] * (width * height)
    for r in range(height):
        y = r if top_down else height - 1 - r
        start = pixoff + r * rowsize
        vals = _unpack(data[start:start + rowsize], width, bpp)
        for x, v in enumerate(vals):
            if v >= ncol:
                raise GfxError("%s: pixel (%d, %d) uses palette index %d, but the palette has %d colours"
                               % (name, x, y, v, ncol))
        pixels[y * width:(y + 1) * width] = vals
    kind = "BMP, palette, %d-bit, %s" % (bpp, "top-down" if top_down else "bottom-up")
    return Picture(width, height, pixels, palette, kind)


def read_image(path):
    data = _read(path)
    name = os.path.basename(path)
    if data[:8] == PNG_SIG:
        return read_png(data, name)
    if data[:2] == b"BM":
        return read_bmp(data, name)
    raise GfxError("%s is not a PNG or BMP file" % path)


def _read(path):
    try:
        with open(path, "rb") as f:
            return f.read()
    except FileNotFoundError:
        raise GfxError("%s: no such file" % path)
    except IsADirectoryError:
        raise GfxError("%s is a directory, not a file" % path)


# ---------------------------------------------------------------------------
# Palette files (input)
# ---------------------------------------------------------------------------

def read_palette_file(path):
    """A palette as 3-bit levels, from a .nxp, text .pal or .act file."""
    data = _read(path)
    name = os.path.basename(path)
    ext = os.path.splitext(path)[1].lower()
    if data.startswith(b"JASC-PAL"):
        lines = data.decode("latin-1").split()
        try:
            count = int(lines[2])
            vals = [int(v) for v in lines[3:3 + 3 * count]]
        except (IndexError, ValueError):
            raise GfxError("%s: not a valid text palette (.pal)" % name)
        if len(vals) < 3 * count or any(v < 0 or v > 255 for v in vals):
            raise GfxError("%s: not a valid text palette (.pal)" % name)
        if count > 256:
            raise GfxError("%s: the palette has %d colours; at most 256 can be used" % (name, count))
        return [rgb_to_333(vals[3 * i:3 * i + 3]) for i in range(count)]
    if ext == ".act":
        if len(data) not in (768, 772):
            raise GfxError("%s: a .act palette is 768 bytes (or 772); this file is %d bytes" % (name, len(data)))
        count = 256
        if len(data) == 772:
            count = struct.unpack(">H", data[768:770])[0] or 256
        return [rgb_to_333(data[3 * i:3 * i + 3]) for i in range(min(count, 256))]
    if ext == ".nxp":
        if len(data) == 0 or len(data) % 2 or len(data) > 512:
            raise GfxError("%s: a .nxp palette is 2 bytes per colour, 2 to 512 bytes; this file is %d bytes"
                           % (name, len(data)))
        pal = []
        for i in range(len(data) // 2):
            b0, b1 = data[2 * i], data[2 * i + 1]
            pal.append((b0 >> 5, (b0 >> 2) & 7, ((b0 & 3) << 1) | (b1 & 1)))
        return pal
    raise GfxError("%s: palette files are read as .nxp (Next 9-bit bytes), .pal (text) or .act" % name)


# ---------------------------------------------------------------------------
# Colour reduction
# ---------------------------------------------------------------------------

BAYER4 = ((0, 8, 2, 10), (12, 4, 14, 6), (3, 11, 1, 9), (15, 7, 13, 5))


def _bayer8():
    m = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for x in range(8):
            q = BAYER4[y % 4][x % 4]
            m[y][x] = 4 * q + (0, 2, 3, 1)[(y // 4) * 2 + (x // 4)]
    return m


BAYER8 = _bayer8()
LEVEL_STEP = 255.0 / 7


def _dist2(a, b):
    return (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 + (a[2] - b[2]) ** 2


def median_cut(counts, n, method):
    """At most `n` colours (3-bit levels) chosen from {(r, g, b): count}."""
    boxes = [sorted(counts.items())]
    while len(boxes) < n:
        best = None
        for i, box in enumerate(boxes):
            if len(box) < 2:
                continue
            for ch in range(3):
                vals = [c[ch] for c, _ in box]
                rng = max(vals) - min(vals)
                if best is None or rng > best[0]:
                    best = (rng, i, ch)
        if best is None or best[0] == 0:
            break
        _, i, ch = best
        box = sorted(boxes[i], key=lambda item: (item[0][ch], item[0]))
        total = sum(c for _, c in box)
        acc = 0
        cut = 1
        for k, (_, c) in enumerate(box):
            acc += c
            if acc * 2 >= total:
                cut = k + 1
                break
        cut = max(1, min(cut, len(box) - 1))
        boxes[i:i + 1] = [box[:cut], box[cut:]]
    result = set()
    for box in boxes:
        total = sum(c for _, c in box)
        avg = tuple(int(sum(col[ch] * c for col, c in box) / total + 0.5) for ch in range(3))
        result.add(rgb_to_333(avg, method))
    return sorted(result)


def reduce_picture(pic, colours=256, method="nearest", dither="none", alpha_threshold=127,
                   transparent=None, fixed=None):
    """Turn any picture into palette indexes.

    `fixed` is a palette (3-bit levels) to map onto; without it a palette of
    at most `colours` entries is chosen. Pixels with alpha at or below
    `alpha_threshold` get index `transparent`, which no other pixel uses.
    Returns (Indexed, list of messages).
    """
    width, height = pic.width, pic.height
    rgba = pic.rgba()
    clear = [p[3] <= alpha_threshold for p in rgba]
    has_clear = any(clear)
    notes = []
    if has_clear and transparent is None:
        raise GfxError("the image has transparent pixels (alpha %d or less). Give --transparent-index N, "
                       "the index that the program sets as transparent" % alpha_threshold)
    reserve = transparent if has_clear else None

    if fixed is not None:
        palette = list(fixed)
        if reserve is not None and reserve >= len(palette):
            palette += [(0, 0, 0)] * (reserve + 1 - len(palette))
        choices = [i for i in range(len(palette)) if i != reserve]
        if not choices:
            raise GfxError("the palette has no colour left for the opaque pixels")
    else:
        if not 1 <= colours <= 256:
            raise GfxError("--colors must be 1 to 256, not %d" % colours)
        if reserve is not None and reserve >= colours:
            raise GfxError("the transparent index %d is outside a palette of %d colours; give --transparent-index "
                           "below %d" % (reserve, colours, colours))
        room = colours - (1 if reserve is not None else 0)
        counts = {}
        for p, c in zip(rgba, clear):
            if not c:
                key = c333_to_rgb(rgb_to_333(p, method))
                counts[key] = counts.get(key, 0) + 1
        if room == 0 and counts:
            raise GfxError("--colors %d leaves no colour for the opaque pixels" % colours)
        if len(counts) <= room:
            chosen = sorted(set(rgb_to_333(c, method) for c in counts))
        else:
            chosen = median_cut(counts, room, method)
            notes.append("%d Next colours in the image; median cut chose %d" % (len(counts), len(chosen)))
        slots = [i for i in range(256) if i != reserve]
        size = len(chosen)
        if reserve is not None:
            size = max(size + 1, reserve + 1)
        palette = [(0, 0, 0)] * size
        for k, c in enumerate(chosen):
            palette[slots[k]] = c
        if reserve is not None:
            palette[reserve] = MAGENTA_333
        choices = [slots[k] for k in range(len(chosen))]

    targets = [(i, c333_to_rgb(palette[i])) for i in choices]
    cache = {}

    def nearest(rgb):
        i = cache.get(rgb)
        if i is None:
            best = None
            for idx, t in targets:
                d = _dist2(rgb, t)
                if best is None or d < best[0]:
                    best = (d, idx)
            i = best[1]
            cache[rgb] = i
        return i

    pixels = [0] * (width * height)
    if dither == "fs":
        err = [[0.0, 0.0, 0.0] for _ in range(width + 2)]
        for y in range(height):
            nxt = [[0.0, 0.0, 0.0] for _ in range(width + 2)]
            for x in range(width):
                k = y * width + x
                if clear[k]:
                    pixels[k] = reserve
                    continue
                p = rgba[k]
                e = err[x + 1]
                want = [min(255.0, max(0.0, p[ch] + e[ch])) for ch in range(3)]
                idx = nearest(tuple(int(v + 0.5) for v in want))
                pixels[k] = idx
                got = c333_to_rgb(palette[idx])
                for ch in range(3):
                    d = want[ch] - got[ch]
                    err[x + 2][ch] += d * 7 / 16
                    nxt[x][ch] += d * 3 / 16
                    nxt[x + 1][ch] += d * 5 / 16
                    nxt[x + 2][ch] += d * 1 / 16
            err = nxt
    elif dither in ("bayer4", "bayer8"):
        m = BAYER4 if dither == "bayer4" else BAYER8
        n = len(m)
        for y in range(height):
            for x in range(width):
                k = y * width + x
                if clear[k]:
                    pixels[k] = reserve
                    continue
                off = ((m[y % n][x % n] + 0.5) / (n * n) - 0.5) * LEVEL_STEP
                p = rgba[k]
                pixels[k] = nearest(tuple(min(255, max(0, int(p[ch] + off + 0.5))) for ch in range(3)))
    elif dither == "none":
        for k, p in enumerate(rgba):
            pixels[k] = reserve if clear[k] else nearest(c333_to_rgb(rgb_to_333(p, method)))
    else:
        raise GfxError("unknown dither %r" % dither)
    return Indexed(width, height, pixels, palette), notes


# ---------------------------------------------------------------------------
# Turning a file into the model
# ---------------------------------------------------------------------------

def parse_remap(text):
    try:
        a, b = text.split("=")
        a, b = int(a, 0), int(b, 0)
    except ValueError:
        raise GfxError("--remap-transparent wants N=M, two indexes, for example 0=227; not %r" % text)
    if not (0 <= a <= 255 and 0 <= b <= 255):
        raise GfxError("--remap-transparent: indexes are 0 to 255")
    return a, b


def minimise(ix, reserve):
    """Sort the used colours in RGB order, drop repeats, and renumber the pixels.

    The index `reserve`, when pixels use it, keeps its place and its colour.
    """
    used = ix.used()
    keep = reserve if reserve is not None and reserve in used else None
    colours = sorted(set(ix.palette[i] for i in used if i != keep))
    slots = [i for i in range(256) if i != keep]
    if len(colours) > len(slots):
        raise GfxError("the image has more than 256 colours")
    where = {c: slots[k] for k, c in enumerate(colours)}
    size = len(colours)
    if keep is not None:
        size = max(size + 1, keep + 1)
    palette = [(0, 0, 0)] * size
    for c, i in where.items():
        palette[i] = c
    if keep is not None:
        palette[keep] = ix.palette[keep]
    pixels = [i if i == keep else where[ix.palette[i]] for i in ix.pixels]
    return Indexed(ix.width, ix.height, pixels, palette), len(colours)


def load_indexed(path, args, bits, out, transparent=None, remap=None):
    """Read IMAGE and apply the colour options. `bits` is 8, 4 or 1."""
    pic = read_image(path)
    method = args.round
    if getattr(args, "std", False) and bits != 8:
        raise GfxError("--std is the 8-bit standard palette; it cannot be used with %d-bit data" % bits)
    if pic.indexed:
        if args.dither != "none":
            out.append("note: --dither is for true-colour images; %s is a palette image, so it is not used"
                       % os.path.basename(path))
        palette = [rgb_to_333(c, method) for c in pic.palette]
        ix = Indexed(pic.width, pic.height, list(pic.pixels), palette)
        if getattr(args, "std", False):
            ix.pixels = [std_index(pic.palette[i], method) for i in ix.pixels]
            ix.palette = list(STD_PALETTE)
            out.append("input: %s; colours mapped to standard palette indexes" % pic.kind)
        else:
            out.append("input: %s; pixel indexes kept as painted" % pic.kind)
    else:
        colours = 256 if bits == 8 else (16 if bits == 4 else 2)
        if transparent is None and bits == 8:
            transparent = DEFAULT_TRANSPARENT
        fixed = STD_PALETTE if getattr(args, "std", False) else None
        ix, notes = reduce_picture(pic, colours, method, args.dither, args.alpha_threshold, transparent, fixed)
        out.append("input: %s; reduced to palette indexes (%s, dither %s). The indexes are new: "
                   "use the palette written with them" % (pic.kind, "standard palette" if fixed else
                                                          "at most %d colours" % colours, args.dither))
        out.extend("note: " + n for n in notes)
    if remap is not None:
        a, b = remap
        if b >= len(ix.palette):
            ix.palette += [(0, 0, 0)] * (b + 1 - len(ix.palette))
        if a < len(ix.palette):
            ix.palette[b] = ix.palette[a]
        n = sum(1 for p in ix.pixels if p == a)
        ix.pixels = [b if p == a else p for p in ix.pixels]
        out.append("remapped %d pixels from index %d to index %d" % (n, a, b))
    if getattr(args, "min", False):
        ix, count = minimise(ix, transparent)
        out.append("--min: %d different colours, sorted and packed from index 0" % count)
    return ix


def add_colour_args(p, transparent=True):
    p.add_argument("--round", choices=ROUND_METHODS, default="nearest",
                   help="how an 8-bit colour channel becomes 3 bits (default nearest)")
    p.add_argument("--std", action="store_true",
                   help="use the standard palette: each pixel becomes its colour's RRRGGGBB index")
    p.add_argument("--min", action="store_true",
                   help="sort the used colours, drop repeats, and renumber the pixels from index 0 (not for reduce)")
    p.add_argument("--dither", choices=("none", "fs", "bayer4", "bayer8"), default="none",
                   help="dither when a true-colour image is reduced (default none)")
    p.add_argument("--alpha-threshold", type=_int_range(0, 255), default=127, metavar="N",
                   help="true-colour pixels with alpha N or less are transparent (default 127)")
    if transparent:
        p.add_argument("--transparent-index", type=_int_range(0, 255), metavar="N",
                       help="the index that the program sets as transparent")


# ---------------------------------------------------------------------------
# Small helpers
# ---------------------------------------------------------------------------

def _int_range(lo, hi):
    def conv(text):
        try:
            v = int(text, 0)
        except ValueError:
            raise argparse.ArgumentTypeError("%r is not a number" % text)
        if not lo <= v <= hi:
            raise argparse.ArgumentTypeError("%d is outside %d to %d" % (v, lo, hi))
        return v
    return conv


def _size(text):
    try:
        w, h = text.lower().split("x")
        w, h = int(w), int(h)
    except ValueError:
        raise argparse.ArgumentTypeError("%r is not a size; write WxH, for example 16x16" % text)
    if w < 1 or h < 1:
        raise argparse.ArgumentTypeError("%r: width and height must be 1 or more" % text)
    return w, h


def parse_index_list(text):
    out = set()
    for part in text.split(","):
        part = part.strip()
        if not part:
            continue
        try:
            if "-" in part[1:]:
                k = part.index("-", 1)
                a, b = int(part[:k], 0), int(part[k + 1:], 0)
                out.update(range(a, b + 1))
            else:
                out.add(int(part, 0))
        except ValueError:
            raise GfxError("--priority-indexes wants numbers and ranges, for example 1,2,16-31; not %r" % text)
    if any(not 0 <= i <= 255 for i in out):
        raise GfxError("--priority-indexes: indexes are 0 to 255")
    return out


def out_path(args, ext, suffix=""):
    if getattr(args, "out", None):
        return args.out
    stem = os.path.splitext(args.image)[0]
    return stem + suffix + ext


def beside(path, ext):
    return os.path.splitext(path)[0] + ext


def write_file(path, data, out, what):
    try:
        with open(path, "wb") as f:
            f.write(data)
    except OSError as e:
        raise GfxError("cannot write %s: %s" % (path, e.strerror or e))
    out.append("wrote %s: %s, %d bytes" % (path, what, len(data)))


def check_not_input(paths, inputs):
    real_in = {os.path.realpath(p) for p in inputs}
    for p in paths:
        if os.path.realpath(p) in real_in:
            raise GfxError("the output %s is the input file; give another --out" % p)


def check_4bit(ix, what):
    for k, p in enumerate(ix.pixels):
        if p > 15:
            raise GfxError("pixel (%d, %d) uses index %d. %s holds 4-bit pixels, indexes 0 to 15. "
                           "Repaint with indexes 0 to 15, or use --min to pack 16 or fewer colours"
                           % (k % ix.width, k // ix.width, p, what))


def warn_magenta(ix, out, layer):
    used = [i for i in ix.used() if i < len(ix.palette) and rgb332_byte(ix.palette[i]) == DEFAULT_TRANSPARENT]
    if used:
        out.append("note: palette index %s: colour byte 0xE3. %s does not show this colour while NextReg 0x14 "
                   "holds 0xE3 (its reset value)" % (", ".join(str(i) for i in used), layer))


# ---------------------------------------------------------------------------
# Commands
# ---------------------------------------------------------------------------

COMMANDS = []


def command(name, help, args):
    def wrap(fn):
        COMMANDS.append((name, help, args, fn))
        return fn
    return wrap


A = lambda *flags, **kw: (flags, kw)   # noqa: E731


@command("palette", "write a palette file from an image, or the standard palette", [
    A("image", nargs="?", metavar="IMAGE", help="PNG or BMP image (not needed with --std)"),
    A("--bits", type=int, choices=(8, 4), default=8, help="8: 256 entries (default); 4: 16 entries"),
    A("--format", choices=("nxp", "rgb332", "act"), default="nxp",
      help="nxp: 2 bytes per entry (default); rgb332: 1 byte per entry; act: 3 bytes per entry"),
    A("--priority-indexes", metavar="LIST", help="set the Layer 2 priority bit of these entries (nxp only)"),
    A("--out", metavar="FILE", help="output file"),
])
def cmd_palette(args, out):
    if args.format != "nxp" and args.priority_indexes:
        raise GfxError("--priority-indexes is for the nxp format only")
    priority = parse_index_list(args.priority_indexes) if args.priority_indexes else set()
    count = 256 if args.bits == 8 else 16
    if args.image is None:
        if not args.std:
            raise GfxError("give an IMAGE, or --std for the standard palette")
        if args.bits != 8:
            raise GfxError("--std is the 8-bit standard palette; it cannot be used with --bits 4")
        palette = STD_PALETTE
        if not args.out:
            raise GfxError("give --out FILE when there is no IMAGE")
    else:
        ix = load_indexed(args.image, args, args.bits, out, args.transparent_index)
        if args.bits == 4:
            check_4bit(ix, "A 4-bit palette")
        palette = ix.palette
    ext = {"nxp": ".nxp", "rgb332": ".rgb332", "act": ".act"}[args.format]
    path = out_path(args, ext)
    if args.image:
        check_not_input([path], [args.image])
    if args.format == "nxp":
        data = palette_bytes(palette, count, priority)
        what = "%d entries, 2 bytes each" % count
    elif args.format == "rgb332":
        data = bytes(rgb332_byte(palette[i]) if i < len(palette) else 0 for i in range(count))
        what = "%d entries, 1 byte each (RRRGGGBB)" % count
    else:
        data = bytearray()
        for i in range(256):
            data += bytes(c333_to_rgb(palette[i]) if i < min(len(palette), count) else (0, 0, 0))
        data = bytes(data)
        what = "256 entries, R G B"
    write_file(path, data, out, "palette, " + what)


L2_MODES = {"256x192": (256, 192, 8), "320x256": (320, 256, 8), "640x256": (640, 256, 4)}


def layer2_bytes(ix, mode):
    w, h, _ = L2_MODES[mode]
    p = ix.pixels
    if mode == "256x192":
        return bytes(p)
    if mode == "320x256":
        return bytes(p[y * w + x] for x in range(w) for y in range(h))
    return bytes((p[y * w + 2 * c] << 4) | p[y * w + 2 * c + 1] for c in range(w // 2) for y in range(h))


@command("layer2", "write a Layer 2 image (.nxi or .sl2)", [
    A("image", metavar="IMAGE", help="PNG or BMP image of exactly the mode's size"),
    A("--mode", required=True, choices=tuple(L2_MODES), help="Layer 2 mode; 640x256 is 4 bits per pixel"),
    A("--format", choices=("nxi", "sl2"), default="nxi",
      help="nxi: an embedded palette goes first (default); sl2: an embedded palette goes last"),
    A("--palette", choices=("sep", "embed", "none"), default="sep",
      help="sep: a .nxp file beside the image (default); embed: in the same file; none: no palette"),
    A("--priority-indexes", metavar="LIST", help="set the Layer 2 priority bit of these palette entries"),
    A("--split", action="store_true", help="write the image as 16K files NAME_0, NAME_1, ..."),
    A("--out", metavar="FILE", help="output file (default: IMAGE with .nxi or .sl2)"),
])
def cmd_layer2(args, out):
    w, h, bits = L2_MODES[args.mode]
    priority = parse_index_list(args.priority_indexes) if args.priority_indexes else set()
    if args.split and args.palette == "embed":
        raise GfxError("--split writes image data only; use --palette sep or --palette none")
    ix = load_indexed(args.image, args, bits, out, args.transparent_index)
    if (ix.width, ix.height) != (w, h):
        raise GfxError("the image is %dx%d; Layer 2 mode %s needs exactly %dx%d"
                       % (ix.width, ix.height, args.mode, w, h))
    if bits == 4:
        check_4bit(ix, "Layer 2 640x256")
    warn_magenta(ix, out, "Layer 2")
    image = layer2_bytes(ix, args.mode)
    count = 256 if bits == 8 else 16
    pal = palette_bytes(ix.palette, count, priority)
    path = out_path(args, "." + args.format)
    pal_path = beside(path, ".nxp")
    check_not_input([path, pal_path], [args.image])
    order = "rows" if args.mode == "256x192" else "columns"
    if args.split:
        stem, ext = os.path.splitext(path)
        for k in range(0, len(image), 16384):
            write_file("%s_%d%s" % (stem, k // 16384, ext), image[k:k + 16384], out,
                       "Layer 2 %s, part %d (16K)" % (args.mode, k // 16384))
    elif args.palette == "embed":
        data = pal + image if args.format == "nxi" else image + pal
        where = "first" if args.format == "nxi" else "last"
        write_file(path, data, out, "Layer 2 %s in %s, %d-byte palette %s" % (args.mode, order, len(pal), where))
    else:
        write_file(path, image, out, "Layer 2 %s in %s" % (args.mode, order))
    if args.palette == "sep":
        write_file(pal_path, pal, out, "palette, %d entries" % count)


def cut_cells(ix, cw, ch, what):
    if ix.width % cw or ix.height % ch:
        raise GfxError("the image is %dx%d, which is not a whole number of %dx%d %s"
                       % (ix.width, ix.height, cw, ch, what))
    cells = []
    for cy in range(ix.height // ch):
        for cx in range(ix.width // cw):
            px = []
            for y in range(ch):
                start = (cy * ch + y) * ix.width + cx * cw
                px.extend(ix.pixels[start:start + cw])
            cells.append((cx, cy, px))
    return cells


def pack4(px):
    return bytes((px[i] << 4) | px[i + 1] for i in range(0, len(px), 2))


def pack1(px, width):
    out = bytearray()
    for row in range(len(px) // width):
        for start in range(0, width, 8):
            b = 0
            for i in range(8):
                x = start + i
                if x < width and px[row * width + x]:
                    b |= 0x80 >> i
            out.append(b)
    return bytes(out)


@command("sprites", "write sprite patterns (.spr) from a sheet", [
    A("image", metavar="IMAGE", help="PNG or BMP sprite sheet"),
    A("--bits", type=int, choices=(8, 4), default=8, help="8: 256-byte patterns (default); 4: 128-byte patterns"),
    A("--cell", type=_size, default=(16, 16), metavar="WxH", help="cell size (default 16x16, the hardware size)"),
    A("--remap-transparent", metavar="N=M", help="change index N to index M, and copy palette entry N to M"),
    A("--skip-empty", action="store_true", help="leave out cells that are all the transparent index"),
    A("--palette", choices=("sep", "embed", "none"), default="sep",
      help="sep: a .nxp file beside the patterns (default); embed: palette first in the .spr; none"),
    A("--out", metavar="FILE", help="output file (default: IMAGE with .spr)"),
])
def cmd_sprites(args, out):
    cw, ch = args.cell
    bits = args.bits
    t = args.transparent_index
    if bits == 4 and t is not None and t > 15:
        raise GfxError("--transparent-index for 4-bit sprites is 0 to 15: NextReg 0x4B is compared "
                       "with the 4-bit pixel")
    if bits == 4 and cw % 2:
        raise GfxError("4-bit cells hold two pixels per byte, so the cell width must be even")
    if t is None and bits == 8:
        t = DEFAULT_TRANSPARENT
    if args.skip_empty and t is None:
        raise GfxError("--skip-empty with 4-bit sprites needs --transparent-index N (0 to 15)")
    remap = parse_remap(args.remap_transparent) if args.remap_transparent else None
    ix = load_indexed(args.image, args, bits, out, t, remap)
    if bits == 4:
        check_4bit(ix, "A 4-bit sprite")
    cells = cut_cells(ix, cw, ch, "cells")
    data = bytearray()
    kept = 0
    skipped = []
    for cx, cy, px in cells:
        if args.skip_empty and all(p == t for p in px):
            skipped.append("(%d, %d)" % (cx, cy))
            continue
        data += bytes(px) if bits == 8 else pack4(px)
        kept += 1
    size = cw * ch * bits // 8
    if skipped:
        out.append("skipped %d empty cells (column, row): %s" % (len(skipped), " ".join(skipped)))
    if (cw, ch) == (16, 16):
        limit = 64 if bits == 8 else 128
        if kept > limit:
            out.append("warning: %d patterns; pattern RAM holds %d %d-bit patterns at once" % (kept, limit, bits))
    else:
        out.append("note: the hardware pattern is 16x16; these %dx%d cells are not sprite patterns as they are"
                   % (cw, ch))
    count = 256 if bits == 8 else 16
    pal = palette_bytes(ix.palette, count)
    path = out_path(args, ".spr")
    pal_path = beside(path, ".nxp")
    check_not_input([path, pal_path], [args.image])
    what = "%d %d-bit patterns of %d bytes (%dx%d)" % (kept, bits, size, cw, ch)
    if args.palette == "embed":
        write_file(path, pal + bytes(data), out, what + ", after a %d-byte palette" % len(pal))
    else:
        write_file(path, bytes(data), out, what)
    if args.palette == "sep":
        write_file(pal_path, pal, out, "palette, %d entries" % count)


# Tile views. For flags (x mirror, y mirror, rotate) the hardware shows source
# pixel PERM[f][i] at screen pixel i (both row * 8 + column).
T_XMIRROR, T_YMIRROR, T_ROTATE = 0x08, 0x04, 0x02
FLAG_ORDER = (0, T_XMIRROR, T_YMIRROR, T_XMIRROR | T_YMIRROR,
              T_ROTATE, T_ROTATE | T_XMIRROR, T_ROTATE | T_YMIRROR, T_ROTATE | T_XMIRROR | T_YMIRROR)


def tile_view_index(flags, x, y):
    """The source pixel (row * 8 + column) that the hardware shows at screen (x, y)."""
    rot = bool(flags & T_ROTATE)
    fx = 7 - x if bool(flags & T_XMIRROR) != rot else x
    fy = 7 - y if flags & T_YMIRROR else y
    if rot:
        return fx * 8 + fy          # column fy, row fx
    return fy * 8 + fx


PERM = {f: tuple(tile_view_index(f, i % 8, i // 8) for i in range(64)) for f in FLAG_ORDER}


def source_for_view(cell, flags):
    """The tile that, shown with `flags`, looks like `cell`."""
    src = [0] * 64
    perm = PERM[flags]
    for i in range(64):
        src[perm[i]] = cell[i]
    return tuple(src)


DEDUPE_FLAGS = {"none": (), "repeat": (0,), "mirror": FLAG_ORDER[:4], "rotate": FLAG_ORDER}


@command("tiles", "write tile definitions (.nxt) and a tilemap (.nxm) from an image", [
    A("image", metavar="IMAGE", help="PNG or BMP image, a whole number of 8x8 tiles"),
    A("--bits", type=int, choices=(4, 1), default=4,
      help="4: 32-byte tiles (default); 1: 8-byte text-mode tiles"),
    A("--text-mode", action="store_true", help="text-mode tiles (the same as --bits 1)"),
    A("--dedupe", choices=tuple(DEDUPE_FLAGS), default="none",
      help="none: every cell is a new tile (default); repeat: reuse equal tiles; mirror: also mirrored; "
           "rotate: also rotated"),
    A("--pal-offset", type=_int_range(0, 127), metavar="N", help="palette offset in every map entry"),
    A("--pal-from-index", action="store_true",
      help="take each cell's palette offset from the high bits of its pixel indexes"),
    A("--tile-offset", type=_int_range(0, 511), default=0, metavar="N", help="add N to every tile number in the map"),
    A("--map-entry", type=int, choices=(1, 2), default=2, help="bytes per map entry (default 2)"),
    A("--palette", choices=("sep", "none"), default="sep", help="sep: write a .nxp file (default); none"),
    A("--out", metavar="PREFIX", help="output prefix: writes PREFIX.nxt, PREFIX.nxm, PREFIX.nxp"),
])
def cmd_tiles(args, out):
    text = args.text_mode or args.bits == 1
    bits = 1 if text else 4
    if args.pal_offset is not None and args.pal_from_index:
        raise GfxError("give --pal-offset or --pal-from-index, not both")
    if text and args.dedupe in ("mirror", "rotate"):
        raise GfxError("text-mode tiles cannot be mirrored or rotated; use --dedupe none or repeat")
    if args.map_entry == 1:
        if args.dedupe in ("mirror", "rotate"):
            raise GfxError("--dedupe %s needs mirror and rotate bits, which only 2-byte map entries have. "
                           "Use --map-entry 2" % args.dedupe)
        if args.pal_offset or args.pal_from_index:
            raise GfxError("1-byte map entries have no palette offset (it comes from NextReg 0x6C). "
                           "Use --map-entry 2")
    if not text and args.pal_offset is not None and args.pal_offset > 15:
        raise GfxError("--pal-offset for 4-bit tiles is 0 to 15")
    ix = load_indexed(args.image, args, 8 if args.pal_from_index else bits, out, args.transparent_index)
    cells = cut_cells(ix, 8, 8, "8x8 tiles")
    cols = ix.width // 8
    rows = ix.height // 8

    tiles = []          # tuples of 64 values
    lookup = {}
    entries = []
    allowed = DEDUPE_FLAGS[args.dedupe]
    shift = 1 if text else 4
    for cx, cy, px in cells:
        if args.pal_from_index:
            banks = set(p >> shift for p in px)
            if len(banks) > 1:
                raise GfxError("tile at column %d, row %d (pixels %d,%d to %d,%d) mixes palette offsets %s; "
                               "with --pal-from-index all pixels of a cell use indexes from one offset"
                               % (cx, cy, cx * 8, cy * 8, cx * 8 + 7, cy * 8 + 7,
                                  ", ".join(str(b) for b in sorted(banks))))
            pal = banks.pop()
            vals = tuple(p & ((1 << shift) - 1) for p in px)
        else:
            pal = args.pal_offset or 0
            if text:
                vals = tuple(1 if p else 0 for p in px)
            else:
                for k, p in enumerate(px):
                    if p > 15:
                        raise GfxError("pixel (%d, %d) uses index %d. 4-bit tiles use indexes 0 to 15: repaint, "
                                       "use --min, or use --pal-from-index for palette offsets"
                                       % (cx * 8 + k % 8, cy * 8 + k // 8, p))
                vals = tuple(px)
        found = None
        for f in allowed:
            n = lookup.get(source_for_view(vals, f))
            if n is not None:
                found = (n, f)
                break
        if found is None:
            n = len(tiles)
            tiles.append(vals)
            lookup.setdefault(vals, n)
            found = (n, 0)
        entries.append((found[0] + args.tile_offset, found[1], pal))

    top = max(e[0] for e in entries)
    if args.map_entry == 1 and top > 255:
        raise GfxError("tile number %d does not fit a 1-byte map entry (0 to 255). Use --map-entry 2 or --dedupe"
                       % top)
    if top > 511:
        raise GfxError("tile number %d is more than 511, the most a tilemap can use. Use --dedupe or a smaller "
                       "--tile-offset" % top)
    tmap = bytearray()
    for n, f, pal in entries:
        if args.map_entry == 1:
            tmap.append(n)
        else:
            attr = (pal << 1) if text else ((pal << 4) | f)
            tmap += bytes((n & 0xFF, attr | (n >> 8)))
    if top > 255:
        out.append("note: tile numbers above 255 set attribute bit 0 (tile number bit 8). Use 512-tile mode "
                   "(NextReg 0x6B bit 1)")
    defs = bytearray()
    for t in tiles:
        defs += pack4(t) if not text else pack1(t, 8)

    prefix = args.out or os.path.splitext(args.image)[0]
    paths = [prefix + ".nxt", prefix + ".nxm", prefix + ".nxp"]
    check_not_input(paths, [args.image])
    write_file(paths[0], bytes(defs), out, "%d %s tiles of %d bytes" % (len(tiles), "text-mode 1-bit" if text
                                                                         else "4-bit", 8 if text else 32))
    write_file(paths[1], bytes(tmap), out, "map %dx%d, %d-byte entries, row by row"
               % (cols, rows, args.map_entry))
    if (cols, rows) not in ((40, 32), (80, 32)):
        out.append("note: the map is %dx%d; sp_tmap_restore copies a whole 40x32 or 80x32 map" % (cols, rows))
    if args.palette == "sep":
        if args.pal_from_index:
            write_file(paths[2], palette_bytes(ix.palette, 256), out, "palette, 256 entries")
        elif text:
            out.append("note: no palette written. Text-mode pixels are 0 or 1 with no colour of their own; "
                       "use --pal-from-index to keep the image's colours")
        else:
            write_file(paths[2], palette_bytes(ix.palette, 16), out, "palette, 16 entries")


# The flip flags in the top bits of a .tmx cell, as tilemap attribute bits.
TMX_H, TMX_V, TMX_D = 0x80000000, 0x40000000, 0x20000000
TMX_FLAGS = {
    0: 0,
    TMX_H: T_XMIRROR,
    TMX_V: T_YMIRROR,
    TMX_H | TMX_V: T_XMIRROR | T_YMIRROR,
    TMX_D: T_ROTATE | T_XMIRROR,
    TMX_D | TMX_H: T_ROTATE,
    TMX_D | TMX_V: T_ROTATE | T_XMIRROR | T_YMIRROR,
    TMX_D | TMX_H | TMX_V: T_ROTATE | T_YMIRROR,
}


def read_tmx(path):
    """(file name, <map> element) of a .tmx file."""
    name = os.path.basename(path)
    return name, _read_xml(path, name, "map", "a .tmx tile map")


def _read_xml(path, name, tag, what):
    try:
        root = ET.fromstring(_read(path))
    except ET.ParseError as e:
        raise GfxError("%s is not a valid XML file: %s" % (name, e))
    if root.tag != tag:
        raise GfxError("%s is not %s (its top element is <%s>, not <%s>)" % (name, what, root.tag, tag))
    return root


def tmx_cells(name, layer):
    """(width, height, cell values row by row) of a <layer>. Only CSV data of a fixed size."""
    label = "%s: layer %r" % (name, layer.get("name", ""))
    w, h = xml_int(layer, "width", label), xml_int(layer, "height", label)
    dnode = layer.find("data")
    if dnode is None or dnode.get("encoding") != "csv" or dnode.find("chunk") is not None:
        raise GfxError("%s: the layer data is not CSV. Save the map with the tile layer format CSV, "
                       "and with a fixed size (not infinite)" % label)
    try:
        cells = [int(v) for v in (dnode.text or "").replace("\n", "").split(",") if v.strip()]
    except ValueError:
        raise GfxError("%s: the CSV layer data has a value that is not a number" % label)
    if len(cells) != w * h:
        raise GfxError("%s: the layer is %dx%d but has %d cells" % (label, w, h, len(cells)))
    return w, h, cells


def xml_int(node, key, label, default=None):
    """A whole number from an attribute. Without a default, the attribute must be there."""
    text = node.get(key)
    if text is None and default is not None:
        return default
    try:
        return int(text)
    except (TypeError, ValueError):
        raise GfxError("%s: %s is %r, not a whole number" % (label, key, text))


@command("tilemap", "write a tilemap (.nxm) from a .tmx tile map (XML, CSV tile layer)", [
    A("tmx", metavar="FILE.tmx", help=".tmx tile map; the first tile layer is converted, in CSV format"),
    A("--blank", type=_int_range(0, 511), default=0, metavar="N", help="tile number for empty cells (default 0)"),
    A("--map-entry", type=int, choices=(1, 2), default=2, help="bytes per map entry (default 2)"),
    A("--out", metavar="FILE", help="output file (default: FILE with .nxm)"),
])
def cmd_tilemap(args, out):
    name, root = read_tmx(args.tmx)
    firsts = [int(ts.get("firstgid", "1")) for ts in root.findall("tileset")]
    first = min(firsts) if firsts else 1
    if len(firsts) > 1:
        out.append("note: %d tilesets; tile numbers count from the lowest first number, %d" % (len(firsts), first))
    layers = root.findall("layer")
    if not layers:
        raise GfxError("%s has no tile layer" % name)
    if len(layers) > 1:
        out.append("note: %d tile layers; only the first, %r, is converted" % (len(layers), layers[0].get("name")))
    w, h, cells = tmx_cells(name, layers[0])
    tmap = bytearray()
    for k, v in enumerate(cells):
        flags = TMX_FLAGS[v & (TMX_H | TMX_V | TMX_D)]
        gid = v & 0x0FFFFFFF
        if gid == 0:
            n, flags = args.blank, 0
        else:
            n = gid - first
        where = "cell at column %d, row %d" % (k % w, k // w)
        if n < 0:
            raise GfxError("%s: %s has tile %d, below the tileset's first number %d" % (name, where, gid, first))
        if args.map_entry == 1:
            if flags:
                raise GfxError("%s: %s is flipped or rotated; 1-byte map entries cannot hold that. "
                               "Use --map-entry 2" % (name, where))
            if n > 255:
                raise GfxError("%s: %s uses tile %d; 1-byte map entries hold 0 to 255" % (name, where, n))
            tmap.append(n)
        else:
            if n > 511:
                raise GfxError("%s: %s uses tile %d; a tilemap holds tiles 0 to 511" % (name, where, n))
            tmap += bytes((n & 0xFF, flags | (n >> 8)))
    path = args.out or beside(args.tmx, ".nxm")
    check_not_input([path], [args.tmx])
    write_file(path, bytes(tmap), out, "map %dx%d, %d-byte entries, row by row" % (w, h, args.map_entry))


# A block of iso3d, sp_iso_block_t: int16_t x, y, z; uint8_t pic, flags. Low bytes first.
ISO_BLOCK = struct.Struct("<hhhBB")
ISO_MIRROR, ISO_FLOOR = 0x01, 0x02       # SP_ISO_MIRROR, SP_ISO_FLOOR
ISO_MAX_BLOCKS = 65535                   # uint16_t
TMX_ANY_FLAG = 0xF0000000


def _depth(text):
    try:
        d = tuple(int(v) for v in text.split(","))
    except ValueError:
        d = ()
    if len(d) != 3 or any(not -128 <= v <= 127 for v in d):
        raise argparse.ArgumentTypeError("%r is not a depth; write DX,DY,DZ, each -128 to 127" % text)
    return d


def _c_name(text, label):
    name = re.sub(r"[^A-Za-z0-9]+", "_", text).strip("_").upper()
    if not name:
        raise GfxError("%s: the name %r has no letter or digit for a C name" % (label, text))
    return name


def _int16(v, label, what):
    if not -32768 <= v <= 32767:
        raise GfxError("%s: %s is %d; the world holds -32768 to 32767" % (label, what, v))
    return v


def _iso_tiles(tmx, name, root, inputs):
    """The cell values that a tileset of the map has. Adds the .tsx files that it reads to `inputs`."""
    tiles = set()
    for ts in root.findall("tileset"):
        label = "%s: tileset" % name
        first = xml_int(ts, "firstgid", label)
        source = ts.get("source")
        if source:
            path = os.path.join(os.path.dirname(tmx), source)
            inputs.append(path)
            label = os.path.basename(path)
            ts = _read_xml(path, label, "tileset", "a .tsx tileset")
        if ts.find("image") is not None:
            tiles.update(range(first, first + xml_int(ts, "tilecount", label)))
        else:                            # a collection of images numbers its tiles one by one
            tiles.update(first + xml_int(t, "id", label) for t in ts.findall("tile"))
    if not tiles:
        raise GfxError("%s has no tileset with tiles" % name)
    return tiles


def _property(node, name):
    for p in node.findall("properties/property"):
        if p.get("name") == name:
            return p
    return None


def _iso_z(layer, place, step, label):
    p = _property(layer, "z")
    if p is None:
        return _int16(place * step, label, "z")
    return _int16(xml_int(p, "value", "%s: property z" % label), label, "z")


def _bool(text, label):
    if text not in ("true", "false"):
        raise GfxError("%s is %r, not true or false" % (label, text))
    return text == "true"


def read_tiled_project(path):
    """(file name, {name: class for objects}, {name: enum}) of a .tiled-project file, as its JSON objects."""
    name = os.path.basename(path)
    try:
        types = json.loads(_read(path).decode("utf-8")).get("propertyTypes", [])
        classes = {t["name"]: t for t in types if t.get("type") == "class" and "object" in t.get("useAs", ())}
        enums = {t["name"]: t for t in types if t.get("type", "enum") == "enum"}
    except (ValueError, AttributeError, KeyError, TypeError) as e:
        raise GfxError("%s is not a .tiled-project file: %s" % (name, e))
    return name, classes, enums


def _enum_number(value, enum, label):
    """The number of an enum's value: its place in the list from 0, or the sum of the bits of its flags."""
    values, flags = enum.get("values", []), enum.get("valuesAsFlags", False)
    top = (1 << len(values)) - 1 if flags else len(values) - 1
    text = str(value)
    if re.fullmatch(r"\d+", text) and text not in values:
        if int(text) <= top:
            return int(text)
    elif flags:
        parts = [v for v in text.split(",") if v]
        if all(v in values for v in parts):
            return sum(1 << values.index(v) for v in set(parts))
    elif text in values:
        return values.index(text)
    raise GfxError("%s is %r, which the enum %s does not have" % (label, text, enum.get("name")))


def _iso_members(o, cls, project, where):
    """[(member, number)] of an object: the values in the map, and the class's defaults for the rest."""
    pname, _, enums = project
    out = []
    for m in cls.get("members", []):
        label = "%s: member %r of class %r" % (where, m.get("name"), cls["name"])
        kind, enum = m.get("type"), m.get("propertyType")
        set_here = _property(o, m.get("name"))
        value = m.get("value") if set_here is None else set_here.get("value", "")
        if enum in enums and kind in ("int", "string"):
            number = _enum_number(value, enums[enum], label)
        elif kind == "int":
            try:
                number = int(value)
            except (TypeError, ValueError):
                raise GfxError("%s is %r, not a whole number" % (label, value))
        elif kind == "bool":
            number = int(value if isinstance(value, bool) else _bool(value, label))
        else:
            raise GfxError("%s is a %s in %s; only int, bool and enum members are converted" % (label, kind, pname))
        out.append((m["name"], number))
    return out


class IsoPlace:
    """An object of the map: its class or "", its numbers and its members."""

    def __init__(self, name, cls, numbers, members):
        self.name, self.cls, self.numbers, self.members = name, cls, numbers, members


def _iso_objects(layer, z, cell, tile_height, project, label):
    """(the IsoPlace of each object with a name, the number without one)."""
    found, nameless = [], 0
    for o in layer.findall("object"):
        oname = o.get("name", "")
        where = "%s, object %s %r" % (label, o.get("id", "?"), oname)
        if o.get("template"):
            raise GfxError("%s uses a template, which is not converted" % where)
        try:
            x, y, w, h, turn = (float(o.get(k, "0")) for k in ("x", "y", "width", "height", "rotation"))
            # Tiled measures an object along both axes of an isometric map in tile heights.
            column, row = math.floor(x / tile_height), math.floor(y / tile_height)
            x0, y0, x1, y1 = (math.floor(v * cell / tile_height + 0.5) for v in (x, y, x + w, y + h))
        except (ValueError, OverflowError):
            raise GfxError("%s has a place or size that is not a number" % where)
        where += " at column %d, row %d" % (column, row)
        cls = o.get("class") or o.get("type") or ""       # Tiled 1.9 writes class, the others type
        if cls and project and cls not in project[1]:
            raise GfxError("%s has class %r, and %s has no such class for objects" % (where, cls, project[0]))
        if not oname:
            nameless += 1
            continue
        kinds = [c.tag for c in o if c.tag not in ("properties", "point")]
        if o.get("gid"):
            kinds.append("tile")
        if kinds:
            raise GfxError("%s has the shape %s; only points and rectangles are converted" % (where, kinds[0]))
        if turn and (w or h):
            raise GfxError("%s is rotated; only rectangles along the cells are converted" % where)
        for v, what in ((x0, "x"), (y0, "y"), (x1, "the far x"), (y1, "the far y")):
            _int16(v, where, what)
        numbers = (x0, y0, z, x1 - x0, y1 - y0) if w or h else (x0, y0, z)
        members = _iso_members(o, project[1][cls], project, where) if cls and project else []
        found.append(IsoPlace(oname, cls, numbers, members))
    return found, nameless


def _iso_header(name, prefix, sizes, objects):
    defines, owner = [], {}

    def define(key, value, what):
        if key in owner:
            raise GfxError("%s: %s and %s both make the name %s" % (name, owner[key], what, key))
        owner[key] = what
        defines.append("#define %s %s" % (key, value))

    for k, v in sizes:
        define("%s_%s" % (prefix, k), v, "the map")
    for cname, places in objects.items():
        full = "%s_%s" % (prefix, cname)
        what = "object %r" % places[0].name
        defines.append("")
        define(full + "_COUNT", len(places), what)
        if len(places) == 1:
            for k, v in zip(("X", "Y", "Z", "XSIZE", "YSIZE"), places[0].numbers):
                define("%s_%s" % (full, k), v, what)
        define(full + "_LIST", ", ".join("{ %s }" % ", ".join(map(str, p.numbers)) for p in places), what)
        for k, (member, number) in enumerate(places[0].members):
            key = "%s_%s" % (full, _c_name(member, "%s: %s" % (name, what)))
            owned = "member %r of %s" % (member, what)
            if len(places) == 1:
                define(key, number, owned)
            define(key + "_LIST", ", ".join(str(p.members[k][1]) for p in places), owned)
    lines = ["/* Made by sp.py gfx iso3d from %s. Edit that file, not this one. */" % _ascii(name),
             "#ifndef %s_ISO3D_H" % prefix, "#define %s_ISO3D_H" % prefix, ""]
    return "\n".join(lines + defines + ["", "#endif", ""]).encode("ascii")


def _ascii(text):
    return text.encode("ascii", "replace").decode("ascii").replace("*/", "")


@command("iso3d", "write the blocks of an iso3d map, and a C header, from an isometric .tmx map (XML, CSV tile layers)", [
    A("tmx", metavar="FILE.tmx", help="isometric .tmx map of a fixed size, with its tile layers in CSV format"),
    A("--cell", type=_int_range(1, 32767), default=16, metavar="N", help="world units in a cell, along x and y (default 16)"),
    A("--step", type=_int_range(0, 32767), default=16, metavar="N",
      help="world units of height between tile layers that have no property z (default 16)"),
    A("--depth", type=_depth, metavar="DX,DY,DZ",
      help="sort the blocks from back to front, floors first, by x * DX + y * DY + z * DZ. Write --depth=-1,1,1 when DX is negative"),
    A("--index", action="store_true", help="group the blocks by cell and write an index of the cells (.idx)"),
    A("--project", metavar="FILE", help="the .tiled-project file with the classes of the objects"),
    A("--out", metavar="PREFIX", help="output files PREFIX.blk, PREFIX.h and PREFIX.idx (default: FILE)"),
])
def cmd_iso3d(args, out):
    name, root = read_tmx(args.tmx)
    if root.get("orientation") != "isometric":
        raise GfxError("%s: the map's orientation is %s, not isometric" % (name, root.get("orientation")))
    if root.get("infinite", "0") != "0":
        raise GfxError("%s: the map is infinite. Only a map of a fixed size is converted" % name)
    if root.find("group") is not None:
        raise GfxError("%s: layer group %r: move its layers out of the group" % (name, root.find("group").get("name", "")))
    columns, rows = xml_int(root, "width", name), xml_int(root, "height", name)
    tile_height = xml_int(root, "tileheight", name)
    if columns < 1 or rows < 1 or tile_height < 1:
        raise GfxError("%s: the map's width, height and tile height must be 1 or more" % name)
    inputs = [args.tmx]
    tiles = _iso_tiles(args.tmx, name, root, inputs)
    first = min(tiles)
    prefix = _c_name(os.path.splitext(name)[0], name)
    if prefix[0].isdigit():
        raise GfxError("%s: the file name starts the names in the header, so it must start with a letter" % name)

    project = None
    if args.project:
        project = read_tiled_project(args.project)
        inputs.append(args.project)

    blocks, objects = [], {}
    place = nameless = 0
    for layer in root:
        if layer.tag not in ("layer", "objectgroup"):
            continue
        label = "%s: layer %r" % (name, layer.get("name", ""))
        z = _iso_z(layer, place, args.step, label)
        if layer.tag == "objectgroup":
            found, n = _iso_objects(layer, z, args.cell, tile_height, project, label)
            nameless += n
            for p in found:
                places = objects.setdefault(_c_name(p.name, label), [])
                places.append(p)
                if p.name != places[0].name:
                    raise GfxError("%s: objects %r and %r both make the same names in the header"
                                   % (label, places[0].name, p.name))
                if len(p.numbers) != len(places[0].numbers):
                    raise GfxError("%s: %r is a point in one place and a rectangle in another" % (label, p.name))
                if p.cls != places[0].cls:
                    raise GfxError("%s: %r has class %r in one place and %r in another"
                                   % (label, p.name, places[0].cls, p.cls))
            continue
        place += 1
        p = _property(layer, "floor")
        floor = ISO_FLOOR if p is not None and _bool(p.get("value"), "%s: property floor" % label) else 0
        w, h, cells = tmx_cells(name, layer)
        if (w, h) != (columns, rows):
            raise GfxError("%s is %dx%d, but the map is %dx%d" % (label, w, h, columns, rows))
        for k, v in enumerate(cells):
            gid = v & ~TMX_ANY_FLAG
            if gid == 0:
                continue
            column, row = k % w, k // w
            where = "%s, cell at column %d, row %d" % (label, column, row)
            if v & TMX_ANY_FLAG & ~TMX_H:
                raise GfxError("%s is flipped vertically or rotated; a block can only be flipped horizontally" % where)
            if gid not in tiles:
                raise GfxError("%s has tile %d, which is not in a tileset of the map" % (where, gid))
            if gid - first > 255:
                raise GfxError("%s uses picture %d; a block holds 0 to 255" % (where, gid - first))
            blocks.append((_int16(column * args.cell, where, "x"), _int16(row * args.cell, where, "y"), z,
                           gid - first, floor | (ISO_MIRROR if v & TMX_H else 0)))
    if not place:
        raise GfxError("%s has no tile layer" % name)
    if len(blocks) > ISO_MAX_BLOCKS:
        raise GfxError("%s has %d blocks; a map holds %d" % (name, len(blocks), ISO_MAX_BLOCKS))

    # Both sorts keep the order of the file for blocks that are equal: layer, row, column.
    if args.depth:
        blocks.sort(key=lambda b: (not b[4] & ISO_FLOOR, sum(p * d for p, d in zip(b, args.depth))))
    index = bytearray()
    if args.index:
        def cell(b):
            return b[1] // args.cell * columns + b[0] // args.cell
        blocks.sort(key=cell)
        starts = [0] * (columns * rows + 1)
        for b in blocks:
            starts[cell(b) + 1] += 1
        total = 0
        for n in starts:
            total += n
            index += struct.pack("<H", total)

    if not project and any(p.cls for places in objects.values() for p in places):
        out.append("note: objects have a class; give --project to check it and to convert its members")
    if nameless:
        out.append("note: %d objects have no name; they are not in the header" % nameless)
    base = args.out or os.path.splitext(args.tmx)[0]
    paths = [base + ".blk", base + ".h"] + ([base + ".idx"] if args.index else [])
    check_not_input(paths, inputs)
    sizes = (("BLOCKS", len(blocks)), ("COLUMNS", columns), ("ROWS", rows), ("CELL", args.cell))
    header = _iso_header(name, prefix, sizes, objects)
    write_file(paths[0], b"".join(ISO_BLOCK.pack(*b) for b in blocks), out, "%d blocks of 8 bytes" % len(blocks))
    write_file(paths[1], header, out, "C header")
    if args.index:
        write_file(paths[2], bytes(index), out, "index of %dx%d cells, 2-byte entries, row by row" % (columns, rows))



# ULA colours: colour number = green 4, red 2, blue 1.
ULA_NAMES = ("black", "blue", "red", "magenta", "green", "cyan", "yellow", "white")
ULA_WARN_DISTANCE = 40


def _ula_candidates():
    out = [((0, 0, 0), 0, False)]
    for level in (205, 215):
        for n in range(1, 8):
            out.append(((level if n & 2 else 0, level if n & 4 else 0, level if n & 1 else 0), n, False))
    for n in range(1, 8):
        out.append(((255 if n & 2 else 0, 255 if n & 4 else 0, 255 if n & 1 else 0), n, True))
    return out


ULA_CANDIDATES = _ula_candidates()


def ula_colour(rgb):
    """(colour number, bright, distance) of the nearest ULA colour."""
    best = None
    for c, n, bright in ULA_CANDIDATES:
        d = _dist2(rgb, c)
        if best is None or d < best[0]:
            best = (d, n, bright)
    return best[1], best[2], best[0] ** 0.5


def scr_offset(x, y):
    """Byte offset of pixel (x, y) in a ULA screen's bitmap."""
    return ((y & 0xC0) << 5) | ((y & 7) << 8) | ((y & 0x38) << 2) | (x >> 3)


@command("scr", "write a ULA screen (.scr, 6912 bytes) from a 256x192 image", [
    A("image", metavar="IMAGE", help="PNG or BMP image, 256x192"),
    A("--attrs", choices=("yes", "no"), default="yes", help="no: write only the 6144 bitmap bytes"),
    A("--out", metavar="FILE", help="output file (default: IMAGE with .scr)"),
])
def cmd_scr(args, out):
    pic = read_image(args.image)
    if (pic.width, pic.height) != (256, 192):
        raise GfxError("the image is %dx%d; a ULA screen is 256x192" % (pic.width, pic.height))
    rgba = pic.rgba()
    cache = {}
    far = 0
    colours = []
    for p in rgba:
        key = p[:3]
        c = cache.get(key)
        if c is None:
            n, bright, d = ula_colour(key)
            c = (n, bright and n != 0, d)
            cache[key] = c
        if c[2] > ULA_WARN_DISTANCE:
            far += 1
        colours.append((c[0], c[1]))
    if far:
        out.append("warning: %d pixels are far from every ULA colour; each was given the nearest one" % far)
    bitmap = bytearray(6144)
    attrs = bytearray(768)
    prev = None
    mixed = []
    for cy in range(24):
        for cx in range(32):
            cell = [colours[(cy * 8 + y) * 256 + cx * 8 + x] for y in range(8) for x in range(8)]
            found = []
            for c in cell:
                if c not in found:
                    found.append(c)
            if len(found) > 2:
                raise GfxError("cell at column %d, row %d (pixels %d,%d to %d,%d) has %d colours: %s. A ULA cell "
                               "holds 2" % (cx, cy, cx * 8, cy * 8, cx * 8 + 7, cy * 8 + 7, len(found),
                                            ", ".join(("bright " if b else "") + ULA_NAMES[n] for n, b in found)))
            first = found[0]
            if len(found) == 2:
                second = found[1]
            elif prev is not None and prev[0] == first:
                second = prev[1]
            else:
                second = (0, False)
            bits = [c != first for c in cell]
            # Compare the attribute fields: paper is number * 8, ink is number, each + 0x40 when bright.
            if (first[0] << 3) | (0x40 if first[1] else 0) > second[0] | (0x40 if second[1] else 0):
                first, second = second, first
                bits = [not b for b in bits]
            if first[1] != second[1] and first[0] != 0 and second[0] != 0:
                mixed.append("(%d, %d)" % (cx, cy))
            prev = (first, second)
            attrs[cy * 32 + cx] = (first[0] << 3) | second[0] | (0x40 if first[1] or second[1] else 0)
            for y in range(8):
                b = 0
                for x in range(8):
                    if bits[y * 8 + x]:
                        b |= 0x80 >> x
                bitmap[scr_offset(cx * 8, cy * 8 + y)] = b
    if mixed:
        out.append("warning: %d cells mix bright and normal colours, and both show bright (column, row): %s"
                   % (len(mixed), " ".join(mixed[:20]) + (" ..." if len(mixed) > 20 else "")))
    path = out_path(args, ".scr")
    check_not_input([path], [args.image])
    if args.attrs == "yes":
        write_file(path, bytes(bitmap + attrs), out, "ULA screen, bitmap and attributes")
    else:
        write_file(path, bytes(bitmap), out, "ULA screen bitmap only")


@command("font", "write a 1-bit font (.fnt, 8 bytes per character) from a sheet of 8x8 characters", [
    A("image", metavar="IMAGE", help="PNG or BMP image, a whole number of 8x8 characters"),
    A("--threshold", type=_int_range(0, 255), default=128, metavar="N",
      help="true-colour images: a pixel is set when red, green and blue are all N or more (default 128)"),
    A("--out", metavar="FILE", help="output file (default: IMAGE with .fnt)"),
])
def cmd_font(args, out):
    pic = read_image(args.image)
    if pic.width % 8 or pic.height % 8:
        raise GfxError("the image is %dx%d, which is not a whole number of 8x8 characters" % (pic.width, pic.height))
    if pic.indexed:
        on = [1 if p else 0 for p in pic.pixels]
        out.append("input: %s; a pixel is set when its index is not 0" % pic.kind)
    else:
        t = args.threshold
        on = [1 if p[3] >= 128 and p[0] >= t and p[1] >= t and p[2] >= t else 0 for p in pic.pixels]
        out.append("input: %s; a pixel is set when red, green and blue are all %d or more" % (pic.kind, t))
    ix = Indexed(pic.width, pic.height, on, [])
    data = bytearray()
    cells = cut_cells(ix, 8, 8, "characters")
    for _, _, px in cells:
        data += pack1(px, 8)
    path = out_path(args, ".fnt")
    check_not_input([path], [args.image])
    write_file(path, bytes(data), out, "font, %d characters of 8 bytes" % len(cells))


@command("reduce", "reduce any image to an 8-bit palette PNG with Next colours", [
    A("image", metavar="IMAGE", help="PNG or BMP image"),
    A("--colors", type=_int_range(1, 256), metavar="N", help="palette size, 1 to 256 (default 256)"),
    A("--palette-from", metavar="FILE", help="map onto this palette (.nxp, text .pal or .act)"),
    A("--out", metavar="PNG", help="output PNG (default: IMAGE_reduced.png)"),
])
def cmd_reduce(args, out):
    if args.min:
        raise GfxError("--min is not used by reduce; its palette is already sorted and packed")
    if args.std and args.palette_from:
        raise GfxError("give --std or --palette-from, not both")
    fixed = None
    if args.std:
        fixed = STD_PALETTE
    elif args.palette_from:
        fixed = read_palette_file(args.palette_from)
    if fixed is not None and args.colors is not None:
        raise GfxError("--colors chooses a new palette; it cannot be used with --std or --palette-from")
    colours = args.colors or 256
    t = args.transparent_index
    if t is None and (len(fixed) if fixed is not None else colours) > DEFAULT_TRANSPARENT:
        t = DEFAULT_TRANSPARENT
    pic = read_image(args.image)
    ix, notes = reduce_picture(pic, colours, args.round, args.dither, args.alpha_threshold, t, fixed)
    out.append("input: %s" % pic.kind)
    out.extend("note: " + n for n in notes)
    clear = t if t is not None and t in ix.pixels else None
    path = out_path(args, ".png", "_reduced")
    check_not_input([path], [args.image])
    data = write_png_indexed(ix.width, ix.height, ix.pixels, [c333_to_rgb(c) for c in ix.palette], clear)
    used = len(set(ix.pixels))
    write_file(path, data, out, "palette PNG %dx%d, %d palette entries, %d used%s"
               % (ix.width, ix.height, len(ix.palette), used,
                  ", transparent index %d" % clear if clear is not None else ""))


def write_png_rgb(width, height, rgba):
    """An 8-bit RGB PNG, or RGBA when any pixel's alpha is not 255."""
    alpha = any(p[3] != 255 for p in rgba)
    ch = 4 if alpha else 3
    out = PNG_SIG + _chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6 if alpha else 2, 0, 0, 0))
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        for p in rgba[y * width:(y + 1) * width]:
            raw += bytes(p[:ch])
    out += _chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    return out + _chunk(b"IEND", b"")


@command("scale", "scale an image by whole numbers (nearest neighbour) and write an RGB or RGBA PNG", [
    A("image", metavar="IN", help="PNG or BMP image"),
    A("output", metavar="OUT", help="output PNG"),
    A("--x", type=_int_range(1, 64), default=1, metavar="N", help="width factor, 1 to 64 (default 1)"),
    A("--y", type=_int_range(1, 64), default=1, metavar="M", help="height factor, 1 to 64 (default 1)"),
])
def cmd_scale(args, out):
    check_not_input([args.output], [args.image])
    pic = read_image(args.image)
    src = pic.rgba()
    w, h = pic.width * args.x, pic.height * args.y
    rgba = []
    for y in range(pic.height):
        row = []
        for p in src[y * pic.width:(y + 1) * pic.width]:
            row.extend([p] * args.x)
        for _ in range(args.y):
            rgba.extend(row)
    data = write_png_rgb(w, h, rgba)
    alpha = any(p[3] != 255 for p in src)
    write_file(args.output, data, out, "%s PNG %dx%d, from %dx%d scaled %dx%d"
               % ("RGBA" if alpha else "RGB", w, h, pic.width, pic.height, args.x, args.y))


def _describe_palette(data, out):
    n = len(data) // 2
    prio = sum(1 for i in range(n) if data[2 * i + 1] & 0x80)
    out.append("  %d entries, 2 bytes each%s" % (n, ", %d with the Layer 2 priority bit" % prio if prio else ""))
    show = []
    for i in range(min(n, 16)):
        b0, b1 = data[2 * i], data[2 * i + 1]
        show.append("%d:%d%d%d" % (i, b0 >> 5, (b0 >> 2) & 7, ((b0 & 3) << 1) | (b1 & 1)))
    out.append("  first entries as index:RGB 3-bit levels: " + " ".join(show))


@command("inspect", "describe a Next data file, or a PNG or BMP image", [
    A("file", metavar="FILE", help=".nxi .sl2 .nxp .spr .nxt .nxm .scr .fnt .png .bmp"),
])
def cmd_inspect(args, out):
    path = args.file
    data = _read(path)
    size = len(data)
    ext = os.path.splitext(path)[1].lower()
    out.append("%s: %d bytes" % (path, size))
    if data[:8] == PNG_SIG or data[:2] == b"BM":
        pic = read_image(path)
        out.append("  image %dx%d, %s" % (pic.width, pic.height, pic.kind))
        if pic.indexed:
            out.append("  palette of %d colours, %d used" % (len(pic.palette), len(set(pic.pixels))))
        else:
            out.append("  %d different colours" % len(set(pic.pixels)))
        return
    if ext == ".nxp":
        if size % 2 or size > 512:
            out.append("  not a .nxp palette: it must be 2 bytes per entry, at most 512 bytes")
        else:
            _describe_palette(data, out)
        return
    if ext in (".nxi", ".sl2"):
        guesses = []
        for mode, (w, h, bits) in L2_MODES.items():
            img = w * h * bits // 8
            for pal in ((0, 512, 256) if bits == 8 else (0, 32, 16)):
                if size == img + pal:
                    guesses.append("Layer 2 %s%s" % (mode, ", with a %d-byte palette %s" %
                                                     (pal, "first" if ext == ".nxi" else "last") if pal else ""))
        if size == 16384:
            guesses.append("one 16K part of a Layer 2 image")
        out.append("  " + (" or ".join(guesses) if guesses else "no Layer 2 size matches"))
        if size == 81920:
            out.append("  320x256 (8-bit) and 640x256 (4-bit) are the same size; the program must know which")
        return
    if ext == ".spr":
        if size % 128:
            out.append("  not a whole number of patterns (128 or 256 bytes)")
        else:
            parts = ["%d 4-bit patterns" % (size // 128)]
            if size % 256 == 0:
                parts.insert(0, "%d 8-bit patterns" % (size // 256))
            out.append("  " + " or ".join(parts) + " (16x16), with no palette")
        return
    if ext == ".nxt":
        parts = []
        if size % 32 == 0:
            parts.append("%d 4-bit tiles" % (size // 32))
        if size % 8 == 0:
            parts.append("%d text-mode tiles" % (size // 8))
        out.append("  " + (" or ".join(parts) if parts else "not a whole number of tiles"))
        return
    if ext == ".nxm":
        sizes = []
        for cols in (40, 80):
            for cell in (1, 2):
                if size == cols * 32 * cell:
                    sizes.append("%dx32 with %d-byte entries" % (cols, cell))
        out.append("  " + (" or ".join(sizes) if sizes else "not a full 40x32 or 80x32 map") +
                   ("; %d entries if 2 bytes each" % (size // 2) if size % 2 == 0 else ""))
        if size % 2 == 0:
            tiles = set()
            flags = {T_XMIRROR: 0, T_YMIRROR: 0, T_ROTATE: 0}
            pals = set()
            for i in range(0, size, 2):
                tiles.add(data[i] | ((data[i + 1] & 1) << 8))
                for f in flags:
                    if data[i + 1] & f:
                        flags[f] += 1
                pals.add(data[i + 1] >> 4)
            out.append("  read as 2-byte entries: tiles %d to %d, palette offsets %s, x mirror %d, y mirror %d, "
                       "rotate %d" % (min(tiles), max(tiles), ",".join(str(p) for p in sorted(pals)),
                                      flags[T_XMIRROR], flags[T_YMIRROR], flags[T_ROTATE]))
        return
    if ext == ".scr":
        if size == 6912:
            out.append("  ULA screen, bitmap and attributes; %d different attribute bytes" % len(set(data[6144:])))
        elif size == 6144:
            out.append("  ULA screen bitmap, no attributes")
        else:
            out.append("  not a ULA screen (6912 or 6144 bytes)")
        return
    if ext == ".fnt":
        out.append("  " + ("%d characters of 8 bytes" % (size // 8) if size % 8 == 0 else "not a whole number of "
                                                                                           "8-byte characters"))
        return
    raise GfxError("%s: inspect knows .nxi .sl2 .nxp .spr .nxt .nxm .scr .fnt .png .bmp, not %s"
                   % (path, ext or "a file with no extension"))


# ---------------------------------------------------------------------------

COLOUR_COMMANDS = ("palette", "layer2", "sprites", "tiles", "reduce")


class _Parser(argparse.ArgumentParser):
    def error(self, message):
        self.print_usage(sys.stderr)
        raise GfxError(message)


def build_parser(prog):
    parser = _Parser(prog=prog, description="Convert images into ZX Spectrum Next data. See docs/gfx.md.")
    sub = parser.add_subparsers(dest="cmd", metavar="COMMAND", parser_class=_Parser)
    for name, help, args, fn in COMMANDS:
        p = sub.add_parser(name, help=help, description=help)
        for flags, kw in args:
            p.add_argument(*flags, **kw)
        if name in COLOUR_COMMANDS:
            add_colour_args(p)
        p.set_defaults(handler=fn)
    return parser


def main(argv=None, prog="sp.py gfx"):
    """Run one command. Returns 0 on success, 1 on an error, 2 on a usage error."""
    parser = build_parser(prog)
    try:
        args = parser.parse_args(argv)
    except GfxError as e:
        print("%s: error: %s" % (prog, e), file=sys.stderr)
        return 2
    except SystemExit as e:              # --help
        return e.code if isinstance(e.code, int) else 0
    if not getattr(args, "handler", None):
        parser.print_help()
        return 2
    out = []
    try:
        args.handler(args, out)
    except (GfxError, OSError) as e:
        for line in out:
            print(line)
        print("%s: error: %s" % (prog, e), file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        print("%s: stopped" % prog, file=sys.stderr)
        return 130
    for line in out:
        print(line)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:], prog=os.path.basename(sys.argv[0])))
