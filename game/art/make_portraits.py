#!/usr/bin/env python3
"""Draws the leaders, the portraits of the units and the pictures of the technologies, 48x48 in 16 colors each.
Run: python3 make_portraits.py

Shapes are drawn four times as large, and each pixel then takes the color that
covers most of it, so edges are clean and no new colors appear. Light comes from
the left. The red of the first player is changed to the others' in the game.
"""
from collections import Counter

from PIL import Image, ImageDraw

import make_sprites as ms
import ship_pictures as ships
import modern_pictures
import tech_pictures

SIZE, BIG = 48, 4
EXTRA = {                                               # skin, hair and cloth that the map has no use for
    "PALE": "F2CDA8", "PALE_DK": "C99672", "TAN": "D09A68", "TAN_DK": "9C6A44", "BROWN": "96623E", "BROWN_DK": "643E28",
    "FIRE": "E8742C", "FIRE_DK": "A8431C", "GOLD_HAIR": "F0C85A", "GOLD_HAIR_DK": "BA8630", "GRAY_HAIR": "D8D4CC", "GRAY_HAIR_DK": "9A958E",
    "DARK_HAIR": "4A3426", "DARK_HAIR_DK": "2E2019", "ICE": "A8D4E8", "ICE_DK": "6496B4", "SEA": "2E8C94", "SEA_DK": "1E5C68",
    "LEAF": "5E8C3C", "LEAF_DK": "3C6230", "LIP": "A8503C", "NIGHT": "2C3850", "NIGHT_LT": "3C4C68",
}
C = {name: rgb[:3] for name, rgb in ms.PAL.items()} | {n: tuple(int(v[i:i + 2], 16) for i in (0, 2, 4)) for n, v in EXTRA.items()}


class Picture:
    def __init__(self, sky, low):
        """A plain ground of two colors, the lower one rising in a checker."""
        self.img = Image.new("RGB", (SIZE * BIG, SIZE * BIG), C[sky])
        self.draw = ImageDraw.Draw(self.img)
        self.mask = Image.new("1", self.img.size)       # what belongs to the figure
        self.cover = ImageDraw.Draw(self.mask)
        for y in range(SIZE):
            for x in range(SIZE):
                if y > 34 or (y > 24 and (x + y) % 2 == 0) or (y > 15 and x % 2 == 0 and y % 2 == 0):
                    self.draw.rectangle([x * BIG, y * BIG, x * BIG + BIG - 1, y * BIG + BIG - 1], fill=C[low])

    def _both(self, shape, points, color, **more):
        points = [(x * BIG, y * BIG) for x, y in points]
        getattr(self.draw, shape)(points, fill=C[color], **more)
        getattr(self.cover, shape)(points, fill=1, **more)

    def poly(self, color, *points): self._both("polygon", points, color)
    def oval(self, color, x0, y0, x1, y1): self._both("ellipse", [(x0, y0), (x1, y1)], color)
    def box(self, color, x0, y0, x1, y1): self._both("rectangle", [(x0, y0), (x1 - 1 / BIG, y1 - 1 / BIG)], color)
    def line(self, color, wide, *points): self._both("line", points, color, width=round(wide * BIG), joint="curve")

    def ground(self, color, x0, y0, x1, y1):
        """Something behind the figure, and no part of it."""
        self.draw.rectangle([x0 * BIG, y0 * BIG, x1 * BIG - 1, y1 * BIG - 1], fill=C[color])

    def finish(self):
        out, solid = Image.new("RGBA", (SIZE, SIZE)), set()
        for y in range(SIZE):
            for x in range(SIZE):
                part = (x * BIG, y * BIG, (x + 1) * BIG, (y + 1) * BIG)
                covered = [bool(v) for v in self.mask.crop(part).getdata()]
                inside = 2 * sum(covered) >= len(covered)       # half a pixel or more belongs to the figure, and none of the ground shows in it
                if inside: solid.add((x, y))
                votes = Counter(c for c, v in zip(self.img.crop(part).getdata(), covered) if v == inside)
                out.putpixel((x, y), max(sorted(votes), key=votes.get) + (255,))
        for y in range(SIZE):                           # a dark line around the figure
            for x in range(SIZE):
                if (x, y) not in solid and any(p in solid for p in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1))):
                    out.putpixel((x, y), C["INK"] + (255,))
        return out


# --- People ---

def shoulders(p, light, dark, wide=17, top=36):
    p.poly(dark, (24 - wide, 48), (24 - wide + 2, top + 4), (24 - 7, top), (24 + 7, top), (24 + wide - 2, top + 4), (24 + wide, 48))
    p.poly(light, (24 - wide, 48), (24 - wide + 2, top + 4), (24 - 7, top), (24 + 3, top), (24 + 6, 48))


def face(p, skin, wide=8.5, top=12, chin=35, brow="DARK_HAIR_DK", stern=1, eyes="INK"):
    dark, x = skin + "_DK", 24
    p.box(dark, x - 4, chin - 5, x + 5, chin + 4)                                      # neck
    jaw = chin - 6
    p.poly(skin, (x - wide, top + 3), (x - wide + 3, top), (x + wide - 3, top), (x + wide, top + 3), (x + wide, jaw - 2), (x + wide - 3, jaw + 3), (x + 3, chin), (x - 3, chin), (x - wide + 3, jaw + 3), (x - wide, jaw - 2))
    p.poly(dark, (x + wide - 3, top), (x + wide, top + 3), (x + wide, jaw - 2), (x + wide - 3, jaw + 3), (x + 3, chin), (x - 1, chin), (x + wide - 5, jaw + 1), (x + wide - 3, jaw - 4))
    p.oval(skin, x - wide - 2, 21, x - wide + 1, 27)                                    # ears
    p.oval(dark, x + wide - 1, 21, x + wide + 2, 27)
    for side in (-1, 1):
        a = x + side * 4.5
        p.box("SNOW", a - 1.5, 22, a + 1.5, 24)
        p.box(eyes, a - 0.5, 22, a + 0.5 + (side < 0) * 0, 24)
        p.line(brow, 1.2, (a - 2.6, 20.4 - (side > 0) * 0 + side * -0.0 + (stern if side > 0 else 0) * 0), (a + 2.6, 20.4))
        if stern: p.box(brow, a - side * 2.4 - 0.6, 20.6, a - side * 2.4 + 0.6, 21.6)
    p.line(dark, 1.2, (x + 1, 22), (x + 1.4, 27))                                       # nose
    p.box(dark, x - 1.4, 27, x + 2, 28)
    p.box("LIP", x - 2.5, 30.5, x + 2.5, 31.5)


def beard(p, light, dark, end=41, wide=9):
    x = 24
    p.poly(dark, (x - wide, 24), (x - wide + 2, 29), (x - 4, 28.5), (x + 4, 28.5), (x + wide - 2, 29), (x + wide, 24), (x + wide, 31), (x + 5, end - 2), (x, end + 1), (x - 5, end - 2), (x - wide, 31))
    p.poly(light, (x - wide, 24), (x - wide + 2, 29), (x - 4, 28.5), (x + 2, 28.5), (x + 3, 34), (x - 1, end), (x - 5, end - 2), (x - wide, 31))
    p.box("LIP", x - 2, 30.5, x + 2, 31.5)


# --- The leaders ---

def ashfolk():
    """Flame-red hair standing up, ash across the eyes, wolf fur on the shoulders."""
    p = Picture("NIGHT", "FIRE_DK")
    p.poly("FIRE_DK", (12, 30), (11, 14), (8, 9), (14, 9), (14, 3), (20, 6), (24, 0), (28, 6), (34, 2), (34, 9), (40, 9), (37, 15), (37, 32), (33, 38), (15, 38))
    p.poly("FIRE", (13, 30), (12, 14), (10, 10), (15, 10), (16, 5), (21, 8), (24, 2), (26, 8), (27, 12), (16, 16), (16, 34))
    shoulders(p, "STONE_DK", "ROCK_DK", 21, 36)
    face(p, "PALE", brow="FIRE_DK")
    for a in (19.5, 28.5): p.box("ROCK_DK", a - 2.5, 25, a + 2.5, 27)                    # ash paint
    p.line("BANNER", 1, (17, 27), (17, 30)); p.line("BANNER", 1, (31, 27), (31, 30))
    p.poly("FIRE", (15, 19), (15, 11), (24, 9), (33, 11), (33, 18), (29, 13), (25, 16), (22, 13), (18, 16))
    for x in range(6, 44, 4): p.poly("STONE" if x < 26 else "STONE_DK", (x - 3, 40), (x, 35 + abs(x - 24) / 6), (x + 3, 40), (x, 46))
    p.oval("MARK", 21, 40, 27, 46); p.oval("FIRE_DK", 23, 42, 25.5, 44.5)
    return p


