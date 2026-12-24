#!/usr/bin/env python3
"""Draws every sprite into ../assets as 16-color PNGs. Run: python3 make_sprites.py

Ground tiles are 32x16 diamonds. Objects are 32x32, standing on a diamond that
fills their bottom 16 rows. Light comes from the left.
"""
import math
import random
import re
from pathlib import Path

from PIL import Image, ImageDraw

HERE = Path(__file__).parent
OUT = HERE.parent / "assets"
PAL = {name: tuple(int(rgb[i:i + 2], 16) for i in (0, 2, 4)) + (255,)
       for name, rgb in re.findall(r"#define PAL_(\w+)\s+0x([0-9A-F]{6})",
                                   (HERE.parent / "src/palette.h").read_text())}
CLEAR = (0, 0, 0, 0)


def save(img, name):
    """Save with an exact palette, so the N64 tools never pick new colors."""
    colors = sorted(set(img.getdata()) - {CLEAR})
    assert len(colors) <= 15, f"{name}: {len(colors)} colors plus clear, limit is 16"
    table = [CLEAR] + colors
    out = Image.new("P", img.size)
    out.putpalette([c for color in table for c in color[:3]])
    out.putdata([table.index(p) for p in img.getdata()])
    out.save(OUT / f"{name}.ci4.png", transparency=0, bits=4)


def ground(shade):
    """Fill a diamond by calling shade(u, v, px, py); u runs right-down, v left-down."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    for py in range(15):
        half = 2 * (py + 1) if py < 8 else 2 * (15 - py)
        for px in range(16 - half, 16 + half):
            a, b = (px + 0.5 - 16) / 16, (py + 0.5) / 7.5
            color = shade((a + b) / 2, (b - a) / 2, px, py)
            if color:
                img.putpixel((px, py), PAL[color])
    return img


def speckle(base, specks, seed, amount):
    rng = random.Random(seed)
    spots = {(rng.randrange(32), rng.randrange(16)): rng.choice(specks) for _ in range(amount)}
    return lambda u, v, px, py: spots.get((px, py), base)


def ocean(u, v, px, py):
    return "OCEAN_LT" if py % 5 == 2 and (px + py * 3) % 16 < 5 else "OCEAN"


def field(u, v, px, py):
    return "FIELD" if int(v * 6) % 2 == 0 else "FIELD_DK"


# Which way each river or road bit runs: +x, -x, +y, -y. Must match map_view.c.
SIDES = [(1, 0.5), (0, 0.5), (0.5, 1), (0.5, 0)]


def path(mask, bands):
    """A line from the center to each side in the mask; bands are (width, color)."""
    def shade(u, v, px, py):
        best = math.hypot(u - 0.5, v - 0.5)
        for bit, (eu, ev) in enumerate(SIDES):
            if mask >> bit & 1:
                du, dv = eu - 0.5, ev - 0.5
                t = max(0, min(1, ((u - 0.5) * du + (v - 0.5) * dv) / 0.25))
                best = min(best, math.hypot(u - 0.5 - t * du, v - 0.5 - t * dv))
        return next((color for width, color in bands if best < width), None)
    return shade


RIVER = [(0.06, "RIVER_LT"), (0.17, "RIVER"), (0.22, "SAND_DK")]
ROAD = [(0.08, "ROAD"), (0.13, "ROAD_DK")]


def cursor(color):
    """A bright diamond outline with a dark line inside, to show on any ground."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    for py in range(15):
        half = 2 * (py + 1) if py < 8 else 2 * (15 - py)
        for i in range(5):
            for px in (16 - half + i, 15 + half - i):
                if (16 - px) * (px - 15) <= 0 or half > i:
                    img.putpixel((px, py), PAL[color if i < 3 else "INK"])
    return img


