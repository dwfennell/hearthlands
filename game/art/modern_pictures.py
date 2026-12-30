"""The portraits of the planes and the modern ships, 48x48. Used by make_portraits.py.

Drawn after photographs of ships and planes of the 1940s: a Fletcher class destroyer, an Iowa
class battleship, an Essex class carrier, an attack transport, a Spitfire and a B-17.
"""


def sea(p, *foam):
    """The water in front of a hull, with foam along it. Behind the outline, so it stays flat."""
    p.ground("OCEAN", 0, 41, 48, 48)
    for x, y, length in foam: p.ground("SNOW", x, y, x + length, y + 1)


def flag(p, x, y):
    p.box("STEEL_DK", x, y, x + 1.2, y + 11)
    p.poly("TEAM0", (x + 1, y), (x + 9, y + 1), (x + 8, y + 3), (x + 9, y + 5.6), (x + 1, y + 5))


def fighter(P):
    """Seen from the side and a little above, climbing to the left."""
    p = P("ICE", "ICE_DK")
    p.poly("STEEL_DK", (22, 21), (31, 18), (37, 3), (33, 1.6), (28, 4))                             # the far wing
    p.poly("STEEL", (23, 21), (28, 19), (34, 3), (32, 2.4), (28, 5))
    p.poly("TEAM0_DK", (8, 24), (15, 19), (25, 18), (36, 23), (46, 27), (45, 31), (33, 33), (18, 33), (9, 30))
    p.poly("TEAM0", (8, 24), (15, 19), (25, 18), (36, 23), (46, 27), (45, 28.6), (30, 28), (9, 28))
    p.poly("TEAM0_DK", (38, 24), (42, 14), (46, 14), (47, 27)); p.poly("TEAM0", (39, 24), (42.6, 15), (44, 15), (43.6, 26))
    p.poly("STEEL", (36, 28), (47, 32), (46, 34), (36, 31))
    p.poly("ICE", (20, 19), (23, 14.6), (28, 14.6), (33, 20.6), (28, 20), (20, 20)); p.line("STEEL_DK", 1.1, (25.4, 14.6), (26, 20)); p.box("SNOW", 22.6, 16, 24.4, 18)
    p.poly("STEEL_DK", (15, 29), (30, 29), (26, 40), (20, 46), (15, 45.6), (13, 41)); p.poly("STEEL", (15, 29), (27, 29), (22, 40), (17, 45), (14.6, 42))       # the near wing
    p.oval("SNOW", 15.4, 33, 23, 40.6); p.oval("TEAM0", 16.8, 34.4, 21.6, 39.2)
    p.poly("MARK", (4, 27), (9, 23.4), (9, 30.6)); p.line("STEEL_DK", 1.6, (6.6, 13), (7.4, 27), (6.6, 41))
    for x in (12, 15, 18): p.line("INK", 1, (x, 23.4), (x + 1.6, 23.4))
    return p