def tidewardens():
    """A sea captain: dark skin, a blue scarf on the head, a gold ring, a white beard cut short."""
    p = Picture("ICE", "SEA")
    shoulders(p, "SEA", "SEA_DK", 19)
    face(p, "BROWN", brow="GRAY_HAIR", stern=0)
    beard(p, "GRAY_HAIR", "GRAY_HAIR_DK", 38, 8.5)
    p.poly("SEA_DK", (14, 19), (14, 12), (19, 6), (29, 6), (34, 12), (34, 19), (38, 26), (41, 34), (36, 33), (33, 20))
    p.poly("SEA", (14, 19), (14, 12), (19, 6), (26, 6), (28, 18), (24, 17))
    p.line("MARK", 1.6, (14, 18.5), (24, 16.8), (34, 18.5))
    p.oval("MARK", 12.4, 26, 16, 30.5); p.oval("SEA", 13.6, 27.2, 15, 29.2)
    p.poly("SNOW", (17, 37), (24, 47), (31, 37), (27, 37), (24, 41), (21, 37))
    p.line("MARK", 1.4, (9, 41), (12, 48)); p.line("MARK", 1.4, (39, 41), (36, 48))
    return p


def oakholders():
    """An old scholar in a green hood, with oak leaves on the brow and round glasses."""
    p = Picture("WALL_DK", "WOOD_DK")
    p.poly("LEAF_DK", (8, 48), (10, 22), (15, 8), (24, 2), (33, 8), (38, 22), (40, 48))
    p.poly("LEAF", (8, 48), (10, 22), (15, 8), (24, 2), (25, 5), (16, 14), (14, 30), (17, 48))
    p.poly("FOREST_DK", (14, 34), (14, 14), (19, 8), (29, 8), (34, 14), (34, 34))
    face(p, "PALE", wide=8, top=13, brow="SNOW", stern=0)
    p.poly("GRAY_HAIR_DK", (15, 24), (18, 29), (30, 29), (33, 24), (33, 34), (29, 47), (24, 48), (19, 47), (15, 34))
    p.poly("GRAY_HAIR", (15, 24), (18, 29), (28, 29), (28, 36), (24, 47), (19, 47), (15, 34))
    p.line("GRAY_HAIR_DK", 0.9, (20, 34), (21, 44)); p.line("SNOW", 0.9, (17, 31), (19, 41))
    p.box("LIP", 22, 30.5, 26, 31.5)
    for a in (19.5, 28.5):                                                              # glasses
        p.oval("MARK", a - 3.6, 19.6, a + 3.6, 26.6); p.oval("SNOW", a - 2.5, 20.8, a + 2.5, 25.6); p.box("INK", a - 0.6, 22, a + 0.9, 24.2)
    p.line("MARK", 1, (23, 22.4), (25, 22.4))
    for x, y in ((16, 14), (20, 11.5), (24, 10.5), (28, 11.5), (32, 14)):
        p.oval("FIELD_DK", x - 2.4, y - 1.6, x + 2.4, y + 1.8); p.box("MARK", x - 0.5, y + 0.5, x + 0.8, y + 1.8)
    return p


def stonekin():
    """Broad and bald, a braided brown beard, a circlet of stone, a mason's apron."""
    p = Picture("ROCK_DK", "STONE_DK")
    shoulders(p, "WOOD", "WOOD_DK", 22, 35)
    p.poly("STONE", (17, 48), (18, 36), (30, 36), (31, 48))
    face(p, "TAN", wide=10, top=8, brow="DARK_HAIR")
    p.poly("TAN_DK", (28, 8), (32, 9), (34, 13), (34, 18), (31, 13))
    p.oval("PALE", 17, 9.5, 20.5, 12)
    beard(p, "DARK_HAIR", "DARK_HAIR_DK", 40, 10.5)
    for x in (18, 24, 30):
        p.poly("DARK_HAIR" if x < 28 else "DARK_HAIR_DK", (x - 2.4, 36), (x + 2.4, 36), (x + 1.6, 45), (x - 1.6, 45)); p.box("MARK", x - 1.7, 41, x + 1.7, 43)
    p.box("STONE_DK", 13.6, 14.6, 34.4, 18.4); p.box("STONE", 13.6, 14.6, 27, 17)
    p.poly("MARK", (24, 13), (26.4, 16.4), (24, 19.6), (21.6, 16.4))
    return p


def sunfielders():
    """A farmer queen: a wide straw hat with poppies, two golden braids, a smile."""
    p = Picture("ICE", "FIELD")
    shoulders(p, "WALL", "WALL_DK", 16)
    for x, tone in ((13.5, "GOLD_HAIR"), (34.5, "GOLD_HAIR_DK")):
        p.poly(tone, (x - 2.5, 20), (x + 2.5, 20), (x + 2.6, 44), (x, 47), (x - 2.6, 44))
        for y in (27, 32, 37): p.line("GOLD_HAIR_DK" if x < 24 else "WOOD", 0.9, (x - 2.2, y), (x + 2.2, y + 2.2))
        p.box("BANNER", x - 2.4, 41, x + 2.4, 43)
    face(p, "TAN", wide=8, brow="GOLD_HAIR_DK", stern=0)
    p.box("TAN", 21, 30, 27, 32); p.line("LIP", 1.3, (20.6, 29.8), (22, 31.2), (26, 31.2), (27.4, 29.8))
    p.poly("GOLD_HAIR", (15, 24), (15, 14), (33, 14), (33, 24), (31, 18), (25, 16), (18, 19))
    p.oval("THATCH_DK", 3, 10, 45, 19); p.oval("THATCH", 3, 9, 43, 16.5)
    p.poly("THATCH_DK", (14, 13), (16, 4), (20, 2), (29, 2), (33, 5), (34, 13)); p.poly("THATCH", (14, 13), (16, 4), (20, 2), (27, 2), (28, 13))
    p.box("BANNER", 14, 10.4, 34, 13)
    p.oval("BANNER", 13, 7, 19, 13); p.oval("MARK", 15, 9, 17, 11)
    p.oval("BANNER", 18, 9, 23, 14); p.oval("MARK", 19.8, 10.8, 21.4, 12.4)
    p.line("LEAF", 1.6, (18, 37), (24, 45), (30, 37))
    return p


def frostmere():
    """Pale, with ice-blue eyes and silver hair in a deep fur hood, a frost star on the brow."""
    p = Picture("NIGHT", "NIGHT_LT")
    for x, y in ((5, 6), (41, 9), (8, 20), (43, 24), (3, 31), (37, 3)): p.draw.rectangle([x * BIG, y * BIG, x * BIG + 3, y * BIG + 3], fill=C["SNOW"])
    shoulders(p, "ICE_DK", "SEA_DK", 20)
    p.oval("STONE", 7, 1, 41, 43); p.oval("SNOW", 7, 1, 37, 41)
    for x, y in ((9, 13), (7, 22), (9, 31), (14, 38), (15, 5), (24, 2), (33, 5), (39, 13), (41, 22), (39, 31), (34, 38)):
        p.oval("SNOW" if x < 30 else "STONE", x - 3.6, y - 3.4, x + 3.6, y + 3.8)
    p.oval("SEA_DK", 12.5, 6.5, 35.5, 40)
    p.poly("GRAY_HAIR_DK", (15, 34), (14, 15), (20, 9), (28, 9), (34, 15), (33, 34)); p.poly("GRAY_HAIR", (15, 34), (14, 15), (20, 9), (24, 9), (24, 34))
    face(p, "PALE", wide=7.5, top=13, brow="GRAY_HAIR_DK", eyes="ICE_DK")
    p.poly("GRAY_HAIR", (16, 24), (16, 13), (24, 11), (19, 17)); p.poly("GRAY_HAIR_DK", (32, 24), (32, 13), (24, 11), (29, 17))
    p.poly("ICE", (24, 10), (25.4, 13.6), (24, 18), (22.6, 13.6)); p.line("ICE", 1, (21.4, 13.8), (26.6, 13.8))
    p.poly("SNOW", (15, 40), (24, 44), (33, 40), (31, 48), (17, 48)); p.oval("ICE", 21.6, 41, 26.4, 46)
    return p


