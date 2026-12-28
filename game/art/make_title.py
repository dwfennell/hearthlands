#!/usr/bin/env python3
"""Draws the title screen: logo, letters, border and cartridge sticker.
Run make_sprites.py first: the city on the sticker is built from its sprites.
"""
import math

from PIL import Image, ImageDraw

from make_sprites import CLEAR, OUT, PAL, save


def rgb(code):
    return tuple(int(code[i:i + 2], 16) for i in (0, 2, 4)) + (255,)


INK, CREAM, GOLD = rgb("211410"), rgb("FFF6D0"), rgb("F2BE48")
# Gold from top to bottom, with the dark line in the middle that metal has.
METAL = [rgb(c) for c in ("FFF9D8", "FFEFA8", "FFDF78", "F8C850", "E8A838", "C87C24", "E09A34", "F6C456", "FFE08A")]

# --- The logo: serif capitals, cut as if in stone ---

CAP = 24            # height of a capital
STEM = 6            # thick strokes
THIN = 3            # thin strokes


def letter(name):
    """Return a mask of one capital, CAP high."""
    width = {"H": 22, "E": 18, "A": 23, "R": 22, "T": 20, "L": 18, "N": 23, "D": 21, "S": 17, "P": 20, "O": 24, "I": 10, "Y": 23, "F": 17}[name]
    img = Image.new("1", (width, CAP))
    d = ImageDraw.Draw(img)
    end = CAP - 1

    def box(x0, y0, x1, y1, on=1):
        d.rectangle([x0, y0, x1 - 1, y1 - 1], fill=on)

    def stem(x, wide=STEM):         # with a foot and a head, softened where they join
        box(x, 0, x + wide, CAP)
        for y0, y1, out in ((0, 2, 2), (2, 3, 1), (CAP - 3, CAP - 2, 1), (CAP - 2, CAP, 2)):
            box(x - out, y0, x + wide + out, y1)

    def bowl(x, y0, x1, y1, thick):     # a half round to the right of a stem
        r = (y1 - y0) / 2
        for y in range(y0, y1):
            for px in range(x, x1):
                v = (y + .5 - y0 - r) / r
                outer = x1 - x - r * .9
                u = max(0, (px + .5 - x - outer) / (r * .9))
                inner_r = r - 2.6
                iu, iv = max(0, (px + .5 - x - outer) / max(1, r * .9 - thick)), v * r / inner_r
                if u * u + v * v <= 1 and not iu * iu + iv * iv < 1:
                    img.putpixel((px, y), 1)

    if name == "H":
        stem(2); stem(14); box(8, 10, 14, 10 + THIN)
    elif name in "EL":
        stem(2)
        box(8, CAP - THIN, 17, CAP); d.polygon([(17, end), (17, end - 7), (15, end - 7), (12, end - 2)], fill=1)
        if name == "E":
            box(8, 0, 16, THIN); d.polygon([(16, 0), (16, 6), (14, 6), (11, 2)], fill=1)
            box(8, 10, 12, 13); box(12, 8, 14, 15)
    elif name == "T":
        stem(7); box(2, 0, 18, THIN)
        d.polygon([(0, 0), (0, 7), (2, 7), (5, 2)], fill=1); d.polygon([(19, 0), (19, 7), (17, 7), (14, 2)], fill=1)
    elif name == "A":
        d.polygon([(10, 0), (12, 0), (21, end), (14, end), (8, 5)], fill=1)
        d.polygon([(10, 0), (11, 4), (5, end), (2, end)], fill=1)
        box(6, 15, 15, 15 + THIN - 1)
        box(0, CAP - 2, 8, CAP); box(12, CAP - 2, 23, CAP)
    elif name == "N":
        box(3, 2, 6, CAP); box(0, 0, 8, 2); box(0, CAP - 2, 9, CAP)
        box(17, 0, 20, CAP); box(14, 0, 23, 2)
        d.polygon([(3, 0), (9, 0), (19, end), (15, end)], fill=1)
    elif name == "D":
        stem(2); bowl(8, 0, 21, CAP, 6)
    elif name == "R":
        stem(2); bowl(8, 0, 19, 13, 5)
        d.polygon([(9, 12), (14, 12), (21, end), (15, end)], fill=1); box(15, CAP - 2, 22, CAP)
    elif name == "P":
        stem(2); bowl(8, 0, 20, 14, 5)
    elif name == "I":
        stem(2)
    elif name == "F":
        stem(2)
        box(8, 0, 16, THIN); d.polygon([(16, 0), (16, 6), (14, 6), (11, 2)], fill=1)
        box(8, 10, 12, 13); box(12, 8, 14, 15)
    elif name == "O":
        for y in range(CAP):
            for x in range(width):
                u, v = (x + .5 - 12) / 12, (y + .5 - 12) / 12
                iu, iv = (x + .5 - 12) / 6, (y + .5 - 12) / 9.4
                if u * u + v * v <= 1 and iu * iu + iv * iv >= 1: img.putpixel((x, y), 1)
    elif name == "Y":
        d.polygon([(2, 0), (9, 0), (14, 11), (14, 14), (8, 14), (8, 12)], fill=1)
        d.polygon([(17, 0), (20, 0), (14, 13), (12, 11)], fill=1)
        box(8, 12, 14, CAP); box(7, CAP - 3, 15, CAP - 2); box(5, CAP - 2, 17, CAP)
        box(0, 0, 11, 2); box(14, 0, 23, 2)
    elif name == "S":
        points = []
        for i in range(61):         # two arcs, thick in the middle
            t = i / 60
            a = math.radians(-35 - 235 * t * 2) if t < .5 else math.radians(-90 + 235 * (t - .5) * 2)
            cx, cy, r = (8, 6.5, 5.0) if t < .5 else (8, 17, 5.2)
            points.append((cx + r * 1.12 * math.cos(a), cy + r * math.sin(a), 1.4 + 1.7 * math.sin(math.pi * t) ** 2))
        for x, y, r in points:
            d.ellipse([x - r, y - r, x + r, y + r], fill=1)
        box(13, 1, 15, 8); box(1, 16, 3, 23)
    return img