def bomber(P):
    """Coming on, with the long wing and all four engines."""
    p = P("ICE", "ICE_DK")
    p.poly("TEAM0_DK", (21, 20), (23, 2), (26, 2), (28, 20)); p.poly("TEAM0", (21, 20), (23, 2), (24.4, 2), (25, 20))
    p.poly("STEEL_DK", (12, 13), (36, 13), (36, 15.4), (12, 15.4))
    p.poly("STEEL_DK", (0, 17), (18, 21), (30, 21), (48, 17), (48, 22), (31, 30), (17, 30), (0, 22)); p.poly("SNOW", (0, 17), (18, 21), (30, 21), (48, 17), (48, 19.6), (30, 25), (18, 25), (0, 19.6))
    p.oval("STEEL_DK", 15.6, 14, 32.4, 37); p.oval("STEEL", 15.6, 14, 28.6, 35)
    p.poly("ICE_DK", (18, 21), (20, 17), (28, 17), (30, 21)); p.box("ICE", 19.6, 18, 23.4, 21); p.box("STEEL_DK", 23.4, 17, 24.6, 21)
    p.oval("ICE_DK", 18.6, 24, 29.4, 34.6); p.oval("ICE", 18.6, 24, 26.6, 32); p.line("STEEL_DK", 1, (24, 24), (24, 34.6)); p.line("STEEL_DK", 1, (18.6, 29), (29.4, 29))
    for x, y in ((4.6, 22.4), (12, 25.4), (36, 25.4), (43.4, 22.4)):
        p.oval("INK", x - 3, y - 3, x + 3, y + 3); p.oval("STEEL_DK", x - 2, y - 2, x + 2, y + 2); p.line("SNOW", 1.1, (x - 2.4, y - 4.6), (x + 2.4, y + 4.6)); p.box("MARK", x - 1, y - 1, x + 1, y + 1)
    for x, y in ((14, 38), (24, 41), (34, 38)): p.poly("GOLD_HAIR_DK", (x - 2, y - 3), (x + 2, y - 3), (x + 1, y)); p.poly("DARK_HAIR", (x - 2, y), (x + 2, y), (x + 2, y + 3), (x, y + 6), (x - 2, y + 3)); p.box("MARK", x - 2, y + .6, x + 2, y + 1.8)
    return p


def transport(P):
    """A big steamer with cranes at both ends and landing boats along its side."""
    p = P("ICE", "ICE_DK"); sea(p, (2, 43, 9), (17, 44, 8), (33, 43, 10))
    for x in (10, 38):
        p.box("GOLD_HAIR_DK", x - 1, 7, x + 1, 26); p.line("GOLD_HAIR", 1.4, (x, 21), (x - 6, 11)); p.line("GOLD_HAIR", 1.4, (x, 21), (x + 6, 11))
    p.box("STEEL_DK", 16, 17, 33, 28); p.box("SNOW", 16, 17, 30, 28); p.box("STEEL_DK", 18, 12, 30, 18); p.box("SNOW", 18, 12, 27, 18)
    for x in (18, 21, 24, 27): p.box("NIGHT", x, 20, x + 1.6, 22); p.box("NIGHT", x, 14, x + 1.6, 15.6)
    p.box("INK", 21.6, 2, 27.4, 5); p.box("TEAM0", 21.6, 4, 25.4, 12); p.box("TEAM0_DK", 25.4, 4, 27.4, 12)
    p.poly("STEEL_DK", (0, 22), (6, 26), (42, 26), (48, 24), (46, 41), (5, 41)); p.poly("STEEL", (0, 22), (6, 26), (42, 26), (47.6, 25), (47, 32), (3, 32)); p.box("TEAM0", 3.6, 36, 46.4, 38.4)
    for x in (10, 20, 30): p.poly("WOOD_DK", (x, 27), (x + 8, 27), (x + 7, 31.4), (x + 1, 31.4)); p.box("WOOD", x, 27, x + 8, 28.6)
    return p


def destroyer(P):
    """Long, low and lean, throwing up a wave at the bow."""
    p = P("ICE", "ICE_DK"); sea(p, (9, 43, 9), (24, 44, 8), (36, 43, 10))
    p.line("STEEL_DK", 1.4, (21, 6), (21, 20)); p.line("STEEL_DK", 1.2, (18, 9), (24, 9)); flag(p, 43, 18)
    p.box("STEEL_DK", 13, 19, 23, 32); p.box("STEEL", 13, 19, 20, 32); p.box("STEEL_DK", 15, 14, 23, 20); p.box("STEEL", 15, 14, 20.4, 20); p.box("INK", 15, 16, 19.6, 17.6)
    for x in (25, 32): p.poly("INK", (x, 15), (x + 5, 15), (x + 5.4, 18), (x + .4, 18)); p.poly("TEAM0", (x + .4, 18), (x + 3.6, 18), (x + 4, 31), (x + 1, 31)); p.poly("TEAM0_DK", (x + 3.4, 18), (x + 5.4, 18), (x + 6, 31), (x + 3.8, 31))
    p.line("INK", 1.8, (8, 25.4), (1, 23.4)); p.poly("STEEL_DK", (6.4, 30), (6.4, 24), (8, 22.6), (13, 23), (13, 30)); p.poly("STEEL", (6.4, 29), (6.4, 24), (8, 22.6), (10.6, 23), (10.6, 29))
    p.box("STEEL_DK", 38.4, 25, 43, 31); p.box("STEEL", 38.4, 25, 41, 31)
    p.poly("STEEL_DK", (0, 27), (12, 30), (47, 31), (47, 38), (45, 41), (7, 41)); p.poly("STEEL", (0, 27), (12, 30), (47, 31), (47, 33.6), (13, 34), (4, 33.6))
    p.box("SNOW", 9, 35, 10.4, 39); p.box("SNOW", 12, 35, 15, 36.2); p.box("SNOW", 13.6, 36, 15, 39)
    p.poly("SNOW", (4, 36), (9, 41), (12, 43), (0, 43)); p.poly("ICE", (5, 39), (8, 42), (2, 42))
    return p


