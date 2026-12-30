"""The pictures of the technologies, one thing each, 48x48. make_portraits.py saves them.

They are named as in rules/types.h, in the same order.
"""
from math import cos, pi, sin


def ring(p, light, dark, x, y, r, inside, thick):
    p.oval(dark, x - r, y - r, x + r, y + r)
    p.oval(light, x - r, y - r, x + r - 1.5, y + r - 1.5)
    p.oval(inside, x - r + thick, y - r + thick, x + r - thick, y + r - thick)


def cog(p, light, dark, x, y, r, teeth, hole):
    for i in range(teeth):
        a = i * 2 * pi / teeth
        p.line(dark if cos(a) + sin(a) > 0 else light, r * 0.42, (x, y), (x + (r + 2.6) * cos(a), y + (r + 2.6) * sin(a)))
    ring(p, light, dark, x, y, r, hole, r * 0.58)


def pottery(P):
    p = P("WALL_DK", "WOOD_DK")
    p.oval("INK", 8, 41, 42, 47)
    p.line("ROOF0_DK", 3, (15, 17), (8, 21), (12, 30)); p.line("ROOF0_DK", 3, (33, 17), (40, 21), (36, 30))
    p.poly("ROOF0_DK", (17, 5), (31, 5), (30, 13), (39, 23), (37, 34), (30, 45), (18, 45), (11, 34), (9, 23), (18, 13))
    p.poly("ROOF0", (17, 5), (26, 5), (25, 13), (30, 23), (28, 35), (23, 45), (18, 45), (11, 34), (9, 23), (18, 13))
    p.box("INK", 16, 4, 32, 7)
    p.line("INK", 2, (10, 22), (38, 22)); p.line("INK", 2, (11, 32), (37, 32))
    p.line("SNOW", 1.6, (11, 29), (15, 25), (19, 29), (23, 25), (27, 29), (31, 25), (36, 29))
    return p


def bronze(P):
    """A round shield before two spears."""
    p = P("ICE", "LEAF_DK")
    for a, b in ((7, 41), (41, 7)):
        p.line("DARK_HAIR", 2.4, (a, 6), (b, 47))
        d = 1 if a < b else -1
        p.poly("GOLD_HAIR_DK", (a - 3 * d, -1), (a + 4 * d, 5), (a + 3 * d, 11), (a - 3 * d, 8))
    ring(p, "HORSE", "HORSE_DK", 24, 26, 18, "GOLD_HAIR_DK", 3)
    p.oval("PRODUCTION", 11, 13, 32, 34); p.oval("GOLD_HAIR_DK", 13, 15, 37, 39)
    ring(p, "HORSE", "HORSE_DK", 24, 26, 10, "GOLD_HAIR_DK", 2)
    p.oval("HORSE_DK", 19, 21, 29, 31); p.oval("PRODUCTION", 19, 21, 27, 29)
    for i in range(8): x, y = 24 + 12.6 * cos(i * pi / 4 + 0.4), 26 + 12.6 * sin(i * pi / 4 + 0.4); p.oval("HORSE_DK", x - 1, y - 1, x + 1.4, y + 1.4)
    return p


def archery(P):
    p = P("ICE", "LEAF_DK")
    p.line("WOOD_DK", 3, (12, 38), (8, 47)); p.line("WOOD_DK", 3, (36, 38), (40, 47))
    p.oval("STONE_DK", 5, 5, 43, 43)
    for r, c in ((18, "SNOW"), (14, "BANNER"), (10, "SNOW"), (6, "BANNER"), (2.4, "MARK")): p.oval(c, 24 - r, 24 - r, 24 + r, 24 + r)
    p.line("WOOD_DK", 2, (24, 24), (41, 9)); p.poly("SNOW", (36, 9), (42, 3), (43, 7), (38, 13)); p.poly("STONE", (39, 13), (43, 8), (47, 9), (42, 15))
    return p


