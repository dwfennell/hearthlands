#!/usr/bin/env python3
"""Draws the leaders, the portraits of the units and the pictures of the technologies, 48x48 in 16 colors each.
Run: python3 make_portraits.py

Shapes are drawn four times as large, and each pixel then takes the color that
covers most of it, so edges are clean and no new colors appear. Light comes from
the left. The red of the first player is changed to the others' in the game.
"""
from collections import Counter

from PIL import Image, ImageDraw, ImageOps

import make_sprites as ms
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

    def finish(self):
        out, solid = Image.new("RGBA", (SIZE, SIZE)), set()
        for y in range(SIZE):
            for x in range(SIZE):
                part = (x * BIG, y * BIG, (x + 1) * BIG, (y + 1) * BIG)
                inside = sum(self.mask.crop(part).getdata()) > 0
                if inside: solid.add((x, y))
                votes = Counter(self.img.crop(part).getdata())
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


def cannon():
    p = land()
    p.poly("WOOD_DK", (22, 25), (31, 24), (47, 39), (47, 45), (40, 45)); p.poly("WOOD", (24, 25), (31, 24), (47, 39), (46, 41))
    p.poly("STEEL_DK", (5, 15), (11, 6), (38, 22), (39, 29), (33, 33)); p.poly("STEEL", (8, 11), (11, 6), (38, 22), (38, 25))
    p.oval("STEEL_DK", 34, 23, 42, 31); p.line("ROCK_DK", 2, (17, 9.6), (12, 19)); p.line("ROCK_DK", 2, (28, 16), (23, 26))
    p.oval("STEEL", 2.6, 4.6, 13.4, 16.6); p.oval("INK", 4.6, 6.6, 11.6, 14.8)
    p.poly("TEAM0_DK", (27, 24), (36, 24), (43, 33), (40, 38)); p.poly("TEAM0", (27, 24), (33, 24), (41, 34), (39, 37))
    wheel(p, 24, 34, 11)
    for x, y in ((4.5, 42), (10.5, 42), (7.5, 37)): p.oval("ROCK_DK", x - 3, y - 3, x + 3, y + 3); p.box("STEEL", x - 1.6, y - 1.8, x, y - 0.4)
    return p


# --- Boats: the same drawing as on the map, but larger ---

class Larger:
    """Draws on a Picture what was meant for a sprite of 32x32."""

    def __init__(self, p, times):
        self.p, self.times, self.names = p, times, {rgb: name for name, rgb in reversed(ms.PAL.items())}

    def _points(self, points):
        flat = [v for q in points for v in (q if isinstance(q, tuple) else (q,))]
        return [((flat[i] + 0.5) * self.times, (flat[i + 1] + 0.5) * self.times) for i in range(0, len(flat), 2)]

    def polygon(self, points, fill): self.p.poly(self.names[fill], *self._points(points)); self.p.line(self.names[fill], 0.8, *self._points(points + points[:1]))
    def line(self, points, fill, width=1): self.p.line(self.names[fill], width * self.times * 0.95, *self._points(points))
    def rectangle(self, box, fill): (x0, y0), (x1, y1) = self._points(box); h = self.times / 2; self.p.box(self.names[fill], x0 - h, y0 - h, x1 + h, y1 + h)
    def ellipse(self, box, fill): (x0, y0), (x1, y1) = self._points(box); h = self.times / 2; self.p.oval(self.names[fill], x0 - h, y0 - h, x1 + h, y1 + h)
    def point(self, points, fill):
        for x, y in points: self.rectangle([x, y, x, y], fill)


def enlarged(make, times=1.45):
    p = Picture("ICE", "OCEAN")

    class Obj(ms.Obj):
        def __init__(self):
            super().__init__()
            self.draw = Larger(p, times)

    kept = ms.Obj, ms.paint, ms.outlined
    ms.Obj, ms.paint, ms.outlined = Obj, lambda *a: None, lambda img: img
    make(0)
    ms.Obj, ms.paint, ms.outlined = kept
    return p


def war_galley():
    """Longer oars and a larger ram, to tell it from the galley."""
    p = enlarged(ms.war_galley)
    for i in range(5):
        x, y = 13.5 + 4.6 * i, 32.5 + 2.3 * i
        p.line("DARK_HAIR_DK", 3.2, (x, y), (x - 6, y + 7)); p.line("THATCH", 1.7, (x, y), (x - 6, y + 7))
    p.poly("STEEL_DK", (39, 36), (47.6, 42), (38, 43)); p.poly("STEEL", (39, 36), (47.6, 42), (39, 40))
    return p


def frigate():
    """Sails the other way than the galleon."""
    p = enlarged(ms.frigate)
    p.img, p.mask = ImageOps.mirror(p.img), ImageOps.mirror(p.mask)
    return p


LEADERS = [ashfolk, tidewardens, oakholders, stonekin, sunfielders, frostmere, anyone]
UNITS = [settler, worker, scout, warrior, archer, spearman, horseman, swordsman, catapult, pikeman, knight, musketeer,
         cannon, cavalry, lambda: enlarged(ms.galley), war_galley, frigate,
         great, lambda: enlarged(ms.galleon), lambda: enlarged(ms.ironclad), caravan]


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
    pictures |= {f"idea{i}": make(Picture) for i, make in enumerate(tech_pictures.TECHS)}
    out = {}
    for name, p in pictures.items():
        out[name] = fewer(p.finish())
        ms.save(out[name], name)
    print(f"{len(out)} pictures")
    return out


if __name__ == "__main__":
    main()