def battleship(P):
    """Broad and heavy: three long guns in each great turret, and a tower between them."""
    p = P("ICE", "ICE_DK"); sea(p, (1, 43, 8), (15, 44, 9), (32, 43, 12))
    p.box("STEEL_DK", 25, 3, 26.4, 12); p.box("STEEL_DK", 21, 10, 30, 28); p.box("STEEL", 21, 10, 26.4, 28); p.box("STEEL_DK", 19, 8, 31.6, 12); p.box("STEEL", 19, 8, 27, 12); p.box("INK", 20, 9.4, 26, 10.8); p.box("INK", 22, 15, 26, 16.6); p.box("INK", 22, 19, 26, 20.6)
    p.box("INK", 32, 11, 38, 14); p.box("TEAM0", 32, 13, 36, 27); p.box("TEAM0_DK", 36, 13, 38, 27)
    flag(p, 41, 9)
    p.box("STEEL_DK", 17, 23, 41, 31); p.box("STEEL", 17, 23, 34, 26)
    p.line("STEEL_DK", 1.5, (4, 16), (15, 20)); p.line("STEEL", 1.5, (3, 19), (15, 22))
    p.poly("STEEL_DK", (12, 25), (13, 18), (22, 17), (23, 25)); p.poly("STEEL", (12, 22), (13, 18), (22, 17), (22.4, 20))
    p.line("STEEL_DK", 1.5, (0, 23), (9, 27)); p.line("STEEL", 1.5, (0, 26.4), (9, 29))
    p.poly("STEEL_DK", (6, 32), (7, 25), (16, 24), (18, 32)); p.poly("STEEL", (6, 29), (7, 25), (16, 24), (16.8, 27.6))
    p.poly("STEEL_DK", (0, 31), (8, 31), (48, 30), (48, 37), (45, 42), (6, 42)); p.poly("STEEL", (0, 31), (8, 31), (48, 30), (48, 33), (10, 34.6), (2, 34)); p.box("ROOF0_DK", 5, 40, 45.6, 42)
    for x in (27, 33, 39): p.oval("INK", x, 27, x + 2.4, 29.4)
    return p