def riding(P):
    p = P("ICE", "SAND_DK")
    p.poly("WOOD_DK", (12, 48), (15, 30), (18, 14), (27, 7), (33, 8), (41, 24), (42, 31), (36, 34), (28, 28), (32, 48))
    p.poly("THATCH_DK", (17, 48), (19, 30), (21, 16), (27, 9), (33, 9), (38, 23), (38, 28), (34, 30), (27, 25), (27, 36), (29, 48))
    p.poly("DARK_HAIR_DK", (12, 48), (13, 28), (17, 13), (25, 5), (28, 9), (21, 18), (19, 32), (19, 48))
    p.poly("WOOD_DK", (27, 9), (29, 1), (33, 9))
    p.oval("INK", 29, 14, 32, 17); p.oval("INK", 38, 27, 40, 29)
    p.line("BANNER", 1.8, (22, 14), (30, 25), (39, 21)); p.line("BANNER", 1.8, (29, 24), (22, 41))
    p.oval("MARK", 28, 22, 32, 26)
    return p


def masonry(P):
    p = P("ICE", "LEAF_DK")
    for row, y in enumerate((36, 27, 18)):
        for i in range(-1, 4):
            x = i * 14 + (7 if row % 2 else 0) - 1 + row
            if row == 2 and i > 1: continue
            p.box("ROCK_DK", x, y, x + 14, y + 9); p.box("STONE_DK", x + 1, y, x + 13, y + 8); p.box("STONE", x + 1, y, x + 12, y + 3)
    p.line("WOOD_DK", 3, (36, 13), (42, 4)); p.poly("STEEL_DK", (22, 14), (34, 9), (38, 15), (28, 21)); p.poly("STEEL", (22, 14), (34, 9), (35, 12))
    return p


def writing(P):
    p = P("WALL_DK", "WOOD_DK")
    p.poly("STONE", (9, 10), (35, 10), (35, 43), (9, 43)); p.poly("SNOW", (9, 10), (31, 10), (31, 43), (9, 43))
    for y in (7, 39): p.box("THATCH_DK", 6, y, 38, y + 6); p.box("THATCH", 6, y, 38, y + 3); p.box("WOOD_DK", 4, y + 1, 7, y + 5); p.box("WOOD_DK", 37, y + 1, 40, y + 5)
    for y, end in ((18, 30), (23, 27), (28, 30), (33, 20)): p.line("INK", 1.4, (13, y), (end, y))
    p.poly("SEA_DK", (23, 34), (30, 18), (43, 3), (44, 13), (34, 27)); p.poly("SEA", (23, 34), (30, 18), (43, 3), (36, 18)); p.line("SNOW", 1, (22, 36), (42, 6))
    return p


def currency(P):
    p = P("NIGHT", "BANNER")
    for x, n in ((7, 3), (22, 6)):
        for i in range(n):
            y = 41 - i * 5
            p.oval("GOLD_HAIR_DK", x, y - 3, x + 18, y + 5); p.oval("MARK", x, y - 5, x + 18, y + 2)
        p.oval("GOLD_HAIR_DK", x + 5, y - 3.4, x + 13, y + 0.6)
    p.oval("GOLD_HAIR_DK", 5, 5, 21, 21); p.oval("MARK", 5, 5, 19.6, 19.6); p.oval("GOLD_HAIR", 8, 8, 17, 17); p.box("GOLD_HAIR_DK", 11.5, 9, 13.5, 16)
    return p


def iron(P):
    p = P("NIGHT", "FIRE_DK")
    p.poly("ROCK_DK", (14, 46), (18, 36), (30, 36), (34, 46)); p.poly("STEEL_DK", (3, 24), (45, 24), (40, 31), (31, 32), (30, 37), (18, 37), (16, 32), (8, 30))
    p.poly("STEEL", (3, 24), (45, 24), (43, 27), (6, 27))
    p.poly("FIRE", (13, 19), (39, 19), (39, 24), (13, 24)); p.box("GOLD_HAIR", 18, 20, 33, 22)
    p.line("WOOD_DK", 3, (26, 9.6), (44, 1)); p.poly("STEEL_DK", (16, 6), (25, 1), (30, 9.6), (21, 15)); p.poly("STEEL", (16, 6), (25, 1), (27, 4), (18, 9)); p.line("SNOW", 1, (17, 5.8), (25, 1.6))
    for x, y in ((9, 15), (36, 13), (42, 17)): p.oval("MARK", x - 1, y - 1, x + 1, y + 1)
    return p


