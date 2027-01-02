#!/usr/bin/env python3
"""Draws every picture of the game:

    python3 art/draw.py

It writes the PNG files in art/ and art/map/, which are in git. Run it after a change here, then make.

A colour is (red, green, blue), each from 0 to 7. Blocks use the 256 standard colours of Layer 2.
The movers have sets of 16 colours: a pixel of colour c in set s has the number s * 16 + c, and
the engine takes the low 4 bits. Colour 3 of each set is the clear one.
"""
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
with open(os.path.join(HERE, "..", "banks.mk")) as banks:       # it has the place of the framework
    FRAMEWORK = next(line.split(":=")[1].strip() for line in banks if line.startswith("SP_LIB :="))
sys.path.insert(0, os.path.join(HERE, "..", FRAMEWORK, "tools"))
import sp_gfx  # noqa: E402

CLEAR = 0xE3
STANDARD = [sp_gfx.c333_to_rgb(c) for c in sp_gfx.STD_PALETTE]
BAYER = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def rgb(r, g, b):
    """The Layer 2 colour: 3 bits of red and green, 2 of blue."""
    return r << 5 | g << 2 | b >> 1


def save(name, w, h, pixels, palette=STANDARD):
    with open(os.path.join(HERE, name), "wb") as f:
        f.write(sp_gfx.write_png_indexed(w, h, bytes(pixels), palette, CLEAR))


