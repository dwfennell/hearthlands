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
    for u, v in by_depth(rng.sample(spots, 3)):
        o.house(u, v, u + 0.28, v + 0.26, 3, 4, WOOD, THATCH, rng.random() < 0.5)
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


def outline(img):
    """Dark edge around a shape, so units stand out from the land."""
    out = img.copy()
    for y in range(32):
        for x in range(32):
            near = [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]
            if img.getpixel((x, y)) == CLEAR and any(
                    0 <= a < 32 and 0 <= b < 32 and img.getpixel((a, b)) != CLEAR for a, b in near):
                out.putpixel((x, y), PAL["INK"])
    return out


def settler():
    """A covered cart flying a red banner."""
    o = Obj()
    d = o.draw
    d.polygon([(7, 22), (22, 22), (21, 25), (8, 25)], fill=PAL["WOOD"])
    d.pieslice([6, 11, 23, 32], 180, 360, fill=PAL["SNOW"])
    d.rectangle([6, 22, 23, 32], fill=CLEAR)
    d.polygon([(7, 22), (22, 22), (21, 25), (8, 25)], fill=PAL["WOOD"])
    for x in (11, 15, 19):
        d.line([(x, 13), (x, 21)], fill=PAL["WALL_DK"])
    for x in (10, 19):
        d.ellipse([x - 3, 23, x + 3, 29], fill=PAL["WOOD_DK"])
        d.point([(x, 26)], fill=PAL["THATCH"])
    d.line([(23, 4), (23, 22)], fill=PAL["WOOD_DK"])
    d.polygon([(24, 4), (29, 6), (24, 9)], fill=PAL["BANNER"])
    return outline(o.img)


def ruins():
    o, rng = Obj(), random.Random(8)
    o.pave("SAND_DK", 0.08)
    o.walls(0.15, 0.2, 0.5, 0.3, 5, *STONE)
    o.walls(0.6, 0.45, 0.7, 0.8, 3, *STONE)
    for _ in range(9):
        x, y = o.at(rng.uniform(0.2, 0.8), rng.uniform(0.3, 0.85))
        o.draw.rectangle([x, y, x + 1, y], fill=PAL[rng.choice(["STONE", "STONE_DK", "ROCK_DK"])])
    return o.img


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
        "cursor": cursor("CURSOR"), "cursor_holding": cursor("BANNER"), "settler": settler(), "ruins": ruins(),
        "obj_forest": forest(), "obj_hills": hills(), "obj_mountain": mountain(),
    }
    for mask in range(16):
        sprites[f"river{mask}"] = ground(path(mask, RIVER))
        sprites[f"road{mask}"] = ground(path(mask, ROAD))
    for i in range(4):
        sprites[f"huts{i}"] = huts(i)
        sprites[f"houses{i}"] = houses(i)
        sprites[f"dense{i}"] = dense(i)
    for name, img in sprites.items():
        save(img, name)
    print(f"{len(sprites)} sprites")
    return sprites


if __name__ == "__main__":
    main()