def philosophy(P):
    """A marble head with a long beard."""
    p = P("SEA_DK", "NIGHT")
    p.poly("STONE_DK", (10, 44), (12, 38), (18, 35), (30, 35), (36, 38), (38, 44)); p.poly("STONE", (10, 44), (12, 38), (18, 35), (24, 35), (24, 44))
    p.box("STONE_DK", 7, 42, 41, 48); p.box("STONE", 7, 42, 30, 45); p.box("SNOW", 7, 42, 41, 43)
    p.poly("STONE", (14, 14), (18, 9), (30, 9), (34, 14), (34, 30), (14, 30)); p.poly("SNOW", (15, 14), (18, 9), (29, 9), (31, 14), (30, 30), (15, 30))
    for x, y in ((14, 14), (16, 9), (21, 6), (27, 6), (32, 9), (34, 14), (13, 19), (35, 19)): p.oval("STONE_DK", x - 3.4, y - 3.4, x + 3.4, y + 3.4); p.oval("STONE", x - 3.4, y - 3.4, x + 2, y + 2)
    for x in (19.5, 28.5): p.box("STONE_DK", x - 3, 17, x + 3, 19); p.box("STONE_DK", x - 2, 20, x + 2, 22)
    p.poly("STONE", (24, 18), (26.6, 26), (22, 26)); p.line("STONE_DK", 1.2, (25.4, 19), (26.8, 26), (23, 26.4))
    p.poly("STONE_DK", (13, 24), (17, 28), (31, 28), (35, 24), (34, 37), (24, 47), (14, 37)); p.poly("STONE", (13, 24), (17, 28), (28, 28), (28, 37), (24, 46), (14, 37))
    for x in (18, 22, 26, 30): p.line("ROCK_DK", 1, (x, 32), (x + (24 - x) * 0.4, 42))
    p.box("ROCK_DK", 21, 30, 27, 31.4)
    return p


def mathematics(P):
    """A pair of compasses drawing a circle around a triangle."""
    p = P("WALL_DK", "WALL_DK")
    p.poly("SNOW", (4, 6), (44, 6), (44, 45), (4, 45)); p.poly("STONE", (41, 6), (44, 6), (44, 45), (4, 45), (4, 42), (41, 42))
    ring(p, "SEA", "SEA", 23, 29, 13, "SNOW", 1.6)
    for a, b in (((23, 16), (12, 36)), ((12, 36), (34, 36)), ((34, 36), (23, 16))): p.line("BANNER", 1.4, a, b)
    p.line("GOLD_HAIR_DK", 3, (30, 7), (23, 29)); p.line("GOLD_HAIR_DK", 3, (31, 7), (37, 31)); p.line("MARK", 1.4, (29, 8), (22.6, 28)); p.line("INK", 1.6, (23, 27), (22.6, 31)); p.line("INK", 1.6, (36.6, 29), (37.4, 33))
    p.oval("GOLD_HAIR_DK", 27, 2, 34, 9); p.oval("MARK", 28, 3, 32, 7)
    return p


def feudalism(P):
    p = P("ICE", "LEAF_DK")
    p.box("STONE_DK", 8, 22, 40, 46); p.box("STONE", 8, 22, 28, 46)
    for x in (4, 32):
        p.box("ROCK_DK", x, 16, x + 12, 47); p.box("STONE_DK", x, 16, x + 9, 47); p.box("STONE", x, 16, x + 4, 47)
        for i in range(3): p.box("STONE_DK" if i else "STONE", x - 1 + i * 5, 12, x + 2.6 + i * 5, 17)
        p.box("INK", x + 5, 24, x + 7, 30)
    for i in range(3): p.box("STONE", 17 + i * 5.4, 19, 20 + i * 5.4, 23)
    p.oval("INK", 18, 29, 30, 41); p.box("INK", 18, 35, 30, 47)
    for x in (21, 24, 27): p.line("WOOD_DK", 1.2, (x, 31), (x, 47))
    p.line("WOOD_DK", 1.4, (24, 20), (24, 3)); p.poly("BANNER", (24.6, 3), (36, 6), (24.6, 11))
    return p