def reedfolk():
    """A river elder: warm brown skin, dark hair going gray and pinned up with reeds, a wrap the green of water plants."""
    p = Picture("SEA", "LEAF_DK")
    for x, lean, tall in ((4, 1, 9), (9, -1, 15), (40, 1, 13), (45, -1, 7)):               # bulrushes behind
        p.draw.line([(x * BIG, 48 * BIG), ((x + lean) * BIG, tall * BIG)], fill=C["LEAF"], width=5)
        p.draw.ellipse([(x + lean - 1.7) * BIG, (tall - 1) * BIG, (x + lean + 1.7) * BIG, (tall + 9) * BIG], fill=C["DARK_HAIR"])
    shoulders(p, "LEAF", "LEAF_DK", 18)
    p.line("GOLD_HAIR", 1.7, (23, 9), (12, 0)); p.line("GOLD_HAIR_DK", 1.7, (25, 9), (36, 1))   # the reeds that hold the hair
    p.oval("DARK_HAIR_DK", 16, 0, 32, 13); p.oval("DARK_HAIR", 16, 0, 28, 11)
    p.poly("DARK_HAIR_DK", (13, 28), (13, 15), (18, 8), (30, 8), (35, 15), (35, 28)); p.poly("DARK_HAIR", (13, 28), (13, 15), (18, 8), (26, 8), (26, 28))
    face(p, "BROWN", wide=8.5, top=12, brow="GRAY_HAIR_DK", stern=0)
    p.box("BROWN", 21, 30, 27, 32); p.line("LIP", 1.3, (20.4, 29.8), (22, 31.3), (26, 31.3), (27.6, 29.8))
    p.poly("DARK_HAIR", (15, 23), (15, 13), (24, 10), (22, 14), (18, 17)); p.poly("DARK_HAIR_DK", (33, 23), (33, 13), (24, 10), (27, 14), (30, 17))
    p.line("GRAY_HAIR", 1.5, (23, 10.6), (18.4, 14), (15.8, 20)); p.line("GRAY_HAIR", 1.3, (22, 2), (20, 8))
    p.oval("ICE", 12.6, 27, 15.6, 31); p.oval("ICE", 32.6, 27, 35.6, 31)
    p.poly("SEA_DK", (13, 38), (24, 46), (35, 38), (39, 42), (25, 48), (20, 48), (9, 42)); p.line("ICE", 1.2, (12, 40), (24, 47.4), (36, 40))
    return p


def duskmarch():
    """A marshal at nightfall: a high dark collar edged with silver, black hair swept back, a moustache, a crescent moon at the throat."""
    p = Picture("NIGHT", "ROOF0_DK")
    for x, y in ((5, 5), (42, 7), (10, 14), (38, 17)): p.draw.rectangle([x * BIG, y * BIG, x * BIG + 3, y * BIG + 3], fill=C["SNOW"])
    p.poly("INK", (1, 48), (3, 38), (10, 34), (9, 22), (17, 34), (31, 34), (39, 22), (38, 34), (45, 38), (47, 48))
    p.poly("NIGHT_LT", (3, 48), (5, 39), (12, 35), (11, 26), (18, 36), (24, 40), (24, 48))
    p.line("STEEL", 1.4, (9.6, 23), (17, 35), (24, 40)); p.line("STEEL_DK", 1.4, (38.4, 23), (31, 35), (24, 40))
    p.poly("INK", (14, 25), (13, 13), (18, 6), (30, 5), (35, 12), (34, 25))
    face(p, "PALE", wide=8, top=11, brow="INK")
    p.poly("INK", (15.6, 21), (15, 12), (20, 6), (30, 6), (33, 12), (32.4, 21), (31, 14), (24, 11.4), (17.4, 14)); p.line("NIGHT_LT", 1.3, (17, 12), (21, 8), (28, 7.4))
    p.poly("INK", (24, 28.4), (28.6, 29.2), (31, 27.6), (29.4, 31), (24, 30.4), (18.6, 31), (17, 27.6), (19.4, 29.2))
    for x in (7, 39):                                                                       # epaulets
        p.poly("GOLD_HAIR_DK", (x - 5, 41), (x + 6, 38), (x + 7, 42), (x - 5, 45))
        p.poly("GOLD_HAIR", (x - 5, 41), (x + 6, 38), (x + 6, 39.6), (x - 5, 42.6))
    p.poly("ROOF0_DK", (17, 36), (31, 36), (28, 48), (20, 48)); p.oval("SNOW", 20, 38, 28.4, 46.4); p.oval("ROOF0_DK", 22.8, 37, 29.6, 44)
    return p


def lampwrights():
    """A keeper of lamps: night-blue hair cut short, a round collar with stars, a lit lantern held up."""
    p = Picture("NIGHT", "NIGHT_LT")
    for x, y in ((5, 4), (12, 9), (33, 3), (4, 21), (29, 7)): p.draw.rectangle([x * BIG, y * BIG, x * BIG + 3, y * BIG + 3], fill=C["SNOW"])
    p.draw.ellipse([32 * BIG, 10 * BIG, 54 * BIG, 32 * BIG], fill=C["FIRE_DK"])
    shoulders(p, "NIGHT_LT", "INK", 19)
    p.poly("INK", (13, 31), (13, 13), (19, 5), (29, 5), (35, 13), (35, 30)); p.poly("NIGHT_LT", (13, 31), (13, 13), (19, 5), (24, 5), (18, 14), (17, 31))
    face(p, "TAN", wide=8, top=12, brow="INK", stern=0)
    p.poly("INK", (15.6, 20), (15, 11), (21, 7), (30, 8), (33, 13), (32.6, 20), (28, 15.4), (20, 15.4)); p.line("NIGHT_LT", 1.4, (16, 14), (21, 9), (27, 9))
    p.poly("GOLD_HAIR_DK", (12, 38), (24, 46), (36, 38), (37, 42), (24, 48), (11, 42)); p.poly("GOLD_HAIR", (12, 38), (24, 46), (24, 48), (11, 42))
    p.line("GOLD_HAIR_DK", 1.4, (37, 15), (41, 11), (45, 15)); p.poly("GOLD_HAIR_DK", (35, 18), (41, 13.6), (47, 18)); p.box("FIRE", 36, 18, 46, 30); p.box("MARK", 38, 19.4, 44, 29); p.poly("SNOW", (41, 20.6), (43, 25), (41, 28), (39, 25))
    p.box("GOLD_HAIR_DK", 35, 30, 47, 33); p.poly("TAN", (37, 33), (45, 33), (46, 39), (38, 40)); p.poly("NIGHT_LT", (37, 39), (46, 38), (47, 48), (36, 48))
    return p


def farsteppe():
    """A rider of the plains: a tall fur hat with a feather, two long dark braids, cheeks red from the wind."""
    p = Picture("ICE", "GOLD_HAIR_DK")
    shoulders(p, "ROOF0", "ROOF0_DK", 20)
    face(p, "TAN", wide=9, top=12, brow="DARK_HAIR_DK")
    p.box("LIP", 16, 26.4, 19, 28.4); p.box("LIP", 29, 26.4, 32, 28.4)
    p.poly("SNOW", (33, 8), (37, 0), (43, 0), (41, 5), (36, 12)); p.poly("DARK_HAIR", (38.6, 0), (43, 0), (41.6, 4), (39, 4))
    p.poly("ROOF0", (15, 9), (20, 0), (28, 0), (33, 9)); p.poly("ROOF0_DK", (25, 0), (28, 0), (33, 9), (26, 9))
    for x in range(12, 38, 4): p.oval("HORSE" if x < 27 else "HORSE_DK", x - 2.8, 7, x + 3.4, 16)
    p.poly("SNOW", (14, 48), (20, 37), (24, 41), (20, 48)); p.poly("STONE", (34, 48), (28, 37), (24, 41), (28, 48))
    for x, color in ((12, "DARK_HAIR"), (36, "DARK_HAIR_DK")):                        # the braids
        for y in range(18, 46, 5): p.oval(color, x - 2.8, y, x + 2.8, y + 6)
        p.box("MARK", x - 2.4, 42, x + 2.4, 44.4)
    return p


def brasshaven():
    """A maker: gray hair pinned up, goggles of brass on the forehead, a leather apron, a spot of soot."""
    p = Picture("STONE_DK", "ROCK_DK")
    shoulders(p, "WALL", "WALL_DK", 18); p.poly("HORSE_DK", (13, 48), (15, 39), (33, 39), (35, 48)); p.poly("HORSE", (13, 48), (15, 39), (25, 39), (26, 48))
    p.line("HORSE", 2.6, (16, 40), (18, 35.4)); p.line("HORSE_DK", 2.6, (32, 40), (30, 35.4))
    p.oval("GRAY_HAIR_DK", 18, 0, 33, 12); p.oval("GRAY_HAIR", 18, 0, 29, 10)
    p.poly("GRAY_HAIR_DK", (13, 27), (13, 14), (19, 7), (29, 7), (35, 14), (35, 27)); p.poly("GRAY_HAIR", (13, 27), (13, 14), (19, 7), (26, 7), (26, 20))
    face(p, "PALE", wide=8.5, top=13, brow="GRAY_HAIR_DK", stern=0); p.box("PALE", 21, 30, 27, 32); p.line("LIP", 1.3, (20.4, 30), (22, 31.3), (26, 31.3), (27.6, 30))
    p.box("ROCK_DK", 28, 27, 31, 28.6)
    p.line("HORSE_DK", 2.4, (13, 15), (35, 15))
    for x in (18.6, 29.4): p.oval("GOLD_HAIR_DK", x - 5.2, 9.4, x + 5.2, 19); p.oval("GOLD_HAIR", x - 5.2, 9.4, x + 4, 18); p.oval("SEA", x - 3, 11.4, x + 3, 17); p.box("ICE", x - 2, 12.4, x, 14)
    p.oval("GOLD_HAIR_DK", 37, 27, 48, 38); p.oval("GOLD_HAIR", 37, 27, 46.6, 37); p.oval("ROCK_DK", 40, 30, 45, 35)
    for x, y in ((42.5, 26.4), (36.4, 32.4), (42.5, 38.4)): p.box("GOLD_HAIR", x - 1.4, y - 1.4, x + 1.4, y + 1.4)
    p.line("STEEL_DK", 2.2, (42.5, 39), (42.5, 48))
    return p


