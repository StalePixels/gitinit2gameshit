#!/usr/bin/env python3
"""Makes the art and the maps of the isometric start projects (docs/tools.md, "sp.py new"):

    python3 tools/iso3d/make_start.py

art/NAME.tiled-project, art/blocks.tsx, art/blocks.png and art/walker.png, fixed/world.tmx and
scroll/world.tmx. sp.py copies them into a project. The files are in git: run this after a change here.

The view is xx 2, xy -2, yx 1, yy 1, yz 2, shift 1, with cells of 16 units:
a cell is 32 x 16 pixels and a unit of height is a pixel. Each picture of a block is
32 x 32, and the projected place of its block is at pixel 16, 16 of it.
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(HERE))
import sp_gfx  # noqa: E402

SIZE, CELL, CLEAR = 32, 16, 0xE3


def rgb(r, g, b):
    return r << 5 | g << 2 | b


def ground(px, py, z):
    """The place on the plane at height z under the middle of a pixel, in quarters of a unit."""
    sx, sy = 2 * (px - 16) + 1, 2 * (py - 16 + z) + 1      # halves of a pixel
    return 2 * sy + sx, 2 * sy - sx


def face(px, py, z):
    """ground(), or None outside the cell."""
    at = ground(px, py, z)
    return at if min(at) >= 0 and max(at) < 4 * CELL else None


def inside(px, py):
    """Whether the line of sight through a pixel meets the block: its x and y grow by 1 for each unit of height."""
    at = ground(px, py, 0)
    return max(0, -min(at)) < min(4 * CELL, 4 * CELL - max(at))


def flat(colour, edge):
    def pixel(px, py):
        at = face(px, py, 0)
        return CLEAR if at is None else edge if min(at) < 4 else colour
    return pixel


def block(top, edge, left, right, window=None):
    def pixel(px, py):
        at = face(px, py, CELL)
        if at:
            return edge if max(at) >= 4 * CELL - 4 else top
        if not inside(px, py):
            return CLEAR
        if px >= 16:
            return right
        down = py - px // 2                 # along the left face, from its top edge
        return window if window is not None and 4 <= px < 12 and 12 <= down < 20 else left
    return pixel


TILES = [
    flat(rgb(2, 4, 1), rgb(1, 3, 1)),
    flat(rgb(1, 3, 1), rgb(1, 2, 0)),
    block(rgb(5, 5, 2), rgb(7, 7, 3), rgb(3, 3, 1), rgb(2, 2, 1)),
    block(rgb(6, 4, 1), rgb(7, 6, 2), rgb(4, 2, 0), rgb(3, 1, 0)),
    block(rgb(3, 4, 3), rgb(5, 6, 3), rgb(2, 2, 2), rgb(1, 1, 1), rgb(7, 6, 0)),
]
FLIP = 0x80000000


def layer(number, name, z, cells, floor=False):
    return (' <layer id="%d" name="%s" width="%d" height="%d"%s>\n'
            '  <properties>\n%s   <property name="z" type="int" value="%d"/>\n  </properties>\n'
            '  <data encoding="csv">\n%s\n</data>\n </layer>\n'
            % (number, name, len(cells[0]), len(cells), ' offsety="%d"' % -z if z else "",
               '   <property name="floor" type="bool" value="true"/>\n' if floor else "", z,
               ",\n".join(",".join(map(str, row)) for row in cells)))


def write_map(folder, floor, blocks, upper, hero, walk):
    """hero: column, row. walk: column, row, columns, rows."""
    with open(os.path.join(HERE, folder, "world.tmx"), "w") as f:
        f.write('<?xml version="1.0" encoding="UTF-8"?>\n'
                '<map version="1.10" tiledversion="1.12.2" orientation="isometric" renderorder="right-down" '
                'width="%d" height="%d" tilewidth="32" tileheight="16" infinite="0" nextlayerid="5" nextobjectid="3">\n'
                ' <tileset firstgid="1" source="blocks.tsx"/>\n' % (len(floor[0]), len(floor)))
        f.write(layer(1, "floor", 0, floor, True) + layer(2, "blocks", 0, blocks) + layer(3, "upper", 16, upper))
        f.write(' <objectgroup id="4" name="places">\n'
                '  <properties>\n   <property name="z" type="int" value="0"/>\n  </properties>\n'
                '  <object id="1" name="hero" type="mover" x="%d" y="%d">\n   <point/>\n  </object>\n'
                '  <object id="2" name="walk" type="area" x="%d" y="%d" width="%d" height="%d"/>\n'
                ' </objectgroup>\n</map>\n' % tuple(CELL * n for n in hero + walk))


def room():
    size = 8
    floor = [[1 + (c + r) % 2 for c in range(size)] for r in range(size)]
    blocks = [[0] * size for _ in range(size)]
    upper = [[0] * size for _ in range(size)]
    for k in range(size):
        blocks[0][k] = 3
        blocks[k][0] = 3
    for c, r, n in ((0, 0, 3), (4, 0, 5), (0, 4, 5 | FLIP), (7, 0, 4), (0, 7, 4)):
        upper[r][c] = n
    for c, r, n in ((3, 4, 4), (4, 4, 5), (3, 5, 5 | FLIP)):
        blocks[r][c] = n
    upper[4][3] = 4
    write_map("fixed", floor, blocks, upper, (1, 3), (1, 3, 6, 1))


def land():
    """A wall all round, and a pillar in every fourth cell each way."""
    size = 24
    floor = [[1 + (c + r) % 2 for c in range(size)] for r in range(size)]
    blocks = [[0] * size for _ in range(size)]
    upper = [[0] * size for _ in range(size)]
    for k in range(size):
        blocks[0][k] = blocks[k][0] = blocks[size - 1][k] = blocks[k][size - 1] = 3
    for r in range(4, size - 1, 4):
        for c in range(4, size - 1, 4):
            blocks[r][c] = 4 if (c + r) & 4 else 5 | (FLIP if c & 8 else 0)
            upper[r][c] = 4 if (c + r) & 4 else 0
    write_map("scroll", floor, blocks, upper, (2, 2), (2, 2, 20, 20))


room()
land()

pixels = bytearray()
for py in range(SIZE):
    for t in TILES:
        pixels += bytes(t(px, py) for px in range(SIZE))
palette = [sp_gfx.c333_to_rgb(c) for c in sp_gfx.STD_PALETTE]
out = os.path.join(HERE, "art")
with open(os.path.join(out, "blocks.png"), "wb") as f:
    f.write(sp_gfx.write_png_indexed(SIZE * len(TILES), SIZE, pixels, palette, CLEAR))

with open(os.path.join(out, "blocks.tsx"), "w") as f:
    f.write('<?xml version="1.0" encoding="UTF-8"?>\n'
            '<tileset version="1.10" tiledversion="1.12.2" name="blocks" tilewidth="32" tileheight="32" '
            'tilecount="%d" columns="%d">\n'
            ' <grid orientation="isometric" width="32" height="16"/>\n'
            ' <image source="blocks.png" width="%d" height="32"/>\n</tileset>\n'
            % (len(TILES), len(TILES), SIZE * len(TILES)))


def walker():
    """24 x 32 pixels: a round body with the light from the left. Colours 4 to 12 and 14 of 16,
    because a sprite takes the low 4 bits, and 3 is clear there."""
    half = [3, 5, 6, 6, 6, 6, 5, 3, 4, 7, 9, 10, 11, 11, 12, 12, 12, 12, 12, 12, 12, 11, 11, 11, 10, 10, 9, 9, 8, 7, 5, 3]
    pixels = bytearray()
    for y, n in enumerate(half):
        row = bytearray([CLEAR]) * 24
        for x in range(12 - n, 12 + n):
            row[x] = 4 if x in (12 - n, 11 + n) else 5 + (x - (12 - n)) * 4 // n
        if y == 4:
            row[13] = row[16] = 14      # the eyes look to the right
        pixels += row
    return pixels


# the edge, then from light to dark, and the eyes
WALKER = {4: 0x24, 5: 0xFE, 6: 0xFD, 7: 0xF8, 8: 0xF4, 9: 0xD0, 10: 0xAC, 11: 0x88, 12: 0x64, 14: 0xFF}
with open(os.path.join(out, "walker.png"), "wb") as f:
    colours = [palette[WALKER.get(n, 0)] for n in range(256)]
    colours[CLEAR] = palette[CLEAR]
    f.write(sp_gfx.write_png_indexed(24, 32, walker(), colours, CLEAR))


def place(number, name, colour, members):
    return {"color": colour, "drawFill": True, "id": number, "members": members, "name": name,
            "type": "class", "useAs": ["object"]}


def number(name):
    return {"name": name, "type": "int", "value": 0}


project = {
    "automappingRulesFile": "", "commands": [], "extensionsPath": "extensions", "folders": ["."], "properties": [],
    "propertyTypes": [place(1, "area", "#ff40c0ff", []),
                      place(2, "mover", "#ffffc000", [number("palette"), number("pic")])],
}
# The layout that Tiled writes: sorted keys, and an empty list on two lines.
text = json.dumps(project, indent=4, sort_keys=True)
text = "\n".join(line if "[]" not in line else line.replace("[]", "[\n" + " " * (len(line) - len(line.lstrip())) + "]")
                 for line in text.split("\n"))
with open(os.path.join(out, "NAME.tiled-project"), "w") as f:
    f.write(text + "\n")