def guilds(P):
    """The sign over a workshop's door: a hammer across a saw."""
    p = P("NIGHT_LT", "WOOD_DK")
    p.box("WOOD_DK", 2, 4, 46, 8); p.line("ROCK_DK", 1.4, (13, 8), (13, 14)); p.line("ROCK_DK", 1.4, (35, 8), (35, 14))
    p.poly("GOLD_HAIR_DK", (6, 13), (42, 13), (42, 33), (24, 46), (6, 33)); p.poly("SEA_DK", (8.5, 15.5), (39.5, 15.5), (39.5, 32), (24, 43), (8.5, 32))
    p.line("INK", 5, (14, 38), (30, 22)); p.line("THATCH", 3, (15, 37), (31, 21)); p.poly("INK", (23.4, 20), (31, 14), (39.6, 23), (33, 29.6)); p.poly("STEEL_DK", (25, 20), (31, 15.5), (38, 23), (33, 28)); p.poly("STEEL", (25, 20), (31, 15.5), (33, 18), (28, 23))
    p.poly("INK", (9.6, 18), (14.4, 15), (36, 30), (37.6, 35.6), (31, 40.6), (28, 37)); p.poly("STEEL", (11, 18), (14, 16.4), (34, 33), (30, 37)); p.poly("THATCH_DK", (29, 32), (34, 30), (36, 35), (31, 39))
    return p


def chivalry(P):
    """A great helm with a plume, before a lance."""
    p = P("NIGHT_LT", "BANNER")
    p.poly("ROOF0_DK", (22, 10), (26, 2), (37, 1), (45, 9), (45, 23), (40, 16), (34, 11)); p.poly("BANNER", (22, 10), (26, 2), (36, 2), (42, 10), (33, 8))
    p.poly("STEEL_DK", (10, 18), (17, 9), (31, 9), (38, 18), (38, 36), (24, 46), (10, 36)); p.poly("STEEL", (10, 18), (17, 9), (24, 9), (24, 46), (10, 36))
    p.box("INK", 12, 21, 22.5, 24.4); p.box("INK", 25.5, 21, 36, 24.4)
    p.box("MARK", 22.5, 11, 25.5, 45); p.box("MARK", 10, 26, 38, 28.4)
    for y in (32, 36): p.box("INK", 15, y, 17, y + 2); p.box("INK", 18.6, y, 20.6, y + 2); p.box("INK", 28, y, 30, y + 2); p.box("INK", 31.6, y, 33.6, y + 2)
    return p


def learning(P):
    """Books, and a candle to read by."""
    p = P("NIGHT", "WOOD_DK")
    for y, x0, x1, light, dark in ((38, 4, 40, "SEA", "SEA_DK"), (30, 8, 38, "BANNER", "ROOF0_DK"), (22, 5, 35, "LEAF", "LEAF_DK")):
        p.box(dark, x0, y, x1, y + 8); p.box(light, x0, y, x1, y + 2.4); p.box("SNOW", x1 - 5, y + 2.4, x1 - 0.6, y + 6.4); p.box("MARK", x0 + 5, y, x0 + 7, y + 8)
    p.oval("GOLD_HAIR_DK", 9, 18, 27, 24); p.box("STONE", 14.4, 10, 21.6, 21); p.box("SNOW", 14.4, 10, 19, 21)
    p.oval("FIRE", 14.6, 2, 21.4, 11); p.poly("FIRE", (15, 6), (18.4, -1), (21, 6)); p.oval("MARK", 16.4, 5, 19.8, 10)
    return p


def banking(P):
    """An open chest of gold."""
    p = P("NIGHT", "NIGHT_LT")
    p.poly("DARK_HAIR", (5, 20), (8, 7), (40, 7), (43, 20)); p.poly("WOOD_DK", (8, 7), (40, 7), (41, 11), (7, 11))
    p.oval("GOLD_HAIR_DK", 7, 13, 41, 31)
    for x, y in ((12, 20), (20, 17), (28, 17), (35, 20), (16, 23), (24, 21), (31, 23)): p.oval("GOLD_HAIR_DK", x - 4, y - 3, x + 4, y + 4); p.oval("MARK", x - 4, y - 4, x + 3.4, y + 2)
    p.box("DARK_HAIR", 4, 25, 44, 45); p.box("WOOD_DK", 4, 25, 34, 45); p.box("STEEL_DK", 4, 25, 44, 28)
    for x in (8, 36): p.box("STEEL_DK", x, 25, x + 4, 45); p.box("STEEL", x, 25, x + 1.6, 45)
    p.box("STEEL", 20, 25, 28, 34); p.oval("INK", 22.6, 27, 25.4, 30); p.box("INK", 23.4, 29, 24.6, 32.4)
    return p