def highterrace():
    """A steward of the terraces: a topknot with a green pin, a thin beard, a high collar, steps of fields behind."""
    p = Picture("ICE", "LEAF_DK")
    for y, x in ((14, 34), (21, 30), (28, 26)):
        p.ground("LEAF_DK", x, y, 48, 48); p.ground("LEAF", x, y, 48, y + 3)
    for y, x in ((22, 9), (30, 13)):
        p.ground("LEAF_DK", 0, y, x, 48); p.ground("LEAF", 0, y, x, y + 3)
    shoulders(p, "GOLD_HAIR_DK", "HORSE_DK", 19)
    p.oval("INK", 19, 0, 29, 10); p.line("LEAF", 1.8, (13, 7), (35, 3)); p.oval("MARK", 11, 5, 15, 9)
    p.poly("INK", (14, 24), (14, 13), (19, 7), (29, 7), (34, 13), (34, 24)); p.line("DARK_HAIR", 1.4, (16, 14), (20, 9), (26, 9))
    face(p, "TAN", wide=8.4, top=12, chin=36, brow="INK")
    p.line("INK", 1.3, (18, 32), (20, 29.4), (28, 29.4), (30, 32)); p.poly("INK", (22.4, 33.4), (25.6, 33.4), (24.6, 42), (23.4, 42))
    p.poly("LEAF", (8, 48), (13, 38), (18, 35), (24, 44), (22, 48)); p.poly("LEAF_DK", (40, 48), (35, 38), (30, 35), (24, 44), (26, 48)); p.line("MARK", 1.3, (18, 36), (24, 45), (30, 36))
    return p


def anyone():
    """Somebody still in the shadows."""
    p = Picture("FOG", "FOG_LT")
    p.poly("STONE_DK", (4, 48), (7, 39), (17, 35), (13, 26), (14, 13), (20, 7), (28, 7), (34, 13), (35, 26), (31, 35), (41, 39), (44, 48))
    p.line("MARK", 3.6, (19.5, 18), (20.5, 14.6), (24, 13), (27.6, 14.6), (28.2, 18), (24.4, 22), (24, 26)); p.box("MARK", 22.2, 28.4, 25.8, 32)
    return p


# --- Units: someone from their ranks, in the player's color ---

def land(): return Picture("OCEAN_LT", "GRASS_DK")
def tunic(p, wide=17): shoulders(p, "TEAM0", "TEAM0_DK", wide)
def mail(p, wide=18): shoulders(p, "STEEL", "STEEL_DK", wide)


def spear(p, x, tip="STEEL"):
    p.line("WOOD_DK", 2, (x, 10), (x, 48))
    p.poly("STEEL_DK", (x, 0), (x + 2.8, 7), (x, 12), (x - 2.8, 7)); p.poly(tip, (x, 0), (x, 12), (x - 2.8, 7))


def shield(p, x, y, r, face_="TEAM0"):
    p.oval("STEEL_DK", x - r, y - r, x + r, y + r); p.oval("TEAM0_DK", x - r + 1.6, y - r + 1.6, x + r - 1.6, y + r - 1.6)
    p.oval(face_, x - r + 1.6, y - r + 1.6, x + r - 3.4, y + r - 2.6); p.oval("STEEL", x - 2.4, y - 2.4, x + 2.4, y + 2.4)


def settler():
    p = land(); tunic(p)
    p.poly("THATCH_DK", (36, 19), (44, 19), (41.6, 25), (47, 33), (45, 43), (33, 43), (31, 33), (38, 25)); p.poly("THATCH", (36, 19), (41, 19), (40, 25), (43, 33), (41, 41), (33, 41), (32, 33), (38, 25))
    p.line("WOOD_DK", 1.6, (37, 24.6), (43, 24.6))
    face(p, "SKIN", stern=0); beard(p, "HORSE", "HORSE_DK", 36, 8.5)
    p.poly("WOOD_DK", (15, 14), (17, 5), (31, 5), (33, 14)); p.poly("WOOD", (15, 14), (17, 5), (27, 5), (27, 14)); p.oval("WOOD_DK", 8, 11.6, 40, 19); p.oval("WOOD", 8, 11, 36, 16.6); p.box("DARK_HAIR_DK", 15, 10.4, 33, 13)
    p.line("WOOD_DK", 2.2, (6, 14), (6, 48))
    return p


def worker():
    p = land(); shoulders(p, "WALL", "WALL_DK"); p.box("TEAM0", 17, 38, 21, 48); p.box("TEAM0_DK", 27, 38, 31, 48)
    p.line("WOOD_DK", 2.6, (38, 14), (38, 48)); p.line("STEEL_DK", 3.6, (29, 13), (34, 9), (40, 8.6), (46, 12)); p.line("STEEL", 1.6, (29, 12), (34, 8.4), (40, 8))
    face(p, "SKIN", stern=0); p.poly("WOOD_DK", (15, 27), (18, 30), (30, 30), (33, 27), (31, 33), (24, 35.6), (17, 33)); p.box("LIP", 22, 30.5, 26, 31.5)
    p.oval("THATCH_DK", 9, 11, 39, 19); p.oval("THATCH", 9, 10.4, 36, 17); p.poly("THATCH", (16, 13), (18, 5), (29, 5), (32, 13)); p.box("TEAM0", 16, 11, 32, 13.4)
    return p


def scout():
    p = land(); tunic(p, 18)
    p.poly("TEAM0_DK", (11, 38), (13, 14), (20, 5), (27, 3), (35, 14), (37, 38)); p.poly("TEAM0", (11, 38), (13, 14), (20, 5), (27, 3), (18, 14), (16, 36))
    p.poly("INK", (15, 33), (16, 15), (21, 10), (28, 10), (33, 16), (33, 33))
    face(p, "SKIN", wide=7.5, top=13); p.poly("INK", (15.6, 19), (16, 13), (32, 13), (32.4, 19), (24, 17))
    p.line("WOOD", 2.2, (42, 6), (42, 48)); p.oval("MARK", 21.6, 37, 26.4, 42)
    return p


def warrior():
    p = land(); tunic(p); face(p, "SKIN")
    p.poly("WOOD_DK", (13, 26), (13, 12), (19, 5), (28, 5), (33, 11), (33, 25), (31, 18), (16, 18)); p.poly("WOOD", (13, 26), (13, 12), (19, 5), (25, 5), (26, 18), (16, 18))
    beard(p, "HORSE", "HORSE_DK", 37, 8.5)
    p.line("WOOD_DK", 2.4, (38, 3), (38, 48)); p.poly("STEEL_DK", (38, 7), (41, 6.4), (44, 3), (46, 7), (46.4, 11), (46, 15), (44, 19), (41, 14.6), (38, 14)); p.poly("STEEL", (38, 7), (41, 6.4), (44, 3), (46, 7), (46.4, 11), (38, 10.6))
    return p


def archer():
    p = land(); tunic(p)
    p.line("WOOD_DK", 2.6, (36, 1), (43, 10), (45, 24), (43, 38), (36, 47)); p.line("SNOW", 0.9, (36, 1), (36, 47))
    p.line("WOOD", 1.4, (22, 40), (46, 24)); p.poly("STEEL", (48, 22.4), (43.4, 23.4), (45.6, 27))
    face(p, "SKIN"); p.poly("WOOD_DK", (14, 28), (14, 14), (34, 14), (34, 26), (32, 18), (16, 18))
    p.poly("LEAF_DK", (9, 18), (15, 9), (23, 5), (31, 8), (34, 13), (34, 17)); p.poly("LEAF", (9, 18), (15, 9), (23, 5), (27, 6.4), (26, 14)); p.line("LEAF_DK", 2, (8, 18), (22, 15.4), (34, 17))
    p.poly("TEAM0", (17, 14), (13, 5), (6, 1), (8, 8), (14, 15))
    return p


