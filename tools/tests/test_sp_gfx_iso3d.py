"""Tests for "sp.py gfx iso3d". Run "python3 -m unittest" in the tools folder.

Every map, tileset and project is written here. The outputs are decoded with
struct and compared with the map, by the layouts in docs/gfx.md.
"""

import contextlib
import io
import json
import os
import re
import struct
import sys
import tempfile
import unittest

TOOLS = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, TOOLS)

import sp_gfx  # noqa: E402

H, V, D, HEX = 0x80000000, 0x40000000, 0x20000000, 0x10000000
MIRROR, FLOOR = 1, 2
TILESET = '<tileset firstgid="1" name="t" tilewidth="32" tileheight="32" tilecount="%d" columns="1">' \
          '<image source="t.png" width="32" height="32"/></tileset>'


def prop(name, value, kind="int"):
    return '<property name="%s" type="%s" value="%s"/>' % (name, kind, value)


def layer(name, rows, *props, **kw):
    return ('<layer name="%s" width="%d" height="%d"><properties>%s</properties><data encoding="%s">\n%s\n</data></layer>'
            % (name, len(rows[0]), len(rows), "".join(props), kw.get("encoding", "csv"),
               ",\n".join(",".join(map(str, r)) for r in rows)))


def objects(name, body, *props):
    return '<objectgroup name="%s"><properties>%s</properties>%s</objectgroup>' % (name, "".join(props), body)


def point(name, x, y, attrs="", props=""):
    return ('<object id="7" name="%s" x="%s" y="%s" %s><properties>%s</properties><point/></object>'
            % (name, x, y, attrs, props))


def member(name, kind, value, enum=None):
    m = {"name": name, "type": kind, "value": value}
    if enum:
        m["propertyType"] = enum
    return m


def cls(name, *members, **kw):
    return {"id": 1, "name": name, "type": "class", "color": "#ff000000", "members": list(members),
            "useAs": kw.get("use", ["object"])}


def enum(name, values, flags=False, storage="string"):
    return {"id": 2, "name": name, "type": "enum", "values": values, "valuesAsFlags": flags, "storageType": storage}