def gunpowder(P):
    """A keg with a lit fuse."""
    p = P("NIGHT", "FIRE_DK")
    p.poly("DARK_HAIR", (12, 14), (36, 14), (39, 29), (36, 45), (12, 45), (9, 29)); p.poly("WOOD_DK", (12, 14), (28, 14), (30, 29), (28, 45), (12, 45), (9, 29))
    for x in (18, 24): p.line("DARK_HAIR", 1, (x, 15), (x - 1, 45))
    for y in (18, 38): p.box("STEEL_DK", 10, y, 38, y + 4); p.box("STEEL", 10, y, 24, y + 1.6)
    p.oval("DARK_HAIR", 12, 10, 36, 18); p.oval("INK", 20, 12, 28, 16)
    p.line("THATCH", 1.8, (24, 13), (25, 7), (32, 8), (36, 6))
    for i in range(8): p.line("FIRE" if i % 2 else "MARK", 1.6, (38, 6), (38 + 6 * cos(i * pi / 4), 6 + 6 * sin(i * pi / 4)))
    p.oval("SNOW", 36, 4, 40, 8)
    return p


def metallurgy(P):
    """Glowing metal poured into a mold."""
    p = P("NIGHT", "FIRE_DK")
    p.line("ROCK_DK", 2, (16, 0), (16, 8)); p.line("ROCK_DK", 1.6, (6, 16), (8, 7), (25, 5), (29, 12))
    p.poly("STEEL_DK", (5, 14), (31, 9), (34, 13), (30, 27), (15, 31), (8, 26)); p.poly("STEEL", (5, 14), (18, 11.6), (18, 30), (15, 31), (8, 26))
    p.poly("FIRE", (8, 14.6), (31, 10), (34, 13), (14, 17)); p.line("FIRE", 3.6, (32, 13), (36, 20), (36, 38)); p.line("MARK", 1.6, (32, 13), (36, 20), (36, 38))
    p.box("ROCK_DK", 20, 37, 46, 46); p.box("STONE_DK", 20, 37, 46, 39); p.box("FIRE", 24, 37, 43, 41); p.box("MARK", 30, 37, 41, 39)
    for x, y in ((28, 32), (43, 31), (41, 26), (30, 27)): p.oval("MARK", x - 1, y - 1, x + 1, y + 1)
    return p


def tactics(P):
    """A plan of battle: a map with two sides and the way around."""
    p = P("WOOD_DK", "DARK_HAIR")
    p.poly("THATCH", (4, 8), (17, 5), (31, 9), (44, 6), (44, 41), (31, 44), (17, 40), (4, 43)); p.poly("THATCH_DK", (17, 5), (31, 9), (31, 44), (17, 40))
    p.line("SEA", 2.4, (5, 30), (14, 26), (23, 31), (33, 26), (43, 29))
    for x, y in ((9, 13), (19, 13), (29, 14)): p.box("INK", x - 0.6, y - 0.6, x + 8.6, y + 5.6); p.box("SEA_DK", x, y, x + 8, y + 5)
    for x in (13, 24): p.box("INK", x - 0.6, 34.4, x + 8.6, 40.6); p.box("BANNER", x, 35, x + 8, 40)
    p.line("BANNER", 2, (33, 37), (40, 34), (41, 24), (40, 19)); p.poly("BANNER", (36.6, 21), (40, 14), (44, 21))
    return p


def industry(P):
    p = P("WALL_DK", "ROCK_DK")
    for x, y, r in ((13, 9, 4), (18, 5, 4.6), (25, 3, 4), (27, 11, 3.4), (32, 7, 4.4), (39, 4, 5)): p.oval("STONE_DK", x - r, y - r, x + r, y + r)
    for x in (9, 23): p.poly("ROOF0_DK", (x, 40), (x + 1, 12), (x + 6, 12), (x + 7, 40)); p.poly("ROOF0", (x, 40), (x + 1, 12), (x + 3.4, 12), (x + 3.4, 40)); p.box("INK", x + 0.4, 11, x + 6.6, 14)
    p.poly("ROOF0_DK", (3, 46), (3, 30), (13, 24), (13, 30), (23, 24), (23, 30), (33, 24), (33, 46)); p.box("ROOF0", 3, 32, 29, 46)
    for x in (6, 13, 20): p.box("INK", x, 34, x + 5, 39); p.box("MARK", x + 0.6, 34.6, x + 4.4, 38.4)
    cog(p, "STEEL", "STEEL_DK", 35, 36, 7.4, 8, "INK")
    return p