def spearman():
    p = land(); tunic(p); spear(p, 42); face(p, "SKIN")
    p.poly("STEEL_DK", (13, 25), (13, 13), (19, 6), (29, 6), (35, 13), (35, 25), (32, 18), (16, 18)); p.poly("STEEL", (13, 25), (13, 13), (19, 6), (25, 6), (27, 18), (16, 18)); p.box("STEEL_DK", 23, 16, 25.6, 26)
    shield(p, 11, 41, 11)
    return p


def swordsman():
    p = land(); tunic(p, 19)
    p.poly("STEEL_DK", (39, 3), (42, 0), (45, 3), (45, 33), (39, 33)); p.box("STEEL", 39, 4, 42, 33); p.box("MARK", 35, 32, 48, 35); p.box("WOOD_DK", 40.4, 35, 43.6, 42)
    face(p, "SKIN"); p.poly("STEEL_DK", (13, 30), (12, 14), (19, 6), (29, 6), (36, 14), (35, 30), (32, 30), (32, 19), (16, 19), (16, 30)); p.poly("STEEL", (13, 30), (12, 14), (19, 6), (26, 6), (27, 19), (16, 19), (16, 30))
    p.poly("TEAM0", (22, 7), (18, 1), (27, 0), (35, 4), (31, 6), (26, 7)); p.box("STEEL_DK", 22.6, 17, 25.6, 27)
    return p


def pikeman():
    p = land(); mail(p); spear(p, 42); p.poly("STEEL", (39, 10), (33, 15), (39, 18)); face(p, "SKIN")
    beard(p, "HORSE", "HORSE_DK", 36, 8.5)
    p.oval("STEEL_DK", 7, 13, 41, 20); p.poly("STEEL", (7, 16), (15, 13), (17, 6), (24, 3), (27, 5), (27, 17), (14, 19)); p.poly("STEEL_DK", (27, 5), (31, 7), (33, 13), (38, 16), (27, 18))
    p.poly("TEAM0", (14, 37), (24, 42), (34, 37), (34, 41), (24, 46), (14, 41))
    return p


def horse(p, light="HORSE", dark="HORSE_DK", armor=None, bridle="TEAM0"):
    """The head of the horse, in front."""
    mane = armor or "INK"
    p.line("INK", 2.6, (36, 27), (34, 21), (31, 26), (23, 32), (15, 40), (16, 45), (21, 47), (29, 42), (30, 48))
    p.poly(dark, (48, 48), (44, 33), (36, 26), (34, 21), (31, 26), (23, 32), (15, 40), (16, 45), (21, 47), (29, 42), (30, 48))
    p.poly(light, (36, 48), (38, 35), (34, 28), (31, 26), (23, 32), (15, 40), (16, 45), (21, 47), (29, 42), (30, 48))
    p.line(mane, 2.6, (35, 25), (42, 32), (46, 45)); p.box("INK", 29, 32, 31.4, 34); p.box("INK", 17, 41, 18.6, 42.6)
    p.line(bridle, 1.5, (23, 32), (26, 43)); p.line(bridle, 1.5, (26, 42), (38, 45))


def horseman():
    p = land(); tunic(p); spear(p, 7); face(p, "SKIN", chin=33)
    p.poly("WOOD_DK", (14, 22), (14, 12), (20, 6), (28, 6), (34, 12), (34, 22), (31, 16), (17, 16)); p.poly("WOOD", (14, 22), (14, 12), (20, 6), (25, 6), (26, 16), (17, 16)); p.box("TEAM0", 14, 14, 34, 16.4)
    horse(p)
    return p


def knight():
    p = land(); mail(p, 19)
    p.poly("STEEL_DK", (13, 35), (13, 13), (20, 6), (28, 6), (35, 13), (35, 34), (24, 38)); p.poly("STEEL", (13, 35), (13, 13), (20, 6), (24, 6), (25, 38))
    p.box("INK", 15, 20, 33, 23); p.box("STEEL_DK", 23, 18, 25.4, 34)
    for y in (27, 30, 33): p.box("INK", 27, y, 31, y + 1)
    p.poly("TEAM0", (23, 7), (17, 0), (28, 0), (39, 5), (40, 14), (35, 9), (28, 7)); p.poly("TEAM0_DK", (28, 0), (39, 5), (40, 14), (35, 9))
    horse(p, "TEAM0", "TEAM0_DK", "STEEL_DK", "MARK")
    p.poly("HORSE", (23, 32), (15, 40), (16, 45), (21, 47), (26, 43.6)); p.line("MARK", 1.5, (23, 32), (26, 43)); p.box("INK", 17, 41, 18.6, 42.6)
    return p


def cavalry():
    p = land(); tunic(p); p.line("MARK", 1.4, (15, 38), (24, 46)); face(p, "SKIN", chin=33)
    p.line("HORSE_DK", 1.6, (19, 29), (24, 28), (29, 29))
    p.poly("INK", (14, 17), (16, 2), (32, 2), (34, 17)); p.box("TEAM0", 15.6, 3, 21, 14); p.box("MARK", 14, 14, 34, 16.4); p.oval("MARK", 21, 5, 27, 11)
    p.line("STEEL_DK", 3, (3, 2), (5, 18), (10, 33)); p.line("STEEL", 1.4, (3, 2), (5, 18), (10, 33)); p.oval("MARK", 6, 31, 14, 37)
    horse(p, "SNOW", "STONE_DK")
    return p


def musketeer():
    p = land(); tunic(p); p.poly("SNOW", (16, 37), (24, 44), (32, 37), (30, 36), (18, 36))
    face(p, "SKIN"); p.line("HORSE_DK", 1.8, (18, 28.6), (23, 29.4)); p.line("HORSE_DK", 1.8, (30, 28.6), (25, 29.4)); p.poly("HORSE_DK", (22, 32.4), (26, 32.4), (24, 37))
    p.poly("HORSE_DK", (13, 32), (14, 17), (17, 17), (16, 34)); p.poly("HORSE_DK", (35, 32), (34, 17), (31, 17), (32, 34))
    p.oval("INK", 5, 11, 43, 20); p.poly("INK", (15, 14), (17, 5), (31, 5), (33, 14)); p.box("MARK", 15.4, 11.6, 32.6, 13.4); p.poly("TEAM0", (30, 13), (36, 3), (44, 1), (47, 7), (41, 6), (36, 13))
    p.line("WOOD_DK", 3.4, (41, 26), (41, 48)); p.line("STEEL_DK", 2.2, (41, 14), (41, 34))
    return p


def great():
    p = Picture("NIGHT", "NIGHT_LT"); tunic(p, 19)
    for i in range(12):                                                                 # rays
        from math import cos, sin, pi
        a, b = i * pi / 6 - 0.13, i * pi / 6 + 0.13
        p.draw.polygon([(24 * BIG, 20 * BIG), ((24 + 40 * cos(a)) * BIG, (20 + 40 * sin(a)) * BIG), ((24 + 40 * cos(b)) * BIG, (20 + 40 * sin(b)) * BIG)], fill=C["WOOD_DK"])
    tunic(p, 19); face(p, "SKIN", stern=0, brow="SNOW")
    p.poly("STONE", (15, 24), (18, 29), (30, 29), (33, 24), (32, 35), (24, 45), (16, 35)); p.poly("SNOW", (15, 24), (18, 29), (28, 29), (27, 36), (24, 45), (16, 35)); p.box("LIP", 22, 30.5, 26, 31.5)
    p.poly("SNOW", (14, 24), (14, 12), (20, 6), (28, 6), (34, 12), (34, 24), (31, 15), (17, 15))
    p.line("MARK", 2, (14, 15), (24, 13), (34, 15)); p.poly("MARK", (24, 7), (26, 11), (30, 12), (26, 14), (24, 18), (22, 14), (18, 12), (22, 11))
    p.line("MARK", 1.6, (14, 38), (18, 48)); p.line("MARK", 1.6, (34, 38), (30, 48))
    return p


def caravan():
    """The camel, with the trader's bright rug behind."""
    p = Picture("OCEAN_LT", "SAND_DK")
    p.oval("THATCH_DK", 22, 20, 60, 60); p.poly("TEAM0_DK", (30, 48), (32, 24), (48, 20), (48, 48)); p.poly("TEAM0", (30, 48), (32, 24), (40, 21), (39, 48)); p.line("MARK", 1.6, (31.6, 28), (48, 24)); p.line("MARK", 1.6, (30.6, 42), (48, 39))
    p.poly("THATCH_DK", (16, 48), (15, 36), (20, 22), (29, 18), (30, 28), (26, 38), (30, 48)); p.poly("THATCH", (16, 48), (15, 36), (20, 22), (24, 21), (21, 36), (23, 48))
    p.poly("THATCH_DK", (4, 22), (9, 15), (19, 10), (28, 12), (30, 20), (23, 25), (12, 27), (5, 27)); p.poly("THATCH", (4, 22), (9, 15), (19, 10), (26, 11), (24, 17), (14, 22), (5, 25))
    p.poly("THATCH_DK", (23, 12), (26, 5), (30, 9), (28, 14)); p.box("INK", 18, 14, 21, 16.4); p.line("INK", 0.9, (17, 13), (22, 12.6)); p.box("INK", 6, 20, 7.6, 21.4); p.line("WOOD_DK", 1, (5, 25), (13, 23.4))
    p.line("TEAM0", 1.6, (13, 14), (15, 25)); p.line("TEAM0", 1.6, (14, 19), (28, 18)); p.oval("MARK", 17, 36, 22, 41)
    return p