class Pic:
    """A picture with a colour number for each pixel, None where it is clear."""

    def __init__(self, w, h):
        self.w, self.h = w, h
        self.at = {}

    def put(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            if c is None:
                self.at.pop((x, y), None)
            else:
                self.at[x, y] = c

    def rows(self, x, y, rows, colours):
        """Pixels from text: a letter is a colour, a full stop leaves the pixel as it is."""
        for dy, row in enumerate(rows):
            for dx, letter in enumerate(row):
                if letter != ".":
                    self.put(x + dx, y + dy, colours[letter])

    def blob(self, cx, cy, rx, ry, ramp, light=(-0.5, -0.75), lean=0.0):
        """An ellipse, lit from the top left. ramp goes from dark to light."""
        for y in range(self.h):
            for x in range(self.w):
                u = (x - cx - lean * (y - cy)) / rx
                v = (y - cy) / ry
                if u * u + v * v <= 1:
                    lit = 0.5 + 0.5 * (u * light[0] + v * light[1]) + 0.12 * (1 - u * u - v * v)
                    self.put(x, y, ramp[max(0, min(len(ramp) - 1, int(lit * len(ramp))))])

    def line(self, x0, y0, x1, y1, c):
        n = max(abs(x1 - x0), abs(y1 - y0), 1)
        for k in range(n + 1):
            self.put(round(x0 + (x1 - x0) * k / n), round(y0 + (y1 - y0) * k / n), c)

    def box(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.put(x, y, c)

    def outline(self, c):
        """A dark line round everything that is drawn so far."""
        edge = [(x + dx, y + dy) for x, y in self.at for dx, dy in ((0, 1), (1, 0), (0, -1), (-1, 0))
                if (x + dx, y + dy) not in self.at]
        for x, y in edge:
            self.put(x, y, c)


def sheet(name, pics, palette=STANDARD, colours=0):
    """One row of pictures of the same size. colours is added to each number: 16 for each set."""
    w, h = pics[0].w, pics[0].h
    save(name, w * len(pics), h,
         [CLEAR if (x, y) not in p.at else p.at[x, y] + colours for y in range(h) for p in pics for x in range(w)],
         palette)


# --- the blocks ------------------------------------------------------------------------------

def ground(top, soil):
    """A cell of ground, 32 x 24: its top is 32 x 16, and it is 8 thick."""
    p = Pic(32, 24)
    for y in range(24):
        for x in range(32):
            a, d = x - 16 + 0.5, y + 0.5
            wx, wy = d + a / 2, d - a / 2
            if min(wx, wy) >= 0 and max(wx, wy) < 16:
                p.put(x, y, top(int(wx), int(wy), x, y))
            elif 0 <= d - (16 - abs(a) / 2) < 8:
                p.put(x, y, soil(d - (16 - abs(a) / 2), a))
    return p


def noise(seed, choices):
    """A colour for each place, always the same one. choices: a colour and its share."""
    chance = random.Random(seed)
    bag = [c for c, n in choices for _ in range(n)]
    field = [[chance.choice(bag) for _ in range(32)] for _ in range(24)]
    return lambda wx, wy, x, y: field[y][x]


GRASS, GRASS2, LIGHT, DARK = rgb(2, 5, 0), rgb(2, 4, 0), rgb(4, 6, 2), rgb(1, 3, 0)


def soil(depth, a):
    left = a < 0
    if depth < 2:
        return rgb(2, 4, 0) if left else rgb(1, 3, 0)
    spot = (int(a) * 7 + int(depth) * 5) % 11 == 0
    return rgb(5, 4, 2) if spot else rgb(4, 2, 0) if left else rgb(3, 1, 0)


def deep(depth, a):
    return rgb(1, 3, 6) if a < 0 else rgb(0, 2, 4)


def flowers(seed, petals):
    under = noise(seed, [(GRASS, 30), (GRASS2, 6), (LIGHT, 2)])
    chance = random.Random(seed)
    spots = [(chance.randrange(3, 29), chance.randrange(2, 14)) for _ in range(9)]

    def top(wx, wy, x, y):
        for n, (fx, fy) in enumerate(spots):
            if (x, y) in ((fx, fy), (fx + 1, fy)):
                return petals[n % len(petals)]
            if (x, y) == (fx, fy + 1):
                return DARK
        return under(wx, wy, x, y)
    return top


def water(phase):
    def top(wx, wy, x, y):
        wave = (y * 3 + phase * 5 + int(2 * math.sin(x / 3.0 + phase))) % 12
        if wave == 0 and (x // 6 + y + phase) % 3:
            return rgb(3, 6, 6)
        if wave == 1:
            return rgb(1, 3, 6)
        return rgb(1, 4, 6) if (x // 2 + y) % 4 else rgb(1, 3, 6)
    return top


def straw(wx, wy, x, y):
    n = (x * 5 + y * 11 + (x * y) % 7) % 9
    return rgb(7, 7, 2) if n == 0 else rgb(5, 4, 0) if n == 1 else rgb(6, 6, 2) if n < 5 else rgb(6, 5, 0)


def paved(wx, wy, x, y):
    if wx % 8 == 7 or (wy + (4 if wx < 8 else 0)) % 8 == 7:
        return rgb(2, 3, 2)
    return rgb(4, 4, 4) if (x + 3 * y) % 7 else rgb(5, 5, 4)


sheet("map/ground.png", [
    ground(noise(1, [(GRASS, 34), (GRASS2, 5), (LIGHT, 1)]), soil),
    ground(noise(2, [(GRASS, 30), (GRASS2, 9), (LIGHT, 2)]), soil),
    ground(flowers(3, [rgb(7, 7, 6), rgb(7, 6, 0)]), soil),
    ground(flowers(4, [rgb(6, 2, 6), rgb(5, 1, 5), rgb(7, 4, 7)]), soil),
    ground(water(0), deep),
    ground(water(1), deep),
    ground(straw, soil),
    ground(paved, soil),
])


def solid(p, x0, x1, y0, y1, z0, z1, top, left, right, foot=(16, 32)):
    """A box in a cell, in units. top(x, y), left(x, z) and right(y, z) give the colours."""
    for py in range(p.h):
        for px in range(p.w):
            a, d = px - foot[0] + 0.5, py - foot[1] + 0.5
            x, y = d + z1 + a / 2, d + z1 - a / 2
            if x0 <= x < x1 and y0 <= y < y1:
                p.put(px, py, top(x - x0, y - y0))
                continue
            x, z = y1 + a, (y1 + a + y1) / 2 - d
            if x0 <= x < x1 and z0 <= z < z1:
                p.put(px, py, left(x - x0, z))
                continue
            y, z = x1 - a, (x1 + x1 - a) / 2 - d
            if y0 <= y < y1 and z0 <= z < z1:
                p.put(px, py, right(y - y0, z))


def plain(c):
    return lambda a, b: c


def fence():
    """Posts and two rails along x, in the middle of the cell."""
    p = Pic(32, 48)
    wood, pale, shade = rgb(5, 3, 1), rgb(7, 5, 2), rgb(3, 1, 0)
    for z in (3, 8):
        solid(p, 0, 16, 7, 9, z, z + 3, plain(pale), plain(wood), plain(shade))
    for x in (2, 10):
        solid(p, x, x + 3, 7, 10, 0, 14, plain(pale), plain(wood), plain(shade))
    return p


def thistle():
    p = Pic(32, 48)
    stem, leaf, pale = rgb(2, 4, 1), rgb(1, 3, 1), rgb(4, 6, 3)
    for x, top, lean in ((16, 24, 0), (10, 31, -1), (22, 29, 1)):
        p.line(16 + lean, 42, x, top, stem)
        p.line(17 + lean, 42, x + 1, top, leaf)
    for y, n in ((40, 7), (37, 5), (33, 3)):
        for s in (-1, 1):
            p.line(16, y, 16 + s * n, y - 2, stem)
            p.put(16 + s * n, y - 3, pale)
            p.put(16 + s * (n - 2), y, leaf)
    for x, y in ((16, 22), (10, 29), (22, 27)):
        p.rows(x - 4, y - 7, ["p.P.p.P.p", ".pPpPpPp.", ".PpPpPpP.", "..pPpPp..", "..gGggg..", ".gGgGgggd", "..gGggd..",
                              "...gdd..."],
               {"p": rgb(6, 1, 6), "P": rgb(7, 4, 7), "g": stem, "G": pale, "d": leaf})
    return p


def bush():
    """Heather, for hiding behind."""
    p = Pic(32, 48)
    ramp = [rgb(1, 2, 0), rgb(1, 3, 1), rgb(3, 1, 3), rgb(4, 1, 4), rgb(5, 2, 6), rgb(6, 4, 6)]
    for cx, cy, rx, ry in ((11, 38, 8, 6), (21, 38, 8, 6), (16, 34, 9, 7)):
        p.blob(cx, cy, rx, ry, ramp)
    chance = random.Random(5)
    for x, y in sorted(p.at):
        if chance.random() < 0.28:
            p.put(x, y, chance.choice([rgb(6, 3, 6), rgb(7, 5, 7), rgb(2, 4, 1), rgb(4, 1, 4)]))
    p.outline(rgb(1, 1, 1))
    return p


def stone(height, wide, lean, seed):
    """A standing stone."""
    p = Pic(32, 48)
    chance = random.Random(seed)
    ragged = [chance.randrange(-1, 2) for _ in range(48)]
    for k in range(height):
        y = 43 - k
        up = k / height
        half = wide * (1 - 0.28 * up) if up < 0.86 else wide * (1 - 0.28 * up) * (1.9 - 1.15 * up)
        mid = 16 + lean * up
        left, right = round(mid - half + ragged[k // 4] / 2), round(mid + half)
        fold = round(mid + half * 0.25)
        for x in range(left, right + 1):
            drop = abs(x - fold) // 2           # the foot of each side follows the ground
            if k < 4 and y + drop > 44:
                continue
            c = rgb(5, 5, 5) if x < fold else rgb(3, 3, 3)
            if x == left or k > height - 3:
                c = rgb(6, 6, 6)
            if x == right:
                c = rgb(2, 2, 2)
            n = chance.random()
            if n < 0.10:
                c = rgb(4, 4, 4) if x < fold else rgb(2, 3, 2)
            elif n < 0.15 and up < 0.5:
                c = rgb(3, 5, 1)                # moss
            p.put(x, y, c)
    for x in range(8, 25, 3):                   # grass round its foot
        p.line(x, 45, x + (x % 2) - 1, 42, rgb(1, 4, 0))
    return p


sheet("map/things.png", [thistle(), bush(), fence(), stone(34, 7, 2, 1), stone(27, 8, -2, 2)])


def masonry(light, mid, mortar):
    def face(a, z):
        row = int(z) // 4
        if int(z) % 4 == 3 or (int(a) + (4 if row % 2 else 0)) % 8 == 7:
            return mortar
        return light if (row * 5 + (int(a) + (4 if row % 2 else 0)) // 8 * 3) % 4 == 0 else mid
    return face


LEFT = masonry(rgb(6, 5, 4), rgb(5, 5, 4), rgb(4, 3, 3))
RIGHT = masonry(rgb(4, 3, 3), rgb(3, 3, 3), rgb(2, 2, 2))


def tower(kind):
    p = Pic(32, 48)

    def left(a, z):
        if kind == "door" and abs(a - 8) < 4 and z < 11 - abs(a - 8) / 2:
            return rgb(2, 1, 0) if abs(a - 8) < 3 and int(a) % 2 else rgb(4, 2, 0)
        if kind == "window" and abs(a - 8) < 2 and 4 < z < 13:
            return rgb(7, 6, 0) if z < 11 else rgb(7, 7, 4)
        return LEFT(a, z)

    def right(b, z):
        if kind == "window" and abs(b - 8) < 2 and 4 < z < 13:
            return rgb(6, 4, 0)
        return RIGHT(b, z)

    if kind != "top":
        solid(p, 0, 16, 0, 16, 0, 16, plain(rgb(4, 4, 4)), left, right)
        return p
    # the roof: teeth all round, and a saltire
    solid(p, 0, 16, 0, 16, 0, 5, plain(rgb(3, 3, 3)), LEFT, RIGHT)
    teeth = [(x, y) for x in (0, 6, 12) for y in (0, 6, 12) if x != 6 or y != 6]
    for x, y in sorted(teeth, key=sum):
        if (x, y) == (12, 12):
            continue
        solid(p, x, x + 4, y, y + 4, 5, 10, plain(rgb(6, 6, 5)), plain(rgb(5, 5, 4)), plain(rgb(3, 3, 3)))
    p.line(16, 34, 16, 2, rgb(7, 7, 7))
    p.line(17, 34, 17, 3, rgb(3, 3, 3))
    for y in range(9):
        for x in range(13):
            wave = (x // 4) % 2
            cross = abs(x * 8 / 12 - y) < 0.9 or abs(8 - x * 8 / 12 - y) < 0.9
            p.put(18 + x, 3 + y + wave, rgb(7, 7, 7) if cross else rgb(0, 2, 6))
    solid(p, 12, 16, 12, 16, 5, 10, plain(rgb(6, 6, 5)), plain(rgb(5, 5, 4)), plain(rgb(3, 3, 3)))
    return p


def telephone():
    """Nobody knows why it is there. It does not take coins."""
    p = Pic(32, 48)
    red, dark, pale, glass, shade = rgb(7, 0, 0), rgb(4, 0, 0), rgb(7, 3, 2), rgb(6, 7, 6), rgb(4, 5, 6)

    def side(frame, pane):
        def face(a, z):
            a, z = int(a), int(z)
            if z >= 31:
                return rgb(7, 7, 6) if 32 <= z < 35 and 1 < a < 9 else frame
            if z < 5 or a in (0, 1, 9, 10) or a == 5 or z % 6 == 4:
                return frame
            return pane
        return face

    solid(p, 2, 13, 2, 13, 0, 37, plain(pale), side(red, glass), side(dark, shade))
    solid(p, 4, 11, 4, 11, 37, 39, plain(pale), plain(red), plain(dark))
    return p


sheet("map/buildings.png", [tower("door"), tower("window"), tower("top"), telephone()])


def hills():
    """The far side of the glen, 256 x 128: the sky and the Highlands. Under the back edges of the ground it is clear."""
    w, h = 256, 128
    p = Pic(w, h)
    sky = [(2, 2, 6), (3, 3, 6), (4, 4, 6), (5, 4, 6), (6, 5, 6), (7, 5, 4), (7, 6, 4), (7, 7, 4)]

    def dither(level, x, y):
        return int(level + (BAYER[(y & 3) * 4 + (x & 3)] + 0.5) / 16)

    for y in range(h):
        for x in range(w):
            if y >= 56 + abs(x - 127.5) / 2 + 0.5:
                continue
            at = min(y / 78, 1) * (len(sky) - 1)
            n = int(at)
            a, b = sky[n], sky[min(n + 1, len(sky) - 1)]
            p.put(x, y, rgb(*(dither(a[k] + (b[k] - a[k]) * (at - n), x, y) for k in range(3))))
    for cx, cy, rx, ry in ((58, 10, 20, 3), (74, 13, 24, 3), (182, 24, 22, 3), (200, 20, 15, 3), (168, 27, 12, 2)):
        for y in range(h):
            for x in range(w):
                if ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2 <= 1 and (x, y) in p.at:
                    p.put(x, y, rgb(7, 7, 7) if y < cy else rgb(6, 5, 6))

    def ridge(x, peaks):
        return min((top + abs(x - at) * slope, x < at) for at, top, slope in peaks)

    layers = [
        ([(20, 42, 0.5), (66, 30, 0.55), (110, 46, 0.5), (150, 44, 0.45), (196, 33, 0.6), (240, 44, 0.45)],
         (4, 3, 6), (5, 4, 6), True),
        ([(-4, 50, 0.35), (44, 60, 0.4), (90, 52, 0.35), (170, 54, 0.4), (222, 56, 0.35), (262, 52, 0.4)],
         (3, 2, 4), (4, 2, 4), False),
        ([(10, 78, 0.25), (70, 66, 0.3), (128, 54, 0.3), (184, 66, 0.3), (250, 76, 0.25)], (2, 3, 2), (2, 4, 1), False),
    ]
    for peaks, dark, pale, snow in layers:
        for x in range(w):
            top, sunny = ridge(x, peaks)
            top += 1.2 * math.sin(x * 0.55) + 0.8 * math.sin(x * 1.3)
            for y in range(max(0, int(top)), h):
                if (x, y) not in p.at:
                    continue
                # the line between the sunny side and the shady one goes down in a zigzag
                lit = ridge(x + 2.5 * math.sin(y * 0.7), peaks)[1]
                c = pale if lit else dark
                if snow and y - top < 7 + 3 * math.sin(x * 0.9) and y < 48:
                    c = (7, 7, 7) if lit else (5, 5, 7)
                elif (x * 3 + y * 7) % 13 == 0:
                    c = pale
                p.put(x, y, rgb(*c))
    return p


sheet("map/hills.png", [hills()])


# --- the movers ------------------------------------------------------------------------------

K, W, _, SKIN, BLUSH, HAIR, HAIR2, TAM, TAM2, RED, RED2, GREEN, GREEN2, GOLD, CREAM = (
    0, 1, 2, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15)
PIPER = [(1, 0, 1), (7, 7, 7), (4, 4, 4), None, (7, 5, 4), (7, 3, 3), (6, 3, 0), (7, 5, 1),
         (1, 2, 6), (0, 1, 3), (7, 0, 0), (4, 0, 0), (1, 4, 1), (0, 2, 1), (7, 6, 1), (7, 7, 5)]
BARE = list(PIPER)                      # the same piper with no tammy: its two blues are hair
BARE[TAM], BARE[TAM2] = (7, 4, 0), (5, 2, 0)
HAGGIS = [(1, 0, 0), (7, 7, 7), (0, 0, 0), None, (2, 1, 0), (3, 1, 0), (4, 2, 0), (5, 3, 1),
          (6, 4, 2), (7, 5, 3), (7, 3, 4), (7, 6, 5), (3, 2, 1), (5, 2, 1), (7, 7, 3), (1, 1, 1)]
NESSIE = [(0, 1, 1), (7, 7, 7), (0, 0, 0), None, (0, 2, 2), (0, 3, 2), (1, 4, 2), (2, 5, 2),
          (3, 6, 3), (5, 7, 4), (6, 7, 4), (7, 3, 4), (1, 4, 6), (4, 6, 7), (7, 0, 0), (1, 2, 6)]
MIDGES = [(0, 0, 0), (7, 7, 7), (1, 1, 1), None, (3, 3, 3), (5, 5, 6), (1, 4, 6), (4, 6, 7),
          (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0), (0, 0, 0)]


def note_colours(pale, colour, dark):
    return [(1, 0, 1), (7, 7, 7), pale, None, colour, dark] + [(0, 0, 0)] * 10


SETS = [PIPER, BARE, HAGGIS, NESSIE, MIDGES,
        note_colours((7, 5, 5), (7, 1, 1), (4, 0, 0)),
        note_colours((7, 7, 5), (7, 6, 0), (5, 3, 0)),
        note_colours((5, 7, 5), (1, 6, 2), (0, 3, 1))]
COLOURS = [STANDARD[CLEAR] if c is None else sp_gfx.c333_to_rgb(c) for s in SETS for c in s]
COLOURS += STANDARD[len(COLOURS):]


def piper(back, step, play):
    """32 x 32, looking to the right of the screen. His feet are in row 29."""
    p = Pic(28, 32)
    up = -1 if step else 0              # he bobs as he walks
    # legs: cream socks with red tops, and black shoes
    for x, lift in ((8, 2 if step == 1 else 0), (13, 2 if step == 2 else 0)):
        p.box(x, 24, x + 2, 27 - lift, CREAM)
        p.box(x, 25, x + 2, 25, RED)
        p.box(x, 28 - lift, x + (2 if back else 3), 29 - lift, K)
    # the kilt: red tartan, wider at the hem
    for y in range(18, 25):
        for x in range(6 - (y > 20), 18 + (y > 20)):
            c = RED
            if y in (20, 23):
                c = GREEN2
            if (x - 6) % 4 == 2:
                c = GREEN if c == RED else GREEN2
            if (x - 6) % 4 == 0 and y not in (20, 23):
                c = RED2
            p.put(x, y + up, c)
    if not back:                        # his sporran
        p.rows(10, 19 + up, ["GGGG", "WWWW", "WwWW", ".ww."], {"G": GOLD, "W": W, "w": _})
    # the jacket
    for y in range(12, 18):
        for x in range(7, 17):
            p.put(x, y + up, GREEN2 if x < 9 or (back and y == 17) else GREEN)
    if not back:
        p.box(11, 12 + up, 12, 15 + up, W)
        p.put(12, 16 + up, GOLD)
        p.put(12, 17 + up, GOLD)
    # the head, with a good ginger beard
    p.box(8, 6 + up, 16, 12 + up, HAIR if back else SKIN)
    if back:
        p.box(8, 7 + up, 15, 12 + up, HAIR)
        for x in range(8, 17, 2):
            p.put(x, 12 + up, HAIR2)
            p.put(x + 1, 9 + up, HAIR2)
    else:
        p.rows(8, 6 + up, ["hhSSSSSSS", "hSSSSSSSS", "hSSKSSSKS", "hSSKSSSKS", "hBHHSSHHB", "HHHHHHHHH", ".HhHHHhH.",
                           "..HhHhH.."],
               {"h": HAIR2, "H": HAIR, "S": SKIN, "K": K, "B": BLUSH})
        p.put(13, 9 + up, BLUSH)        # his nose
        p.put(14, 9 + up, BLUSH)
        if play:                        # cheeks full of air
            p.rows(7, 9 + up, ["BB......BB", "BBB....BBB", "BBB.KK.BBB"], {"B": BLUSH, "K": K})
    # the tammy: blue, with a red toorie
    p.rows(6, 2 + up, ["...bbbbbbb...", ".bbBBBBBBBbb.", "bBBBBBBBBBBBb", ".bwrwrwrwrwb."],
           {"b": TAM2, "B": TAM, "w": W, "r": RED})
    p.rows(11, 0 + up, [".R.", "RRR", "RRR"] if not up else [".R.", "RRR", "RRR", "RRR"], {"R": RED})
    # the pipes: a tartan bag under his arm, three drones over his shoulder
    side = 17
    big = 1 if play else 0
    for x0, x1, top in ((18, 19, 2), (20, 23, 4), (21, 27, 8)):
        p.line(x0, 14 + up, x1, top + up, K)
        p.put(x1, top + up, W)
        p.put(x1, top + 1 + up, CREAM)
        p.put(round((x0 * 2 + x1 * 3) / 5), round((28 + top * 3) / 5) + up, GOLD)
    for y in range(13 - big, 19 + big):
        for x in range(side - 1 - big, side + 5 + big):
            u, v = (x - side - 1.5) / (3.2 + big), (y - 15.5) / (2.8 + big)
            if u * u + v * v <= 1:
                p.put(x, y + up, GREEN if (x + y) % 4 == 0 else RED2 if (x - y) % 4 == 0 else RED)
    if not back:                        # the chanter, and his hands on it
        p.line(15, 16 + up, 12, 21 + up, K)
        p.put(14, 17 + up, SKIN)
        p.put(13, 17 + up, SKIN)
        p.put(13, 19 + up, SKIN)
        p.put(12, 19 + up, SKIN)
    # no dark line round the drones: three thin sticks would be one thick one
    drones = {at: c for at, c in p.at.items() if at[0] > 17 and at[1] < 12 + up}
    for at in drones:
        del p.at[at]
    p.outline(K)
    p.at.update(drones)
    wide = Pic(32, 32)                  # his middle is in the middle of it, so that a mirror does not move him
    wide.at = {(x + 4, y): c for (x, y), c in p.at.items()}
    return wide


sheet("piper.png", [piper(b, s, pl) for b, s, pl in
                    ((0, 0, 0), (0, 1, 0), (0, 2, 0), (1, 0, 0), (1, 1, 0), (1, 2, 0), (0, 0, 1), (0, 1, 1))], COLOURS)


def haggis(step, happy):
    """24 x 16, looking to the right: two tiles for the engine, where 24 x 17 takes four.
    The legs on its far side are long and those on the near side short."""
    p = Pic(24, 16)
    fur = [4, 5, 6, 7, 8, 9]
    up = 1 if step else 0
    for x, n in ((7, 0 if step == 1 else 1), (15, 1 if step == 1 else 0)):        # the long legs
        p.box(x, 11, x + 1, 12 + n, 12)
        p.put(x + 2, 12 + n, 12)
    p.blob(10.5, 7.8 - up, 9.2, 5.2, fur)
    for x, n in ((5, 1 if step == 1 else 0), (11, 0 if step == 1 else 1)):        # the short ones
        p.box(x, 12, x + 2, 13 + n, 13)
        p.put(x + 3, 13 + n, 13)
    chance = random.Random(9)                       # rough fur
    for x, y in sorted(p.at):
        if p.at[x, y] in fur[1:5] and chance.random() < 0.2:
            p.put(x, y, p.at[x, y] + chance.choice((-1, 1)))
    for x in (4, 7, 10):
        p.put(x, 2 - up + abs(x - 9) // 3, 8)
        p.put(x + 1, 1 + abs(x - 9) // 3, 7)
    p.rows(0, 5 - up, ["8..", "78.", ".67"], {"8": 8, "7": 7, "6": 6})              # its tail
    p.rows(12, 1, ["..67", ".678"], {"6": 6, "7": 7, "8": 8})                       # an ear
    # two big eyes, a nose, a smile
    if happy:
        p.rows(12, 4 - up, [".WWW.WWW", "WWWWWWWW", "WKKWWKKW", "KWWKKWWK"], {"W": 1, "K": 2})
    else:
        p.rows(12, 4 - up, [".WWW.WWW", "WWWWWWWW", "WWKKWWKK", "WWKKWWKK"], {"W": 1, "K": 2})
    p.rows(19, 8 - up, ["PPP", "PPP"], {"P": 10})
    p.rows(14, 9 - up, ["K...K", ".KKK."] if not happy else ["KKKKK", ".RRR."], {"K": 2, "R": 10})
    p.put(13, 8 - up, 10)
    p.outline(0)
    return p


sheet("haggis.png", [haggis(0, 0), haggis(1, 0), haggis(0, 1)], COLOURS, 2 * 16)


def nessie(mouth, hat):
    """32 x 40, out of the water, looking to the right. The water line is row 34."""
    p = Pic(32, 40)
    skin = [4, 5, 6, 7, 8]
    p.blob(5, 33, 5, 5, skin)                       # two humps
    p.blob(14, 33, 6.5, 8, skin)
    for k in range(25):                             # the neck
        t = k / 24
        p.blob(17 + 4 * math.sin(t * 2.6) - 1 + 2 * t, 33 - 21 * t, 4.4 - 1.3 * t, 3.5, skin)
    for k in range(3, 23, 3):                       # its pale front
        t = k / 24
        x = round(19 + 4 * math.sin(t * 2.6) + 2 * t)
        p.box(x, round(33 - 21 * t), x + 1, round(33 - 21 * t) + 1, 10)
    p.blob(20, 9, 6.5, 5, skin)                     # the head
    p.blob(25, 11.5, 5.5, 3.6, skin)
    p.rows(15, 2, ["g...g", "gg..g", ".g.gg"], {"g": 7})
    p.rows(18, 5, [".WWW.WWW", "WWWWWWWW", "WWKKWWKK", "WWKKWWKK", ".WWW.WWW"], {"W": 1, "K": 2})
    p.put(28, 10, 4)
    p.put(30, 10, 4)
    if mouth:
        p.rows(21, 12, [".RRRRRRRRR", "RRRRRRRRR.", "R11R11RR..", ".8888888.."], {"R": 14, "1": 1, "8": 8})
    else:
        p.rows(21, 13, ["K.......K", ".KKKKKKK."], {"K": 2})
    for x, y in ((8, 31), (12, 28), (15, 30), (17, 24), (4, 31), (18, 19)):        # spots
        if (x, y) in p.at:
            p.put(x, y, 9)
            p.put(x + 1, y, 9)
    if hat:
        p.rows(13, 0, ["....RR.....", "...RRRR....", ".BBBBBBBBB.", "BBBBBBBBBBB", ".W1W1W1W1W."],
               {"R": 14, "B": 15, "W": 1, "1": 14})
    p.outline(0)
    for x in range(32):                             # the loch, in front of it
        wave = 34 + round(math.sin(x * 0.8))
        for y in range(wave, 40):
            inside = ((x - 15.5) / 16) ** 2 + ((y - 34) / 5.5) ** 2 <= 1
            if y == wave and inside:
                p.put(x, y, 1 if x % 5 else 13)
            elif inside and (x, y) in p.at or inside and y < wave + 3:
                p.put(x, y, 13 if (x + y) % 5 == 0 else 12)
            else:
                p.put(x, y, None)
    return p


def bubbles():
    """32 x 40, as nessie: something is about to happen."""
    p = Pic(32, 40)
    for cx, cy, r in ((9, 33, 3.2), (17, 31, 4.2), (24, 34, 2.8), (14, 25, 1.8), (21, 24, 1.3)):
        for y in range(40):
            for x in range(32):
                far = math.hypot(x - cx, y - cy)
                if far <= r + 0.3:
                    p.put(x, y, 13 if far > r - 0.9 else 12)
        p.put(round(cx - r / 2), round(cy - r / 2), 1)
        p.put(round(cx - r / 2) + 1, round(cy - r / 2), 1)
    for x in range(3, 29):
        if x % 4:
            p.put(x, 37 + (x // 4) % 2, 1)
    return p


sheet("nessie.png", [nessie(0, 0), nessie(1, 0), nessie(0, 1), bubbles()], COLOURS, 3 * 16)


def note(kind):
    """16 x 16. Pale on the left, dark on the right, and a shine."""
    p = Pic(16, 16)
    art = [["......ccd.......", "......ccdd......", "......cc.dd.....", "......cc..d.....", "......cc..d.....", "......cc.d......",
            "......cc........", "..pcccccc.......", ".pWpccccc.......", ".ppcccccd.......", ".cccccccd.......", "..cccddd........"],
           [".....cccccccccc.", ".....cccccccccc.", ".....cc......cc.", ".....cc......cc.", ".....cc......cc.", ".....cc......cc.",
            ".....cc......cc.", "..pcccc...pcccc.", ".pWpccc..pWpccc.", ".pccccd..pccccd.", ".cccccd..cccccd.", "..cddd....cddd.."],
           [".......cc.......", ".......cc.......", ".......cc.......", ".......cc.......", ".......cc.......", ".......cc.......",
            ".......cc.......", "..pccccccc......", ".pWWpccccc......", ".pWpcccccd......", ".cccccccdd......", "..ccccddd......."]]
    p.rows(0, 2, art[kind], {"p": 2, "c": 4, "d": 5, "W": 1})
    p.outline(0)
    return p


def midges(step):
    """16 x 16. Nobody can count them."""
    p = Pic(16, 16)
    chance = random.Random(20 + step)
    for _ in range(26):
        a, r = chance.random() * 6.3, chance.random() ** 0.6
        x, y = round(7.5 + 7 * r * math.cos(a)), round(7.5 + 6.5 * r * math.sin(a))
        p.put(x, y, 2)
        p.put(x + 1, y - 1, 5)
        if chance.random() < 0.4:
            p.put(x - 1, y - 1, 4)
    return p


# Red, yellow and green notes have the same pixels: the game chooses the set of colours.
sheet("notes.png", [note(0), note(1), note(2)], COLOURS, 5 * 16)
sheet("midges.png", [midges(0), midges(1)], COLOURS, 4 * 16)


# --- the panel: tiles of 8 x 8 for the tilemap ------------------------------------------------

GLYPHS = {
    "A": "01110 10001 10001 11111 10001 10001 10001", "B": "11110 10001 10001 11110 10001 10001 11110",
    "C": "01111 10000 10000 10000 10000 10000 01111", "D": "11110 10001 10001 10001 10001 10001 11110",
    "E": "11111 10000 10000 11110 10000 10000 11111", "F": "11111 10000 10000 11110 10000 10000 10000",
    "G": "01111 10000 10000 10011 10001 10001 01111", "H": "10001 10001 10001 11111 10001 10001 10001",
    "I": "11111 00100 00100 00100 00100 00100 11111", "J": "00111 00010 00010 00010 10010 10010 01100",
    "K": "10001 10010 10100 11000 10100 10010 10001", "L": "10000 10000 10000 10000 10000 10000 11111",
    "M": "10001 11011 10101 10101 10001 10001 10001", "N": "10001 11001 11001 10101 10011 10011 10001",
    "O": "01110 10001 10001 10001 10001 10001 01110", "P": "11110 10001 10001 11110 10000 10000 10000",
    "Q": "01110 10001 10001 10001 10101 10010 01101", "R": "11110 10001 10001 11110 10100 10010 10001",
    "S": "01111 10000 10000 01110 00001 00001 11110", "T": "11111 00100 00100 00100 00100 00100 00100",
    "U": "10001 10001 10001 10001 10001 10001 01110", "V": "10001 10001 10001 10001 01010 01010 00100",
    "W": "10001 10001 10001 10101 10101 11011 10001", "X": "10001 01010 00100 00100 00100 01010 10001",
    "Y": "10001 10001 01010 00100 00100 00100 00100", "Z": "11111 00001 00010 00100 01000 10000 11111",
    "0": "01110 10001 10011 10101 11001 10001 01110", "1": "00100 01100 00100 00100 00100 00100 01110",
    "2": "01110 10001 00001 00110 01000 10000 11111", "3": "11110 00001 00001 01110 00001 00001 11110",
    "4": "00010 00110 01010 10010 11111 00010 00010", "5": "11111 10000 11110 00001 00001 10001 01110",
    "6": "00110 01000 10000 11110 10001 10001 01110", "7": "11111 00001 00010 00100 00100 01000 01000",
    "8": "01110 10001 10001 01110 10001 10001 01110", "9": "01110 10001 10001 01111 00001 00010 01100",
    "!": "00100 00100 00100 00100 00100 00000 00100", "?": "01110 10001 00001 00110 00100 00000 00100",
    ".": "00000 00000 00000 00000 00000 00000 01000", ",": "00000 00000 00000 00000 00000 01000 10000",
    "'": "00100 00100 01000 00000 00000 00000 00000", "-": "00000 00000 00000 01110 00000 00000 00000",
    ":": "00000 01000 00000 00000 00000 01000 00000", "/": "00001 00001 00010 00100 01000 10000 10000",
}

# Sets of 16 colours for the tiles. Colour 0 of each is clear.
TEXT, GOLDEN, TARTAN, LOGO, DRAM, ICON, FADED = range(7)
PANEL = [
    [(7, 0, 6), (7, 7, 7), (1, 0, 2)],
    [(7, 0, 6), (7, 6, 1), (1, 0, 2)],
    [(7, 0, 6), (6, 0, 0), (3, 0, 0), (0, 2, 1), (0, 3, 1), (1, 1, 3), (7, 6, 1), (7, 7, 7), (4, 1, 1)],
    [(7, 0, 6), (7, 6, 1), (1, 0, 2), (7, 0, 0), (4, 0, 0), (0, 4, 1), (0, 2, 1), (7, 7, 7)],
    [(7, 0, 6), (7, 7, 7), (1, 0, 2), (7, 5, 0), (6, 3, 0), (7, 6, 2), (5, 6, 7), (3, 4, 6)],
    [(7, 0, 6), (7, 7, 7), (1, 0, 0), (6, 4, 2), (4, 2, 0), (7, 3, 4), (1, 2, 6), (7, 0, 0)],
    [(7, 0, 6), (3, 3, 4), (1, 0, 2), (2, 2, 3), (1, 1, 2), (2, 2, 3), (2, 2, 3), (2, 2, 3)],
]
PANEL_COLOURS = [sp_gfx.c333_to_rgb(c) for s in PANEL for c in s + [(0, 0, 0)] * (16 - len(s))]
PANEL_COLOURS += [(0, 0, 0)] * (256 - len(PANEL_COLOURS))

panel = [0] * (128 * 128)               # 16 x 16 tiles


def tile(n, x, y, c):
    panel[(n // 16 * 8 + y) * 128 + n % 16 * 8 + x] = c


def tartan(x, y):
    """One thread of the cloth: across where x + y is even, down where it is odd."""
    sett = [1] * 9 + [2] + [4] * 3 + [3] * 3 + [5] * 2 + [3] * 3 + [4] * 3 + [2] + [1] * 3 + [6] + [1] * 3
    return sett[x % 32] if (x + y) % 2 else sett[y % 32]


for y in range(32):                     # tiles 0 to 15: a piece of 4 x 4 tiles that repeats
    for x in range(32):
        tile(y // 8 * 4 + x // 8, x % 8, y % 8, TARTAN * 16 + tartan(x, y))

p = Pic(16, 8)                          # tiles 16 and 17: a haggis for the score
p.blob(7, 4.2, 6.3, 3.6, [4, 4, 3, 3])
p.rows(7, 1, [".11.11", ".12.12", ".11.11", "......5"], {"1": 1, "2": 2, "5": 5})
p.rows(3, 7, ["4..4..4"], {"4": 4})
for (x, y), c in p.at.items():
    tile(16 + x // 8, x % 8, y, ICON * 16 + c)
p = Pic(16, 8)                          # tiles 18 and 19: the tammy
p.rows(1, 0, ["......77.....", ".....7777....", "..666666666..", ".66666666666.", "6666666666666", ".17171717171.",
              "..222222222.."], {"7": 7, "6": 6, "1": 1, "2": 2})
for (x, y), c in p.at.items():
    tile(18 + x // 8, x % 8, y, ICON * 16 + c)


def glyph(letter):
    return [[int(c) for c in row] for row in GLYPHS[letter].split()]


for letter in GLYPHS:                   # tiles 32 to 95: characters with their own code
    p = Pic(8, 8)
    for y, row in enumerate(glyph(letter)):
        for x, on in enumerate(row):
            if on:
                p.put(x + 1, y, 1)
                p.put(x + 2, y, 1)
    for x, y in sorted(p.at):
        if p.at[x, y] == 1:
            for dx, dy in ((1, 1), (0, 1), (1, 0)):
                if (x + dx, y + dy) not in p.at:
                    p.put(x + dx, y + dy, 2)
    for (x, y), c in p.at.items():
        tile(ord(letter), x, y, TEXT * 16 + c)

p = Pic(192, 32)                        # tiles 96 to 191: the name of the game, 24 x 4 tiles, cut from tartan
for n, letter in enumerate("HAGGIS!"):
    tilt = (0, 1, -1, 1, 0, -1, 1)[n]
    for y, row in enumerate(glyph(letter)):
        for x, on in enumerate(row):
            if on:
                for dy in range(4):
                    for dx in range(5):
                        px, py = 3 + n * 27 + x * 4 + dx, 2 + y * 4 + dy + tilt
                        # a brighter cloth than the one round the glen, to be seen from far away
                        p.put(px, py, 1 if px % 12 == 9 or py % 12 == 9 else 5 if px % 12 in (3, 4) or py % 12 in (3, 4)
                              else 4 if (px + py) % 4 == 0 else 3)
p.outline(7)
p.outline(2)
for (x, y), c in p.at.items():
    tile(96 + y // 8 * 24 + x // 8, x % 8, y % 8, LOGO * 16 + c)

p = Pic(48, 56)                         # tiles 192 to 233: a wee dram, 6 x 7 tiles
for y in range(4, 50):
    half = 19 - y * 0.16
    for x in range(48):
        a = (x - 23.5) / half
        if abs(a) > 1:
            continue
        c = None
        if abs(a) > 0.9:
            c = 6 if a < 0 else 7
        elif y > 43:
            c = 6 if (x + y) % 5 else 1
        elif y > 20:
            c = 5 if a < -0.55 else 4 if a > 0.45 else 3
            if y < 23:
                c = 5
        if c is None:                   # the empty part: you see it, and not through it
            c = 1 if abs(a + 0.6) < 0.08 else 7 if (x + y) % 2 else 6
        p.put(x, y, c)
for x, y in ((18, 30), (28, 36), (24, 27), (31, 31)):
    p.put(x, y, 1)
for x in range(48):                     # its rim
    a = (x - 23.5) / 18.5
    if abs(a) <= 1:
        d = round(2.5 * math.sqrt(1 - a * a))
        p.put(x, 4 - d, 1)
        p.put(x, 4 + d, 6)
p.outline(2)
for (x, y), c in p.at.items():
    tile(192 + y // 8 * 6 + x // 8, x % 8, y % 8, DRAM * 16 + c)

for n in range(256):                    # the clear pixels of a tile are colour 0 of its own set
    at = [(n // 16 * 8 + y) * 128 + n % 16 * 8 + x for y in range(8) for x in range(8)]
    own = max(panel[i] for i in at) & 0xF0
    for i in at:
        panel[i] = panel[i] or own

save("panel.png", 128, 128, panel, PANEL_COLOURS)