def sailing(P):
    p = P("ICE", "OCEAN")
    p.line("WOOD_DK", 2, (23, 3), (23, 36)); p.line("WOOD_DK", 1.6, (9, 7), (38, 7))
    p.poly("STONE", (10, 8), (37, 8), (40, 18), (36, 29), (11, 29), (15, 18)); p.poly("SNOW", (10, 8), (28, 8), (31, 18), (27, 29), (11, 29), (15, 18))
    p.poly("BANNER", (18, 8), (24, 8), (27, 18), (23, 29), (17, 29), (21, 18))
    p.poly("DARK_HAIR", (3, 30), (11, 36), (35, 36), (45, 28), (40, 43), (10, 43)); p.poly("WOOD_DK", (3, 30), (11, 36), (35, 36), (45, 28), (43, 34), (34, 39), (10, 39))
    for x in range(1, 48, 8): p.line("OCEAN_LT", 1.6, (x, 45), (x + 3, 43), (x + 6, 45))
    return p


def navigation(P):
    """A compass over the sea."""
    p = P("SEA", "SEA_DK")
    ring(p, "GOLD_HAIR", "GOLD_HAIR_DK", 24, 24, 21, "SNOW", 3.4)
    for i in range(16):
        a, r = i * pi / 8, 14 if i % 2 else 12
        p.line("INK" if i % 4 == 0 else "STONE_DK", 1.2, (24 + r * cos(a), 24 + r * sin(a)), (24 + 16.4 * cos(a), 24 + 16.4 * sin(a)))
    p.poly("STEEL_DK", (20.6, 22), (27, 26), (15.4, 38)); p.poly("BANNER", (20.6, 22), (27, 26), (33, 10)); p.poly("ROOF0_DK", (24, 24), (27, 26), (33, 10))
    p.oval("INK", 21.6, 21.6, 26.4, 26.4); p.oval("MARK", 22.8, 22.8, 25.2, 25.2)
    return p


def engineering(P):
    """A water wheel turning at a stone wall."""
    p = P("ICE", "LEAF_DK")
    p.poly("STONE_DK", (24, 48), (24, 9), (48, 9), (48, 48)); p.box("STONE", 24, 9, 46, 40)
    for y, x in ((15, 26), (15, 37), (22, 31), (29, 26), (29, 37), (36, 31)): p.box("STONE_DK", x, y, x + 8, y + 1.2)
    p.poly("ROOF0", (20, 10), (34, 0), (48, 0), (48, 10))
    for i in range(8):
        a = i * pi / 4 + 0.2
        p.line("WOOD_DK", 2, (20, 26), (20 + 17 * cos(a), 26 + 17 * sin(a))); p.line("WOOD", 4, (20 + 14 * cos(a - .1), 26 + 14 * sin(a - .1)), (20 + 18.6 * cos(a), 26 + 18.6 * sin(a)))
    for i in range(32):
        a = i * pi / 16; b = a + pi / 16
        p.line("WOOD_DK", 2.4, (20 + 15 * cos(a), 26 + 15 * sin(a)), (20 + 15 * cos(b), 26 + 15 * sin(b))); p.line("WOOD", 1.8, (20 + 8 * cos(a), 26 + 8 * sin(a)), (20 + 8 * cos(b), 26 + 8 * sin(b)))
    p.oval("STEEL_DK", 17, 23, 23, 29); p.oval("STEEL", 17.4, 23.4, 21, 27)
    p.box("SEA", 0, 41, 48, 48); p.line("OCEAN_LT", 1.6, (2, 43), (14, 43)); p.line("OCEAN_LT", 1.6, (20, 45), (34, 45)); p.line("SNOW", 1.4, (12, 41), (27, 41))
    return p