def mark(color, width=2):
    """A thin diamond outline, for land that is worked or wants work."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    for py in range(1, 14):
        half = 2 * (py + 1) - 3 if py < 8 else 2 * (15 - py) - 3
        for i in range(width + (width > 1)):
            for px in (16 - half + i, 15 + half - i):
                if half > i:
                    img.putpixel((px, py), PAL[color if i < width else "INK"])
    return img


class Obj:
    """A 32x32 sprite drawn from boxes and roofs placed on the tile."""

    def __init__(self):
        self.img = Image.new("RGBA", (32, 32), CLEAR)
        self.draw = ImageDraw.Draw(self.img)

    def at(self, u, v, h=0):
        return (round(15.5 + (u - v) * 15), round(16 + (u + v) * 7 - h))

    def poly(self, color, *points):
        self.draw.polygon([self.at(*p) for p in points], fill=PAL[color])

    def pave(self, color, inset=0.0):
        a, b = inset, 1 - inset
        self.poly(color, (a, a), (b, a), (b, b), (a, b))

    def walls(self, u0, v0, u1, v1, h, light, dark):
        self.poly(light, (u0, v1), (u1, v1), (u1, v1, h), (u0, v1, h))
        self.poly(dark, (u1, v0), (u1, v1), (u1, v1, h), (u1, v0, h))

    def house(self, u0, v0, u1, v1, h, roof, walls, tiles, along_u=True):
        light, dark = walls
        top, side = tiles
        self.walls(u0, v0, u1, v1, h, light, dark)
        um, vm, r = (u0 + u1) / 2, (v0 + v1) / 2, h + roof
        if along_u:
            self.poly(side, (u0, v0, h), (u1, v0, h), (u1, vm, r), (u0, vm, r))
            self.poly(dark, (u1, v0, h), (u1, v1, h), (u1, vm, r))
            self.poly(top, (u0, v1, h), (u1, v1, h), (u1, vm, r), (u0, vm, r))
        else:
            self.poly(top, (u0, v0, h), (u0, v1, h), (um, v1, r), (um, v0, r))
            self.poly(light, (u0, v1, h), (u1, v1, h), (um, v1, r))
            self.poly(side, (u1, v0, h), (u1, v1, h), (um, v1, r), (um, v0, r))

    def tower(self, u0, v0, u1, v1, h, walls, top):
        self.walls(u0, v0, u1, v1, h, *walls)
        self.poly(top, (u0, v0, h), (u1, v0, h), (u1, v1, h), (u0, v1, h))

    def dot(self, color, u, v, h):
        x, y = self.at(u, v, h)
        self.draw.point([(x, y), (x, y - 1)], fill=PAL[color])


WOOD, WALL, STONE = ("WOOD", "WOOD_DK"), ("WALL", "WALL_DK"), ("STONE", "STONE_DK")
THATCH, ROOF = ("THATCH", "THATCH_DK"), ("ROOF", "ROOF_DK")


def by_depth(items):
    return sorted(items, key=lambda i: i[0] + i[1])


def huts(seed):
    o, rng = Obj(), random.Random(seed + 10)
    spots = [(0.10, 0.12), (0.58, 0.16), (0.16, 0.60), (0.60, 0.60)]
    for i, (u, v) in enumerate(by_depth(rng.sample(spots, 3))):
        o.house(u, v, u + 0.28, v + 0.26, 3, 4, WOOD, ROOF if i == 1 else THATCH, rng.random() < 0.5)
    return o.img


def houses(seed):
    o, rng = Obj(), random.Random(seed + 20)
    o.pave("SAND_DK", 0.04)
    for u, v in by_depth([(0.08, 0.08), (0.54, 0.08), (0.08, 0.54), (0.54, 0.54)]):
        h = rng.choice([4, 5, 6])
        along = rng.random() < 0.5
        o.house(u, v, u + 0.38, v + 0.36, h, 4, WALL, ROOF if rng.random() < 0.75 else THATCH, along)
        o.dot("WOOD_DK", u + 0.18, v + 0.36, 1)
    return o.img


def dense(seed):
    o, rng = Obj(), random.Random(seed + 30)
    o.pave("STONE_DK")
    tall = seed % 4
    for i, (u, v) in enumerate(by_depth([(0.03, 0.03), (0.52, 0.03), (0.03, 0.52), (0.52, 0.52)])):
        if i == tall and i < 3:
            o.tower(u + 0.06, v + 0.06, u + 0.36, v + 0.36, 15, STONE, "SNOW")
            o.dot("WOOD_DK", u + 0.21, v + 0.36, 10)
            continue
        h = rng.choice([7, 8, 9])
        o.house(u, v, u + 0.45, v + 0.44, h, 4, WALL if rng.random() < 0.6 else STONE, ROOF, rng.random() < 0.5)
        for k in (0.12, 0.30):
            o.dot("WOOD_DK", u + k, v + 0.44, 2)
            o.dot("WOOD_DK", u + k, v + 0.44, 5)
    return o.img


def scaffold():
    o = Obj()
    o.pave("SAND_DK", 0.06)
    corners = [(0.15, 0.15), (0.85, 0.15), (0.15, 0.85), (0.85, 0.85)]
    for h in (5, 10):
        for a, b in ((0, 1), (0, 2), (1, 3), (2, 3)):
            o.draw.line([o.at(*corners[a], h), o.at(*corners[b], h)], fill=PAL["WOOD"])
    for c in corners:
        o.draw.line([o.at(*c), o.at(*c, 12)], fill=PAL["WOOD_DK"])
    return o.img


def forest():
    o, rng = Obj(), random.Random(3)
    spots = [(0.2 + 0.3 * i + rng.uniform(-.06, .06), 0.2 + 0.3 * j + rng.uniform(-.06, .06))
             for i in range(3) for j in range(3)]
    for u, v in by_depth(spots):
        x, y = o.at(u, v)
        o.draw.line([(x, y), (x, y - 2)], fill=PAL["WOOD_DK"])
        o.draw.polygon([(x - 3, y - 2), (x, y - 10), (x, y - 2)], fill=PAL["FOREST_LT"])
        o.draw.polygon([(x, y - 10), (x + 3, y - 2), (x, y - 2)], fill=PAL["FOREST_DK"])
        o.draw.line([(x, y - 9), (x, y - 2)], fill=PAL["FOREST"])
    return o.img


def hills():
    o = Obj()
    for cx, base, w, h in ((11, 24, 8, 8), (21, 25, 8, 10), (15, 28, 9, 7)):
        o.draw.pieslice([cx - w, base - h, cx + w, base + h], 180, 360, fill=PAL["HILL_DK"])
        o.draw.pieslice([cx - w, base - h, cx + w - 5, base + h], 180, 360, fill=PAL["HILL"])
    return o.img


def mountain():
    o = Obj()
    for x, y, w, h in ((21, 26, 10, 18), (12, 28, 11, 24)):
        o.draw.polygon([(x - w, y), (x, y - h), (x + 2, y + 1)], fill=PAL["ROCK"])
        o.draw.polygon([(x, y - h), (x + w, y), (x + 2, y + 1)], fill=PAL["ROCK_DK"])
        o.draw.polygon([(x - 3, y - h + 7), (x, y - h), (x + 3, y - h + 6), (x, y - h + 8)], fill=PAL["SNOW"])
    return o.img


# --- What workers build ---

def farm():
    o = Obj()
    for u, v in ((0.1, 0.55), (0.1, 0.8), (0.35, 0.9)):
        x, y = o.at(u, v)
        o.draw.line([(x, y), (x, y - 3)], fill=PAL["WOOD_DK"])
    a, b = o.at(0.1, 0.55, 2), o.at(0.1, 0.8, 2)
    o.draw.line([a, b, o.at(0.35, 0.9, 2)], fill=PAL["WOOD"])
    o.house(0.45, 0.15, 0.85, 0.5, 5, 5, WOOD, THATCH)
    x, y = o.at(0.75, 0.75)
    o.draw.pieslice([x - 4, y - 5, x + 3, y + 4], 180, 360, fill=PAL["THATCH"])
    o.draw.line([(x + 2, y - 2), (x + 3, y - 1)], fill=PAL["THATCH_DK"])
    return o.img


def mine():
    o = Obj()
    o.img.alpha_composite(hills())
    d = o.draw
    d.rectangle([12, 21, 19, 27], fill=PAL["INK"])
    d.line([(11, 27), (11, 20), (20, 20), (20, 27)], fill=PAL["WOOD"])
    d.line([(12, 21), (19, 21)], fill=PAL["WOOD_DK"])
    d.line([(15, 27), (12, 30)], fill=PAL["STEEL_DK"])
    d.line([(18, 27), (15, 30)], fill=PAL["STEEL_DK"])
    d.rectangle([22, 26, 26, 28], fill=PAL["WOOD_DK"])
    d.line([(22, 25), (26, 25)], fill=PAL["ROCK"])
    return o.img


def lumber():
    o = Obj()
    for u, v in ((0.2, 0.2), (0.5, 0.15), (0.2, 0.5), (0.8, 0.2)):
        x, y = o.at(u, v)
        o.draw.line([(x, y), (x, y - 2)], fill=PAL["WOOD_DK"])
        o.draw.polygon([(x - 3, y - 2), (x, y - 10), (x, y - 2)], fill=PAL["FOREST_LT"])
        o.draw.polygon([(x, y - 10), (x + 3, y - 2), (x, y - 2)], fill=PAL["FOREST_DK"])
    for y, xs in ((28, (13, 16, 19)), (25, (14, 17))):
        for x in xs:
            o.draw.rectangle([x, y - 2, x + 2, y], fill=PAL["WOOD"])
            o.draw.point((x + 1, y - 1), fill=PAL["THATCH"])
            o.draw.line([(x + 2, y - 2), (x + 2, y)], fill=PAL["WOOD_DK"])
    return o.img


def fishery():
    o = Obj()
    o.house(0.1, 0.35, 0.45, 0.7, 4, 4, WOOD, THATCH)
    d = o.draw
    d.polygon([(16, 25), (27, 24), (25, 28), (18, 28)], fill=PAL["WOOD_DK"])
    d.line([(16, 25), (27, 24)], fill=PAL["WOOD"])
    d.line([(21, 25), (21, 14)], fill=PAL["WOOD_DK"])
    d.polygon([(22, 14), (22, 22), (27, 22)], fill=PAL["SNOW"])
    d.polygon([(20, 16), (20, 22), (17, 22)], fill=PAL["WALL_DK"])
    return o.img


def clash():
    """Blades meeting, shown where a fight happens."""
    o, d = Obj(), None
    d = o.draw
    points = []
    for i in range(16):
        r = 11 if i % 2 == 0 else 5
        points.append((15.5 + r * math.cos(i * math.pi / 8), 16 + r * 0.9 * math.sin(i * math.pi / 8)))
    d.polygon(points, fill=PAL["BANNER"])
    d.polygon([(15.5 + (x - 15.5) * 0.65, 16 + (y - 16) * 0.65) for x, y in points], fill=PAL["CURSOR"])
    d.line([(9, 22), (22, 9)], fill=PAL["INK"], width=3)
    d.line([(22, 22), (9, 9)], fill=PAL["INK"], width=3)
    d.line([(9, 22), (22, 9)], fill=PAL["STEEL"])
    d.line([(22, 22), (9, 9)], fill=PAL["STEEL"])
    return o.img


# --- Units ---
# Small figures drawn pixel by pixel, lit from the left like the buildings. A
# unit is a few of them standing on the tile, back to front.
INKS = {"h": "STEEL", "H": "STEEL_DK", "s": "SKIN", "S": "SKIN_DK", "w": "WOOD", "W": "WOOD_DK",
        "c": "HORSE", "C": "HORSE_DK", "l": "SNOW", "L": "WALL_DK", "k": "INK", "y": "THATCH", "x": "SHADOW"}

FIGURES = {
    "warrior": """