def wheel(p, x, y, r):
    p.oval("DARK_HAIR_DK", x - r, y - r, x + r, y + r); p.oval("WOOD", x - r + 1.4, y - r + 1.4, x + r - 1.4, y + r - 1.4); p.oval("DARK_HAIR", x - r + 2.8, y - r + 2.8, x + r - 2.8, y + r - 2.8)
    p.line("THATCH", 1.4, (x - r + 2, y), (x + r - 2, y)); p.line("THATCH", 1.4, (x, y - r + 2), (x, y + r - 2)); p.oval("THATCH", x - 2, y - 2, x + 2, y + 2)


def catapult():
    """The arm at rest after a throw, with the next stone in the spoon."""
    p = land()
    p.poly("WOOD_DK", (3, 34), (45, 34), (45, 39), (3, 39)); p.poly("WOOD", (3, 34), (45, 34), (45, 36), (3, 36))
    p.line("WOOD_DK", 3, (17, 35), (27, 17), (37, 35)); p.line("WOOD", 1.4, (16.4, 34), (26.4, 17))
    p.line("DARK_HAIR_DK", 5.4, (41, 34), (13, 11)); p.line("THATCH", 3.2, (41, 34), (13, 11))
    p.oval("STONE_DK", 4, 0.6, 15, 11); p.oval("STONE", 4, 0.6, 12.4, 8.6)
    p.poly("DARK_HAIR_DK", (2, 6), (8, 10), (15, 6), (17, 12), (11, 16), (4, 13)); p.poly("THATCH_DK", (3.4, 8), (8, 11.6), (14.4, 8), (15.4, 11.6), (10.6, 14.6), (5, 12))
    p.box("TEAM0", 19, 34, 24, 39); p.box("TEAM0_DK", 24, 34, 29, 39)
    wheel(p, 11, 39, 7); wheel(p, 37, 39, 7)
    return p


def rifleman():
    """A cap with a peak, straps crossed on the coat, and a rifle with its bayonet."""
    p = land(); tunic(p); p.line("SNOW", 2.2, (15, 37), (27, 48)); p.line("SNOW", 2.2, (33, 37), (21, 48)); p.box("MARK", 22, 41, 26, 45)
    face(p, "SKIN"); p.poly("DARK_HAIR", (17, 28), (22, 27), (24, 28.4), (26, 27), (31, 28), (30, 31), (24, 30), (18, 31))
    p.poly("DARK_HAIR", (14, 26), (14, 16), (17, 16), (16.6, 26)); p.poly("DARK_HAIR", (34, 26), (34, 16), (31, 16), (31.4, 26))
    p.poly("TEAM0_DK", (14, 15), (16, 3), (31, 2), (34, 15)); p.poly("TEAM0", (14, 15), (16, 3), (26, 2.4), (25, 15)); p.box("MARK", 14, 11.4, 34, 13.4)
    p.poly("INK", (12, 16), (15, 13.6), (33, 13.6), (36, 16), (24, 18.4)); p.oval("MARK", 21.4, 5, 26.6, 10)
    p.line("WOOD_DK", 3.6, (41, 24), (41, 48)); p.line("WOOD", 1.4, (40, 24), (40, 48)); p.line("STEEL_DK", 2.2, (41, 13), (41, 30)); p.poly("STEEL", (39.6, 14), (41, 0), (42.6, 14))
    return p


def tank():
    """From the front and a little to the side, over broken ground."""
    p = land()
    p.poly("INK", (1, 45), (1, 27), (6, 22), (16, 22), (18, 45)); p.poly("INK", (33, 45), (33, 24), (41, 22), (47, 28), (47, 45))
    for y in (26, 30, 34, 38, 42): p.box("STEEL_DK", 2.4, y, 12, y + 2.2); p.box("STEEL", 2.4, y, 7, y + 1); p.box("STEEL_DK", 38, y, 46, y + 2.2)
    p.poly("TEAM0_DK", (12, 42), (12, 26), (38, 26), (38, 42)); p.poly("TEAM0", (9, 28), (14, 21), (36, 21), (40, 28)); p.box("TEAM0", 12, 28, 26, 42)
    p.box("INK", 15, 31, 23, 34); p.box("INK", 28, 31, 34, 34)
    for x in (14, 24, 34): p.oval("STEEL", x, 37, x + 2.4, 39.4)
    p.poly("TEAM0_DK", (13, 21), (15, 9), (35, 9), (37, 21)); p.poly("TEAM0", (13, 21), (15, 9), (26, 9), (26, 21)); p.poly("STEEL_DK", (18, 9), (20, 4), (31, 4), (32, 9)); p.poly("STEEL", (18, 9), (20, 4), (26, 4), (26, 9))
    p.line("STEEL_DK", 6, (25, 16), (13, 25)); p.line("STEEL", 2.4, (24, 14.6), (12, 23.6)); p.oval("STEEL", 8, 21, 16, 29); p.oval("INK", 9.4, 22.4, 14.6, 27.6)
    return p


def artillery():
    """A long gun raised to fire over the hills, behind its shield."""
    p = land()
    p.line("STEEL_DK", 5, (24, 36), (45, 44)); p.line("STEEL", 1.6, (24, 34.6), (44, 42.4))
    p.poly("TEAM0_DK", (16, 16), (37, 20), (37, 38), (16, 35)); p.poly("TEAM0", (16, 16), (31, 19), (31, 37), (16, 35))
    for x, y in ((18, 19), (28, 21), (18, 32), (28, 33.6)): p.oval("MARK", x, y, x + 1.8, y + 1.8)
    p.line("INK", 8.4, (28, 27), (5, 7)); p.line("STEEL_DK", 6.4, (28, 27), (5, 7)); p.line("STEEL", 2.6, (27, 24.6), (5, 5.4))
    p.line("STEEL_DK", 8.4, (8.4, 10), (4, 6)); p.oval("INK", 1.4, 2.6, 6.6, 8.6)
    wheel(p, 14, 38, 8.4); wheel(p, 34, 40, 8.4)
    return p


# --- Each people's own kind of unit, in the order of the peoples ---

def wolf_rider():
    """Red hair and ash paint, over a gray wolf that shows its teeth."""
    p = land(); tunic(p); spear(p, 7); face(p, "SKIN", chin=33, brow="FIRE_DK")
    p.poly("FIRE_DK", (14, 24), (12, 12), (16, 9), (16, 4), (22, 7), (25, 2), (28, 7), (34, 5), (34, 11), (36, 14), (34, 23), (31, 15), (17, 15)); p.poly("FIRE", (14, 24), (12, 12), (16, 9), (16, 4), (22, 7), (25, 2), (26, 14), (17, 15))
    for a in (19.5, 28.5): p.box("DARK_HAIR_DK", a - 2.4, 25, a + 2.4, 26.4)
    p.poly("STEEL_DK", (48, 48), (47, 34), (43, 27), (42, 19), (37, 25), (33, 19), (31, 27), (24, 33), (13, 38), (12, 42), (22, 45), (28, 48))
    p.poly("STEEL", (36, 48), (38, 35), (34, 28), (33, 21), (31, 27), (24, 33), (13, 38), (12, 41), (22, 42), (28, 48))
    p.box("MARK", 28, 32, 31, 34); p.box("INK", 29.4, 32, 30.4, 34); p.box("INK", 11.6, 37, 15, 39.6); p.line("INK", 1.2, (14, 42.4), (24, 43), (28, 40.6))
    for x in (16, 19, 22): p.poly("SNOW", (x, 42.6), (x + 2, 42.8), (x + 1, 45.4))
    return p