def carrier(P):
    """The flat deck from end to end, the island on it, and planes ready to go."""
    p = P("ICE", "ICE_DK"); sea(p, (2, 43, 10), (18, 44, 9), (34, 43, 11))
    p.line("STEEL_DK", 1.4, (31, 1), (31, 12)); p.line("STEEL_DK", 1.2, (28, 4), (34, 4))
    p.box("STEEL_DK", 24, 11, 38, 27); p.box("STEEL", 24, 11, 33, 27); p.box("STEEL_DK", 27, 7, 35, 12); p.box("STEEL", 27, 7, 32, 12); p.box("INK", 25, 14, 32, 15.6); p.box("INK", 28, 9, 31.6, 10.4)
    p.box("TEAM0", 24, 18, 33, 22); p.box("TEAM0_DK", 33, 18, 38, 22)
    p.poly("GOLD_HAIR_DK", (0, 29), (9, 23.6), (48, 23.6), (48, 29)); p.poly("GOLD_HAIR", (0, 28), (9, 23.6), (48, 23.6), (48, 24.6), (12, 25))
    for x in (6, 14, 22, 30, 38): p.box("SNOW", x, 26, x + 4.4, 27.2)
    for x in (8, 18):
        p.poly("TEAM0", (x - 3, 24), (x + 7, 21.6), (x + 7, 24.6), (x - 2, 25)); p.poly("TEAM0_DK", (x + 5, 22), (x + 7.4, 19), (x + 7.6, 23)); p.line("STEEL_DK", 1.6, (x + 1.6, 20.6), (x + 2.6, 26)); p.line("SNOW", 1, (x - 3.4, 21.4), (x - 3.4, 26))
    p.poly("STEEL_DK", (0, 29), (48, 29), (48, 33), (0, 32)); p.box("STEEL", 0, 29, 48, 30.4)
    p.poly("STEEL_DK", (4, 32), (47, 32), (45, 42), (9, 42)); p.poly("STEEL", (4, 32), (47, 32), (46.6, 35.4), (6, 35.4))
    for x in range(12, 44, 6): p.box("INK", x, 33, x + 3, 34.4)
    return p


def flight(P):
    """An early biplane over the fields."""
    p = P("ICE", "ICE")
    p.ground("LEAF", 0, 38, 48, 48); p.ground("LEAF_DK", 0, 42, 20, 45); p.ground("GOLD_HAIR", 26, 40, 48, 43); p.ground("LEAF_DK", 30, 45, 48, 48)
    for x, y, r in ((6, 8, 3), (10, 7, 4), (15, 8.6, 2.6)): p.draw.ellipse([(x - r) * 4, (y - r) * 4, (x + r) * 4, (y + r) * 4], fill=(240, 240, 236))
    p.line("DARK_HAIR", 1.4, (13, 14), (15, 29)); p.line("DARK_HAIR", 1.4, (30, 11), (32, 27)); p.line("DARK_HAIR", .9, (13, 14), (32, 27)); p.line("DARK_HAIR", .9, (30, 11), (15, 29))
    p.poly("ROOF0_DK", (9, 21), (22, 19), (45, 21), (45, 24), (24, 27), (10, 26.6)); p.poly("ROOF0", (9, 21), (22, 19), (45, 21), (45, 22), (24, 23.6), (9, 24))
    p.poly("ROOF0_DK", (38, 21), (42, 11), (47, 12), (46, 23)); p.poly("ROOF0", (39, 21), (42, 12), (44.4, 12.4), (43, 22)); p.poly("GOLD_HAIR_DK", (37, 23), (48, 25), (47, 27), (37, 25))
    p.oval("INK", 22, 14, 28, 20.6); p.oval("PALE", 22.6, 16, 26.4, 20); p.box("ICE", 22, 16.6, 24.4, 18.2)
    p.poly("GOLD_HAIR_DK", (4, 13), (35, 7), (39, 10), (6, 16.6)); p.poly("GOLD_HAIR", (4, 13), (35, 7), (37, 8.6), (5, 14.8))
    p.poly("GOLD_HAIR_DK", (6, 29), (36, 23.4), (40, 27), (8, 33)); p.poly("GOLD_HAIR", (6, 29), (36, 23.4), (38, 25.2), (7, 31))
    p.box("STEEL_DK", 6, 20, 10, 27); p.box("SNOW", 5, 12, 6.4, 35); p.oval("MARK", 4, 22, 7.6, 25.6)
    p.line("DARK_HAIR", 1.4, (17, 29), (16, 35)); p.line("DARK_HAIR", 1.4, (22, 29), (24, 34)); p.oval("INK", 12.6, 32, 19, 38.4); p.oval("STEEL", 14.6, 34, 17, 36.4); p.oval("INK", 21.6, 31, 27, 36.4)
    return p