def logo():
    """Gold letters with a light edge, a dark side below them and an outline."""
    masks = [letter(c) for c in "POSTERITY"]
    width = sum(m.width for m in masks) + 3 * (len(masks) - 1)
    flat = Image.new("1", (width, CAP))
    x = 0
    for m in masks:
        flat.paste(m, (x, 0))
        x += m.width + 3
    on = lambda x, y: 0 <= x < width and 0 <= y < CAP and flat.getpixel((x, y))
    out = Image.new("RGBA", (width + 4, CAP + 7), CLEAR)
    side = rgb("7A2A18")
    for y in range(out.height):
        for x in range(out.width):
            fx, fy = x - 2, y - 2
            if on(fx, fy):
                color = METAL[min(8, fy * 9 // CAP)]
                if not on(fx - 1, fy) or not on(fx, fy - 1): color = CREAM
                elif not on(fx + 1, fy) or not on(fx, fy + 1): color = rgb("A85C1C")
            elif any(on(fx, fy - k) for k in (1, 2)): color = side
            elif any(on(fx + i, fy + j) for i in (-1, 0, 1) for j in (-3, -2, -1, 0, 1)): color = INK
            else: continue
            out.putpixel((x, y), color)
    return out


# --- Letters for the menu: bold, 8 high, 7 apart ---

GLYPHS = {}


def glyphs(names, rows):
    """Read a row of 6-wide letters. Row 0 is the top of a capital, 8 and 9 hang below the line."""
    for i, name in enumerate(names.split(" ")):
        GLYPHS[name] = [line[i * 7:i * 7 + 6].ljust(6) for line in rows[1:].rstrip("\n").split("\n")]


glyphs("A B C D E F G H I J", """
 ####  #####   ####  #####  ###### ######  ####  ##  ##  ####     ###
##  ## ##  ## ##  ## ##  ## ##     ##     ##  ## ##  ##   ##       ##
##  ## ##  ## ##     ##  ## ##     ##     ##     ##  ##   ##       ##
###### #####  ##     ##  ## ####   ####   ## ### ######   ##       ##
##  ## ##  ## ##     ##  ## ##     ##     ##  ## ##  ##   ##   ##  ##
##  ## ##  ## ##  ## ##  ## ##     ##     ##  ## ##  ##   ##   ##  ##
##  ## #####   ####  #####  ###### ##      ####  ##  ##  ####   ####
""")
glyphs("K L M N O P Q R S T", """
##  ## ##     ##   # ##  ##  ####  #####   ####  #####   ####  ######
## ##  ##     ### ## ### ## ##  ## ##  ## ##  ## ##  ## ##       ##
####   ##     ###### ###### ##  ## ##  ## ##  ## ##  ## ##       ##
###    ##     ###### ###### ##  ## #####  ##  ## #####   ####    ##
####   ##     ## # # ## ### ##  ## ##     ##  ## ####       ##   ##
## ##  ##     ##   # ##  ## ##  ## ##     ## ##  ## ##      ##   ##
##  ## ###### ##   # ##  ##  ####  ##      ## ## ##  ##  ####    ##
""")
glyphs("U V W X Y Z 0 1 2 3", """
##  ## ##  ## ##   # ##  ## ##  ## ######  ####    ##    ####   ####
##  ## ##  ## ##   # ##  ## ##  ##     ## ##  ##  ###   ##  ## ##  ##
##  ## ##  ## ## # #  ####  ##  ##    ##  ## ###   ##       ##     ##
##  ## ##  ## ######   ##    ####    ##   ######   ##      ##    ###
##  ## ##  ## ######  ####    ##    ##    ### ##   ##     ##       ##
##  ##  ####  ### ## ##  ##   ##   ##     ##  ##   ##    ##    ##  ##
 ####    ##   ##   # ##  ##   ##   ######  ####  ###### ######  ####
""")
glyphs("4 5 6 7 8 9 : , . '", """
   ### ######  ####  ######  ####   ####                         ##
  #### ##     ##         ## ##  ## ##  ##   ##                   ##
 ## ## #####  #####     ##  ##  ## ##  ##   ##                  ##
##  ##     ## ##  ##   ##    ####   #####
######     ## ##  ##  ##    ##  ##     ##
    ## ##  ## ##  ##  ##    ##  ##    ##    ##     ##     ##
    ##  ####   ####   ##     ####   ###     ##     ##     ##
                                                  ##
""")
glyphs("a b c d e f g h i j", """
       ##                ##          ###         ##       ##      ##
       ##                ##         ##           ##
 ####  #####   ####   #####  ####  ####    ##### #####   ###     ###
    ## ##  ## ##  ## ##  ## ##  ##  ##    ##  ## ##  ##   ##      ##
 ##### ##  ## ##     ##  ## ######  ##    ##  ## ##  ##   ##      ##
##  ## ##  ## ##  ## ##  ## ##      ##    ##  ## ##  ##   ##      ##
 ##### #####   ####   #####  ####   ##     ##### ##  ##  ####     ##
                                              ##                  ##
                                           ####                ####
""")
glyphs("k l m n o p q r s t", """
##      ###                                                      ##
##       ##                                                      ##
## ##    ##   ## ##  #####   ####  #####   ##### ## ##   ##### #####
####     ##   ###### ##  ## ##  ## ##  ## ##  ## ### ## ##       ##
###      ##   ###### ##  ## ##  ## ##  ## ##  ## ##      ####    ##
####     ##   ## # # ##  ## ##  ## ##  ## ##  ## ##         ##   ##
## ##   ####  ##   # ##  ##  ####  #####   ##### ##     #####     ###
                                   ##         ##
                                   ##         ##
""")
glyphs("u v w x y z < > - +", """


##  ## ##  ## ##   # ##  ## ##  ## ######    ##  ##            ##
##  ## ##  ## ## # #  ####  ##  ##    ##    ##    ##           ##
##  ## ##  ## ######   ##   ##  ##   ##    ##      ##   ####  ######
##  ##  ####  ######  ####  ##  ##  ##      ##    ##           ##
 #####   ##    ## ## ##  ##  ##### ######    ##  ##            ##
                                ##
                             ####
""")


def letters():
    """All of ASCII from space on, 16 to a row, in cells of 8x12. White to tan, over a dark drop."""
    out = Image.new("RGBA", (128, 72), CLEAR)
    shades = [rgb(c) for c in ("FFFFFF", "FFFFFF", "FFFFFF", "F4EEE0", "E8DCC4", "DCCCAC", "D0BC98", "D0BC98", "D0BC98")]
    for code in range(32, 127):
        rows = GLYPHS.get(chr(code))
        if not rows: continue
        x0, y0 = (code - 32) % 16 * 8, (code - 32) // 16 * 12
        dots = [(x, y) for y, row in enumerate(rows) for x, c in enumerate(row) if c == "#"]
        for x, y in dots: out.putpixel((x0 + x + 1, y0 + y + 1), INK)
        for x, y in dots: out.putpixel((x0 + x, y0 + y), shades[min(y, 8)])
    return out


def write(img, x, y, words, colors):
    """Letters on the sticker, outlined."""
    dots = [(x + i * 7 + dx, y + dy) for i, c in enumerate(words) for dy, row in enumerate(GLYPHS[c]) for dx, on in enumerate(row) if on == "#"]
    for px, py in dots:
        for i in (-1, 0, 1):
            for j in (-1, 0, 1, 2): img.putpixel((px + i, py + j), INK)
    for px, py in dots: img.putpixel((px, py), colors[(py - y) * len(colors) // 7])


# --- The border: a band that sweeps around one corner, as on boxes of the time ---

TOP, SIDE, ROUND = 15, 25, 42       # how thick, and how round inside
EMBLEM = """
.......##.......
......####......
.....######.....
....###oo###....
...###oooo###...
..###ooooo.###..
.###oooooo..###.
###.ooo.ooo..###
..#.oo...oo..#..
..#.oo.w.oo..#..
..#.oowwwoo..#..
..#..owwwo...#..
..#...ooo....#..
..############..
"""


def emblem(img, x0, y0):
    colors = {"#": CREAM, "o": rgb("F08030"), "w": rgb("FFE27A"), ".": rgb("5A1C16")}
    rows = EMBLEM.strip().split("\n")
    for y, row in enumerate(rows):
        inside = [x for x, c in enumerate(row) if c == "#"]
        for x, c in enumerate(row):
            if inside[0] <= x <= inside[-1]: img.putpixel((x0 + x, y0 + y), colors[c])


def border():
    """The whole 320x240 screen; the parts with something in them are cut out by main."""
    line = []
    for i in range(400):            # the inner edge: in from the left, around, and down
        t = i / 399
        line.append((130 + (320 - SIDE - ROUND - 130) * t, TOP * math.sin(t * math.pi / 2) ** .8 - .01))
        a = math.radians(-90 + 90 * t)
        line.append((320 - SIDE - ROUND + ROUND * math.cos(a), TOP + ROUND + ROUND * math.sin(a)))
        line.append((320 - SIDE * math.cos(t * math.pi / 2) ** .8, TOP + ROUND + (232 - TOP - ROUND) * t))
    out = Image.new("RGBA", (320, 240), CLEAR)
    bands = [(1.2, INK), (3.8, GOLD), (5, INK), (7, rgb("E0563A")), (99, rgb("A8322A"))]
    for y in range(240):
        for x in range(320):
            if x < 130 or (y > TOP + ROUND + 2 and x < 320 - SIDE - 2) or (y > TOP + 2 and x < 320 - SIDE - ROUND): continue
            near = min(line, key=lambda p: (p[0] - x - .5) ** 2 + (p[1] - y - .5) ** 2)
            corner_x, corner_y = 320 - SIDE - ROUND, TOP + ROUND
            if x >= corner_x and y < corner_y: outside = math.hypot(x + .5 - corner_x, y + .5 - corner_y) >= ROUND
            elif y < corner_y: outside = y + .5 < near[1]
            else: outside = x + .5 > near[0]
            if not outside: continue
            away = math.hypot(near[0] - x - .5, near[1] - y - .5)
            color = next(c for limit, c in bands if away < limit)
            if color == bands[-1][1] and (x + y) % 4 == 0 and away > 12: color = rgb("94281F" if away < 20 else "80201A")
            out.putpixel((x, y), color)
    emblem(out, 292, 12)
    return out


# --- The sticker, as on a cartridge ---

WIDE, HIGH = 148, 104
BAYER = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]


def ramp(colors, t, x, y):
    """Pick from a row of colors, mixing neighbors in a pattern of dots."""
    at = max(0, min(.999, t)) * (len(colors) - 1)
    return colors[int(at) + (at % 1 > (BAYER[y % 4][x % 4] + .5) / 16)]


def scene():
    img = Image.new("RGBA", (WIDE, HIGH), INK)
    d = ImageDraw.Draw(img)
    sky = [rgb(c) for c in ("1E2448", "3A2C5C", "74365E", "B84A4A", "E87838", "FFB048", "FFE08A")]
    horizon, sun = 50, (70, 47)
    for y in range(horizon + 2):
        for x in range(WIDE):
            glow = max(0, 1 - math.hypot((x - sun[0]) * .8, (y - sun[1]) * 1.5) / 40) * .35
            img.putpixel((x, y), ramp(sky, (y / horizon) ** 1.2 * .85 + glow, x, y))
    d.ellipse([sun[0] - 9, sun[1] - 9, sun[0] + 9, sun[1] + 9], fill=rgb("FFF6C0"))
    for base, tall, color, light, step in ((horizon, 13, "5C3A5C", "8A4C5C", 17), (horizon + 3, 9, "3C3450", "584058", 11)):
        for x in range(WIDE):
            h = tall * (.5 + .3 * math.sin(x / step) + .25 * math.sin(x / step * 2.3 + 1)) * (.45 + .55 * min(1, abs(x - sun[0]) / 50))
            for y in range(int(base - h), base + 3): img.putpixel((x, y), rgb(light if y < base - h + 1.5 else color))
    land = [rgb(c) for c in ("8A7A3C", "6B7A3A", "4E6A38", "355230", "24392A")]
    for y in range(horizon + 3, HIGH):
        for x in range(WIDE): img.putpixel((x, y), ramp(land, (y - horizon) / (HIGH - horizon), x, y))
    for y in range(horizon + 2, HIGH):          # the river takes the light of the sky, and is wide enough for ships
        t = (y - horizon) / (HIGH - horizon)
        mid, half = 68 + 9 * math.sin(t * 4.2) + t * 4, 1 + 17 * math.sin(min(1, t * 1.5) * math.pi / 2)
        for x in range(int(mid - half), int(mid + half) + 1):
            if not 0 <= x < WIDE: continue
            img.putpixel((x, y), rgb("B9783C") if abs(x - mid) > half - 1 else ramp([rgb("FFE08A"), rgb("E89848"), rgb("8A7C88"), rgb("4A6A8C"), rgb("34506E")], t * 1.3, x, y))
    # The newest part of the city stands against the sky: chimneys and a hall of glass.
    brick, shade, glow = rgb("8A4038"), rgb("5C2A30"), rgb("E08848")
    for x, top, wide in ((92, 25, 4), (101, 20, 5), (119, 23, 5)):
        for i in range(26):                                     # smoke, thinner as it drifts
            sx, sy, r = x + 2 - i * .8, top - 2 - 5 * math.sin(i / 11), 1.4 + i * .13
            for py in range(int(sy - r), int(sy + r) + 1):
                for px in range(int(sx - r), int(sx + r) + 1):
                    if 0 <= px < WIDE and py >= 14 and math.hypot(px - sx, py - sy) <= r and BAYER[py % 4][px % 4] > i * .5 - 3: img.putpixel((px, py), rgb("9A6470") if py < sy else rgb("5C4460"))
        d.rectangle([x, top, x + wide - 1, 56], fill=brick); d.rectangle([x + wide - 2, top, x + wide - 1, 56], fill=shade)
        d.line([(x, top), (x, 56)], fill=glow); d.rectangle([x - 1, top, x + wide, top + 1], fill=shade)
    d.rectangle([84, 44, 127, 58], fill=shade)
    for x in range(84, 127, 6): d.polygon([(x, 44), (x, 41), (x + 5, 44)], fill=brick)                              # saw-tooth roofs
    d.pieslice([103, 32, 121, 52], 180, 360, fill=rgb("F6C878")); d.rectangle([101, 42, 123, 52], fill=rgb("E8A858"))
    for x in range(101, 124, 4): d.line([(x, 42), (x, 52)], fill=rgb("8A5A48"))
    d.arc([103, 32, 121, 52], 180, 360, fill=rgb("8A5A48")); d.arc([108, 32, 116, 52], 180, 360, fill=rgb("8A5A48"))
    d.line([(101, 42), (123, 42)], fill=rgb("FFF0C0")); d.line([(112, 29), (112, 32)], fill=rgb("FFF0C0"))
    img.alpha_composite(Image.open(OUT / "ironclad.ci4.png").convert("RGBA"), (69, 46))
    # Below it the older ages, from the sprites of the game: the first huts are nearest.
    spots = [(84, 37, "dense0"), (101, 39, "dense1"), (92, 44, "castle"), (113, 45, "dense3"), (108, 52, "dense2"), (84, 56, "houses0"),
             (99, 59, "houses1"), (115, 61, "houses2"), (90, 67, "houses3"), (107, 70, "huts0"), (93, 77, "huts1"), (112, 80, "huts2"), (78, 74, "huts3")]
    for x, y, name in spots:
        s = Image.open(OUT / f"{name}.ci4.png").convert("RGBA")
        img.alpha_composite(s, (x, y)) if x + 32 <= WIDE else img.alpha_composite(s.crop((0, 0, WIDE - x, 32)), (x, y))
    # A rock in front, and the leader showing a child what became of it all.
    d.polygon([(0, 82), (10, 78), (26, 80), (44, 79), (58, 85), (70, 92), (82, 103), (0, 103)], fill=rgb("3A3038"))
    for a, b in (((0, 82), (10, 78)), ((10, 78), (26, 80)), ((26, 80), (44, 79)), ((44, 79), (58, 85)), ((58, 85), (70, 92))): d.line([a, b], fill=rgb("9A6A50"))
    d.polygon([(8, 86), (30, 84), (22, 94), (4, 96)], fill=rgb("4C3E42")); d.polygon([(36, 88), (56, 90), (48, 98), (32, 96)], fill=rgb("4C3E42"))
    red, dark, deep, lit = (rgb(c) for c in ("B0342A", "7C201E", "501418", "F07838"))
    d.rectangle([29, 62, 32, 79], fill=rgb("6A4630")); d.rectangle([36, 62, 39, 79], fill=rgb("A87048"))        # legs
    d.rectangle([28, 74, 33, 80], fill=rgb("3A2418")); d.rectangle([35, 74, 41, 80], fill=rgb("5A3820"))
    d.polygon([(27, 50), (42, 50), (44, 66), (26, 66)], fill=rgb("8A5A34"))                                       # tunic
    for x in range(27, 44, 3): d.line([(x, 58), (x, 66)], fill=rgb("C89048"))
    d.polygon([(27, 35), (40, 35), (42, 46), (37, 64), (30, 78), (18, 74), (2, 76), (8, 64), (16, 48), (21, 39)], fill=red)   # cape
    d.polygon([(27, 38), (30, 46), (24, 62), (14, 74), (8, 74), (18, 58)], fill=dark)
    d.polygon([(36, 44), (38, 48), (32, 66), (28, 76), (24, 74), (30, 58)], fill=dark)
    d.line([(20, 60), (12, 74)], fill=deep); d.line([(34, 52), (27, 74)], fill=deep)
    d.line([(40, 36), (42, 46), (37, 64), (30, 78)], fill=lit); d.line([(27, 35), (40, 35)], fill=lit)
    d.line([(40, 40), (47, 47)], fill=rgb("C88858"), width=3); d.line([(47, 47), (52, 42)], fill=rgb("E8A870"), width=3)       # arm
    d.line([(52, 28), (52, 81)], fill=rgb("3A2418")); d.line([(53, 28), (53, 81)], fill=rgb("D09050"))            # spear
    d.polygon([(52, 16), (50, 23), (52, 28), (53, 28), (55, 23), (53, 16)], fill=rgb("E8E0D0")); d.line([(51, 22), (52, 27)], fill=rgb("8C8C98"))
    d.rectangle([31, 31, 36, 36], fill=rgb("A86C44"))
    d.ellipse([28, 22, 38, 33], fill=rgb("3A2018")); d.rectangle([36, 26, 39, 31], fill=rgb("E0A070"))            # head
    d.line([(28, 26), (31, 25), (36, 25)], fill=GOLD)
    # The child, a little to the right, pointing.
    d.rectangle([60, 80, 61, 87], fill=rgb("6A4630")); d.rectangle([64, 80, 65, 87], fill=rgb("A87048"))
    d.polygon([(60, 69), (65, 69), (67, 81), (58, 81)], fill=rgb("E8D8A8")); d.polygon([(60, 69), (61, 69), (60, 81), (58, 81)], fill=rgb("A88C68"))
    d.line([(59, 76), (66, 76)], fill=red)
    d.line([(65, 71), (72, 67)], fill=rgb("E0A070"), width=2)
    d.ellipse([59, 60, 66, 68], fill=rgb("5A3420")); d.rectangle([65, 63, 66, 67], fill=rgb("E8A870"))
    return img


def sticker():
    img = scene()
    d = ImageDraw.Draw(img)
    # The brand side of the label: the band and emblem of the border again.
    for y in range(HIGH):
        edge = WIDE - 22 + 14 * (y / HIGH) ** 2
        for x in range(int(edge), WIDE):
            away = x - int(edge)
            img.putpixel((x, y), INK if away == 0 or away == 3 else GOLD if away < 3 else rgb("A8322A"))
    emblem(img, WIDE - 18, 8)
    write(img, 44, 5, "POSTERITY", [METAL[i] for i in (0, 1, 2, 4, 5, 6, 8)])
    # Cut out: arched on top, a cream rim, and one corner coming loose.
    out = Image.new("RGBA", (WIDE + 3, HIGH + 3), CLEAR)

    def inside(x, y, rim):
        x0, y0, x1, y1 = rim, rim, WIDE - 1 - rim, HIGH - 1 - rim
        if not (x0 <= x <= x1 and y0 <= y <= y1): return False
        r = 9 - rim
        cx, cy = min(max(x, x0 + r), x1 - r), min(max(y, y0 + r), y1 - r)
        return math.hypot(x - cx, y - cy) <= r + .3

    fold = lambda x, y: x + y - (WIDE + HIGH - 26)      # past 0 the paper is folded over
    for y in range(HIGH):
        for x in range(WIDE):
            if inside(x, y, 0) and fold(x, y) <= 0: out.putpixel((x + 3, y + 3), rgb("171310"))
    for y in range(HIGH):
        for x in range(WIDE):
            if not inside(x, y, 0) or fold(x, y) > 0: continue
            color = img.getpixel((x, y)) if inside(x, y, 3) else CREAM if inside(x, y, 1) else INK
            back = -fold(x, y)
            if back < 16 and x < WIDE - 6 - 0 and y < HIGH - 5 and x > WIDE - 23 and y > HIGH - 23:
                color = INK if back in (0, 15) else rgb("FFFFFF") if back < 4 else rgb("E8DCC4") if back < 9 else rgb("C4B494")
            out.putpixel((x, y), color)
    return out


def save_many(img, name):
    """Up to 255 colors, for the one picture that needs them."""
    colors = sorted(set(img.getdata()) - {CLEAR})
    assert len(colors) <= 255, f"{name}: {len(colors)} colors"
    table = {c: i for i, c in enumerate([CLEAR] + colors)}
    out = Image.new("P", img.size)
    out.putpalette([c for color in table for c in color[:3]])
    out.putdata([table[p] for p in img.getdata()])
    out.save(OUT / f"{name}.ci8.png", transparency=0)


def main():
    save(logo(), "title_logo")
    save(letters(), "title_letters")
    whole = border()
    corner = TOP + ROUND + 3
    save(whole.crop((130, 0, 320, corner)), "title_corner")
    save(whole.crop((320 - SIDE - 1, corner, 320, 240)), "title_side")
    save_many(sticker(), "title_sticker")
    return whole


if __name__ == "__main__":
    whole = main()