def agriculture(P):
    """A plow in turned earth, with ripe wheat behind."""
    p = P("ICE", "GOLD_HAIR_DK")
    for x in range(2, 48, 5):
        p.line("GOLD_HAIR_DK", 1.4, (x, 34), (x + 1, 12)); p.oval("GOLD_HAIR", x - 1, 5 + x % 3, x + 3, 15 + x % 3)
    p.box("DARK_HAIR", 0, 34, 48, 48)
    for y in (37, 41, 45): p.line("HORSE_DK", 1.6, (0, y + 1), (18, y), (48, y + 1))
    p.line("DARK_HAIR_DK", 4.6, (3, 25), (24, 30), (45, 13)); p.line("WOOD", 3, (3, 24.4), (24, 29.4), (45, 12.4)); p.line("WOOD", 2.6, (28, 28), (46, 23))
    p.poly("STEEL_DK", (20, 28), (30, 28), (27, 42), (9, 43)); p.poly("STEEL", (20, 28), (25, 28), (20, 39), (9, 43)); p.line("SNOW", 1.2, (20, 30), (11, 42))
    return p


def printing(P):
    """A screw press with a printed sheet."""
    p = P("WALL_DK", "WOOD_DK")
    for x in (7, 35): p.box("DARK_HAIR", x, 3, x + 6, 46); p.box("WOOD", x, 3, x + 3, 46)
    p.box("DARK_HAIR", 4, 3, 44, 10); p.box("WOOD", 4, 3, 44, 6.4)
    p.box("STEEL_DK", 21, 9, 27, 23); p.box("STEEL", 21, 9, 24, 23)
    for y in (11, 14, 17): p.line("INK", 1.1, (21, y + 1), (27, y))
    p.line("DARK_HAIR_DK", 3, (24, 20), (46, 16)); p.line("THATCH", 1.6, (24, 19.4), (46, 15.4))
    p.box("DARK_HAIR", 13, 23, 35, 28); p.box("THATCH_DK", 13, 23, 35, 25)
    p.poly("DARK_HAIR", (4, 40), (44, 40), (44, 46), (4, 46)); p.box("WOOD", 4, 40, 44, 42)
    p.poly("STONE", (11, 31), (37, 31), (41, 41), (7, 41)); p.poly("SNOW", (11, 30), (37, 30), (41, 40), (7, 40))
    for y, a in ((32, 14), (34.4, 13), (36.8, 12)): p.line("INK", 1, (a, y), (22, y)); p.line("INK", 1, (26, y), (48 - a, y))
    return p


def steam(P):
    """An engine on its rails, coming on."""
    p = P("ICE", "GRASS_DK")
    for x, y, r in ((16, 6, 5), (24, 4, 5.4), (33, 5, 5), (41, 3, 5)): p.oval("STONE", x - r, y - r, x + r, y + r)
    for x, y, r in ((15, 5, 3.6), (23, 3, 4), (32, 4, 3.6)): p.oval("SNOW", x - r, y - r, x + r, y + r)
    p.poly("INK", (11, 21), (9, 9), (20, 9), (18, 21)); p.box("STEEL_DK", 9, 8, 20, 11)
    p.poly("ROOF0_DK", (29, 38), (29, 12), (47, 12), (47, 38)); p.box("ROOF0", 29, 14, 40, 38); p.box("INK", 27, 10, 48, 13); p.box("MARK", 32, 17, 42, 25); p.box("GOLD_HAIR_DK", 37, 17, 42, 25)
    p.box("INK", 6, 20, 30, 37); p.box("STEEL_DK", 6, 21, 30, 28); p.box("STEEL", 6, 22, 30, 24); p.box("MARK", 14, 20, 16, 36); p.box("MARK", 23, 20, 25, 36)
    p.poly("ROOF0_DK", (0, 43), (6, 34), (11, 34), (11, 43)); p.poly("ROOF0", (0, 43), (6, 34), (8, 34), (5, 43))
    for x, r in ((15, 5), (26, 5), (40, 7)): ring(p, "STEEL", "INK", x, 43 - r, r, "ROOF0_DK", 1.8); p.oval("STEEL", x - 1, 42 - r, x + 1, 44 - r)
    p.line("STEEL", 1.6, (15, 38), (40, 36.6)); p.box("DARK_HAIR", 0, 43, 48, 45); p.box("STEEL", 0, 43, 48, 44)
    for x in range(1, 48, 7): p.box("DARK_HAIR", x, 45, x + 4, 48)
    return p