def radio(P):
    """A set in its wooden case, with its round speaker and a glowing dial."""
    p = P("NIGHT_LT", "WOOD_DK")
    for x, y in ((4, 5), (12, 4)): p.draw.ellipse([x * 4, y * 4, x * 4 + 5, y * 4 + 5], fill=(240, 240, 236))
    for r in (5, 9): p.draw.arc([(37 - r) * 4, (2 - r) * 4, (37 + r) * 4, (2 + r) * 4], 100, 170, fill=(240, 200, 90), width=5); p.draw.arc([(37 - r) * 4, (2 - r) * 4, (37 + r) * 4, (2 + r) * 4], 10, 60, fill=(240, 200, 90), width=5)
    p.line("STEEL", 1.2, (33, 14), (37, 2)); p.oval("MARK", 35.4, .4, 38.8, 3.8)
    p.poly("DARK_HAIR", (6, 45), (6, 22), (11, 13), (18, 9.6), (30, 9.6), (37, 13), (42, 22), (42, 45)); p.poly("THATCH_DK", (6, 45), (6, 22), (11, 13), (18, 9.6), (28, 9.6), (35, 13), (39, 22), (39, 45))
    p.poly("WOOD", (9, 43), (9, 23), (13, 15), (19, 12), (28, 12), (33, 15), (36.6, 23), (36.6, 43))
    p.oval("DARK_HAIR_DK", 13, 13, 33, 31); p.oval("GOLD_HAIR_DK", 14.4, 14.4, 31.6, 29.6)
    for y in (17, 20, 23, 26): p.line("DARK_HAIR", 1.2, (15.6, y), (30.4, y))
    p.box("DARK_HAIR", 21.6, 13.6, 24.4, 30.4)
    p.box("DARK_HAIR_DK", 13, 32.6, 33, 37.4); p.box("MARK", 14, 33.4, 32, 36.6); p.box("BANNER", 24, 33.4, 25.2, 36.6)
    for x in (16, 23, 30): p.oval("DARK_HAIR_DK", x - 2, 38.4, x + 2, 42.4); p.oval("SNOW", x - 1.2, 39, x + .4, 40.6)
    p.box("DARK_HAIR_DK", 4, 44, 44, 47)
    return p


def medicine(P):
    """A brown bottle with a heart on its label, a spoon, and two pills."""
    p = P("ICE", "SEA_DK")
    p.box("INK", 4, 43, 44, 46)
    p.box("SNOW", 14, 3, 27, 10); p.box("STONE", 22, 3, 27, 10)
    p.poly("DARK_HAIR", (15, 10), (26, 10), (26, 15), (33, 21), (33, 44), (8, 44), (8, 21), (15, 15)); p.poly("ROOF0_DK", (15, 10), (21, 10), (21, 15), (25, 21), (25, 44), (8, 44), (8, 21), (15, 15))
    p.line("PALE", 1.6, (11, 22), (11, 27))
    p.box("SNOW", 8, 25, 33, 39); p.box("STONE", 28, 25, 33, 39)
    p.poly("BANNER", (13.6, 30.4), (20, 37.4), (26.4, 30.4), (25, 27.4), (22, 27.2), (20, 29.4), (18, 27.2), (15, 27.4))
    p.line("STEEL_DK", 2, (41, 16), (38, 38)); p.oval("STEEL_DK", 37, 5, 46, 19); p.oval("STEEL", 37.6, 5.6, 43.6, 17)
    for x in (35, 40): p.oval("BANNER", x, 39, x + 5, 44); p.oval("SNOW", x + 2.4, 39, x + 5, 44)
    return p


def economics(P):
    """Prices on the rise over a floor of gold coins."""
    p = P("NIGHT", "NIGHT_LT")
    for x in range(8, 48, 10): p.ground("NIGHT_LT", x, 0, x + 1, 38)
    for y in range(6, 38, 8): p.ground("NIGHT_LT", 0, y, 48, y + 1)
    p.line("LEAF", 3.4, (3, 32), (12, 23), (19, 28), (29, 14), (40, 6)); p.poly("LEAF", (44, 2), (43, 13), (34, 6))
    for x, tall in ((3, 2), (15, 4), (27, 6), (38, 8)):
        for i in range(tall):
            y = 44 - i * 3
            p.oval("GOLD_HAIR_DK", x - 2, y - 2, x + 9, y + 3); p.oval("MARK", x - 2, y - 2.6, x + 8, y + 1)
    return p