....wW...
.WW.wWh..
.sS..Wh..
.sS..W...
ttTTsW...
ttTTsW...
ttTT.W...
yyTT.....
.w.W.....
.w.W.....""",
    "archer": """
.tT..W...
ttTT..W..
.sS...hW.
.sS..h.W.
yyWsshhW.
yyWW.h.W.
yyWW..hW.
.yW...W..
.w.W.W...
.w.W.....""",
    "spearman": """
......h..
......h..
.hH...W..
hhHH..W..
.sS...W..
ttTTT.W..
tltTTsW..
tltTT.W..
ttTTT.W..
.tTT..W..
.w.W..W..""",
    "swordsman": """
.hH...h..
hhHH..h..
.sS...h..
.sS..Ch..
ttTTT.h..
tlTThsW..
tlTTH.W..
ttTTH....
.tTH.....
.H.H.....
.W.W.....""",
    "pikeman": """
......h..
.....hhH.
......W..
.yyyy.W..
hhhHHHW..
.sS...W..
hhHH..W..
ttTTssW..
ttTT..W..
hhHH..W..
.t.T..W..
.W.W..W..""",
    "musketeer": """
.kk...h..
kkkkk.h..
.sS...W..
.sS..WW..
ttTT.W...
tlTTsW...
tlTTsW...
ttTTW....
.l.L.....
.l.L.....
.k.k.....""",
    "scout": """