class Base(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = tmp.name

    def path(self, name):
        return os.path.join(self.dir, name)

    def put(self, name, text):
        with open(self.path(name), "w", encoding="utf-8") as f:
            f.write(text)
        return self.path(name)

    def map(self, *body, **kw):
        size = kw.get("size", (2, 2))
        return self.put(kw.get("name", "m.tmx"),
                        '<?xml version="1.0" encoding="UTF-8"?>\n<map version="1.10" orientation="%s" width="%d" '
                        'height="%d" tilewidth="32" tileheight="16" infinite="%d">%s%s</map>\n'
                        % (kw.get("orientation", "isometric"), size[0], size[1], kw.get("infinite", 0),
                           kw.get("tileset", TILESET % kw.get("tiles", 300)), "".join(body)))

    def project(self, *types):
        return self.put("p.tiled-project", json.dumps({"folders": ["."], "propertyTypes": list(types)}))

    def run_gfx(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = sp_gfx.main(["iso3d"] + [str(a) for a in args])
        return code, out.getvalue(), err.getvalue()

    def ok(self, *args):
        code, out, err = self.run_gfx(*args)
        self.assertEqual((code, err), (0, ""))
        return out

    def fails(self, *args):
        before = sorted(os.listdir(self.dir))
        code, _, err = self.run_gfx(*args)
        self.assertEqual(code, 1, err)
        self.assertEqual(err.count("\n"), 1)
        self.assertEqual(sorted(os.listdir(self.dir)), before, "a refused map wrote a file")
        return err

    def get(self, name):
        with open(self.path(name), "rb") as f:
            return f.read()

    def blocks(self, name="m.blk"):
        return list(struct.iter_unpack("<hhhBB", self.get(name)))

    def defines(self, name="m.h"):
        return dict(re.findall(r"^#define (\w+) (.+)$", self.get(name).decode("ascii"), re.M))


class BlockTests(Base):
    def test_bytes(self):
        self.ok(self.map(layer("a", [[0, 0], [0, 3 | H]], prop("z", -2))))
        self.assertEqual(self.get("m.blk"), bytes.fromhex("1000 1000 feff 02 01"))

    def test_places_and_order_of_the_file(self):
        self.ok(self.map(layer("a", [[1, 0], [2, 256]]), layer("b", [[0, 5], [0, 0]])), "--cell", 10, "--step", 7)
        self.assertEqual(self.blocks(), [(0, 0, 0, 0, 0), (0, 10, 0, 1, 0), (10, 10, 0, 255, 0), (10, 0, 7, 4, 0)])

    def test_step_counts_tile_layers_only(self):
        rows = [[1, 0], [0, 0]]
        self.ok(self.map(layer("a", rows), objects("o", point("p", 0, 0)), layer("b", rows, prop("z", 100)), layer("c", rows)))
        self.assertEqual([b[2] for b in self.blocks()], [0, 100, 32])
        self.assertEqual(self.defines()["M_P_Z"], "16")

    def test_floor_property(self):
        self.ok(self.map(layer("a", [[1, 1 | H], [0, 0]], prop("floor", "true", "bool")),
                         layer("b", [[1, 0], [0, 0]], prop("floor", "false", "bool"))))
        self.assertEqual([b[4] for b in self.blocks()], [FLOOR, FLOOR | MIRROR, 0])
        self.assertIn("floor", self.fails(self.map(layer("a", [[1, 1], [1, 1]], prop("floor", "7", "bool")))))

    def test_depth(self):
        rows = [[1, 2], [3, 4]]
        path = self.map(layer("a", rows), layer("b", rows), layer("f", rows, prop("floor", "true", "bool"), prop("z", 90)))
        for depth in ((1, 1, 1), (-1, 2, 3), (0, 0, -128)):
            self.ok(path, "--depth=%d,%d,%d" % depth)
            got = self.blocks()
            self.assertEqual(len(got), 12)
            self.assertEqual([b[4] for b in got], [FLOOR] * 4 + [0] * 8)
            for part in (got[:4], got[4:]):
                keys = [sum(p * d for p, d in zip(b, depth)) for b in part]
                self.assertEqual(keys, sorted(keys))
        self.ok(path, "--depth", "0,0,0")
        self.assertEqual([b[3] for b in self.blocks()], [0, 1, 2, 3] * 3)
        self.assertEqual(self.run_gfx(path, "--depth", "1,1")[0], 2)
        self.assertEqual(self.run_gfx(path, "--depth", "1,1,128")[0], 2)

    def test_index(self):
        a = [[1, 0, 2], [0, 3, 0]]
        b = [[4, 0, 0], [0, 5, 6]]
        path = self.map(layer("a", a), layer("b", b), size=(3, 2))
        self.ok(path, "--index", "--depth", "0,0,-1")
        index = [v for v, in struct.iter_unpack("<H", self.get("m.idx"))]
        self.assertEqual(index, [0, 2, 2, 3, 3, 5, 6])
        got = self.blocks()
        for row in range(2):
            for column in range(3):
                k = row * 3 + column
                want = [t[row][column] - 1 for t in (b, a) if t[row][column]]
                cell = got[index[k]:index[k + 1]]
                self.assertEqual([c[3] for c in cell], want)
                self.assertTrue(all(c[:2] == (column * 16, row * 16) for c in cell))
        self.ok(path, "--out", self.path("other"))
        self.assertFalse(os.path.exists(self.path("other.idx")))

    def test_header(self):
        self.ok(self.map(layer("a", [[1, 0], [1, 1]]), name="my map-2.tmx"), "--cell", 8)
        text = self.get("my map-2.h").decode("ascii")
        self.assertIn("#ifndef MY_MAP_2_ISO3D_H\n#define MY_MAP_2_ISO3D_H\n", text)
        got = self.defines("my map-2.h")
        self.assertEqual({k: got[k] for k in got if "ISO3D" not in k},
                         {"MY_MAP_2_BLOCKS": "3", "MY_MAP_2_COLUMNS": "2", "MY_MAP_2_ROWS": "2", "MY_MAP_2_CELL": "8"})

    def test_same_output_twice(self):
        path = self.map(layer("a", [[1, 2], [3, 4]]), objects("o", point("p", 1, 2)))
        self.ok(path, "--index")
        first = [self.get("m" + e) for e in (".blk", ".h", ".idx")]
        self.ok(path, "--index")
        self.assertEqual([self.get("m" + e) for e in (".blk", ".h", ".idx")], first)

    def test_external_tilesets(self):
        os.mkdir(self.path("sets"))
        self.put("sets/a.tsx", '<tileset name="a" tilecount="2"><image source="a.png"/></tileset>')
        self.put("sets/b.tsx", '<tileset name="b" tilecount="2"><tile id="0"/><tile id="5"/></tileset>')
        two = '<tileset firstgid="1" source="sets/a.tsx"/><tileset firstgid="3" source="sets/b.tsx"/>'
        self.ok(self.map(layer("a", [[2, 3], [8, 0]]), tileset=two))
        self.assertEqual([b[3] for b in self.blocks()], [1, 2, 7])
        self.assertIn("column 1, row 1 has tile 4", self.fails(self.map(layer("a", [[1, 1], [1, 4]]), tileset=two)))
        gone = '<tileset firstgid="1" source="sets/gone.tsx"/>'
        self.assertIn("gone.tsx: no such file", self.fails(self.map(layer("a", [[1, 1], [1, 1]]), tileset=gone)))

    def test_refused_cells(self):
        for bad, text in ((1 | V, "flipped vertically or rotated"), (1 | D, "flipped vertically or rotated"),
                          (1 | HEX, "flipped vertically or rotated"), (301, "not in a tileset"),
                          (257, "picture 256"), (1 << 32 | 1, "not in a tileset")):
            err = self.fails(self.map(layer("top", [[1, 1], [bad, 1]])))
            self.assertIn(text, err, bad)
            self.assertIn("m.tmx: layer 'top', cell at column 0, row 1", err)

    def test_refused_maps(self):
        good = layer("a", [[1, 1], [1, 1]])
        self.assertIn("orthogonal", self.fails(self.map(good, orientation="orthogonal")))
        self.assertIn("staggered", self.fails(self.map(good, orientation="staggered")))
        self.assertIn("infinite", self.fails(self.map(good, infinite=1)))
        self.assertIn("layer 'a'", self.fails(self.map(layer("a", [["eJxjYGAAAAAEAAE="] * 2] * 2, encoding="base64"))))
        self.assertIn("CSV", self.fails(self.map(layer("a", [[1, 1], [1, 1]], encoding="base64"))))
        self.assertIn("group 'g'", self.fails(self.map('<group name="g">%s</group>' % good)))
        self.assertIn("no tile layer", self.fails(self.map()))
        self.assertIn("no tileset", self.fails(self.map(good, tileset="")))
        self.assertIn("is 1x1, but the map is 2x2", self.fails(self.map(layer("a", [[1]]))))
        self.assertIn("property z", self.fails(self.map(layer("a", [[1, 1], [1, 1]], prop("z", "1.5", "float")))))
        self.assertIn("start with a letter", self.fails(self.map(good, name="1st.tmx")))

    def test_numbers_that_do_not_fit(self):
        rows = [[1, 1], [1, 1]]
        self.ok(self.map(layer("a", rows)), "--cell", 32767)
        self.assertEqual(self.blocks()[3][:2], (32767, 32767))
        self.assertIn("z is 40000", self.fails(self.map(layer("a", rows, prop("z", 40000)))))
        self.assertIn("column 2, row 0: x is 40000", self.fails(self.map(layer("a", [[1, 1, 1]]), size=(3, 1)), "--cell", 20000))
        full = [[1] * 256 for _ in range(256)]
        self.assertIn("65536 blocks", self.fails(self.map(layer("a", full), size=(256, 256))))
        full[0][0] = 0
        self.ok(self.map(layer("a", full), size=(256, 256)), "--index")
        self.assertEqual(len(self.get("m.blk")), 65535 * 8)
        self.assertEqual(struct.unpack("<H", self.get("m.idx")[-2:]), (65535,))


class ObjectTests(Base):
    GROUND = layer("a", [[1, 1], [1, 1]])

    def test_places(self):
        body = (point("start", 24, 8) + point("guard", 0, 0) + point("guard", 16.4, 31.6)
                + '<object id="3" name="Way out" x="8" y="0" width="16" height="12"/>' + point("", 1, 1))
        out = self.ok(self.map(self.GROUND, objects("o", body, prop("z", 5))), "--cell", 32)
        self.assertIn("1 objects have no name", out)
        got = {k: v for k, v in self.defines().items() if k.startswith(("M_S", "M_G", "M_W"))}
        self.assertEqual(got, {
            "M_START_COUNT": "1", "M_START_X": "48", "M_START_Y": "16", "M_START_Z": "5", "M_START_LIST": "{ 48, 16, 5 }",
            "M_GUARD_COUNT": "2", "M_GUARD_LIST": "{ 0, 0, 5 }, { 33, 63, 5 }",
            "M_WAY_OUT_COUNT": "1", "M_WAY_OUT_X": "16", "M_WAY_OUT_Y": "0", "M_WAY_OUT_Z": "5",
            "M_WAY_OUT_XSIZE": "32", "M_WAY_OUT_YSIZE": "24", "M_WAY_OUT_LIST": "{ 16, 0, 5, 32, 24 }"})

    def test_refused(self):
        for body, text in (
                ('<object id="4" name="e" x="0" y="16"><ellipse/></object>', "object 4 'e' at column 0, row 1 has the shape ellipse"),
                ('<object id="4" name="e" x="0" y="0"><polygon points="0,0 1,1"/></object>', "polygon"),
                ('<object id="4" name="e" x="0" y="0" gid="1"/>', "has the shape tile"),
                ('<object id="4" name="e" x="0" y="0" width="2" height="2" rotation="45"/>', "rotated"),
                ('<object id="4" name="e" x="nan" y="0"/>', "not a number"),
                ('<object id="4" name="e" x="inf" y="0"/>', "not a number"),
                ('<object id="4" template="a.tx" x="0" y="0"/>', "template"),
                (point("e", 999999, 0), "x is 999999"),
                (point("...", 0, 0), "no letter or digit"),
                (point("a b", 0, 0) + point("a-b", 0, 0), "'a b' and 'a-b'"),
                (point("a", 0, 0) + '<object id="4" name="a" x="0" y="0" width="2" height="2"/>', "rectangle in another")):
            self.assertIn(text, self.fails(self.map(self.GROUND, objects("o", body))), body)

    def test_members(self):
        project = self.project(
            enum("Way", ["north", "east", "south"]), enum("Doors", ["a", "b", "c"], flags=True),
            enum("Kind", ["x", "y"], storage="int"),
            cls("guard", member("speed", "int", 3), member("awake", "bool", True), member("way", "string", "east", "Way"),
                member("doors", "string", "a,c", "Doors"), member("kind", "int", 1, "Kind")))
        own = (prop("speed", -4) + prop("awake", "false", "bool")
               + '<property name="way" propertytype="Way" value="south"/><property name="doors" propertytype="Doors" value="b,c"/>'
               + '<property name="kind" type="int" propertytype="Kind" value="0"/>')
        path = self.map(self.GROUND, objects("o", point("one", 0, 0, 'type="guard"') + point("two", 0, 0, 'class="guard"', own)
                                             + point("two", 0, 0, 'type="guard"') + point("plain", 0, 0)))
        self.ok(path, "--project", project)
        got = self.defines()
        want = {"SPEED": "3", "AWAKE": "1", "WAY": "1", "DOORS": "5", "KIND": "1"}
        self.assertEqual({k: got["M_ONE_" + k] for k in want}, want)
        self.assertEqual({k: got["M_TWO_%s_LIST" % k] for k in want},
                         {"SPEED": "-4, 3", "AWAKE": "0, 1", "WAY": "2, 1", "DOORS": "6, 5", "KIND": "0, 1"})
        self.assertNotIn("M_TWO_SPEED", got)
        self.assertEqual(got["M_TWO_LIST"], "{ 0, 0, 16 }, { 0, 0, 16 }")
        self.assertIn("give --project", self.ok(path))
        self.assertNotIn("M_ONE_SPEED", self.defines())

    def test_refused_classes(self):
        project = self.project(enum("Way", ["north"]), cls("a", member("m", "float", 1.5)), cls("b", member("way", "string", "up", "Way")),
                               cls("c", member("list", "int", 1)), cls("map only", use=["map"]), cls("d"), cls("e", member("n", "int", 1)))
        for attrs, props, text in (
                ('type="nobody"', "", "object 7 'p' at column 1, row 0 has class 'nobody', and p.tiled-project has no such class"),
                ('type="map only"', "", "has no such class"),
                ('type="a"', "", "member 'm' of class 'a' is a float"),
                ('type="b"', "", "is 'up', which the enum Way does not have"),
                ('type="c"', "", "make the name M_P_LIST"),
                ('type="e"', prop("n", "1.5"), "not a whole number")):
            err = self.fails(self.map(self.GROUND, objects("o", point("p", 16, 0, attrs, props))), "--project", project)
            self.assertIn(text, err)
        err = self.fails(self.map(self.GROUND, objects("o", point("", 16, 0, 'type="nobody"'))), "--project", project)
        self.assertIn("no such class", err)
        err = self.fails(self.map(self.GROUND, objects("o", point("p", 0, 0, 'type="d"') + point("p", 0, 0))), "--project", project)
        self.assertIn("class 'd' in one place and '' in another", err)

    def test_bad_project(self):
        path = self.map(self.GROUND)
        self.assertIn("no such file", self.fails(path, "--project", self.path("gone")))
        for text in ("{", "[]", '{"propertyTypes": [{"type": "class", "useAs": ["object"]}]}'):
            bad = self.put("bad.tiled-project", text)
            self.assertIn("is not a .tiled-project file", self.fails(path, "--project", bad))


if __name__ == "__main__":
    unittest.main()