def computers(P):
    """A terminal of the first kind, green words on its glass, and a tape cabinet behind."""
    p = P("WALL_DK", "ROCK_DK")
    p.box("STEEL_DK", 27, 2, 46, 44); p.box("STEEL", 27, 2, 43, 44)
    for y in (4, 16): p.box("INK", 29, y, 42, y + 10); ring(p, y)
    p.box("BANNER", 37, 28, 39, 30); p.box("MARK", 40, 28, 42, 30)
    p.poly("GRAY_HAIR_DK", (3, 12), (32, 12), (35, 16), (35, 37), (3, 37)); p.box("SNOW", 3, 12, 31, 37)
    p.box("INK", 6, 15, 28, 33); p.box("LEAF_DK", 7, 16, 27, 32)
    for y, a, b in ((18, 8.6, 18), (21, 8.6, 23), (24, 8.6, 14), (24, 16, 25), (27, 8.6, 20)): p.box("FIELD", a, y, b, y + 1.5)
    p.box("MARK", 8.6, 29.4, 11, 31.4)
    p.poly("GRAY_HAIR_DK", (4, 37), (32, 37), (38, 46), (0, 46)); p.poly("SNOW", (4, 37), (30, 37), (33, 43), (1, 43))
    for y, a in ((38.4, 5.4), (41, 4)):
        for i in range(8): p.box("STEEL_DK", a + i * 3.4, y, a + i * 3.4 + 2.2, y + 1.5)
    return p


def rocketry(P):
    """A tall ship on its fire, over the smoke of the pad."""
    p = P("NIGHT", "NIGHT_LT")
    for x, y in ((5, 6), (12, 15), (7, 27), (41, 8), (36, 18), (43, 27), (34, 3)): p.draw.rectangle([x * 4, y * 4, x * 4 + 3, y * 4 + 3], fill=(240, 240, 236))
    p.oval("MARK", 17, 30, 31, 46); p.poly("ROOF0", (18, 32), (30, 32), (27, 46), (21, 46)); p.poly("SNOW", (21, 32), (27, 32), (24.6, 42), (23.4, 42))
    for x, y, r in ((4, 46, 8), (14, 46, 7), (34, 46, 7), (44, 45, 8), (24, 49, 7)): p.oval("STONE", x - r, y - r, x + r, y + r)
    for x, y, r in ((2, 44, 5), (13, 44, 4.4), (33, 44, 4.4), (42, 42, 5)): p.oval("SNOW", x - r, y - r, x + r, y + r)
    p.poly("ROOF0_DK", (19, 21), (12, 33), (19, 31.6)); p.poly("ROOF0_DK", (29, 21), (36, 33), (29, 31.6)); p.poly("ROOF0", (19, 21), (12, 33), (17, 30))
    p.poly("STONE", (18, 32), (18, 13), (24, 1), (30, 13), (30, 32)); p.poly("SNOW", (18, 32), (18, 13), (24, 1), (26, 13), (26, 32))
    p.poly("ROOF0", (18, 13), (24, 1), (30, 13)); p.poly("ROOF0_DK", (26, 13), (24, 1), (30, 13))
    p.oval("STEEL_DK", 20.6, 15.6, 27.4, 22.4); p.oval("ICE", 21.8, 16.8, 26.2, 21.2)
    p.box("INK", 18, 26, 30, 28); p.box("STEEL_DK", 20, 32, 28, 34)
    return p


def ring(p, y):
    """One reel of tape."""
    p.oval("STONE", 31, y + .6, 40, y + 9.4); p.oval("STEEL_DK", 34, y + 3.4, 37, y + 6.4)


UNITS = [fighter, bomber, transport, destroyer, battleship, carrier]
TECHS = [flight, radio, medicine, economics, computers, rocketry]