.WWW.....
WWWWW....
.sS......
.sS..W...
yyTTsW...
yyTT.W...
tyTT.W...
ttTT.W...
.w.W.W...
.w.W.W...
.W.W.....""",
    "worker": """
.yyW.....
yyyWW....
.sS..hhH.
.sS.h.W..
llLL.W...
tlLTsW...
ttTTW....
ttTW.....
.w.W.....
.w.W.....
.W.W.....""",
    "walker": """
.WWW.....
.sS......
.sS......
ttTT.....
ttTTs....
ttTT.....
ttTTT....
.ttTT....
.w.W.....
.W.W.....""",
    "leader": """
.WWW...W
WWWWW..W
.sSS...W
.sS....W
ttTT...W
ttTTTsSW
ttTT...W
ttTT...W
.tTT...W
.w.W...W
.w.W...W
.W.W....""",
    "carrier": """
.kkk....
.sSk....
.sSyyy..
llLyyyy.
llLLyyy.
slLLyy..
llLL....
llLLL...
lllLL...
.w.W....""",
    "child": """
.yy.
.sS.
ttTT
ttTT
.tT.
.w.W""",
    "pack ox": """
......yyyyWW......
.....tyyyWWWT.....
.....ttyyWWTT.....
l.l..tttttTTTT....
cccccttttTTTTTcC..
ccccccttttTTTccCC.
lccccccccccccCCC.C
.ll.ccccccccCCCC.C
....ccccccCCCCCC..
....cc.CC..cc.CC..
....cc.CC..cc.CC..
....kk.kk..kk.kk..""",
    "horseman": """
