#!/usr/bin/env python3
"""Makes a game's pictures in the sizes the menu of a SummerCart64 wants. Needs Pillow.

    menu_art.py <folder to put them in> [--front P] [--back P] [--top P] [--bottom P] [--left P] [--right P]
                [--sticker P | --cartridge P]

--sticker is the sticker alone: it is cut to shape and put on a gray cartridge. --cartridge is a picture of the whole
cartridge. The rest are the sides of the box. "cart cover" puts the folder on the card.
"""
import argparse
import pathlib
import re
import sys

from PIL import Image, ImageDraw

BOX = {"front": (158, 112), "back": (158, 112), "top": (158, 22), "bottom": (158, 22), "left": (112, 22), "right": (112, 22)}
CARTRIDGE = (158, 112)

# A gray cartridge, drawn ten times as large as the menu shows it. Its sticker is 54.9 by 62 mm with a curved top.
BIG = (1580, 1120)
STICKER = (400, 95, 1180, 979)
BODY = "M6,190 Q6,150 50,135 Q790,-130 1530,135 Q1574,150 1574,190 V1050 Q1574,1064 1558,1064 H22 Q6,1064 6,1050 Z"
LABEL = ("M400,187 Q400,141 452,129 Q790,69 1128,129 Q1180,141 1180,187 V927 Q1180,979 1128,979 "
         "H452 Q400,979 400,927 Z")
GROOVES = (("M310,64 V1060", "#54545c", 10), ("M1270,64 V1060", "#54545c", 10), ("M320,64 V1060", "#a8a8b0", 6),
           ("M1280,64 V1060", "#a8a8b0", 6), ("M10,760 H60 Q100,770 100,820 V1060", "#5c5c64", 9),
           ("M1570,760 H1520 Q1480,770 1480,820 V1060", "#5c5c64", 9))
SHADES = ((0.0, (0xA4, 0xA4, 0xAA)), (0.12, (0x8C, 0x8C, 0x93)), (1.0, (0x7C, 0x7C, 0x84)))


def points(path):
    """An outline of moves, lines and curves (M, H, V, Q and Z of SVG) as points."""
    out, x, y = [], 0.0, 0.0
    for kind, numbers in re.findall(r"([MHVQZ])([^MHVQZ]*)", path):
        n = [float(v) for v in re.findall(r"-?[\d.]+", numbers)]
        if kind == "Q":
            for i in range(1, 25):
                t = i / 24
                out.append(((1 - t) ** 2 * x + 2 * t * (1 - t) * n[0] + t * t * n[2],
                            (1 - t) ** 2 * y + 2 * t * (1 - t) * n[1] + t * t * n[3]))
            x, y = n[2], n[3]
        elif kind != "Z":
            x, y = (n[0], n[1]) if kind == "M" else (n[0], y) if kind == "H" else (x, n[0])
            out.append((x, y))
    return out


def shade(t):
    for (a, low), (b, high) in zip(SHADES, SHADES[1:]):
        if t <= b:
            return tuple(round(p + (q - p) * (t - a) / (b - a)) for p, q in zip(low, high))
    return SHADES[-1][1]


def fill(picture, size):
    """The middle of a picture, as large as fits the shape, so that nothing is stretched."""
    w, h = picture.size
    scale = max(size[0] / w, size[1] / h)
    cut_w, cut_h = size[0] / scale, size[1] / scale
    left, top = (w - cut_w) / 2, (h - cut_h) / 2
    return picture.resize(size, Image.LANCZOS, (left, top, left + cut_w, top + cut_h))


def cartridge(sticker):
    plastic = Image.new("RGB", BIG)
    lines = ImageDraw.Draw(plastic)
    for y in range(BIG[1]):
        lines.line((0, y, BIG[0], y), shade(min(y / 1064, 1.0)))
    for path, color, width in GROOVES:
        lines.line(points(path), color, width, "curve")
    body, label = points(BODY), points(LABEL)
    lines.line(body + body[:2], "#5c5c64", 8, "curve")
    lines.line(label + label[:2], "#66666e", 22, "curve")
    cut = Image.new("L", BIG)
    ImageDraw.Draw(cut).polygon(label, 255)
    on = Image.new("RGB", BIG)
    on.paste(fill(sticker.convert("RGB"), (STICKER[2] - STICKER[0], STICKER[3] - STICKER[1])), STICKER[:2])
    plastic.paste(on, (0, 0), cut)
    shape = Image.new("L", BIG)
    ImageDraw.Draw(shape).polygon(body, 255)
    plastic.putalpha(shape)
    return plastic


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folder", type=pathlib.Path)
    for side in [*BOX, "sticker", "cartridge"]:
        parser.add_argument("--" + side, type=pathlib.Path)
    given = parser.parse_args()
    if given.sticker and given.cartridge:
        parser.error("give --sticker or --cartridge, not both")
    made = {}
    for side, size in BOX.items():
        source = getattr(given, side)
        if source:
            made[f"boxart_{side}.png"] = fill(Image.open(source).convert("RGB"), size)
    if given.sticker:
        made["gamepak_front.png"] = cartridge(Image.open(given.sticker)).resize(CARTRIDGE, Image.LANCZOS)
    elif given.cartridge:
        made["gamepak_front.png"] = Image.open(given.cartridge).convert("RGBA").resize(CARTRIDGE, Image.LANCZOS)
    if not made:
        parser.error("no pictures given")
    given.folder.mkdir(parents=True, exist_ok=True)
    for name, picture in made.items():
        picture.save(given.folder / name)
        print(f"{given.folder / name}: {picture.width}x{picture.height}")


if __name__ == "__main__":
    sys.exit(main())