def convoy():
    """The driver under a broad hat, with the covered wagon behind."""
    p = Picture("OCEAN_LT", "SAND_DK")
    p.poly("WALL_DK", (20, 40), (20, 12), (26, 3), (42, 3), (48, 10), (48, 40)); p.poly("SNOW", (20, 40), (20, 12), (26, 3), (36, 3), (33, 12), (33, 40)); p.poly("TEAM0", (26, 40), (26, 12), (30, 3), (35, 3), (32, 12), (32, 40)); p.poly("TEAM0_DK", (40, 40), (40, 3), (44, 5), (45, 40))
    p.box("WOOD", 18, 38, 48, 44); p.box("WOOD_DK", 18, 42, 48, 45); wheel(p, 38, 44, 7)
    # The driver, smaller and to the left.
    p.poly("TEAM0_DK", (2, 48), (4, 38), (10, 35), (20, 35), (26, 39), (28, 48)); p.poly("TEAM0", (2, 48), (4, 38), (10, 35), (16, 35), (18, 48))
    p.box("SKIN_DK", 12, 30, 19, 37); p.poly("SKIN", (8, 19), (22, 19), (22, 29), (18, 34), (12, 34), (8, 29)); p.poly("SKIN_DK", (20, 19), (23, 19), (23, 29), (18, 34), (16, 34), (20, 28))
    p.box("INK", 11, 24, 12.6, 26); p.box("INK", 17, 24, 18.6, 26); p.poly("HORSE", (8, 27), (11, 29), (19, 29), (22, 27), (20, 34), (15, 37), (10, 34)); p.box("LIP", 13, 30.6, 17, 31.8)
    p.oval("THATCH_DK", 1, 16, 30, 23); p.oval("THATCH", 1, 15.4, 27, 21); p.poly("THATCH", (8, 18), (10, 11), (20, 11), (23, 18)); p.box("TEAM0", 8.4, 15.4, 22.6, 17.6)
    return p


def longbow():
    """A deep green hood, and a bow taller than the archer."""
    p = land(); shoulders(p, "LEAF", "LEAF_DK"); p.line("TEAM0", 3.4, (14, 37), (30, 48))
    p.line("DARK_HAIR_DK", 3, (39, 0), (45, 10), (46.6, 24), (45, 38), (39, 48)); p.line("SNOW", 0.9, (39, 0), (39, 48))
    for x in (7, 10, 13): p.line("WOOD", 1.2, (x + 3, 38), (x, 24)); p.poly("TEAM0", (x - 1.6, 20), (x + 1.4, 20), (x + 1, 26), (x - 1, 26))
    p.poly("LEAF_DK", (12, 40), (12, 16), (18, 6), (27, 3), (36, 15), (36, 39)); p.poly("LEAF", (12, 40), (12, 16), (18, 6), (27, 3), (18, 15), (17, 38))
    p.poly("INK", (15.4, 33), (15.6, 16), (20, 10), (28, 10), (33, 16), (33, 33)); face(p, "SKIN", wide=7.6, top=13, brow="GOLD_HAIR_DK")
    p.poly("GOLD_HAIR", (16.4, 21), (16.4, 13), (31, 13), (31.6, 20), (26, 15.6), (20, 17.4)); p.oval("MARK", 21.6, 37, 26.4, 42)
    return p


def hurler():
    """The box of stones that swings the arm, seen from below."""
    p = land()
    p.poly("WOOD_DK", (3, 40), (45, 40), (45, 46), (3, 46)); p.box("WOOD", 3, 40, 45, 42.4)
    p.line("WOOD_DK", 3.6, (9, 41), (25, 12), (40, 41)); p.line("WOOD", 1.6, (8.4, 40), (24.4, 12))
    p.line("DARK_HAIR_DK", 5.4, (39, 21), (6, 3)); p.line("THATCH", 3, (39, 21), (6, 3))
    p.poly("STONE_DK", (30, 18), (47, 18), (45, 36), (32, 36)); p.poly("STONE", (30, 18), (41, 18), (40, 36), (32, 36))
    p.line("INK", 1.1, (31, 24), (46, 24)); p.line("INK", 1.1, (31.6, 30), (45.6, 30)); p.line("INK", 1, (37, 18), (37, 24)); p.line("INK", 1, (40, 24), (40, 30)); p.line("INK", 1, (36, 30), (36, 36))
    p.line("DARK_HAIR", 1.4, (6, 3), (5, 16)); p.oval("STONE_DK", 0.6, 15, 12.6, 27); p.oval("STONE", 0.6, 15, 10, 24)
    p.poly("TEAM0", (19, 24), (25, 24), (25, 37), (22, 34), (19, 37)); p.poly("TEAM0_DK", (25, 24), (30, 24), (30, 37), (27, 34), (25, 37)); p.oval("MARK", 22, 9, 28, 15)
    return p


def homesteader():
    """A wide straw hat, an axe on the shoulder, and a child along."""
    p = land(); shoulders(p, "WALL", "WALL_DK"); p.box("TEAM0", 16, 38, 21, 48); p.box("TEAM0_DK", 27, 38, 32, 48)
    p.line("WOOD_DK", 2.6, (42, 6), (38, 48)); p.poly("STEEL_DK", (40, 5), (47, 2), (47.6, 13), (41, 11)); p.poly("STEEL", (43, 4), (47, 2), (47.6, 13), (44.6, 12))
    face(p, "SKIN", stern=0); p.box("SKIN", 21, 30, 27, 32); p.line("LIP", 1.3, (20.6, 29.8), (22, 31.2), (26, 31.2), (27.4, 29.8))
    p.poly("GOLD_HAIR", (14, 32), (14, 16), (17, 16), (17, 31)); p.poly("GOLD_HAIR_DK", (34, 32), (34, 16), (31, 16), (31, 31))
    p.oval("THATCH_DK", 4, 10.6, 44, 19); p.oval("THATCH", 4, 10, 41, 17); p.poly("THATCH", (14, 13), (17, 4), (30, 4), (34, 13)); p.box("TEAM0", 14.6, 11, 33.4, 13.6)
    p.oval("GOLD_HAIR_DK", 1, 29, 15, 42); p.oval("SKIN", 2.6, 32, 13.4, 43); p.box("INK", 5, 36, 6.4, 38); p.box("INK", 9.4, 36, 10.8, 38); p.poly("GOLD_HAIR", (2.4, 35), (4, 30), (12, 30), (13.6, 35), (8, 33)); p.poly("TEAM0", (0, 48), (3, 42.4), (13, 42.4), (16, 48))
    return p


def ice_guard():
    """A white fur hood, frost in the beard, a tall shield and a spear of blue ice."""
    p = Picture("NIGHT", "NIGHT_LT"); shoulders(p, "ICE", "ICE_DK", 19); spear(p, 43, "ICE")
    p.oval("STONE", 9, 2, 39, 38); p.oval("SNOW", 9, 2, 35, 36)
    face(p, "SKIN", wide=8, top=12, brow="GRAY_HAIR_DK"); beard(p, "SNOW", "STONE", 39, 8.5)
    p.poly("ICE_DK", (15, 19), (15, 12), (20, 8), (28, 8), (33, 12), (33, 19), (24, 16)); p.poly("ICE", (15, 19), (15, 12), (20, 8), (25, 8), (25, 16))
    p.poly("STEEL_DK", (1, 27), (19, 27), (19, 43), (10, 48), (1, 43)); p.poly("TEAM0", (2.6, 28.6), (12, 28.6), (12, 46), (10, 47), (2.6, 42.4)); p.poly("TEAM0_DK", (12, 28.6), (17.4, 28.6), (17.4, 42.4), (12, 46))
    p.line("SNOW", 1.5, (10, 31), (10, 42)); p.line("SNOW", 1.5, (5.4, 33.6), (14.6, 39.6)); p.line("SNOW", 1.5, (14.6, 33.6), (5.4, 39.6))
    return p


def dike_builder():
    """A reed hat, a spade, and the wall of earth and stakes that holds the water back."""
    p = Picture("OCEAN_LT", "SEA"); p.poly("DARK_HAIR_DK", (0, 48), (0, 38), (48, 34), (48, 48))
    for x in (3, 9, 40, 46): p.poly("WOOD_DK", (x - 2, 48), (x - 2, 30), (x, 27), (x + 2, 30), (x + 2, 48)); p.box("WOOD", x - 2, 31, x, 48)
    tunic(p); p.line("LEAF", 3, (15, 37), (30, 48))
    p.line("WOOD_DK", 2.6, (39, 14), (39, 48)); p.poly("STEEL_DK", (34, 1), (44, 1), (44, 12), (39, 17), (34, 12)); p.poly("STEEL", (34, 1), (39, 1), (39, 17), (34, 12))
    face(p, "BROWN", stern=0); p.box("BROWN", 21, 30, 27, 32); p.line("LIP", 1.3, (20.6, 30), (22, 31.2), (26, 31.2), (27.4, 30))
    p.oval("THATCH_DK", 7, 11, 41, 20); p.poly("THATCH_DK", (12, 15), (18, 5), (30, 5), (36, 15)); p.oval("THATCH", 7, 10.4, 36, 18); p.poly("THATCH", (12, 14), (18, 5), (27, 5), (30, 14)); p.line("LEAF", 2, (13, 13.6), (35, 13.6))
    return p


