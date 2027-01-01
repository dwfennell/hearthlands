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


def teamed(colors):
    return PAL["TEAM0"] in colors or PAL["ROOF0"] in colors


def share_palettes(sprites):
    """As few palettes as will do, as a list of colors for each sprite. Changing palette costs time."""
    needs = {name: set(img.getdata()) - {CLEAR} for name, img in sprites.items()}
    shared, chosen = [], {}
    # Those in team colors go first and together: each of their palettes is needed four times.
    for name in sorted(needs, key=lambda n: (not teamed(needs[n]), -len(needs[n]), n)):
        fits = [p for p in shared if len(p | needs[name]) <= 15 and (teamed(needs[name]) or not teamed(p))]
        if fits:
            best = min(fits, key=lambda p: len(p | needs[name]) - len(p))
            best |= needs[name]
        else:
            best = set(needs[name])
            shared.append(best)
        chosen[name] = best
    print(f"{len(shared)} palettes")
    return {name: sorted(colors) for name, colors in chosen.items()}


def save(img, name, colors=None):
    """Save with an exact palette, so the N64 tools never pick new colors."""
    colors = colors or sorted(set(img.getdata()) - {CLEAR})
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


def ocean(step):
    """Open water. Short waves grow and shrink over the four steps."""
    waves = [(9, 6, 0), (20, 9, 2), (13, 11, 1), (19, 4, 3)]        # x, y, which step it is longest
    def shade(u, v, px, py):
        for x, y, longest in waves:
            size = (4, 2, 0, 2)[(step - longest) % 4]
            if py == y and abs(px - x) < size:
                return "OCEAN_LT"
        return "OCEAN"
    return shade


def field(along):
    def shade(u, v, px, py):
        return "FIELD" if int((v if along else u) * 6) % 2 == 0 else "FIELD_DK"
    return shade


def edge(mask, bands, ragged=0.0, seed=0):
    """Bands along the sides in the mask, for where one kind of ground meets another."""
    rng = random.Random(seed)
    wobble = [[rng.uniform(-ragged, ragged) for _ in range(9)] for _ in SIDES]
    def shade(u, v, px, py):
        near = 9
        for bit, (away, along) in enumerate(((1 - u, v), (u, v), (1 - v, u), (v, u))):
            if mask >> bit & 1:
                near = min(near, away + wobble[bit][int(max(0, min(1, along)) * 8)] * 0.5)
        for width, color in bands:
            if near < width:
                return color(px, py) if callable(color) else color
        return None
    return shade