.......WW.......
.......sS.....h.
.......sS....W..
.cC...ttTT..W...
cccC..ttTTsW....
cc.cC.tTTW......
.c.ccccTTccC....
...cccccTTccC...
...cccccccCCCc..
...cc.....CC.C..
...c.c...C.C..C.
...c.c...C.C....
..C..C...C.C....""",
    "knight": """
......hH.......h
......hhH.....W.
......sS.....W..
.hH..hhHH...W...
hhhH.tlTT..W....
hh.hHtlTTsW.....
.h.htttTT.tT....
...tttttTTttT...
...tttttTTTTTc..
...tt.....TT.C..
...t.c...T.C..C.
...c.c...C.C....
..C..C...C.C....""",
    "cavalry": """
.......kk.......
......kkkk....h.
.......sS....h..
.cC...ttTT..h...
cccC..tlTTsh....
cc.cC.tlTT.y....
.c.cccctTTcC....
...ccccyTTccC...
...cccccccCCCc..
...cc.....CC.C..
...c.c...C.C..C.
...c.c...C.C....
..C..C...C.C....""",
}


def paint(img, name, x, y, team):
    """Draw a figure with the middle of its feet at x, y, on a small shadow."""
    rows = FIGURES[name].strip("\n").split("\n")
    width = max(map(len, rows))
    inks = INKS | {"t": f"TEAM{team}", "T": f"TEAM{team}_DK"}
    half = width // 3
    for sx in range(-half, half + 3):
        for sy in range(-1, 2):
            if abs(sy) * 2 + abs(sx - 1) <= half + 2:
                img.putpixel((x + sx, y + sy), PAL["SHADOW"])
    left, top = x - (width // 2 if width > 10 else 2), y - len(rows) + 1
    for row, line in enumerate(rows):
        for col, ink in enumerate(line):
            if ink != "." and 0 <= left + col < 32 and 0 <= top + row < 32:
                img.putpixel((left + col, top + row), PAL[inks[ink]])


def squad(name, team, spots):
    o = Obj()
    for x, y in spots:
        paint(o.img, name, x, y, team)
    return o.img


FOOT = [(16, 20), (8, 24), (22, 25), (14, 28)]
PAIR = [(18, 21), (12, 28)]


def wheel(o, u, v, h, r):
    x, y = o.at(u, v, h)
    o.draw.ellipse([x - r + 1, y - r, x + r - 1, y + r], fill=PAL["WOOD_DK"])
    o.draw.ellipse([x - r + 2, y - r + 1, x + r - 3, y + r - 1], fill=PAL["WOOD"])
    o.draw.point([(x - 1, y)], fill=PAL["INK"])


def settler(team):
    """A family on the move, leading an ox loaded with all they own."""
    o = Obj()
    paint(o.img, "pack ox", 19, 21, team)
    paint(o.img, "carrier", 23, 27, team)
    paint(o.img, "leader", 7, 26, team)
    paint(o.img, "child", 15, 29, team)
    return o.img


def catapult(team):
    o = Obj()
    o.poly("SHADOW", (0.15, 0.2), (0.95, 0.2), (0.95, 0.8), (0.15, 0.8))
    wheel(o, 0.3, 0.25, 3, 3)
    o.walls(0.15, 0.28, 0.85, 0.36, 5, "WOOD", "WOOD_DK")
    o.walls(0.15, 0.6, 0.85, 0.68, 5, "WOOD", "WOOD_DK")
    for v in (0.32, 0.64):
        o.draw.line([o.at(0.4, v, 5), o.at(0.55, v, 14)], fill=PAL["WOOD_DK"], width=2)
        o.draw.line([o.at(0.75, v, 5), o.at(0.55, v, 14)], fill=PAL["WOOD"])
    o.draw.line([o.at(0.55, 0.32, 14), o.at(0.55, 0.64, 14)], fill=PAL["THATCH"], width=2)
    o.draw.line([o.at(0.75, 0.5, 5), o.at(0.2, 0.5, 18)], fill=PAL["THATCH"], width=2)
    x, y = o.at(0.2, 0.5, 19)
    o.draw.ellipse([x - 2, y - 2, x + 2, y + 1], fill=PAL["STONE"])
    o.draw.line([(x, y + 1), (x + 2, y + 1)], fill=PAL["STONE_DK"])
    wheel(o, 0.3, 0.72, 3, 3)
    wheel(o, 0.72, 0.72, 3, 3)
    paint(o.img, "warrior", 5, 28, team)
    return o.img


def cannon(team):
    o = Obj()
    o.poly("SHADOW", (0.2, 0.25), (0.95, 0.25), (0.95, 0.75), (0.2, 0.75))
    wheel(o, 0.55, 0.28, 4, 4)
    o.draw.line([o.at(0.95, 0.5, 1), o.at(0.5, 0.5, 6)], fill=PAL["WOOD_DK"], width=3)
    a, b = o.at(0.72, 0.5, 7), o.at(0.2, 0.5, 5)
    o.draw.line([a, b], fill=PAL["STEEL_DK"], width=4)
    o.draw.line([(a[0], a[1] - 1), (b[0], b[1] - 1)], fill=PAL["STEEL"], width=2)
    o.draw.ellipse([b[0] - 2, b[1] - 3, b[0] + 1, b[1] + 2], fill=PAL["INK"])
    wheel(o, 0.55, 0.74, 4, 4)
    paint(o.img, "musketeer", 24, 28, team)
    return o.img


# Boats sail toward the lower right. All of these are in pixels.
def hull(o, deck, side, rail, planks=("WOOD", "WOOD_DK", "THATCH_DK")):
    """A hull on the water: the wake, the side we see, the deck, the rail."""
    o.draw.line([(side[-1][0] - 3, side[-1][1] + 1), (side[-2][0] + 3, side[-2][1] + 2)], fill=PAL["OCEAN_LT"], width=2)
    o.draw.polygon(side, fill=PAL[planks[1]])
    o.draw.polygon(deck, fill=PAL[planks[2]])
    o.draw.line(rail, fill=PAL[planks[0]], width=2)


def sail(o, mast, top, foot, left, right, team=None, cloth=("SNOW", "WALL_DK")):
    """A square sail that bellies toward the bow, with a band in the team's color."""
    o.draw.line([(mast, top - 2), (mast, foot + 4)], fill=PAL["WOOD_DK"])
    o.draw.polygon([(left, top), (right, top + 3), (right + 1, foot + 2), (left + 1, foot - 1)], fill=PAL[cloth[0]])
    o.draw.line([(left, top), (left + 1, foot - 1)], fill=PAL[cloth[1]])
    o.draw.line([(left + 1, foot - 1), (right + 1, foot + 2)], fill=PAL[cloth[1]])
    if team is not None:
        middle = (top + foot) // 2
        o.draw.line([(left + 1, middle - 1), (right, middle + 2)], fill=PAL[f"TEAM{team}"], width=3)