def dusk_rider():
    """Hooded, with only the eyes to be seen, on a black horse under the moon."""
    p = Picture("NIGHT", "NIGHT_LT"); p.draw.ellipse([33 * BIG, 2 * BIG, 45 * BIG, 14 * BIG], fill=C["SNOW"]); p.draw.ellipse([37 * BIG, 0, 48 * BIG, 11 * BIG], fill=C["NIGHT"])
    tunic(p, 19); p.poly("INK", (12, 38), (13, 14), (20, 5), (28, 5), (35, 14), (36, 38)); p.line("STEEL_DK", 1.3, (13, 34), (14, 14), (20, 6), (27, 5.6))
    face(p, "SKIN", wide=7.4, top=13, chin=33, brow="INK"); p.poly("TEAM0", (15, 26), (24, 24.8), (24, 38), (15, 35)); p.poly("TEAM0_DK", (24, 24.8), (33, 26), (33, 35), (24, 38)); p.poly("INK", (15.6, 21), (16, 13), (32, 13), (32.4, 21), (28, 16.4), (20, 16.4))
    p.line("STEEL_DK", 2.6, (4, 4), (9, 33)); p.line("STEEL", 1.2, (3.4, 4), (8.4, 33)); p.line("MARK", 2, (4, 33), (14, 31))
    horse(p, "DARK_HAIR", "DARK_HAIR_DK", "INK", "MARK"); p.box("SNOW", 29, 32, 31, 33.6)
    return p


def ship(make): return lambda: make(Picture)


LEADERS = [ashfolk, tidewardens, oakholders, stonekin, sunfielders, frostmere, reedfolk, duskmarch, lampwrights, farsteppe, brasshaven, highterrace, anyone]
UNITS = [settler, worker, scout, warrior, archer, spearman, horseman, swordsman, catapult, pikeman, knight, musketeer,
         ship(ships.cannon), cavalry, ship(ships.galley), ship(ships.war_galley), ship(ships.frigate),
         great, ship(ships.galleon), ship(ships.ironclad), caravan, rifleman, tank, artillery] + [ship(make) for make in modern_pictures.UNITS]


def fire_lance():
    """A wide round cap, and a long tube of bamboo that spits fire."""
    p = Picture("NIGHT", "NIGHT_LT"); tunic(p); p.line("MARK", 1.6, (16, 37), (24, 45), (32, 37)); face(p, "SKIN")
    p.poly("INK", (14, 20), (13, 12), (18, 5), (30, 5), (35, 12), (34, 20), (32, 17), (16, 17)); p.poly("STONE_DK", (15, 13), (19, 6.4), (25, 6.4), (23, 13)); p.box("TEAM0", 14, 14, 24, 17); p.box("TEAM0_DK", 24, 14, 34, 17); p.oval("MARK", 22, 2, 26, 6)
    p.line("WOOD_DK", 3.6, (40, 17), (40, 48)); p.line("THATCH", 1.6, (39.4, 18), (39.4, 48)); p.line("MARK", 1.4, (38, 24), (42.4, 24)); p.line("MARK", 1.4, (38, 34), (42.4, 34))
    p.poly("FIRE", (35, 15), (33, 7), (37, 9), (39, 0), (43, 7), (47, 5), (45, 15), (40, 19)); p.poly("MARK", (37.6, 15), (38, 10), (40.4, 5), (42.6, 11), (42.6, 15), (40, 17.6))
    return p


def hawk_rider():
    """Hair tied back in the wind, and a hawk on the glove."""
    p = land(); tunic(p); p.poly("HORSE", (12, 42), (17, 36), (31, 36), (36, 42), (24, 46)); face(p, "SKIN", brow="DARK_HAIR_DK")
    p.poly("DARK_HAIR_DK", (14, 24), (13, 13), (19, 6), (29, 6), (35, 13), (34, 24), (32, 17), (16, 17)); p.poly("DARK_HAIR", (14, 24), (13, 13), (19, 6), (25, 6), (24, 16), (16, 17)); p.line("TEAM0", 2.4, (14, 16), (34, 16))
    p.poly("DARK_HAIR_DK", (14, 15), (7, 12), (2, 17), (0, 27), (5, 21), (13, 20))
    p.poly("HORSE_DK", (34, 48), (36, 39), (46, 37), (48, 48))
    p.poly("WOOD_DK", (36, 38), (35, 24), (38, 16), (44, 15), (47, 24), (47, 38), (43, 45)); p.poly("SNOW", (36.4, 36), (36, 25), (39, 20), (42, 26), (41, 37))
    for x, y in ((38, 27), (40, 31), (38, 34)): p.box("WOOD", x, y, x + 1.4, y + 1.6)
    p.oval("WOOD", 35.4, 11, 45, 21); p.poly("MARK", (36, 15), (32, 17.4), (35, 20), (37, 18)); p.box("INK", 38, 14.4, 40, 16.4); p.line("MARK", 1.8, (39, 38), (39, 41)); p.line("MARK", 1.8, (43, 38), (43, 41))
    return p


def bombard():
    """Down the mouth of a barrel of brass as wide as a door."""
    p = land()
    p.poly("WOOD_DK", (2, 41), (46, 41), (46, 47), (2, 47)); p.box("WOOD", 2, 41, 46, 43.4)
    p.poly("GOLD_HAIR_DK", (18, 8), (40, 3), (47, 9), (47, 34), (30, 42), (18, 42)); p.poly("GOLD_HAIR", (18, 8), (40, 3), (44, 6), (26, 16))
    p.poly("TEAM0_DK", (36, 4), (40, 3), (45, 8), (45, 35), (41, 37), (41, 10)); p.poly("TEAM0", (36, 4), (40, 3), (43, 6), (39, 8))
    p.oval("GOLD_HAIR_DK", 2, 8, 36, 43); p.oval("GOLD_HAIR", 2, 8, 34, 41); p.oval("THATCH_DK", 6, 12, 31, 38); p.oval("INK", 8, 14, 30, 37)
    p.oval("STONE_DK", 13, 20, 28, 35); p.oval("STONE", 13, 20, 24, 31)
    for x, y in ((5, 24), (18.6, 9.4), (33, 25), (18.6, 40)): p.oval("MARK", x - 1.4, y - 1.4, x + 1.4, y + 1.4)
    return p


def hill_guard():
    """A hat of straw with a brim of iron, scales on the shoulders, a broad blade on a pole."""
    p = Picture("OCEAN_LT", "LEAF_DK"); tunic(p, 19)
    for row, y in enumerate((38, 42, 46)):
        for x in range(8 + row % 2 * 2, 42, 4): p.oval("MARK" if x < 24 else "GOLD_HAIR_DK", x - 1.5, y - 1.5, x + 1.5, y + 1.7)
    face(p, "SKIN"); p.line("INK", 1.3, (19, 31), (21, 29), (27, 29), (29, 31))
    p.poly("THATCH_DK", (4, 20), (24, 1), (44, 20), (24, 16)); p.poly("THATCH", (4, 20), (24, 1), (29, 6), (26, 16)); p.line("STEEL", 1.8, (4, 20), (24, 16), (44, 20)); p.oval("TEAM0", 21, 0, 27, 6)
    p.line("LEAF_DK", 1.3, (15, 19), (20, 36)); p.line("LEAF_DK", 1.3, (33, 19), (28, 36))
    p.line("WOOD_DK", 2.6, (42, 18), (42, 48)); p.poly("STEEL_DK", (40, 22), (40, 2), (44, 0), (48, 8), (46, 18), (44, 22)); p.poly("STEEL", (40, 22), (40, 2), (43, 1), (43, 22))
    return p


OWN = [wolf_rider, convoy, longbow, hurler, homesteader, ice_guard, dike_builder, dusk_rider, fire_lance, hawk_rider, bombard, hill_guard]


def fewer(img, most=15):
    """Colors with the least pixels go to the nearest other."""
    while True:
        count = Counter(img.getdata())
        if len(count) <= most: return img
        team = {C["TEAM0"] + (255,), C["TEAM0_DK"] + (255,)}
        rare = min((c for c in count if c not in team), key=lambda c: (count[c], c))
        near = min((c for c in count if c != rare and c not in team), key=lambda c: (sum((a - b) ** 2 for a, b in zip(c, rare)), c))
        img.putdata([near if q == rare else q for q in img.getdata()])


def main():
    pictures = {f"face{i}": make() for i, make in enumerate(LEADERS)} | {f"person{i}": make() for i, make in enumerate(UNITS)}
    pictures |= {f"ownface{i}": make() for i, make in enumerate(OWN)}
    pictures |= {f"idea{i}": make(Picture) for i, make in enumerate(tech_pictures.TECHS + modern_pictures.TECHS)}
    out = {}
    for name, p in pictures.items():
        out[name] = fewer(p.finish())
        ms.save(out[name], name)
    print(f"{len(out)} pictures")
    return out


if __name__ == "__main__":
    main()