# Light surf on the water along the shore.
SHORE = [(0.07, lambda x, y: "SNOW" if (x + y * 3) % 7 < 4 else "RIVER_LT"), (0.13, "RIVER_LT"), (0.24, "RIVER"), (0.32, "OCEAN_LT")]
# The unknown closes in: solid, then a checker, then a few specks.
FOG_EDGE = [(0.10, "FOG"), (0.26, lambda x, y: "FOG" if (x + y) % 2 == 0 else None),
            (0.42, lambda x, y: "FOG" if x % 2 == 0 and (x // 2 + y) % 2 == 0 else None)]


# A people's land ends here: a thin line in its color, just inside.
BORDER = [(0.045, None), (0.115, "TEAM0"), (0.165, lambda x, y: "TEAM0_DK" if (x + y) % 2 == 0 else None)]


# Around the land a city works, only where it ends: a line around every tile was a net over the picture.
WORKED = [(0.085, "SNOW"), (0.15, "INK")]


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
ROAD = [(0.10, "ROAD"), (0.16, "ROAD_DK")]      # pale with dark edges, to show on grass, hills and plains alike


def tracks(mask):
    """Rails on wooden ties, from the center to each side in the mask."""
    def shade(u, v, px, py):
        best, along = math.hypot(u - 0.5, v - 0.5), 0
        for bit, (eu, ev) in enumerate(SIDES):
            if mask >> bit & 1:
                du, dv = eu - 0.5, ev - 0.5
                t = max(0, min(1, ((u - 0.5) * du + (v - 0.5) * dv) / 0.25))
                off = math.hypot(u - 0.5 - t * du, v - 0.5 - t * dv)
                if off < best:
                    best, along = off, t
        return rail_color(best, along * 0.5)
    return shade


def rail_color(off, along):
    if off < 0.07:
        return "WOOD_DK" if int(along * 16) % 2 == 0 else "STONE_DK"
    return "STEEL" if off < 0.13 else "WOOD_DK" if off < 0.19 and int(along * 16) % 2 == 0 else None


def rail_link(across):
    """The same from one tile to the next one corner to corner."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    for py in range(16):
        for px in range(32):
            off = abs(py + 0.5 - 8) * 2 / 28 if across else abs(px + 0.5 - 16) / 20
            color = rail_color(off, (px if across else py * 2) / 32)
            if color:
                img.putpixel((px, py), PAL[color])
    return img


def link(across):
    """A road from the middle of one tile to the next one corner to corner: across the picture, or down it."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    for py in range(16):
        for px in range(32):
            off = abs(py + 0.5 - 8) * 2 if across else abs(px + 0.5 - 16)          # a tile is half as high as it is wide
            color = next((color for width, color in ROAD if off < width * (28 if across else 20)), None)
            if color:
                img.putpixel((px, py), PAL[color])
    return img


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


def shade(odd):
    """Every other pixel dark, over land out of reach of the city on show. One for each way the dots can fall."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    for py in range(16):
        half = 2 * (py + 1) if py < 8 else 2 * (16 - py)
        for px in range(16 - half, 16 + half):
            if (px + py + odd) % 2:
                img.putpixel((px, py), PAL["INK"])
    return img


def plus():
    """Land where a city's next houses could go. At the back of the tile, clear of the dots for what it brings in."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    d = ImageDraw.Draw(img)
    d.rectangle([13, 2, 19, 4], fill=PAL["INK"])
    d.rectangle([15, 0, 17, 6], fill=PAL["INK"])
    d.line([(14, 3), (18, 3)], fill=PAL["MARK"])
    d.line([(16, 1), (16, 5)], fill=PAL["MARK"])
    return img


def rise():
    """A house that can go taller: an arrow up."""
    img = Image.new("RGBA", (32, 16), CLEAR)
    d = ImageDraw.Draw(img)
    d.polygon([(16, 1), (11, 6), (11, 7), (14, 7), (14, 10), (18, 10), (18, 7), (21, 7), (21, 6)], fill=PAL["INK"])
    for i in range(4):
        d.line([(16 - i, 2 + i), (16 + i, 2 + i)], fill=PAL["MARK"])
    d.rectangle([15, 6, 17, 9], fill=PAL["MARK"])
    return img


# How things on the map are drawn, so that they look like one game:
# - What moves has a dark line around it (outlined): units, ships, planes, the cursor. What stands still never has.
#   Its faces set it apart: light from the upper left, so the left wall is light and the right wall dark.
# - Everything that stands is seen at the angle of the tile, with a roof or top and two sides. Nothing is drawn flat from the front.
# - There are two scales. A soldier is 9 to 12 pixels tall, so that armies can be read. On the land a door is 2 wide and 3 tall, a hut 7
#   or 8 tall and a tree 9 to 12.
# - How much of the tile a thing may fill: a resource 12x8, a farm, mine or post 18x12 and quiet because there are many, a fort 22x16,
#   a unit 26x20. Cities and wonders are the heroes, and may fill it all.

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
THATCH, ROOF = ("THATCH", "THATCH_DK"), ("ROOF0", "ROOF0_DK")


def by_depth(items):
    return sorted(items, key=lambda i: i[0] + i[1])


def huts(seed):
    o, rng = Obj(), random.Random(seed + 10)
    spots = [(0.10, 0.12), (0.58, 0.16), (0.16, 0.60), (0.60, 0.60)]
    for i, (u, v) in enumerate(by_depth(rng.sample(spots, 3))):
        o.house(u, v, u + 0.28, v + 0.26, 3, 4, WOOD, ROOF if i == 1 else THATCH, rng.random() < 0.5)
        x, y = o.at(u + 0.14, v + 0.26)
        o.draw.rectangle([x, y - 2, x, y], fill=PAL["INK"])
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


# The same three sizes in other ages. A look keeps the people's color on its roofs, so that
# whose city it is shows in every age.
BRICK, GLASS, MUD = ("BRICK", "BRICK_DK"), ("STEEL", "STEEL_DK"), ("WALL_DK", "THATCH_DK")
FOUR = [(0.06, 0.06), (0.53, 0.06), (0.06, 0.53), (0.53, 0.53)]


def windows(o, u0, v1, wide, high, color, start=2, step=3):
    """Rows of windows on the lit side of a building."""
    for h in range(start, high - 1, step):
        for k in range(1, 4):
            o.draw.point([o.at(u0 + wide * k / 4, v1, h)], fill=PAL[color])


def ancient_houses(seed):
    """Boxes of dried mud with flat roofs, a few of them covered."""
    o, rng = Obj(), random.Random(seed + 40)
    o.pave("SAND_DK", 0.05)
    covered = rng.randrange(4)
    for i, (u, v) in enumerate(FOUR):
        h = rng.choice([4, 5, 6])
        if i == covered or rng.random() < 0.25:
            o.house(u, v, u + 0.36, v + 0.36, h, 3, MUD, ROOF, rng.random() < 0.5)
        else:
            o.tower(u, v, u + 0.36, v + 0.36, h, MUD, "SAND")
        o.dot("WOOD_DK", u + 0.18, v + 0.36, 1)
    return o.img


def ancient_dense(seed):
    """Taller ones around a hall with columns."""
    o, rng = Obj(), random.Random(seed + 50)
    o.pave("SAND_DK")
    hall = seed % 4
    for i, (u, v) in enumerate(FOUR):
        if i == hall:
            o.house(u, v, u + 0.44, v + 0.40, 7, 4, ("SNOW", "STONE_DK"), ROOF, True)
            for k in (0.08, 0.20, 0.32):
                o.draw.line([o.at(u + k, v + 0.40, 1), o.at(u + k, v + 0.40, 6)], fill=PAL["STONE_DK"])
            continue
        h = rng.choice([6, 7, 9])
        o.tower(u, v, u + 0.42, v + 0.40, h, MUD, "ROOF0" if rng.random() < 0.5 else "SAND")
        for k in (0.12, 0.30):
            o.dot("WOOD_DK", u + k, v + 0.40, 2)
    return o.img


def chimney(o, u, v, h, tall):
    x, y = o.at(u, v, h)
    o.draw.line([(x, y), (x, y - tall)], fill=PAL["BRICK_DK"])
    o.draw.line([(x + 1, y), (x + 1, y - tall)], fill=PAL["BRICK"])


def brick_huts(seed):
    o, rng = Obj(), random.Random(seed + 60)
    for i, (u, v) in enumerate(by_depth(rng.sample([(0.08, 0.10), (0.56, 0.14), (0.12, 0.58), (0.58, 0.58)], 3))):
        o.house(u, v, u + 0.32, v + 0.28, 4, 3, BRICK if i != 1 else WALL, ROOF, rng.random() < 0.5)
        chimney(o, u + 0.08, v + 0.10, 6, 2)
    return o.img


def brick_houses(seed):
    """Rows of houses, each row under one roof."""
    o, rng = Obj(), random.Random(seed + 70)
    o.pave("STONE_DK", 0.04)
    for v in (0.06, 0.54):
        h = rng.choice([6, 7])
        o.house(0.05, v, 0.95, v + 0.36, h, 3, BRICK if rng.random() < 0.7 else WALL, ROOF, True)
        for k in range(6):
            o.dot("CURSOR" if rng.random() < 0.3 else "INK", 0.12 + k * 0.15, v + 0.36, 3)
        for k in (0.2, 0.7):
            chimney(o, k + rng.random() * 0.1, v + 0.18, h + 2, 2)
    return o.img


def brick_dense(seed):
    """Tall houses of brick, and a factory with its chimney."""
    o, rng = Obj(), random.Random(seed + 80)
    o.pave("STONE_DK")
    works = seed % 4
    for i, (u, v) in enumerate(FOUR):
        u, v = u - 0.03, v - 0.03
        if i == works:
            for k in range(3):                      # a roof like the teeth of a saw
                o.house(u + k * 0.15, v, u + k * 0.15 + 0.15, v + 0.44, 6, 3, BRICK, ROOF, False)
            chimney(o, u + 0.06, v + 0.10, 6, 14)
            continue
        h = rng.choice([10, 11, 13])
        wall = BRICK if rng.random() < 0.65 else STONE
        o.house(u, v, u + 0.44, v + 0.44, h, 2, wall, ROOF, rng.random() < 0.5)
        windows(o, u, v + 0.44, 0.44, h, "INK" if wall is STONE else "THATCH")
    return o.img


def modern_huts(seed):
    """Low houses among lawns."""
    o, rng = Obj(), random.Random(seed + 90)
    for i, (u, v) in enumerate(by_depth(rng.sample([(0.08, 0.10), (0.54, 0.12), (0.10, 0.56), (0.56, 0.56)], 3))):
        o.house(u, v, u + 0.34, v + 0.30, 3, 2, ("SNOW", "WALL_DK"), ROOF, i != 1)
        o.dot("RIVER", u + 0.12, v + 0.30, 1)
        o.dot("RIVER", u + 0.24, v + 0.30, 1)
    return o.img


def modern_houses(seed):
    """Blocks of flats, no two the same height."""
    o, rng = Obj(), random.Random(seed + 100)
    o.pave("STONE_DK", 0.03)
    for i, (u, v) in enumerate(FOUR):
        h = rng.choice([5, 7, 9])
        wall = [("SNOW", "WALL_DK"), STONE, BRICK][rng.randrange(3)]
        o.tower(u, v, u + 0.38, v + 0.38, h, wall, ROOF[(i + seed) % 2])
        windows(o, u, v + 0.38, 0.38, h, "RIVER" if wall is not BRICK else "THATCH")
    return o.img


def modern_dense(seed):
    """Towers of steel and glass over the flats."""
    o, rng = Obj(), random.Random(seed + 110)
    o.pave("STONE_DK")
    tall = [0, 1, 2, 0][seed % 4]
    for i, (u, v) in enumerate(FOUR):
        u, v = u - 0.03, v - 0.03
        if i == tall or (seed == 3 and i == 3):
            h = 12 if i != tall else 15 if i == 0 else 21             # the back corner has the least room above it
            o.tower(u + 0.04, v + 0.04, u + 0.38, v + 0.38, h, GLASS, "ROOF0")
            for row in range(2, h - 1, 2):
                a, b = o.at(u + 0.06, v + 0.38, row), o.at(u + 0.36, v + 0.38, row)
                o.draw.line([a, b], fill=PAL["RIVER"])
            if i == tall:
                x, y = o.at(u + 0.2, v + 0.2, h)
                o.draw.line([(x, y), (x, y - 3)], fill=PAL["STEEL_DK"])
            continue
        h = rng.choice([9, 11, 14])
        wall = STONE if rng.random() < 0.5 else ("SNOW", "WALL_DK")
        o.tower(u, v, u + 0.44, v + 0.44, h, wall, ROOF[(i + seed) % 2])
        windows(o, u, v + 0.44, 0.44, h, "RIVER", step=2)
    return o.img


AGES = [("ancient_", huts, ancient_houses, ancient_dense), ("", huts, houses, dense),
        ("brick_", brick_huts, brick_houses, brick_dense), ("modern_", modern_huts, modern_houses, modern_dense)]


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


def tree(o, x, y, h, w=3):
    o.draw.line([(x, y), (x, y - 2)], fill=PAL["WOOD_DK"])
    o.draw.polygon([(x - w, y - 2), (x, y - h), (x, y - 2)], fill=PAL["FOREST_LT"])
    o.draw.polygon([(x, y - h), (x + w, y - 2), (x, y - 2)], fill=PAL["FOREST_DK"])
    o.draw.line([(x, y - h + 1), (x, y - 2)], fill=PAL["FOREST"])


def round_tree(o, x, y):
    """A leafy one among the firs."""
    o.draw.line([(x, y), (x, y - 3)], fill=PAL["WOOD_DK"])
    o.draw.ellipse([x - 3, y - 8, x + 3, y - 2], fill=PAL["FOREST"])
    o.draw.ellipse([x - 3, y - 8, x + 1, y - 4], fill=PAL["FOREST_LT"])
    o.draw.point([(x - 1, y - 7), (x - 2, y - 6)], fill=PAL["GRASS"])


def forest(seed):
    o, rng = Obj(), random.Random(seed * 7 + 3)
    spots = [(0.2 + 0.3 * i + rng.uniform(-.09, .09), 0.2 + 0.3 * j + rng.uniform(-.09, .09))
             for i in range(3) for j in range(3)]
    if seed == 2:                                   # a small clearing
        spots = spots[:4] + spots[5:8]
    for n, (u, v) in enumerate(by_depth(spots)):
        x, y = o.at(u, v)
        if (n + seed) % 4 == 1 and seed:
            round_tree(o, x, y)
        else:
            tree(o, x, y, rng.choice([8, 9, 10, 11]))
    return o.img


# Each hill: middle, foot, half width, height.
HILLS = [((11, 24, 8, 8), (21, 25, 8, 10), (15, 28, 9, 7)), ((20, 23, 8, 9), (10, 26, 8, 7), (20, 28, 8, 5)),
         ((15, 24, 10, 11), (22, 27, 7, 6)), ((9, 24, 6, 5), (19, 25, 9, 8), (12, 28, 8, 6))]


def hills(seed=0):
    o, rng = Obj(), random.Random(seed + 50)
    for cx, base, w, h in HILLS[seed]:
        for y in range(base - h, base + 1):
            half = w * math.sqrt(max(0, 1 - ((base - y) / h) ** 2))
            for x in range(round(cx - half), round(cx + half) + 1):
                side = (x - cx) / w + (base - y) / h * 0.35
                if 0 <= x < 32:
                    o.img.putpixel((x, y), PAL["GRASS_LT" if side < -0.28 and (x + y) % 2 == 0 and y < base - h * 0.45
                                                else "HILL" if side < 0.42 else "HILL_DK"])
    for _ in range(4):                              # tufts of grass
        x, y = rng.randrange(7, 25), rng.randrange(22, 27)
        if o.img.getpixel((x, y)) == PAL["HILL"]:
            o.draw.point([(x, y), (x + 1, y - 1)], fill=PAL["HILL_DK"])
    return o.img


# Each peak: middle, foot, half width, height.
PEAKS = [((21, 26, 10, 18), (12, 28, 11, 24)), ((10, 26, 9, 17), (20, 28, 11, 22)), ((16, 27, 14, 25), (24, 29, 7, 11))]


def mountain(seed):
    o, rng = Obj(), random.Random(seed + 60)
    for x, y, w, h in PEAKS[seed]:
        ridge = [(x, y - h), (x + 1, y - h * 2 // 3), (x - 1, y - h // 3), (x + 2, y + 1)]
        o.draw.polygon([(x - w, y)] + ridge, fill=PAL["ROCK"])
        o.draw.polygon(ridge + [(x + w, y)], fill=PAL["ROCK_DK"])
        for _ in range(3):                          # cracks
            a = rng.uniform(0.35, 0.85)
            cx, cy = round(x - w * a * 0.5), round(y - h * (1 - a))
            o.draw.line([(cx, cy), (cx - 1, cy + 2)], fill=PAL["ROCK_DK"])
        cap = max(4, h // 3)
        for py in range(y - h, y - h + cap + 3):
            for px in range(x - 8, x + 9):
                if not 0 <= px < 32 or abs(px - x) > w * (py - y + h) / h + 1 or o.img.getpixel((px, py)) not in (PAL["ROCK"], PAL["ROCK_DK"]):
                    continue
                if py < y - h + cap + (px * 5 + seed) % 3 - abs(px - x) // 3:
                    o.img.putpixel((px, py), PAL["SNOW" if px <= x + (py - y + h) // 4 else "STONE"])
    return o.img


# --- What workers build ---

def farm():
    """A small barn and a haystack, quiet because there are many."""
    o = Obj()
    o.house(0.42, 0.14, 0.78, 0.42, 3, 4, ("WALL_DK", "WOOD"), ("WOOD", "WOOD_DK"))
    x, y = o.at(0.6, 0.42)
    o.draw.line([(x, y - 2), (x, y - 1)], fill=PAL["WOOD_DK"])
    for x, y in ((11, 26),):                # stacks: a rounded top on a dark base, tied around
        o.draw.polygon([(x - 3, y), (x - 3, y - 3), (x - 1, y - 6), (x + 1, y - 6), (x + 3, y - 3), (x + 3, y)], fill=PAL["FIELD"])
        o.draw.line([(x + 1, y - 6), (x + 3, y - 3), (x + 3, y)], fill=PAL["THATCH_DK"])
        o.draw.line([(x - 3, y - 2), (x + 3, y - 2)], fill=PAL["THATCH_DK"])
        o.draw.line([(x - 3, y + 1), (x + 3, y + 1)], fill=PAL["WOOD_DK"])
        o.draw.point([(x - 1, y - 5), (x - 2, y - 4)], fill=PAL["MARK"])
    return o.img


def mine(seed=0):
    """The hill left whole, with a small heap of broken rock at its foot and a low, dark mouth in it.
    The heap says what it is, and the hill stays the larger shape: a tall opening looks like a door."""
    o = Obj()
    o.img.alpha_composite(hills((0, 2)[seed]))
    rows = ["...ss........",
            "..sssdk......",
            ".sswwwwk.....",
            ".sdw##wdks...",
            "ssd###wdsdsk.",
            "sdk###wkdgksd",
            ".k.###.kdkdk."]
    if seed: rows = ["......ss.....",
                     "....sssdk....",
                     "...swwwwdk...",
                     ".s.sw##wddk..",
                     "sdssw###dkdk.",
                     "dgkdw###dkkd.",
                     "kdkk.###.kd.."]
    color = {"s": "STONE", "d": "STONE_DK", "k": "ROCK_DK", "w": "WOOD", "#": "INK", "g": "MARK"}
    x, y = (8, 21) if seed == 0 else (11, 21)
    for b, row in enumerate(rows):
        for a, c in enumerate(row):
            if c != ".": o.img.putpixel((x + a, y + b), PAL[color[c]])
    return o.img


def lumber(seed=0):
    o, rng = Obj(), random.Random(seed + 70)
    for u, v in by_depth([(0.15, 0.15), (0.45, 0.12), (0.8, 0.15), (0.12, 0.45), (0.12, 0.8), (0.5, 0.42)][:6 - seed]):
        x, y = o.at(u, v)
        tree(o, x, y, rng.choice([8, 9, 10]))
    x, y = (17, 28) if seed == 0 else (15, 28)
    for row, count in ((0, 3), (1, 2)):
        for n in range(count):
            left, foot = x + n * 3 + row, y - row * 2
            o.draw.rectangle([left, foot - 1, left + 2, foot], fill=PAL["WOOD"])
            o.draw.point((left, foot - 1), fill=PAL["THATCH"])
    o.draw.line([(x, y + 1), (x + 8, y + 1)], fill=PAL["WOOD_DK"])
    for u, v in ((0.85, 0.55), (0.35, 0.75)):                           # stumps
        a, b = o.at(u, v)
        o.draw.point([(a, b), (a + 1, b)], fill=PAL["THATCH_DK"])
    return o.img


def smoke(step):
    """What rises from a chimney, in four steps."""
    o = Obj()
    puffs = [(0, 0, 1), (1, 5, 1), (0, 10, 2), (2, 16, 1)]
    for sway, rise, r in puffs:
        y = 24 - rise - step * 5 // 4
        for dx in range(-r, r + 1):
            for dy in range(-r, r + 1):
                if abs(dx) + abs(dy) <= r and (rise < 8 or (dx + dy + step) % 2 == 0) and y + dy >= 0:
                    o.img.putpixel((15 + sway + dx, y + dy), PAL["SNOW" if dx + dy < 0 else "STONE"])
    return o.img


def post():
    """A trader's awning on poles, open on all sides, with casks and a bale under it: no walls, so that it is not taken for a house.
    It stands back from the middle, so a river still shows."""
    o = Obj()
    d = o.draw
    a, b, c, e = 0.10, 0.10, 0.56, 0.48                                 # left, back, right, front
    o.poly("SAND_DK", (a - 0.06, b), (c + 0.14, b), (c + 0.14, e + 0.08), (a - 0.06, e + 0.08))           # trodden ground
    for u, v in ((c, b), (a, e), (c, e)):                               # poles
        x, y = o.at(u, v)
        d.line([(x, y), (x, y - 5)], fill=PAL["WOOD_DK"])
    x, y = o.at(0.30, 0.34)
    d.rectangle([x - 2, y - 2, x + 1, y + 1], fill=PAL["BRICK"])        # a bale of cloth and a cask
    d.rectangle([x + 3, y - 1, x + 5, y + 1], fill=PAL["WOOD"])
    d.line([(x + 3, y - 1), (x + 5, y - 1)], fill=PAL["THATCH"])
    m = (b + e) / 2                                                     # the cloth, with a ridge along its middle
    o.poly("THATCH_DK", (a, b, 5), (c, b, 5), (c, m, 8), (a, m, 8))
    o.poly("WALL_DK", (a, m, 8), (c, m, 8), (c, e, 5), (a, e, 5))
    o.poly("THATCH", (a + 0.16, m, 8), (a + 0.30, m, 8), (a + 0.30, e, 5), (a + 0.16, e, 5))
    o.poly("WOOD", (c, b, 5), (c, e, 5), (c, m, 8))
    return o.img


def fishery():
    """A hut, a jetty on piles and a rowing boat: no sail, which would be a ship."""
    o = Obj()
    o.house(0.12, 0.30, 0.42, 0.58, 3, 4, WOOD, THATCH)
    o.poly("WOOD", (0.40, 0.44, 2), (0.84, 0.44, 2), (0.84, 0.56, 2), (0.40, 0.56, 2))
    for u in (0.52, 0.68, 0.84):
        x, y = o.at(u, 0.56)
        o.draw.line([(x, y - 1), (x, y)], fill=PAL["WOOD_DK"])
    x, y = 12, 27                                                       # the boat, along the other side of the tile
    o.draw.polygon([(x, y - 1), (x + 7, y + 2), (x + 5, y + 3), (x + 1, y + 1)], fill=PAL["WOOD_DK"])
    o.draw.line([(x, y - 2), (x + 7, y + 1)], fill=PAL["THATCH"])
    o.draw.line([(x + 1, y - 1), (x + 5, y + 1)], fill=PAL["WOOD"])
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
        "c": "HORSE", "C": "HORSE_DK", "l": "SNOW", "L": "WALL_DK", "k": "INK", "y": "THATCH", "x": "SHADOW",
        "g": "FOREST_LT", "G": "FOREST_DK", "i": "RIVER_LT", "I": "RIVER", "K": "STONE_DK", "R": "BANNER", "m": "MARK", "F": "BANNER"}

FIGURES = {
    "warrior": """
.....hhH.
.WW.hhhH.
WWWW.hwH.
.sS...w..
.sS..sw..
ttTTss...
sttTT.w..
sSttT....
yytTy....
.s.S.....
.w.W.....""",
    "archer": """
.tT..W...
ttTT..W..
.sS...hW.
.sS..h.W.
ttTsshhW.
ttTT.h.W.
ttTT..hW.
.yW...W..
.w.W.W...
.w.W.....""",
    "spearman": """
......h..
.....hhH.
......W..
......W..
.hH...W..
hhHH..W..
.sS...W..
.ttT..W..
tttTTsW..
tltTTsW..
tttTT.W..
.tTT..W..
.w.W..W..""",
    "swordsman": """
.tt......
ttTT..h..
hhHH..h..
.sS...h..
.sS...h..
tttTTChC.
tltTTsW..
tltTT....
tltTT....
tttTT....
.H.H.....
.W.W.....""",
    "pikeman": """
......h..
.....hhH.
......W..
......W..
......W..
......W..
.hhH..W..
hhhHHHW..
.sS...W..
ttTTT.W..
ttTTssW..
ttTT..W..
hhHH..W..
.t.T..W..
.W.W..W..""",
    "musketeer": """
.kk.......
kkkkk.....
.sS.......
.sS.......
ttlTsWhhhh
ttTlWW....
tlTT......
ttTT......
.l.L......
.l.L......
.k.k......""",
    "rifleman": """
......h..
.tTT..h..
ttTTT.h..
.sS...W..
WttT.WW..
WtTTsW...
WttTW....
.kkkk....
.yLL.....
.L.L.....
.L.L.....
.k.k.....""",
    "kneeling": """
.tTT......
ttTTT.....
.sS.....hh
WttTsWWh..
WtTTWW....
WttT......
.LLyL.....
kk.kk.....""",
    "scout": """
..tT....w
.ttTT...w
.tsST...w
.tsST...w
ttTTT...w
ttTTTT.sw
ttTTTTs.w
ttTTTT..w
ttTTTT..w
tttTTT..w
.w..W...w
.w..W...w
ww.WW....""",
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
    "dog": """
l.l.....l
llL....l.
kllllllL.
.llllLLL.
..l.L.l.L
..l.L.l.L""",
    "child": """
.yy.
.sS.
ttTT
ttTT
.tT.
.w.W""",
    "horseman": """
.......WW.......
.......sS.....h.
.......sS....W..
.cC...ttTT..W...
cccC..ttTTsW....
cc.cC.tTTW......
.c.cccttTTcC....
...cccttTTTcC...
...cccccccCCCc..
...cc.....CC.C..
...c.c...C.C..C.
...c.c...C.C....
..C..C...C.C....""",
    "wolf_rider": """
.......RR.......
......RsS.....h.
.......sS....W..
......ttTT..W...
.k.k..ttTTsW....
.HHH..tTTW......
HyHHhhttTThhH...
hhHHhhttTTTHHHH.
.kHHhhhtTHHHH.HH
...HHhhhHHHH...H
...hh.....HH....
..hh.h...H.HH...
..h..h...H..H...
.hh.hh..HH.HH...""",
    "longbow": """
.GG...hW...
GGGG.h..W..
.sS..h...W.
.sS..h...W.
ttTsshhhhWh
gtTG.h...W.
gtTG.h...W.
gtTG.h...W.
ggTG.h..W..
.w.W..hW...
.w.W.......
.W.W.......""",
    "mule": """
.......h.h
.......cC.
.yy...cccC
.ttTyccccC
yttTycC...
cttTccC...
cccccCC...
c.c.C.C...
c.c.C.C...
k.k.k.k...""",
    "homesteader": """
.yyy.....
yyyyy..hH
.sS....hH
.sS....W.
ttTT..W..
ttTTssW..
ltTT.W...
lltTW....
.w.W.....
.w.W.....
.W.W.....""",
    "ice_guard": """
.......i..
......iiI.
.......W..
.lLl...W..
llLLL..W..
liiLL..W..
.sSL...W..
liTLL..W..
tttTTs.W..
ttlTT..W..
tlilT..W..
ttlTT..W..
.tTT...W..
.w.W...W..""",
    "dike_builder": """
...yy...W
.yyyyyW.W
yyyyyyyWW
..sS....W
..sS....W
.ttTT...W
.ttTTGsWW
.gtTGG..W
.ggGG...W
.s.S...hH
.s.S...hH
.G.G....H""",
    "dusk_rider": """
.......kk.......
......kkkk.....h
......ksSk....h.
.kK...tTKk...h..
kkkK.ttTTksWh...
kkykKttTTk.W....
.k.kttttTTK.....
...tttttTTTK....
...kkkkkkKKKKK..
...kk.....KK.K..
...k.k...K.K..K.
...k.k...K.K....
..K..K...K.K....""",
    "camel": """
............yy..
...........yyyw.
...........yy...
....ww.....yw...
...lltTll..yw...
..lltTTllL.yw...
..lLtTTlLLyyw...
.yyLtTTLLyyyw...
.yyytTTyyyyw....
w.yyyyyyyyw.....
..yy.....ww.....
..y.w...w.W.....
..y.w...w.W.....
..y.w...w.W.....
..w.w...W.W.....""",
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
    "fire_lance": """
.........m.
........mFm
.........F.
........h..
..K.....W..
.KKK...W...
.sS....W...
.sS...W....
ttTT.sW....
mtTTsW.....
ttTT.W.....
ttmTW......
.K.W.......
.K.K.......
.K.K.......""",
    "hawk_rider": """
..............W.w
..............wWW
.......WW......W.
......lsSl.....y.
.......sS.....s..
.cC...ttTT..sT...
lcCC..ttTTTT.....
ll.cC.tTTT.......
.c.cccttTTcC.....
...cccttTTTcC....
...lllccccCCCl...
...ll.....CC.l...
...c.c...C.C..l..
...c.c...C.C.....
..C..C...C.C.....""",
    "gunner": """
..yy...
.yyyy..
..sS...
..sS...
.ttTTs.
ttTTT.s
lllTT..
lllLT..
.l.L...
.k.k...""",
    "hill_guard": """
.......hh.
.......hhH
.......W..
...y...W..
..yyy..W..
.yyyyy.W..
yyyyyyyW..
..sS...W..
.tmTT..W..
ttTTTssW..
tmTmT..W..
.ggGG..W..
gg.GG..W..
.t.T...W..
.W.W...W..""",
    "cavalry": """
.......kk.......
......kkkk....h.
.......sS....h..
.lL...ttTT..h...
lllL..tlTTsh....
ll.lL.tlTT.y....
.l.lllltTTlL....
...llllyTTllL...
...lllllllLLLl..
...ll.....LL.L..
...l.l...L.L..L.
...l.l...L.L....
..L..L...L.L....""",
}


def outlined(figure):
    """With a dark line around it, to stand out from roofs and trees."""
    out = figure.copy()
    for y in range(32):
        for x in range(32):
            near = [(x + dx, y + dy) for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)) if 0 <= x + dx < 32 and 0 <= y + dy < 32]
            if figure.getpixel((x, y)) == CLEAR and any(figure.getpixel(p) not in (CLEAR, PAL["SHADOW"]) for p in near):
                out.putpixel((x, y), PAL["INK"])
    return out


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
    figure = Image.new("RGBA", img.size, CLEAR)
    for row, line in enumerate(rows):
        for col, ink in enumerate(line):
            if ink != "." and 0 <= left + col < 32 and 0 <= top + row < 32:
                figure.putpixel((left + col, top + row), PAL[inks[ink]])
    img.alpha_composite(outlined(figure))


def squad(name, team, spots):
    o = Obj()
    for x, y in spots:
        paint(o.img, name, x, y, team)
    return o.img


# Each kind of soldier stands in its own way, because at this size the outline of the group
# tells more than what one of them holds.
ARC = [(16, 20), (7, 24), (23, 26)]
BAND = [(17, 21), (7, 24), (20, 28)]                    # loose
WALL_OF = [(23, 22), (15, 25), (7, 28)]                 # shields side by side
WEDGE = [(9, 21), (23, 22), (15, 28)]
BLOCK = [(15, 21), (9, 25), (20, 27)]                   # tight, under tall pikes
LINE = [(7, 20), (13, 24), (19, 28)]                    # all with a clear shot
PAIR = [(18, 21), (12, 28)]


class Smaller:
    """Draws everything a little smaller, toward a point near the foot of the tile. Lines keep their width, so edges stay sharp."""

    def __init__(self, o, k, x=16, y=27):
        self.to, self.k, self.x, self.y = o.draw, k, x, y

    def __getattr__(self, shape):
        def draw(points, **how):
            flat = [c for p in points for c in p] if isinstance(points[0], tuple) else points
            put = [round(at + (c - at) * self.k) for c, at in zip(flat, (self.x, self.y) * len(flat))]
            getattr(self.to, shape)(put, **how)
        return draw


def wheel(o, u, v, h, r):
    x, y = o.at(u, v, h)
    o.draw.ellipse([x - r + 1, y - r, x + r - 1, y + r], fill=PAL["WOOD_DK"])
    o.draw.ellipse([x - r + 2, y - r + 1, x + r - 3, y + r - 1], fill=PAL["WOOD"])
    o.draw.point([(x - 1, y)], fill=PAL["INK"])


def settler(team):
    """A family on the move, carrying all they own."""
    o = Obj()
    paint(o.img, "leader", 10, 23, team)
    paint(o.img, "carrier", 21, 25, team)
    paint(o.img, "child", 15, 29, team)
    return o.img


def caravan(team):
    """A loaded camel and the trader who leads it."""
    o = Obj()
    paint(o.img, "camel", 13, 26, team)
    paint(o.img, "walker", 25, 27, team)
    return o.img


def scout(team):
    """One traveler in a hooded cloak, with a dog running ahead."""
    o = Obj()
    paint(o.img, "scout", 18, 23, team)
    paint(o.img, "dog", 11, 28, team)
    return o.img


def great(team):
    """One person in a long robe, a head taller than a soldier, with a star on a staff."""
    o = Obj()
    x, y = 14, 28
    o.draw.polygon([(x - 3, y), (x - 2, y - 6), (x + 2, y - 6), (x + 3, y)], fill=PAL[f"TEAM{team}"])
    o.draw.polygon([(x + 1, y - 6), (x + 2, y - 6), (x + 3, y), (x + 1, y)], fill=PAL[f"TEAM{team}_DK"])
    o.draw.line([(x - 3, y), (x + 3, y)], fill=PAL["MARK"])
    o.draw.rectangle([x - 1, y - 10, x + 1, y - 7], fill=PAL["SKIN"])
    o.draw.line([(x - 1, y - 11), (x + 1, y - 11)], fill=PAL["SNOW"])
    o.draw.point([(x - 2, y - 10), (x - 1, y - 7), (x, y - 7), (x + 1, y - 7), (x, y - 6)], fill=PAL["SNOW"])
    o.draw.point([(x + 4, y - 4), (x + 5, y - 5)], fill=PAL["SKIN"])
    o.draw.line([(x + 6, y), (x + 6, y - 11)], fill=PAL["WOOD_DK"])
    for dx, dy in ((0, -1), (-1, 0), (1, 0), (0, 1), (0, 0)):
        o.img.putpixel((x + 6 + dx, y - 13 + dy), PAL["MARK"] if (dx or dy) else PAL["CURSOR"])
    return outlined(o.img)


def rifleman(team):
    """Two on their feet and one on a knee, aiming."""
    o = Obj()
    paint(o.img, "rifleman", 20, 22, team)
    paint(o.img, "rifleman", 9, 24, team)
    paint(o.img, "kneeling", 18, 28, team)
    return o.img


def catapult(team):
    o = Obj()
    o.draw = Smaller(o, 0.72)
    o.poly("SHADOW", (0.15, 0.2), (0.95, 0.2), (0.95, 0.8), (0.15, 0.8))
    wheel(o, 0.3, 0.25, 3, 3)
    o.walls(0.15, 0.28, 0.85, 0.36, 5, "WOOD", "WOOD_DK")
    o.walls(0.15, 0.6, 0.85, 0.68, 5, "WOOD", "WOOD_DK")
    for v in (0.32, 0.64):
        o.draw.line([o.at(0.4, v, 5), o.at(0.55, v, 14)], fill=PAL["WOOD_DK"], width=2)
        o.draw.line([o.at(0.75, v, 5), o.at(0.55, v, 14)], fill=PAL["WOOD"])
    o.draw.line([o.at(0.55, 0.32, 14), o.at(0.55, 0.64, 14)], fill=PAL["THATCH"], width=2)
    o.draw.line([o.at(0.75, 0.5, 5), o.at(0.2, 0.5, 18)], fill=PAL["THATCH"], width=2)
    x, y = o.at(0.62, 0.5, 11)
    o.draw.polygon([(x, y), (x + 5, y + 1), (x + 5, y + 5), (x, y + 4)], fill=PAL[f"TEAM{team}"])       # their cloth, over the frame
    o.draw.line([(x + 5, y + 1), (x + 5, y + 5)], fill=PAL[f"TEAM{team}_DK"])
    x, y = o.at(0.2, 0.5, 19)
    o.draw.ellipse([x - 2, y - 2, x + 2, y + 1], fill=PAL["STONE"])
    o.draw.line([(x, y + 1), (x + 2, y + 1)], fill=PAL["STONE_DK"])
    wheel(o, 0.3, 0.72, 3, 3)
    wheel(o, 0.72, 0.72, 3, 3)
    o.img = outlined(o.img)
    paint(o.img, "warrior", 5, 28, team)
    return o.img


def cannon(team):
    o = Obj()
    o.poly("SHADOW", (0.2, 0.25), (0.95, 0.25), (0.95, 0.75), (0.2, 0.75))
    wheel(o, 0.55, 0.28, 4, 4)
    o.draw.line([o.at(0.95, 0.5, 1), o.at(0.5, 0.5, 6)], fill=PAL[f"TEAM{team}_DK"], width=3)
    o.draw.line([(o.at(0.8, 0.5, 2)[0], o.at(0.8, 0.5, 2)[1] - 1), o.at(0.45, 0.5, 7)], fill=PAL[f"TEAM{team}"], width=2)     # a painted carriage
    a, b = o.at(0.72, 0.5, 7), o.at(0.2, 0.5, 5)
    o.draw.line([a, b], fill=PAL["STEEL_DK"], width=4)
    o.draw.line([(a[0], a[1] - 1), (b[0], b[1] - 1)], fill=PAL["STEEL"], width=2)
    o.draw.ellipse([b[0] - 2, b[1] - 3, b[0] + 1, b[1] + 2], fill=PAL["INK"])
    wheel(o, 0.55, 0.74, 4, 4)
    o.img = outlined(o.img)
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
    return outlined(o.img)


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
    return outlined(o.img)


def frigate(team):
    """Two masts of sail over a high side with guns."""
    o = Obj()
    hull(o, [(3, 13), (8, 12), (23, 19), (29, 23), (22, 23), (5, 17)],
         [(3, 11), (5, 16), (21, 23), (29, 21), (25, 29), (19, 30), (7, 25), (4, 20)],
         [(3, 11), (5, 16), (21, 23), (29, 21)])
    o.draw.line([(5, 19), (20, 26)], fill=PAL["WALL"], width=2)
    o.draw.line([(5, 21), (20, 28)], fill=PAL[f"TEAM{team}"])
    for x in range(7, 20, 4):
        o.draw.rectangle([x, 19 + (x - 5) * 7 // 15, x + 1, 20 + (x - 5) * 7 // 15], fill=PAL["INK"])
    for mast, top in (10, 3), (20, 6):
        sail(o, mast, top + 7, top + 13, mast - 5, mast + 4)
        sail(o, mast, top + 1, top + 6, mast - 4, mast + 3)
        pennant(o, mast, top - 3, team)
    return outlined(o.img)


def galleon(team):
    """A fat merchant ship: high at the back, low in the middle, full sails."""
    o = Obj()
    hull(o, [(3, 14), (9, 13), (23, 20), (29, 23), (22, 25), (6, 19)],
         [(1, 8), (7, 12), (7, 17), (20, 24), (29, 22), (26, 28), (20, 31), (7, 27), (3, 21)],
         [(7, 17), (20, 24), (29, 22)])
    o.draw.polygon([(1, 8), (4, 7), (10, 10), (7, 12)], fill=PAL["THATCH"])
    o.draw.line([(1, 8), (7, 12), (7, 17)], fill=PAL["WOOD"], width=1)
    for y in (12, 15):                              # lit windows in the stern
        o.draw.point([(3, y), (5, y + 1)], fill=PAL["MARK"])
    o.draw.line([(6, 22), (20, 28)], fill=PAL[f"TEAM{team}"], width=2)
    o.draw.rectangle([14, 18, 16, 20], fill=PAL["THATCH"])
    sail(o, 11, 3, 13, 6, 15)
    sail(o, 20, 6, 17, 15, 25, team)
    pennant(o, 11, 0, team)
    return outlined(o.img)


def ironclad(team):
    """Low and gray, with sloped iron sides, a round turret and a smoking funnel."""
    o = Obj()
    hull(o, [(2, 17), (8, 15), (24, 22), (30, 26), (22, 27), (5, 21)],
         [(2, 17), (5, 21), (21, 28), (30, 25), (26, 30), (20, 31), (7, 26), (3, 21)],
         [(2, 17), (5, 21), (21, 28), (30, 25)], ("STEEL", "STEEL_DK", "STONE_DK"))
    o.draw.polygon([(6, 17), (8, 12), (13, 12), (19, 15), (19, 21), (16, 22)], fill=PAL["STEEL_DK"])
    o.draw.polygon([(8, 12), (13, 12), (19, 15), (15, 17)], fill=PAL["STEEL"])
    for x in (9, 13):
        o.draw.rectangle([x, 16 + (x - 9) // 2, x + 1, 17 + (x - 9) // 2], fill=PAL["INK"])
    o.draw.rectangle([10, 4, 13, 13], fill=PAL["INK"])
    o.draw.line([(10, 5), (10, 13)], fill=PAL["STEEL_DK"])
    o.draw.rectangle([10, 6, 13, 8], fill=PAL[f"TEAM{team}"])
    o.draw.ellipse([5, 0, 9, 3], fill=PAL["STONE"])
    o.draw.ellipse([8, 1, 12, 4], fill=PAL["SNOW"])
    o.draw.ellipse([19, 19, 26, 25], fill=PAL["STEEL_DK"])
    o.draw.ellipse([19, 17, 26, 22], fill=PAL["STEEL"])
    o.draw.line([(24, 21), (30, 24)], fill=PAL["INK"], width=2)
    o.draw.line([(4, 13), (4, 18)], fill=PAL["WOOD_DK"])
    o.draw.rectangle([0, 12, 3, 15], fill=PAL[f"TEAM{team}"])
    return outlined(o.img)


def artillery(team):
    """A long steel gun behind a shield in its owner's color, with one of the crew."""
    o = Obj()
    o.draw = Smaller(o, 0.78)
    o.poly("SHADOW", (0.1, 0.25), (1.0, 0.25), (1.0, 0.8), (0.1, 0.8))
    wheel(o, 0.6, 0.24, 4, 4)
    o.draw.line([o.at(1.0, 0.5, 0), o.at(0.62, 0.5, 5)], fill=PAL["STEEL_DK"], width=3)
    a, b = o.at(0.74, 0.5, 7), o.at(0.0, 0.5, 11)
    o.draw.line([a, b], fill=PAL["STEEL_DK"], width=3)
    o.draw.line([(a[0], a[1] - 1), (b[0], b[1] - 1)], fill=PAL["STEEL"])
    x, y = o.at(0.5, 0.5, 6)
    o.draw.polygon([(x - 4, y - 7), (x + 4, y - 3), (x + 4, y + 4), (x - 4, y)], fill=PAL[f"TEAM{team}_DK"])
    o.draw.polygon([(x - 4, y - 7), (x + 3, y - 4), (x + 3, y + 2), (x - 4, y - 1)], fill=PAL[f"TEAM{team}"])
    o.draw.line([(x - 1, y - 2), (b[0], b[1])], fill=PAL["STEEL_DK"], width=2)
    wheel(o, 0.6, 0.78, 4, 4)
    o.img = outlined(o.img)
    paint(o.img, "rifleman", 25, 28, team)
    return o.img


def tank(team):
    """Tracks as long as the hull, plates in its owner's color and a turret with one gun."""
    o = Obj()
    o.draw = Smaller(o, 0.82)
    light, dark = PAL[f"TEAM{team}"], PAL[f"TEAM{team}_DK"]
    o.poly("SHADOW", (0.05, 0.2), (1.0, 0.2), (1.0, 0.85), (0.05, 0.85))
    o.draw.polygon([(3, 19), (13, 14), (28, 21), (28, 24), (18, 29), (3, 22)], fill=PAL["INK"])                # both tracks
    o.draw.polygon([(3, 18), (6, 17), (21, 24), (21, 28), (18, 29), (3, 22)], fill=PAL["STEEL_DK"])
    for i in range(5):
        x, y = 5 + i * 3, 20 + i * 3 // 2
        o.draw.rectangle([x, y, x + 1, y + 1], fill=PAL["STEEL"])
    o.draw.polygon([(6, 16), (14, 12), (27, 18), (27, 20), (20, 23), (6, 17)], fill=dark)                     # hull
    o.draw.polygon([(6, 15), (14, 11), (26, 17), (19, 21)], fill=light)
    o.draw.polygon([(10, 12), (15, 9), (21, 12), (21, 16), (16, 18), (10, 15)], fill=dark)                     # turret
    o.draw.polygon([(10, 11), (15, 8), (21, 11), (16, 14)], fill=light)
    o.draw.line([(19, 14), (29, 18)], fill=PAL["INK"], width=2)
    o.draw.line([(19, 13), (29, 17)], fill=PAL["STEEL"])
    o.draw.rectangle([13, 8, 16, 10], fill=PAL["STEEL_DK"])
    o.draw.line([(13, 8), (16, 8)], fill=PAL["STEEL"])
    o.img = outlined(o.img)
    return o.img


GRAY = ("STEEL", "STEEL_DK", "STONE_DK")


def gun(o, x, y, team=None, size=3, barrels=1):
    """A turret, with its guns toward the bow."""
    for i in range(barrels):
        o.draw.line([(x + 1, y + 1 - i * 2), (x + 3 + size, y + 3 - i * 2 + size // 3)], fill=PAL["INK"])
    o.draw.ellipse([x - size, y - 1, x + size - 1, y + 2], fill=PAL["STEEL_DK"])
    o.draw.ellipse([x - size, y - 2, x + size - 1, y + 1], fill=PAL["SNOW" if team is None else f"TEAM{team}"])


def funnel(o, x, y, tall, team):
    o.draw.rectangle([x, y - tall, x + 2, y], fill=PAL[f"TEAM{team}"])
    o.draw.line([(x + 2, y - tall), (x + 2, y)], fill=PAL[f"TEAM{team}_DK"])
    o.draw.line([(x, y - tall), (x + 2, y - tall)], fill=PAL["INK"])


def block(o, x0, y0, x1, y1, tall, light="SNOW", dark="WALL_DK"):
    """A house on deck: a slanted box whose near side runs with the ship."""
    slope = (x1 - x0) // 2
    o.draw.polygon([(x0, y0 - tall), (x1, y0 + slope - tall), (x1, y0 + slope), (x0, y0)], fill=PAL[dark])
    o.draw.polygon([(x0, y0 - tall), (x0 + y1, y0 - tall - y1 // 2), (x1 + y1, y0 + slope - tall - y1 // 2), (x1, y0 + slope - tall)], fill=PAL[light])
    o.draw.polygon([(x1, y0 + slope - tall), (x1 + y1, y0 + slope - tall - y1 // 2), (x1 + y1, y0 + slope - y1 // 2), (x1, y0 + slope)], fill=PAL["STONE"])


def transport(team):
    """High sides, white cabins in the middle, and a crane at each end."""
    o = Obj()
    hull(o, [(2, 13), (8, 11), (24, 18), (30, 21), (22, 23), (5, 17)],
         [(2, 13), (5, 17), (21, 24), (30, 20), (27, 27), (20, 31), (6, 25), (3, 20)],
         [(2, 13), (5, 17), (21, 24), (30, 20)], ("STEEL", "STEEL_DK", "THATCH_DK"))
    o.draw.line([(5, 22), (20, 29), (27, 25)], fill=PAL[f"TEAM{team}"], width=2)
    block(o, 10, 17, 17, 4, 5)
    for x in (11, 13, 15):
        o.draw.point([(x, 15 + (x - 10) // 2)], fill=PAL["INK"])
    funnel(o, 14, 13, 7, team)
    for x, y in ((6, 14), (24, 21)):
        o.draw.line([(x, y), (x, y - 10)], fill=PAL["WOOD_DK"])
        o.draw.line([(x, y - 3), (x + 4, y - 8)], fill=PAL["MARK"])
        o.draw.line([(x, y - 3), (x - 3, y - 7)], fill=PAL["MARK"])
    return outlined(o.img)


def destroyer(team):
    """Long and slim, with two funnels and a gun at each end."""
    o = Obj()
    hull(o, [(1, 14), (6, 13), (25, 21), (31, 24), (23, 24), (4, 17)],
         [(1, 14), (4, 17), (22, 25), (31, 23), (27, 28), (21, 29), (5, 21), (2, 17)],
         [(1, 14), (4, 17), (22, 25), (31, 23)], GRAY)
    gun(o, 5, 14, size=2)
    funnel(o, 9, 16, 7, team)
    funnel(o, 13, 18, 7, team)
    block(o, 17, 21, 20, 3, 7, "SNOW", "STEEL")
    o.draw.line([(19, 13), (19, 6)], fill=PAL["INK"])
    o.draw.line([(17, 8), (21, 8)], fill=PAL["INK"])
    gun(o, 25, 21, size=2)
    return outlined(o.img)


def battleship(team):
    """Broad, with a great turret before and behind the tower."""
    o = Obj()
    hull(o, [(0, 13), (7, 10), (25, 18), (31, 23), (22, 25), (4, 18)],
         [(0, 13), (4, 18), (21, 26), (31, 22), (27, 29), (20, 31), (6, 25), (2, 19)],
         [(0, 13), (4, 18), (21, 26), (31, 22)], GRAY)
    o.draw.line([(5, 22), (20, 29), (27, 26)], fill=PAL[f"TEAM{team}_DK"])
    gun(o, 5, 13, size=3, barrels=2)
    funnel(o, 9, 15, 8, team)
    funnel(o, 10, 15, 8, team)
    block(o, 13, 18, 18, 4, 7, "SNOW", "STEEL")
    block(o, 14, 11, 16, 3, 5, "SNOW", "STEEL")
    o.draw.line([(17, 7), (17, 1)], fill=PAL["INK"])
    o.draw.polygon([(18, 1), (22, 2), (18, 4)], fill=PAL[f"TEAM{team}"])
    gun(o, 23, 20, size=4, barrels=2)
    return outlined(o.img)


def carrier(team):
    """A flat deck from end to end, with the island on the far side and two planes."""
    o = Obj()
    o.draw.polygon([(3, 18), (19, 27), (28, 24), (25, 29), (19, 31), (6, 24)], fill=PAL["STEEL_DK"])
    o.draw.line([(4, 25), (17, 31)], fill=PAL["OCEAN_LT"], width=2)
    o.draw.polygon([(0, 15), (10, 9), (31, 20), (21, 26)], fill=PAL["STONE"])
    o.draw.polygon([(0, 15), (21, 26), (31, 20), (31, 22), (21, 28), (0, 17)], fill=PAL["STEEL_DK"])
    for i in range(4):
        o.draw.line([(5 + i * 5, 14 + i * 5 // 2), (7 + i * 5, 15 + i * 5 // 2)], fill=PAL["SNOW"])
    o.draw.polygon([(25, 23), (28, 21), (31, 20), (21, 26)], fill=PAL[f"TEAM{team}"])
    block(o, 14, 13, 19, 3, 6, "SNOW", "STEEL")
    o.draw.line([(17, 7), (17, 1)], fill=PAL["INK"])
    o.draw.polygon([(18, 1), (22, 2), (18, 4)], fill=PAL[f"TEAM{team}"])
    for x, y in ((6, 15), (12, 19)):                 # planes, waiting
        o.draw.line([(x - 2, y - 1), (x + 2, y + 1)], fill=PAL[f"TEAM{team}"])
        o.draw.line([(x - 1, y + 1), (x + 2, y - 1)], fill=PAL[f"TEAM{team}_DK"])
    return outlined(o.img)


def fighter(team):
    """In the air, over its own shadow. Planes head for the lower right, like ships."""
    o = Obj()
    o.draw = Smaller(o, 0.82)
    light, dark = PAL[f"TEAM{team}"], PAL[f"TEAM{team}_DK"]
    o.draw.polygon([(12, 27), (16, 25), (24, 29), (20, 31)], fill=PAL["SHADOW"])
    o.draw.polygon([(24, 6), (28, 7), (20, 15), (9, 21), (6, 20), (13, 12)], fill=PAL["STEEL"])      # wings
    o.draw.line([(28, 7), (20, 15), (9, 21)], fill=PAL["STEEL_DK"])
    o.draw.polygon([(5, 5), (8, 5), (24, 16), (25, 19), (21, 19), (5, 9)], fill=light)               # body
    o.draw.line([(5, 9), (21, 19), (25, 19)], fill=dark)
    o.draw.polygon([(3, 1), (6, 2), (9, 8), (5, 7)], fill=dark)                                       # tail
    o.draw.line([(3, 11), (10, 5)], fill=PAL["STEEL"], width=2)
    o.draw.polygon([(13, 10), (16, 10), (19, 13), (16, 14)], fill=PAL["INK"])                         # glass
    o.draw.point([(15, 11), (16, 11)], fill=PAL["SNOW"])
    for x, y in ((9, 18), (24, 8)):
        o.draw.rectangle([x, y, x + 1, y + 1], fill=light)
    o.draw.line([(24, 22), (28, 15)], fill=PAL["SNOW"])                                               # propeller
    return outlined(o.img)


def bomber(team):
    """Bigger, with a long wing and four engines."""
    o = Obj()
    o.draw = Smaller(o, 0.9)
    light, dark = PAL[f"TEAM{team}"], PAL[f"TEAM{team}_DK"]
    o.draw.polygon([(10, 28), (15, 25), (25, 29), (20, 31)], fill=PAL["SHADOW"])
    o.draw.polygon([(27, 3), (31, 4), (21, 15), (5, 25), (1, 23), (12, 12)], fill=PAL["SNOW"])
    o.draw.line([(31, 4), (21, 15), (5, 25)], fill=PAL["STEEL_DK"])
    o.draw.polygon([(3, 5), (7, 4), (24, 14), (27, 19), (22, 20), (4, 10)], fill=PAL["STEEL"])
    o.draw.line([(4, 10), (22, 20), (27, 19)], fill=PAL["STEEL_DK"], width=2)
    o.draw.polygon([(2, 0), (6, 1), (9, 8), (4, 8)], fill=light)
    o.draw.line([(6, 1), (9, 8)], fill=dark)
    o.draw.line([(1, 12), (11, 4)], fill=PAL["SNOW"], width=2)
    o.draw.line([(9, 8), (13, 15)], fill=light, width=3)
    o.draw.rectangle([22, 15, 24, 17], fill=PAL["INK"])
    o.draw.point([(22, 15)], fill=PAL["SNOW"])
    for x, y in ((7, 21), (12, 18), (24, 9), (28, 5)):
        o.draw.line([(x, y), (x + 2, y + 1)], fill=PAL["INK"], width=2)
        o.draw.point([(x + 3, y + 2)], fill=PAL["MARK"])
    return outlined(o.img)


# --- Each people's own kind of unit: another outline than the common kind, not only other colors ---

def convoy(team):
    """A covered wagon behind a mule, and its driver."""
    o = Obj()
    for x in (19, 26):
        o.draw.ellipse([x - 3, 19, x + 2, 24], fill=PAL["WOOD_DK"]); o.draw.ellipse([x - 2, 20, x + 1, 22], fill=PAL["WOOD"]); o.draw.point([(x, 21)], fill=PAL["INK"])
    o.draw.rectangle([16, 17, 28, 19], fill=PAL["WOOD"]); o.draw.line([(16, 19), (28, 19)], fill=PAL["WOOD_DK"])
    o.draw.polygon([(16, 17), (16, 12), (18, 10), (27, 10), (28, 12), (28, 17)], fill=PAL["SNOW"])
    o.draw.polygon([(24, 17), (24, 10), (27, 10), (28, 12), (28, 17)], fill=PAL["WALL_DK"])
    o.draw.rectangle([19, 10, 21, 17], fill=PAL[f"TEAM{team}"]); o.draw.rectangle([25, 10, 26, 17], fill=PAL[f"TEAM{team}_DK"])
    o.img = outlined(o.img)
    paint(o.img, "mule", 7, 26, team)
    paint(o.img, "walker", 14, 28, team)
    return o.img


def hurler(team):
    """A tall tower of an engine: a long arm, a great box of stones for a weight, a boulder in the sling."""
    o = Obj()
    o.draw = Smaller(o, 0.74)
    o.poly("SHADOW", (0.1, 0.2), (0.95, 0.2), (0.95, 0.85), (0.1, 0.85))
    o.draw.polygon([(5, 25), (9, 22), (28, 25), (24, 29)], fill=PAL["WOOD_DK"]); o.draw.line([(5, 25), (24, 29)], fill=PAL["WOOD"], width=2)
    for foot in (11, 22): o.draw.line([(foot, 26), (17, 9)], fill=PAL["WOOD"], width=2)
    o.draw.line([(24, 24), (18, 9)], fill=PAL["WOOD_DK"], width=2)
    o.draw.line([(24, 14), (5, 3)], fill=PAL["THATCH"], width=2)
    o.draw.rectangle([22, 13, 28, 20], fill=PAL["STONE"]); o.draw.rectangle([26, 13, 28, 20], fill=PAL["STONE_DK"]); o.draw.line([(22, 16), (28, 16)], fill=PAL["STONE_DK"])
    o.draw.polygon([(14, 12), (20, 12), (20, 18), (17, 16), (14, 18)], fill=PAL[f"TEAM{team}"]); o.draw.line([(20, 12), (20, 18)], fill=PAL[f"TEAM{team}_DK"])
    o.draw.ellipse([2, 3, 8, 9], fill=PAL["STONE"]); o.draw.line([(4, 9), (7, 8)], fill=PAL["STONE_DK"])
    o.img = outlined(o.img)
    paint(o.img, "warrior", 5, 29, team)
    return o.img


def homesteaders(team):
    """Two grown-ups with an axe and a pack, two children, and a goat."""
    o = Obj()
    paint(o.img, "homesteader", 20, 21, team)
    paint(o.img, "carrier", 8, 23, team)
    paint(o.img, "child", 24, 28, team)
    paint(o.img, "child", 17, 28, team)
    paint(o.img, "dog", 8, 29, team)
    return o.img


def bombard(team):
    """A huge barrel of brass with hoops around it, on a low sledge, and its gunner."""
    o = Obj()
    o.draw.polygon([(3, 25), (8, 21), (24, 27), (19, 31)], fill=PAL["SHADOW"])
    o.draw.polygon([(4, 24), (8, 21), (22, 26), (18, 29)], fill=PAL["WOOD_DK"]); o.draw.line([(4, 24), (18, 28)], fill=PAL["WOOD"], width=2)
    o.draw.polygon([(5, 16), (9, 13), (21, 19), (21, 25), (16, 26), (5, 22)], fill=PAL["THATCH_DK"])
    o.draw.polygon([(5, 16), (9, 13), (21, 19), (18, 21), (5, 17)], fill=PAL["THATCH"]); o.draw.line([(9, 14), (19, 19)], fill=PAL["MARK"])
    for x, y in ((9, 13), (14, 16)): o.draw.line([(x, y), (x - 1, y + 9)], fill=PAL[f"TEAM{team}"], width=2)
    o.draw.ellipse([15, 19, 21, 26], fill=PAL["THATCH"]); o.draw.ellipse([17, 21, 20, 25], fill=PAL["INK"])
    o.img = outlined(o.img)
    paint(o.img, "gunner", 25, 21, team)
    return o.img


# In the order of the peoples.
OWN_SPRITES = [
    lambda t: squad("wolf_rider", t, PAIR), convoy, lambda t: squad("longbow", t, ARC), hurler, homesteaders,
    lambda t: squad("ice_guard", t, WALL_OF), lambda t: squad("dike_builder", t, PAIR + [(24, 27)]), lambda t: squad("dusk_rider", t, PAIR),
    lambda t: squad("fire_lance", t, [(8, 20), (14, 24), (20, 28)]), lambda t: squad("hawk_rider", t, [(15, 25)]), bombard, lambda t: squad("hill_guard", t, BLOCK)]


UNIT_SPRITES = {
    "settler": settler, "worker": lambda t: squad("worker", t, PAIR + [(23, 26)]),
    "scout": scout, "warrior": lambda t: squad("warrior", t, BAND),
    "archer": lambda t: squad("archer", t, ARC), "spearman": lambda t: squad("spearman", t, WALL_OF),
    "horseman": lambda t: squad("horseman", t, PAIR), "swordsman": lambda t: squad("swordsman", t, WEDGE),
    "catapult": catapult, "pikeman": lambda t: squad("pikeman", t, BLOCK),
    "knight": lambda t: squad("knight", t, PAIR), "musketeer": lambda t: squad("musketeer", t, LINE),
    "cannon": cannon, "cavalry": lambda t: squad("cavalry", t, PAIR),
    "great": great, "galley": galley, "war_galley": war_galley, "frigate": frigate, "galleon": galleon, "ironclad": ironclad,
    "caravan": caravan, "rifleman": rifleman, "tank": tank, "artillery": artillery,
    "fighter": fighter, "bomber": bomber, "transport": transport, "destroyer": destroyer, "battleship": battleship, "carrier": carrier,
}


def good(kind):
    """What a tile has to offer, small and to the right, so that farms and mines still show."""
    o = Obj()
    if kind == 0:                                   # sheaves of wheat
        for x, y in ((20, 24), (25, 23), (22, 27)):
            o.draw.line([(x, y), (x, y - 5)], fill=PAL["FIELD_DK"])
            o.draw.line([(x - 1, y - 6), (x - 1, y - 3)], fill=PAL["MARK"])
            o.draw.line([(x + 1, y - 6), (x + 1, y - 3)], fill=PAL["FIELD"])
            o.draw.point([(x, y - 7), (x, y - 5)], fill=PAL["MARK"])
            o.draw.point([(x - 1, y - 1), (x, y - 1), (x + 1, y - 1)], fill=PAL["WOOD_DK"])
    elif kind == 1:                                 # a horse at grass, and another behind it
        for x, y, coat, shade in ((23, 22, "HORSE_DK", "WOOD_DK"), (17, 26, "HORSE", "HORSE_DK")):
            o.draw.rectangle([x, y - 5, x + 5, y - 3], fill=PAL[coat])
            o.draw.line([(x, y - 3), (x + 5, y - 3)], fill=PAL[shade])
            for leg in (0, 1, 4, 5):
                o.draw.line([(x + leg, y - 2), (x + leg, y)], fill=PAL[shade if leg in (1, 4) else coat])
            o.draw.line([(x + 6, y - 7), (x + 6, y - 5)], fill=PAL[coat])
            o.draw.line([(x + 7, y - 7), (x + 8, y - 6)], fill=PAL[coat])
            o.draw.point([(x + 5, y - 7), (x + 5, y - 6), (x - 1, y - 4), (x - 1, y - 3)], fill=PAL["INK"])
    elif kind == 3:                                 # a pale crust on the ground, with a few low crystals
        o.draw.polygon([(14, 26), (18, 23), (25, 23), (28, 26), (23, 29), (17, 29)], fill=PAL["SAND_DK"])
        for x, y, h in ((17, 26, 3), (22, 25, 5), (25, 27, 3), (20, 28, 2)):
            o.draw.polygon([(x - 1, y), (x - 1, y - h + 1), (x, y - h), (x + 1, y - h + 2), (x + 1, y)], fill=PAL["STONE"])
            o.draw.line([(x - 1, y), (x - 1, y - h + 1)], fill=PAL["WALL"])
    elif kind == 4:                                 # a dark seam come to the surface, each lump with a side in the light
        for x, y, r in ((21, 24, 3), (17, 27, 3), (25, 27, 3)):
            o.draw.polygon([(x - r, y), (x - r + 1, y - r), (x, y - r - 1), (x + r - 1, y - r + 1), (x + r, y), (x + 1, y + 1), (x - 1, y + 1)], fill=PAL["INK"])
            o.draw.polygon([(x - r + 1, y - 1), (x - r + 1, y - r), (x, y - r - 1), (x, y - r + 1)], fill=PAL["ROCK_DK"])
    elif kind == 5:                                 # a black pool with a small derrick over it
        o.draw.ellipse([15, 24, 27, 28], fill=PAL["INK"])
        o.draw.line([(17, 26), (20, 25)], fill=PAL["STEEL_DK"])
        for a, b in (((18, 26), (21, 16)), ((25, 26), (22, 16)), ((19, 23), (24, 21)), ((24, 23), (20, 20))): o.draw.line([a, b], fill=PAL["WOOD"] if a[0] < 20 else PAL["WOOD_DK"])
        o.draw.line([(20, 15), (23, 15)], fill=PAL["THATCH_DK"])
    else:                                           # a low outcrop, red with rust: no outline, like the hills and rocks around it
        for x, y, r in ((23, 23, 4), (17, 26, 4), (25, 28, 3)):
            o.draw.polygon([(x - r, y), (x - r + 1, y - r + 1), (x - 1, y - r - 1), (x + 1, y - r), (x + r, y - 1), (x + r, y)], fill=PAL["ROCK_DK"])
            o.draw.polygon([(x - r, y), (x - r + 1, y - r + 1), (x - 1, y - r - 1), (x, y - r), (x, y)], fill=PAL["STONE_DK"])
            o.draw.line([(x - r + 1, y - r + 1), (x - 1, y - r - 1)], fill=PAL["STONE"])
            o.draw.line([(x - 1, y - r + 1), (x + 1, y - 1)], fill=PAL["BRICK"])
            o.draw.point([(x - r + 1, y - 1), (x + r - 1, y - 1)], fill=PAL["BRICK"])
    return o.img


def launch(ready):
    """A concrete pad with its red tower, and on it the ship while it is being put together."""
    o = Obj()
    o.pave("STONE_DK", 0.02)
    o.poly("STONE", (0.10, 0.10), (0.90, 0.10), (0.90, 0.90), (0.10, 0.90))
    o.poly("STEEL_DK", (0.34, 0.34), (0.80, 0.34), (0.80, 0.80), (0.34, 0.80))
    for u, v in ((0.12, 0.88), (0.88, 0.12), (0.88, 0.88)): o.dot("MARK", u, v, 0)
    x, y = o.at(0.24, 0.40, 0)                      # the tower
    for k in range(0, 16, 4):
        o.draw.line([(x - 2, y - k), (x + 2, y - k - 4)], fill=PAL["BANNER"])
        o.draw.line([(x + 2, y - k), (x - 2, y - k - 4)], fill=PAL["BANNER"])
    for k in (-2, 2): o.draw.line([(x + k, y), (x + k, y - 17)], fill=PAL["BANNER"])
    x, y = o.at(0.56, 0.56, 1)
    o.draw.line([(x - 7, y - 12), (x - (3 if ready else 5), y - 12)], fill=PAL["BANNER"])
    if ready:
        o.draw.rectangle([x - 2, y - 13, x + 2, y], fill=PAL["SNOW"])
        o.draw.rectangle([x + 1, y - 13, x + 2, y], fill=PAL["STONE"])
        o.draw.polygon([(x - 2, y - 14), (x, y - 18), (x + 2, y - 14)], fill=PAL["BANNER"])
        o.draw.rectangle([x - 2, y - 9, x + 2, y - 9], fill=PAL["STEEL_DK"])
        o.draw.polygon([(x - 3, y - 6), (x - 6, y + 1), (x - 3, y + 1)], fill=PAL["BANNER"])
        o.draw.polygon([(x + 3, y - 6), (x + 6, y + 1), (x + 3, y + 1)], fill=PAL["BANNER"])
    return o.img


def ruins():
    o, rng = Obj(), random.Random(8)
    o.pave("SAND_DK", 0.08)
    o.walls(0.15, 0.2, 0.5, 0.3, 5, *STONE)
    o.walls(0.6, 0.45, 0.7, 0.8, 3, *STONE)
    for _ in range(9):
        x, y = o.at(rng.uniform(0.2, 0.8), rng.uniform(0.3, 0.85))
        o.draw.rectangle([x, y, x + 1, y], fill=PAL[rng.choice(["STONE", "STONE_DK", "ROCK_DK"])])
    return o.img


def ramparts(o, a, b, h, top, r=0.13):
    """A square of walls with a tower on each corner and a gate in front."""
    def corner(u, v):
        o.tower(u - r, v - r, u + r, v + r, h + 3, STONE, top)
        x, y = o.at(u + r, v + r, h + 3)
        o.draw.point([(x, y - 1), (x - 2, y - 2), (x + 2, y - 2)], fill=PAL["STONE_DK"])
    corner(a, a)
    o.walls(a, a, b, a + 0.04, h, *STONE)
    o.walls(a, a, a + 0.04, b, h, *STONE)
    yield
    corner(b, a)
    corner(a, b)
    o.walls(a, b - 0.06, b, b, h, *STONE)
    o.walls(b - 0.06, a, b, b, h, *STONE)
    for k in range(1, 5):                           # battlements
        t = a + (b - a) * k / 5
        for u, v in ((t, b), (b, t)):
            x, y = o.at(u, v, h + 1)
            o.draw.point([(x, y)], fill=PAL["SNOW" if v == b else "STONE"])
    x, y = o.at((a + b) / 2, b, 0)
    o.draw.rectangle([x - 1, y - 2, x, y], fill=PAL["INK"])
    corner(b, b)


def fort():
    o = Obj()
    o.poly("SAND_DK", (0.14, 0.14), (0.90, 0.14), (0.90, 0.90), (0.14, 0.90))
    walls = ramparts(o, 0.27, 0.77, 3, "STONE", 0.10)
    next(walls)
    o.house(0.40, 0.38, 0.62, 0.60, 3, 3, WOOD, THATCH)
    next(walls, None)
    return o.img


def castle():
    o = Obj()
    o.poly("STONE_DK", (0.10, 0.10), (0.94, 0.10), (0.94, 0.94), (0.10, 0.94))
    walls = ramparts(o, 0.24, 0.80, 5, "SNOW", 0.11)
    next(walls)
    o.tower(0.34, 0.34, 0.62, 0.62, 13, STONE, "SNOW")
    for u, v, h in ((0.48, 0.62, 10), (0.62, 0.48, 10)):
        o.dot("INK", u, v, h)
    for u, v in ((0.34, 0.62), (0.62, 0.62), (0.62, 0.34)):
        x, y = o.at(u, v, 14)
        o.draw.point([(x, y)], fill=PAL["STONE"])
    next(walls, None)
    return o.img


def wonder(kind):
    """No roofs in ROOF here: those would read as the first player's."""
    o = Obj()
    o.pave("STONE_DK" if kind not in (3,) else "GRASS_DK", 0.02)
    if kind == 0:                                   # Great Wall: it goes on behind the houses, with a tower at each end
        o.tower(0.02, 0.30, 0.30, 0.70, 15, STONE, "SNOW")
        o.walls(0.30, 0.38, 0.72, 0.62, 8, *STONE)
        o.poly("STONE", (0.30, 0.38, 8), (0.72, 0.38, 8), (0.72, 0.62, 8), (0.30, 0.62, 8))
        for k in range(4):
            x, y = o.at(0.33 + k * 0.11, 0.62, 9)
            o.draw.line([(x, y), (x, y - 1)], fill=PAL["SNOW"])
        o.tower(0.72, 0.30, 1.0, 0.70, 15, STONE, "SNOW")
        x, y = o.at(0.51, 0.62, 0)
        o.draw.rectangle([x - 1, y - 4, x + 1, y], fill=PAL["INK"])
        for u in (0.16, 0.86):
            o.dot("INK", u, 0.70, 9)
    elif kind == 1:                                 # Great Lighthouse
        o.tower(0.20, 0.20, 0.80, 0.80, 5, STONE, "STONE")
        o.tower(0.32, 0.32, 0.68, 0.68, 14, WALL, "WALL_DK")
        o.tower(0.40, 0.40, 0.60, 0.60, 19, WALL, "WALL_DK")
        x, y = o.at(0.5, 0.5, 21)
        o.draw.rectangle([x - 1, y - 2, x + 1, y], fill=PAL["MARK"])
        o.draw.point([(x, y - 3), (x, y - 1)], fill=PAL["CURSOR"])
        o.dot("INK", 0.5, 0.68, 6)
    elif kind == 2:                                 # Great Library: columns under a pale roof
        o.walls(0.08, 0.14, 0.92, 0.86, 2, *STONE)
        o.house(0.14, 0.20, 0.86, 0.80, 10, 5, ("WALL_DK", "STONE_DK"), ("SNOW", "STONE"), True)
        for k in range(5):
            x, y = o.at(0.17 + k * 0.165, 0.84, 1)
            o.draw.line([(x, y), (x, y - 8)], fill=PAL["SNOW"])
    elif kind == 3:                                 # Hanging Gardens: three planted terraces
        for i, (a, h) in enumerate(((0.06, 5), (0.22, 11), (0.36, 17))):
            o.tower(a, a, 1 - a, 1 - a, h, WALL, "FOREST_LT")
            for k in range(6 - i):
                t = a + 0.05 + k * (0.92 - 2 * a) / (6 - i)
                for u, v in ((t, 1 - a), (1 - a, t)):
                    x, y = o.at(u, v, h)
                    o.draw.line([(x, y), (x, y + 1 + (k + i) % 3)], fill=PAL["FOREST" if k % 2 else "FOREST_LT"])
        x, y = o.at(0.5, 0.5, 17)
        o.draw.ellipse([x - 2, y - 5, x + 2, y - 1], fill=PAL["FOREST"])
        o.draw.line([(x - 1, y - 4), (x, y - 4)], fill=PAL["FOREST_LT"])
    elif kind == 4:                                 # War Academy: a drill hall with banners
        o.house(0.10, 0.10, 0.90, 0.56, 10, 5, STONE, ("STEEL", "STEEL_DK"), True)
        o.tower(0.66, 0.42, 0.94, 0.70, 15, STONE, "STEEL_DK")
        for u in (0.18, 0.36, 0.54):
            x, y = o.at(u, 0.60, 2)
            o.draw.line([(x, y), (x, y - 9)], fill=PAL["WOOD_DK"])
            o.draw.rectangle([x + 1, y - 9, x + 2, y - 6], fill=PAL["BANNER"])
        x, y = o.at(0.40, 0.84, 0)                  # a practice target
        o.draw.ellipse([x - 2, y - 5, x + 2, y - 1], fill=PAL["SNOW"])
        o.draw.point([(x, y - 3)], fill=PAL["BANNER"])
    elif kind == 5:                                 # Grand Bazaar: domes over a row of stalls
        o.walls(0.10, 0.10, 0.90, 0.62, 8, *WALL)
        o.poly("WALL_DK", (0.10, 0.10, 8), (0.90, 0.10, 8), (0.90, 0.62, 8), (0.10, 0.62, 8))
        for u, v, r in ((0.28, 0.30, 4), (0.70, 0.30, 4), (0.50, 0.40, 5)):
            x, y = o.at(u, v, 8)
            o.draw.pieslice([x - r, y - r - 2, x + r, y + r - 2], 180, 360, fill=PAL["FIELD"])
            o.draw.line([(x + 1, y - r - 1), (x + r - 1, y - 3)], fill=PAL["THATCH_DK"])
            o.draw.point([(x, y - r - 3)], fill=PAL["MARK"])
        for k, color in enumerate(("BANNER", "SNOW", "MARK", "SNOW", "BANNER")):
            u = 0.10 + k * 0.16
            o.poly(color, (u, 0.62, 6), (u + 0.16, 0.62, 6), (u + 0.16, 0.86, 3), (u, 0.86, 3))
    elif kind == 15:                                # Grand Canal: a lock with a boat in it, between stone banks
        o.walls(0.04, 0.04, 0.96, 0.18, 3, *STONE)
        o.poly("STONE", (0.04, 0.04, 3), (0.96, 0.04, 3), (0.96, 0.18, 3), (0.04, 0.18, 3))
        o.poly("RIVER", (0.04, 0.18, 1), (0.96, 0.18, 1), (0.96, 0.84, 1), (0.04, 0.84, 1))
        o.poly("RIVER_LT", (0.10, 0.70, 1), (0.40, 0.70, 1), (0.40, 0.74, 1), (0.10, 0.74, 1))
        x, y = o.at(0.32, 0.46, 2)
        o.draw.polygon([(x - 4, y - 2), (x + 4, y - 2), (x + 2, y), (x - 2, y)], fill=PAL["WOOD_DK"])
        o.draw.line([(x, y - 3), (x, y - 15)], fill=PAL["WOOD_DK"])
        o.draw.polygon([(x + 1, y - 15), (x + 7, y - 5), (x + 1, y - 5)], fill=PAL["SNOW"])
        o.walls(0.72, 0.18, 0.80, 0.84, 6, *WOOD)   # the gate
        o.poly("THATCH", (0.72, 0.18, 6), (0.80, 0.18, 6), (0.80, 0.84, 6), (0.72, 0.84, 6))
        o.walls(0.04, 0.84, 0.96, 0.98, 3, *STONE)
        o.poly("SNOW", (0.04, 0.84, 3), (0.96, 0.84, 3), (0.96, 0.98, 3), (0.04, 0.98, 3))
    elif kind == 16:                                # Great Dam: a high wall that holds back a lake, with water rushing out
        o.poly("RIVER", (0.04, 0.04, 9), (0.96, 0.04, 9), (0.96, 0.42, 9), (0.04, 0.42, 9))
        o.poly("RIVER_LT", (0.30, 0.16, 9), (0.60, 0.16, 9), (0.60, 0.20, 9), (0.30, 0.20, 9))
        o.walls(0.04, 0.42, 0.96, 0.58, 13, *STONE)
        o.poly("SNOW", (0.04, 0.42, 13), (0.96, 0.42, 13), (0.96, 0.58, 13), (0.04, 0.58, 13))
        for u in (0.28, 0.50, 0.72):
            x, y = o.at(u, 0.58, 0)
            o.draw.line([(x, y), (x, y - 8)], fill=PAL["SNOW"])
            o.draw.line([(x + 1, y), (x + 1, y - 7)], fill=PAL["RIVER_LT"])
        o.poly("RIVER", (0.20, 0.62, 0), (0.80, 0.62, 0), (0.80, 0.92, 0), (0.20, 0.92, 0))
    elif kind == 6:                                 # Great Colossus: a bronze giant on a block, with a torch
        o.tower(0.22, 0.22, 0.78, 0.78, 5, STONE, "SNOW")
        x, y = o.at(0.5, 0.5, 6)
        for side in (-2, 1):
            o.draw.rectangle([x + side, y - 6, x + side + 1, y], fill=PAL["THATCH_DK"])
        o.draw.rectangle([x - 3, y - 12, x + 2, y - 6], fill=PAL["THATCH"])
        o.draw.line([(x + 2, y - 12), (x + 2, y - 6)], fill=PAL["THATCH_DK"])
        o.draw.line([(x - 3, y - 6), (x + 2, y - 6)], fill=PAL["WOOD_DK"])
        o.draw.rectangle([x - 1, y - 15, x + 1, y - 13], fill=PAL["THATCH"])
        o.draw.line([(x - 4, y - 11), (x - 4, y - 7)], fill=PAL["THATCH_DK"])
        o.draw.line([(x + 3, y - 11), (x + 4, y - 16)], fill=PAL["THATCH"])
        o.draw.rectangle([x + 4, y - 18, x + 5, y - 17], fill=PAL["MARK"])
    elif kind == 7:                                 # Grand Cathedral: a long hall with two spires
        o.house(0.34, 0.26, 0.96, 0.74, 9, 6, STONE, ("STEEL", "STEEL_DK"), True)
        for v in (0.14, 0.62):
            o.tower(0.10, v, 0.34, v + 0.24, 15, STONE, "STONE_DK")
            x, y = o.at(0.22, v + 0.12, 15)
            o.draw.polygon([(x - 4, y), (x + 3, y), (x, y - 8)], fill=PAL["STEEL_DK"])
            o.draw.polygon([(x - 4, y), (x - 1, y), (x, y - 8)], fill=PAL["STEEL"])
        for u in (0.46, 0.62, 0.78):
            o.dot("MARK", u, 0.74, 4)
        o.dot("INK", 0.22, 0.86, 2)
        o.dot("MARK", 0.22, 0.86, 10)
    elif kind == 8:                                 # Royal Theater: a round open house with a flag
        x, y = o.at(0.5, 0.5, 0)
        o.draw.ellipse([x - 12, y - 5, x + 12, y + 6], fill=PAL["WALL_DK"])
        o.draw.rectangle([x - 12, y - 9, x + 12, y], fill=PAL["WALL_DK"])
        o.draw.rectangle([x - 12, y - 9, x + 3, y], fill=PAL["WALL"])
        o.draw.pieslice([x - 12, y - 5, x + 12, y + 6], 70, 180, fill=PAL["WALL"])
        for k in (-9, -4, 1, 6, 10):
            low = y + round((36 - (k / 2) ** 2) ** 0.5) - 1
            o.draw.line([(x + k, y - 6), (x + k, low)], fill=PAL["WOOD_DK"])
        o.draw.ellipse([x - 13, y - 15, x + 13, y - 3], fill=PAL["THATCH"])
        o.draw.arc([x - 13, y - 15, x + 13, y - 3], 0, 90, fill=PAL["THATCH_DK"])
        o.draw.ellipse([x - 8, y - 12, x + 8, y - 6], fill=PAL["WOOD_DK"])
        o.draw.rectangle([x - 4, y - 9, x + 4, y - 7], fill=PAL["SAND"])
        o.draw.line([(x, y - 20), (x, y - 13)], fill=PAL["INK"])
        o.draw.rectangle([x + 1, y - 20, x + 4, y - 18], fill=PAL["BANNER"])
    elif kind == 9:                                 # Royal Hospital: two white wings and a garden
        o.house(0.08, 0.08, 0.92, 0.36, 9, 4, ("SNOW", "STONE"), ("STEEL", "STEEL_DK"), True)
        o.house(0.08, 0.36, 0.36, 0.92, 9, 4, ("SNOW", "STONE"), ("STEEL", "STEEL_DK"), False)
        o.poly("FOREST_LT", (0.44, 0.44), (0.92, 0.44), (0.92, 0.92), (0.44, 0.92))
        o.poly("SAND", (0.62, 0.44), (0.72, 0.44), (0.72, 0.92), (0.62, 0.92))
        for u in (0.48, 0.64, 0.80):
            o.dot("INK", u, 0.36, 4)
        x, y = o.at(0.22, 0.92, 7)                  # a green cross says what it is
        o.draw.rectangle([x - 1, y - 1, x + 1, y - 1], fill=PAL["FOREST"])
        o.draw.rectangle([x, y - 2, x, y], fill=PAL["FOREST"])
        for u, v in ((0.52, 0.82), (0.84, 0.56)):
            x, y = o.at(u, v, 0)
            o.draw.rectangle([x - 1, y - 3, x + 1, y - 1], fill=PAL["FOREST"])
    elif kind == 18:                                # Great Exhibition: a long glass hall in tiers, with an arch across it
        for a, h, up in ((0.16, 0, 6), (0.30, 6, 5)):
            o.poly("RIVER_LT", (0.04, 1 - a, h), (0.96, 1 - a, h), (0.96, 1 - a, h + up), (0.04, 1 - a, h + up))
            o.poly("RIVER", (0.96, a, h), (0.96, 1 - a, h), (0.96, 1 - a, h + up), (0.96, a, h + up))
            o.poly("SNOW", (0.04, a, h + up), (0.96, a, h + up), (0.96, 1 - a, h + up), (0.04, 1 - a, h + up))
            for k in range(7):                      # its iron frame
                u = 0.04 + k * 0.153
                o.draw.line([o.at(u, 1 - a, h), o.at(u, 1 - a, h + up)], fill=PAL["SNOW"])
        x, y = o.at(0.52, 0.86, 0)
        o.draw.rectangle([x - 4, y - 14, x + 4, y], fill=PAL["RIVER_LT"])
        o.draw.pieslice([x - 5, y - 19, x + 5, y - 9], 180, 360, fill=PAL["SNOW"])
        o.draw.pieslice([x - 3, y - 17, x + 3, y - 10], 180, 360, fill=PAL["RIVER"])
        for k in (-5, 0, 5): o.draw.line([(x + k, y - 13), (x + k, y - 1)], fill=PAL["SNOW"])
        o.draw.line([(x - 4, y - 8), (x + 4, y - 8)], fill=PAL["SNOW"])
        o.draw.rectangle([x - 1, y - 4, x + 1, y], fill=PAL["INK"])
        for u, v, h, color in ((0.10, 0.50, 11, "BANNER"), (0.92, 0.50, 11, "MARK"), (0.52, 0.80, 19, "BANNER")):
            a, b = o.at(u, v, h)
            o.draw.line([(a, b), (a, b - 4)], fill=PAL["INK"])
            o.draw.rectangle([a + 1, b - 4, a + 3, b - 3], fill=PAL[color])
    elif kind == 19:                                # Space Telescope: a white dome, open, with the great tube looking out
        o.tower(0.08, 0.08, 0.92, 0.92, 2, STONE, "STONE")
        x, y = o.at(0.5, 0.5, 2)
        o.draw.rectangle([x - 9, y - 6, x + 9, y], fill=PAL["STONE"])
        o.draw.ellipse([x - 9, y - 4, x + 9, y + 4], fill=PAL["STONE"])
        o.draw.rectangle([x + 4, y - 6, x + 9, y + 1], fill=PAL["STONE_DK"])
        o.draw.pieslice([x - 10, y - 17, x + 10, y + 3], 180, 360, fill=PAL["SNOW"])
        o.draw.pieslice([x - 10, y - 17, x + 10, y + 3], 310, 360, fill=PAL["STONE"])
        o.draw.line([(x - 10, y - 6), (x + 10, y - 6)], fill=PAL["STEEL_DK"])
        o.draw.polygon([(x - 2, y - 8), (x + 2, y - 8), (x + 5, y - 15), (x + 1, y - 17)], fill=PAL["INK"])
        o.draw.line([(x + 1, y - 9), (x + 6, y - 19)], fill=PAL["STEEL"], width=3)
        o.draw.line([(x + 5, y - 20), (x + 8, y - 19)], fill=PAL["MARK"])
        o.draw.rectangle([x - 2, y - 1, x, y + 3], fill=PAL["INK"])
    elif kind == 10:                                # Great Foundry: a stone hall with a glowing mouth
        o.house(0.08, 0.20, 0.72, 0.84, 9, 5, STONE, ("WOOD", "WOOD_DK"), True)
        o.tower(0.70, 0.08, 0.96, 0.34, 21, STONE, "INK")
        x, y = o.at(0.40, 0.84, 0)
        o.draw.rectangle([x - 3, y - 6, x + 2, y], fill=PAL["INK"])
        o.draw.rectangle([x - 2, y - 4, x + 1, y], fill=PAL["CURSOR"])
        o.draw.rectangle([x - 1, y - 2, x, y], fill=PAL["MARK"])
        for u in (0.82, 0.92):                      # finished cannons
            x, y = o.at(u, 0.66, 1)
            o.draw.line([(x - 2, y), (x + 1, y - 1)], fill=PAL["INK"])
    elif kind == 12:                                # Hall of Laws: a dome on a ring of columns, up some steps
        o.tower(0.08, 0.08, 0.92, 0.92, 1, STONE, "STONE")
        o.tower(0.14, 0.14, 0.86, 0.86, 3, STONE, "SNOW")
        x, y = o.at(0.5, 0.5, 2)
        o.draw.rectangle([x - 9, y - 9, x + 9, y + 2], fill=PAL["STONE_DK"])
        for k in (-9, -5, -1, 3, 7):
            o.draw.rectangle([x + k, y - 9, x + k + 1, y + 2 + (k in (-5, -1, 3))], fill=PAL["SNOW"])
        o.draw.rectangle([x - 10, y - 11, x + 10, y - 9], fill=PAL["WALL"])
        o.draw.line([(x - 10, y - 9), (x + 10, y - 9)], fill=PAL["WALL_DK"])
        o.draw.pieslice([x - 8, y - 18, x + 8, y - 4], 180, 360, fill=PAL["FOREST_LT"])
        o.draw.pieslice([x - 8, y - 18, x + 8, y - 4], 300, 360, fill=PAL["FOREST"])
        o.draw.line([(x, y - 20), (x, y - 18)], fill=PAL["MARK"])
    elif kind == 13:                                # Great Charter: the words themselves, cut in a tall stone
        o.tower(0.10, 0.10, 0.90, 0.90, 2, STONE, "STONE")
        o.tower(0.24, 0.24, 0.76, 0.76, 4, STONE, "SNOW")
        x, y = o.at(0.5, 0.5, 3)
        o.draw.rectangle([x - 6, y - 17, x + 6, y], fill=PAL["WALL"])
        o.draw.rectangle([x + 5, y - 17, x + 7, y + 1], fill=PAL["WALL_DK"])
        o.draw.ellipse([x - 8, y - 20, x + 8, y - 15], fill=PAL["SNOW"])
        o.draw.line([(x - 7, y - 16), (x + 7, y - 16)], fill=PAL["WALL_DK"])
        for k, wide in enumerate((8, 7, 8, 5)):
            o.draw.line([(x - 4, y - 13 + k * 3), (x - 4 + wide, y - 13 + k * 3)], fill=PAL["WOOD_DK"])
        o.draw.ellipse([x + 1, y - 4, x + 4, y - 1], fill=PAL["BANNER"])     # its seal
        for u, v in ((0.14, 0.86), (0.86, 0.14)):
            a, b = o.at(u, v, 2)
            o.draw.line([(a, b), (a, b - 5)], fill=PAL["WOOD_DK"])
            o.draw.rectangle([a - 1, b - 7, a + 1, b - 6], fill=PAL["MARK"])
    elif kind == 14:                                # Royal Armory: a keep with battlements, shields on its walls, spears outside
        o.walls(0.12, 0.12, 0.88, 0.80, 12, *STONE)
        o.poly("STONE_DK", (0.12, 0.12, 12), (0.88, 0.12, 12), (0.88, 0.80, 12), (0.12, 0.80, 12))
        for k in range(5):                          # battlements along both walls
            t = k / 4
            for u, v, color in ((0.12 + 0.76 * t, 0.80, "SNOW"), (0.88, 0.12 + 0.68 * t, "STONE")):
                a, b = o.at(u, v, 12)
                o.draw.rectangle([a - 1, b - 2, a, b], fill=PAL[color])
        for u, v in ((0.24, 0.80), (0.76, 0.80), (0.88, 0.60), (0.88, 0.28)):
            a, b = o.at(u, v, 7)
            o.draw.rectangle([a - 1, b - 2, a + 1, b], fill=PAL["BANNER"])
            o.draw.point([(a, b + 1)], fill=PAL["BANNER"])
            o.draw.point([(a, b - 1)], fill=PAL["MARK"])
        a, b = o.at(0.50, 0.80, 0)
        o.draw.rectangle([a - 2, b - 6, a + 1, b], fill=PAL["WOOD_DK"])
        o.draw.line([(a - 2, b - 4), (a + 1, b - 4)], fill=PAL["STEEL"])
        for u in (0.12, 0.20, 0.80, 0.88):          # spears in racks
            a, b = o.at(u, 0.96, 0)
            o.draw.line([(a, b), (a, b - 6)], fill=PAL["THATCH"])
            o.draw.point([(a, b - 8), (a, b - 7)], fill=PAL["SNOW"])
    elif kind == 17:                                # World Broadcast: a mast far above the roofs, sending
        o.tower(0.16, 0.16, 0.84, 0.84, 2, STONE, "STONE")
        x, y = o.at(0.5, 0.5, 2)
        o.draw.line([(x - 6, y + 1), (x, y - 21)], fill=PAL["BANNER"])
        o.draw.line([(x + 6, y + 1), (x, y - 21)], fill=PAL["BANNER"])
        o.draw.line([(x, y + 3), (x, y - 22)], fill=PAL["SNOW"])
        for k, half in ((2, 5), (7, 4), (12, 2)):
            o.draw.line([(x - half, y - k), (x + half, y - k)], fill=PAL["SNOW"])
            o.draw.line([(x - half, y - k), (x + half - 1, y - k - 4)], fill=PAL["BANNER"])
        for r in (4, 7):
            o.draw.arc([x - r, y - 21 - r, x + r, y - 21 + r], 130, 230, fill=PAL["MARK"])
            o.draw.arc([x - r, y - 21 - r, x + r, y - 21 + r], 310, 50, fill=PAL["MARK"])
        o.draw.rectangle([x - 1, y - 23, x + 1, y - 21], fill=PAL["MARK"])
        a, b = o.at(0.78, 0.78, 2)
        o.draw.rectangle([a - 4, b - 5, a + 2, b], fill=PAL["WALL"])
        o.draw.line([(a - 5, b - 6), (a + 3, b - 6)], fill=PAL["ROOF0"], width=2)
        o.draw.point([(a - 2, b - 2), (a, b - 2)], fill=PAL["INK"])
    else:                                           # Triumphal Arch
        o.walls(0.14, 0.34, 0.86, 0.68, 16, *STONE)
        o.poly("SNOW", (0.10, 0.30, 17), (0.90, 0.30, 17), (0.90, 0.72, 17), (0.10, 0.72, 17))
        o.walls(0.10, 0.30, 0.90, 0.72, 17, "SNOW", "STONE")
        o.poly("STONE", (0.12, 0.72, 0), (0.88, 0.72, 0), (0.88, 0.72, 12), (0.12, 0.72, 12))
        o.poly("INK", (0.36, 0.72, 0), (0.64, 0.72, 0), (0.64, 0.72, 9), (0.50, 0.72, 11), (0.36, 0.72, 9))
        for u in (0.18, 0.30, 0.70, 0.82):
            x, y = o.at(u, 0.72, 1)
            o.draw.line([(x, y), (x, y - 10)], fill=PAL["SNOW"])
        x, y = o.at(0.50, 0.50, 18)                 # riders in gold on top
        o.draw.rectangle([x - 3, y - 3, x + 3, y - 1], fill=PAL["MARK"])
        o.draw.point([(x - 3, y - 4), (x + 2, y - 4), (x, y - 5)], fill=PAL["MARK"])
        o.draw.point([(x - 2, y), (x, y), (x + 2, y)], fill=PAL["THATCH_DK"])
    return o.img


def village():
    """Round huts with pointed roofs about a fire: no team lives here."""
    o = Obj()
    for x, y in ((9, 21), (22, 20), (16, 27)):
        o.draw.rectangle([x - 3, y - 4, x + 3, y], fill=PAL["WALL_DK"])
        o.draw.line([(x + 2, y - 4), (x + 3, y)], fill=PAL["WOOD"])
        o.draw.polygon([(x - 5, y - 4), (x, y - 11), (x + 5, y - 4)], fill=PAL["THATCH"])
        o.draw.polygon([(x, y - 11), (x + 5, y - 4), (x + 1, y - 4)], fill=PAL["THATCH_DK"])
        o.draw.rectangle([x - 1, y - 2, x, y], fill=PAL["INK"])
    o.draw.point([(24, 26), (25, 26)], fill=PAL["WOOD_DK"])
    o.draw.point([(24, 25), (25, 25), (24, 24)], fill=PAL["MARK"])
    return o.img


def camp():
    """Pale tents of hide behind stakes, with a skull on a pole and a fire. Pale, to show against trees, and lower than a city's huts."""
    o = Obj()
    o.pave("HILL_DK", 0.20)
    for x, y in ((11, 22), (21, 23)):
        o.draw.polygon([(x - 4, y), (x, y - 7), (x + 4, y)], fill=PAL["WALL"])
        o.draw.polygon([(x, y - 7), (x + 5, y - 1), (x + 4, y), (x + 1, y)], fill=PAL["WALL_DK"])
        o.draw.polygon([(x - 1, y), (x, y - 3), (x + 1, y)], fill=PAL["INK"])
        o.draw.point([(x, y - 8)], fill=PAL["WOOD"])
    for x, y in ((7, 25), (10, 27), (21, 27), (24, 26)):
        o.draw.line([(x, y), (x, y - 2)], fill=PAL["WOOD"])
        o.draw.point([(x, y - 3)], fill=PAL["WALL"])
    o.draw.line([(16, 25), (16, 15)], fill=PAL["WOOD_DK"])
    o.draw.rectangle([15, 13, 17, 15], fill=PAL["SNOW"])
    o.draw.point([(15, 14), (17, 14)], fill=PAL["INK"])
    o.draw.line([(15, 27), (17, 27)], fill=PAL["WOOD_DK"])
    o.draw.point([(15, 26), (16, 26), (17, 26), (16, 25)], fill=PAL["MARK"])
    return o.img


def main():
    OUT.mkdir(exist_ok=True)
    sprites = {
        "coast": ground(speckle("SAND", ["SAND_DK"], 1, 40)),
        "grass0": ground(speckle("GRASS", ["GRASS_DK", "GRASS_LT"], 2, 50)),
        "grass1": ground(speckle("GRASS", ["GRASS_DK", "GRASS_LT", "GRASS_DK"], 12, 34)),
        "plains0": ground(speckle("PLAINS", ["PLAINS_DK", "GRASS_LT"], 3, 60)),
        "plains1": ground(speckle("PLAINS", ["PLAINS_DK", "FIELD"], 13, 44)),
        "forest": ground(speckle("GRASS_DK", ["FOREST_LT"], 4, 60)),
        "hills": ground(speckle("HILL", ["HILL_DK", "GRASS_LT"], 5, 50)),
        "mountain": ground(speckle("ROCK", ["ROCK_DK"], 6, 60)),
        "field0": ground(field(True)), "field1": ground(field(False)),
        "scaffold": scaffold(),
        "cursor": cursor("CURSOR"), "cursor_holding": cursor("BANNER"),
        "mark_worked": mark("SNOW"), "shade0": shade(0), "shade1": shade(1), "plus": plus(), "rise": rise(), "mark_to_do": mark("MARK"), "ruins": ruins(), "fort": fort(), "castle": castle(), "camp": camp(), "village": village(),
        "farm": farm(), "mine0": mine(0), "mine1": mine(1), "lumber0": lumber(0), "lumber1": lumber(1), "fishery": fishery(), "post": post(), "clash": clash(),
    }
    for mask in range(16):
        sprites[f"river{mask}"] = ground(path(mask, RIVER))
        sprites[f"road{mask}"] = ground(path(mask, ROAD))
        sprites[f"rail{mask}"] = ground(tracks(mask))
        if mask:
            sprites[f"worked{mask}"] = ground(edge(mask, WORKED))
            sprites[f"shore{mask}"] = ground(edge(mask, SHORE, 0.10, 5))
            sprites[f"border{mask}"] = ground(edge(mask, BORDER))
            sprites[f"fog_edge{mask}"] = ground(edge(mask, FOG_EDGE, 0.12, 9))
    sprites["road_across"], sprites["road_down"] = link(True), link(False)
    sprites["rail_across"], sprites["rail_down"] = rail_link(True), rail_link(False)
    for i in range(4):
        sprites[f"ocean{i}"] = ground(ocean(i))
        sprites[f"obj_forest{i}"], sprites[f"obj_hills{i}"] = forest(i), hills(i)
        sprites[f"smoke{i}"] = smoke(i)
        for age, *sizes in AGES:
            for size, make in zip(("huts", "houses", "dense"), sizes):
                if age != "ancient_" or size != "huts":         # those are the same in the first two
                    sprites[f"{age}{size}{i}"] = make(i)
    for i in range(6): sprites[f"good{i}"] = good(i)
    for i in range(3):
        sprites[f"obj_mountain{i}"] = mountain(i)
    for i in range(20):
        sprites[f"wonder{i}"] = wonder(i)
    sprites["launch0"], sprites["launch1"] = launch(False), launch(True)
    for name, make in UNIT_SPRITES.items():
        sprites[name] = make(0)
    for i, make in enumerate(OWN_SPRITES): sprites[f"own{i}"] = make(0)
    for old in OUT.glob("*.ci4.png"):               # pictures nothing draws any more
        name = old.name.split(".")[0]
        if name not in sprites and not name.startswith(("title_", "face", "person", "idea", "ownface")):
            old.unlink()
    colors = share_palettes(sprites)
    for name, img in sprites.items():
        save(img, name, colors[name])
    print(f"{len(sprites)} sprites")
    return sprites


if __name__ == "__main__":
    main()