def rifling(P):
    """Down a barrel, with its turning grooves, and two of the bullets."""
    p = P("LEAF", "LEAF_DK")
    ring(p, "STEEL", "STEEL_DK", 20, 21, 19, "INK", 6)
    for i in range(6):
        a = i * pi / 3
        p.line("STEEL_DK", 3.4, *[(20 + r * cos(a + (13 - r) * .1), 21 + r * sin(a + (13 - r) * .1)) for r in (13, 10, 7, 4)])
    p.oval("ICE", 17, 18, 23, 24); p.oval("SNOW", 18, 19, 21, 22)
    for x, y in ((33, 24), (41, 27)):
        p.poly("GOLD_HAIR_DK", (x - 3.4, 47), (x - 3.4, y + 8), (x + 3.4, y + 8), (x + 3.4, 47)); p.box("GOLD_HAIR", x - 3.4, y + 8, x, 47); p.box("GOLD_HAIR_DK", x - 4, 44.6, x + 4, 47)
        p.poly("STEEL_DK", (x - 3, y + 8), (x - 2.4, y + 3), (x, y - 2), (x + 2.4, y + 3), (x + 3, y + 8)); p.poly("SNOW", (x - 3, y + 8), (x - 2.4, y + 3), (x, y - 2), (x - 0.4, y + 8))
    return p


def combustion(P):
    """An early motor car."""
    p = P("GOLD_HAIR", "SAND_DK")
    p.box("DARK_HAIR", 0, 42, 48, 48)
    p.box("INK", 20, 7, 47, 10); p.line("INK", 1.4, (22, 9), (20, 24)); p.line("INK", 1.4, (33, 9), (33, 24)); p.line("INK", 1.4, (45, 9), (45, 24)); p.poly("ICE", (22, 10), (32, 10), (32, 22), (20.6, 22))
    p.poly("ROOF0_DK", (3, 37), (3, 24), (19, 22), (47, 22), (47, 37)); p.poly("ROOF0", (3, 32), (3, 24), (19, 22), (44, 22), (44, 32)); p.line("INK", 1, (20, 23), (20, 36)); p.line("INK", 1, (33, 23), (33, 36))
    p.box("GOLD_HAIR_DK", 1, 23, 4, 37); p.oval("GOLD_HAIR_DK", 1, 25, 8, 32); p.oval("SNOW", 1, 25.6, 6, 31)
    for x in (7, 11, 15): p.line("ROOF0_DK", 1, (x + 2, 25), (x + 2, 31))
    p.line("INK", 2, (2, 36), (8, 32), (18, 36), (30, 38), (35, 32), (46, 36)); p.line("INK", 1.6, (26, 20), (23, 25))
    for x in (11, 38): ring(p, "DARK_HAIR", "INK", x, 38.4, 7.6, "GOLD_HAIR", 2); p.line("WOOD_DK", 1, (x - 5, 38.4), (x + 5, 38.4)); p.line("WOOD_DK", 1, (x, 33.4), (x, 43.4)); p.oval("GOLD_HAIR_DK", x - 1.6, 36.8, x + 1.6, 40)
    return p


def electricity(P):
    """A glowing lamp against the night."""
    p = P("NIGHT", "NIGHT_LT")
    for i in range(12):
        a = i * pi / 6
        p.line("GOLD_HAIR_DK", 1.8, (24 + 18.6 * cos(a), 18 + 18.6 * sin(a)), (24 + 23 * cos(a), 18 + 23 * sin(a)))
    p.poly("GOLD_HAIR", (12, 24), (36, 24), (30, 36), (18, 36)); p.oval("GOLD_HAIR", 9, 3, 39, 33); p.oval("MARK", 11, 5, 34, 29); p.oval("SNOW", 13, 7, 23, 17)
    p.line("ROOF0_DK", 1.5, (20, 36), (19, 20), (22, 24), (24, 19), (26, 24), (29, 20), (28, 36))
    for y in (36, 39.4, 42.8): p.poly("STEEL_DK", (17, y), (31, y), (30, y + 3), (18, y + 3)); p.box("STEEL", 17.6, y, 25, y + 1.8)
    p.box("INK", 21, 45.8, 27, 48)
    return p


TECHS = [pottery, bronze, archery, riding, masonry, writing, currency, iron, philosophy, mathematics, feudalism, guilds, chivalry, learning, banking, gunpowder, metallurgy, tactics, industry, sailing, navigation,
         engineering, agriculture, printing, steam, rifling, combustion, electricity]