def pennant(o, x, y, team):
    o.draw.polygon([(x, y), (x + 5, y + 1), (x, y + 3)], fill=PAL[f"TEAM{team}"])


def galley(team):
    """Broad and round, with bales on deck."""
    o = Obj()
    hull(o, [(4, 15), (10, 13), (22, 18), (28, 23), (21, 24), (6, 19)],
         [(4, 15), (6, 19), (20, 24), (28, 22), (24, 28), (18, 29), (8, 25), (5, 21)],
         [(4, 15), (6, 19), (20, 24), (28, 22)])
    o.draw.rectangle([9, 15, 11, 17], fill=PAL["THATCH"])
    o.draw.rectangle([20, 19, 22, 21], fill=PAL["THATCH"])
    sail(o, 15, 4, 16, 9, 20, team)
    return o.img


def war_galley(team):
    """Long and low: oars, a row of shields, and a ram."""
    o = Obj()
    for x in range(7, 24, 3):
        o.draw.line([(x, 20 + (x - 7) // 3), (x - 3, 25 + (x - 7) // 3)], fill=PAL["THATCH"])
    hull(o, [(2, 13), (7, 12), (24, 20), (29, 25), (22, 24), (5, 17)],
         [(2, 11), (5, 17), (22, 24), (28, 24), (31, 28), (22, 28), (7, 22), (3, 17)],
         [(2, 11), (5, 17), (22, 24), (28, 24)])
    o.draw.line([(27, 27), (31, 28)], fill=PAL["STEEL"], width=2)
    for x in range(7, 23, 3):
        y = 18 + (x - 7) * 7 // 17
        o.draw.rectangle([x, y, x + 1, y + 2], fill=PAL[f"TEAM{team}"])
        o.draw.point([(x + 1, y + 2)], fill=PAL[f"TEAM{team}_DK"])
    sail(o, 15, 4, 14, 10, 20, None, (f"TEAM{team}", f"TEAM{team}_DK"))
    o.draw.line([(11, 8), (20, 11)], fill=PAL["SNOW"], width=2)
    return o.img


def frigate(team):
    """Two masts of sail over a high side with guns."""
    o = Obj()
    hull(o, [(3, 13), (8, 12), (23, 19), (29, 23), (22, 23), (5, 17)],
         [(3, 11), (5, 16), (21, 23), (29, 21), (25, 29), (19, 30), (7, 25), (4, 20)],
         [(3, 11), (5, 16), (21, 23), (29, 21)])
    o.draw.line([(5, 19), (20, 26)], fill=PAL["WALL"], width=2)
    for x in range(7, 20, 4):
        o.draw.rectangle([x, 19 + (x - 5) * 7 // 15, x + 1, 20 + (x - 5) * 7 // 15], fill=PAL["INK"])
    for mast, top in (10, 3), (20, 6):
        sail(o, mast, top + 7, top + 13, mast - 5, mast + 4)
        sail(o, mast, top + 1, top + 6, mast - 4, mast + 3)
        pennant(o, mast, top - 3, team)
    return o.img


UNIT_SPRITES = {
    "settler": settler, "worker": lambda t: squad("worker", t, PAIR + [(23, 26)]),
    "scout": lambda t: squad("scout", t, [(15, 26)]), "warrior": lambda t: squad("warrior", t, FOOT),
    "archer": lambda t: squad("archer", t, FOOT[:3]), "spearman": lambda t: squad("spearman", t, FOOT),
    "horseman": lambda t: squad("horseman", t, PAIR), "swordsman": lambda t: squad("swordsman", t, FOOT),
    "catapult": catapult, "pikeman": lambda t: squad("pikeman", t, FOOT),
    "knight": lambda t: squad("knight", t, PAIR), "musketeer": lambda t: squad("musketeer", t, FOOT),
    "cannon": cannon, "cavalry": lambda t: squad("cavalry", t, PAIR),
    "galley": galley, "war_galley": war_galley, "frigate": frigate,
}


def ruins():
    o, rng = Obj(), random.Random(8)
    o.pave("SAND_DK", 0.08)
    o.walls(0.15, 0.2, 0.5, 0.3, 5, *STONE)
    o.walls(0.6, 0.45, 0.7, 0.8, 3, *STONE)
    for _ in range(9):
        x, y = o.at(rng.uniform(0.2, 0.8), rng.uniform(0.3, 0.85))
        o.draw.rectangle([x, y, x + 1, y], fill=PAL[rng.choice(["STONE", "STONE_DK", "ROCK_DK"])])
    return o.img


def team_roofs(img, team):
    """The same buildings with roofs in a player's color."""
    swap = {PAL["ROOF"]: PAL[f"TEAM{team}"], PAL["ROOF_DK"]: PAL[f"TEAM{team}_DK"]}
    img.putdata([swap.get(p, p) for p in img.getdata()])
    return img


def main():
    OUT.mkdir(exist_ok=True)
    sprites = {
        "ocean": ground(ocean),
        "coast": ground(speckle("SAND", ["SAND_DK"], 1, 40)),
        "grass": ground(speckle("GRASS", ["GRASS_DK", "GRASS_LT"], 2, 50)),
        "plains": ground(speckle("PLAINS", ["PLAINS_DK", "GRASS_LT"], 3, 60)),
        "forest": ground(speckle("GRASS_DK", ["FOREST_LT"], 4, 60)),
        "hills": ground(speckle("HILL", ["HILL_DK", "GRASS_LT"], 5, 50)),
        "mountain": ground(speckle("ROCK", ["ROCK_DK"], 6, 60)),
        "field": ground(field),
        "scaffold": scaffold(),
        "fog": ground(speckle("FOG", ["FOG_LT"], 7, 30)),
        "cursor": cursor("CURSOR"), "cursor_holding": cursor("BANNER"),
        "mark_worked": mark("SAND", 1), "mark_to_do": mark("MARK"), "ruins": ruins(),
        "obj_forest": forest(), "obj_hills": hills(), "obj_mountain": mountain(),
        "farm": farm(), "mine": mine(), "lumber": lumber(), "fishery": fishery(), "clash": clash(),
    }
    for mask in range(16):
        sprites[f"river{mask}"] = ground(path(mask, RIVER))
        sprites[f"road{mask}"] = ground(path(mask, ROAD))
    for team in range(4):
        for i in range(4):
            sprites[f"huts{i}_{team}"] = team_roofs(huts(i), team)
            sprites[f"houses{i}_{team}"] = team_roofs(houses(i), team)
            sprites[f"dense{i}_{team}"] = team_roofs(dense(i), team)
        for name, make in UNIT_SPRITES.items():
            sprites[f"{name}_{team}"] = make(team)
    for name, img in sprites.items():
        save(img, name)
    print(f"{len(sprites)} sprites")
    return sprites


if __name__ == "__main__":
    main()
