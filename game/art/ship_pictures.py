"""The portraits of the ships and the cannon, designed for 48x48. Used by make_portraits.py.

The galley, frigate and galleon were drawn by GPT-6.3 Astra, and the war galley, ironclad and cannon by Gemini 4 Neon.
"""
from math import cos, pi, radians, sin

def foam(p, *strokes):
    """On the water, not part of the ship, so it gets no dark line."""
    for x, y, length in strokes: p.ground("SNOW", x, y, x + length, y + 1)


def surf(p, spans):
    for x0, x1, y, color in spans: p.ground(color, x0, y, x1 + 1, y + 1)


def galley(P):
    p = P("ICE", "OCEAN")
    p.box("WOOD_DK", 21, 2, 24, 33)
    p.box("WOOD", 21, 2, 22, 9)
    p.box("WOOD_DK", 6, 6, 38, 8)
    p.poly("WALL_DK", (9, 7), (35, 7), (39, 14), (40, 21),
           (38, 30), (7, 30), (6, 20), (7, 13))
    p.poly("SNOW", (9, 7), (30, 7), (33, 13), (34, 21),
           (32, 26), (13, 28), (7, 25), (6, 18))
    p.poly("TEAM0", (6, 14), (21, 16), (34, 15), (34, 21),
           (21, 22), (6, 20))
    p.poly("TEAM0_DK", (33, 15), (39, 14), (40, 20), (34, 21))
    p.poly("DARK_HAIR", (4, 26), (12, 28), (36, 27), (43, 24),
           (40, 35), (10, 36))
    for x, y in [(8, 24), (18, 26), (30, 24)]:
        p.box("WOOD_DK", x-1, y-1, x+10, 33)
        p.box("THATCH", x, y, x+9, 32)
        p.box("SAND", x, y, x+8, y+2)
        p.box("THATCH_DK", x+7, y+2, x+9, 32)
        p.box("WOOD", x+3, y, x+5, 32)
        p.box("WOOD", x, y+4, x+9, y+5)
    p.poly("WOOD_DK", (2, 22), (6, 22), (9, 29), (21, 32), (34, 31),
           (41, 27), (43, 21), (46, 21), (44, 33), (39, 40),
           (33, 44), (13, 44), (6, 39), (3, 32))
    p.poly("WOOD", (3, 26), (12, 31), (40, 30), (37, 35),
           (30, 39), (12, 39), (6, 36))
    p.line("THATCH", 2, (3, 23), (6, 29), (12, 32), (21, 33),
           (33, 32), (41, 29), (44, 22))
    p.oval("WOOD_DK", 40, 18, 46, 24)
    p.oval("THATCH", 40, 18, 45, 22)
    p.line("DARK_HAIR", 1.5, (6, 35), (14, 38), (30, 38), (40, 34))
    foam(p, (7, 42, 7), (32, 43, 6), (39, 39, 4))
    return p


def flag(p, x, y, length=12):
    p.box("WOOD_DK", x, y, x+2, y+9)
    p.poly("TEAM0", (x, y), (x, y+4), (x-7, y+4), (x-length, y+1), (x-6, y+1), (x-5, y))


def canvas(p, x, y, w, h):
    p.box("DARK_HAIR", x-1, y-1, x+w+1, y+1)
    p.poly("WALL_DK", (x, y), (x+w, y), (x+w+3, y+h*.55),
           (x+w+2, y+h), (x-1, y+h), (x-2, y+h*.6))
    p.poly("SNOW", (x, y), (x+w-3, y), (x+w, y+h*.5),
           (x+w-1, y+h-2), (x-2, y+h-1), (x-2, y+h*.5))


def frigate(P):
    p = P("ICE", "OCEAN")
    flag(p, 14, 1)
    flag(p, 31, 5, 9)
    p.poly("WALL_DK", (32, 12), (45, 29), (29, 32))
    p.poly("SNOW", (34, 15), (44, 28), (38, 29))
    canvas(p, 24, 13, 10, 9)
    canvas(p, 22, 23, 12, 10)
    p.box("DARK_HAIR", 20, 14, 23, 28)
    canvas(p, 8, 9, 10, 9)
    canvas(p, 6, 19, 14, 10)
    p.poly("WOOD_DK", (5, 27), (34, 30), (38, 32), (6, 32))
    p.line("WOOD_DK", 2, (36, 33), (47, 25))
    p.poly("DARK_HAIR_DK", (2, 27), (12, 27), (16, 30), (36, 31),
           (45, 28), (41, 36), (34, 42), (10, 42), (5, 38))
    p.line("THATCH", 1.6, (2, 27), (12, 27), (16, 29), (36, 30), (44, 28))
    p.poly("SNOW", (4, 31), (11, 32), (37, 32), (43, 31),
           (40, 37), (34, 38), (16, 38), (6, 37))
    for x in range(7, 38, 5):
        p.box("INK", x, 33, x+3, 36)
    p.poly("WOOD", (8, 40), (37, 40), (32, 43), (12, 43))
    foam(p, (5, 41, 7), (31, 42, 7), (39, 38, 5))
    return p


def galleon(P):
    p = P("ICE", "OCEAN")
    flag(p, 21, 1)
    flag(p, 36, 8)
    canvas(p, 30, 14, 11, 19)
    canvas(p, 14, 7, 14, 10)
    canvas(p, 10, 18, 21, 16)
    p.poly("WOOD_DK", (2, 15), (15, 15), (16, 23), (20, 23), (22, 29),
           (32, 31), (44, 27), (46, 27), (43, 37), (36, 45),
           (14, 45), (6, 38), (4, 27))
    p.poly("WOOD", (3, 16), (13, 16), (14, 24), (18, 24), (20, 31),
           (32, 33), (42, 30), (36, 37), (27, 39), (13, 35), (5, 28))
    p.box("THATCH", 2, 15, 16, 17)
    p.box("WOOD_DK", 6, 26, 17, 29)
    for x in (7, 11, 15):
        p.box("MARK", x, 26, x+1, 28)
    p.box("DARK_HAIR", 3, 18, 15, 23)
    for x in (4, 8, 12):
        p.box("MARK", x, 19, x+2, 22)
    p.line("THATCH", 2, (3, 24), (18, 24), (21, 30), (30, 32), (38, 31), (45, 28))
    p.line("THATCH", 2, (5, 29), (16, 32), (24, 36), (34, 37), (43, 34))
    p.line("TEAM0", 3, (9, 36), (18, 40), (28, 42), (38, 41))
    foam(p, (9, 43, 6), (35, 44, 6), (41, 40, 4))
    return p


def billowing(
    p,
    x0,
    y0,
    x1,
    y1,
    bulge,
    lit,
    mid,
    dark,
    band=None,
    top_shadow=None,
    right_shadow=None,
):
    """Draw a billowing square sail with upper-left lighting, optional cast
    shadows under yardarms/trailing edges, and an optional team-colored band."""
    ym = (y0 + y1) / 2.0
    y25 = y0 + (y1 - y0) * 0.28
    y75 = y0 + (y1 - y0) * 0.72

    def left_x(y):
        t = (y - y0) / (y1 - y0)
        return x0 - bulge * sin(pi * t)

    def right_x(y):
        t = (y - y0) / (y1 - y0)
        return x1 - bulge * 0.45 * sin(pi * t)

    ys = [y0, y25, ym, y75, y1]
    pts = [(left_x(y), y) for y in ys] + [(right_x(y), y) for y in reversed(ys)]
    p.poly(mid, *pts)

    # Shaded right & bottom trailing curve
    shade_pts = (
        [(left_x(y) + (right_x(y) - left_x(y)) * 0.64, y) for y in ys]
        + [(right_x(y), y) for y in reversed(ys)]
    )
    p.poly(dark, *shade_pts)
    p.poly(
        dark,
        (left_x(y75), y75),
        (right_x(y75), y75),
        (right_x(y1), y1),
        (left_x(y1), y1),
    )

    # Lit upper-left highlight belly
    if lit:
        hi_ys = [y0 + 0.6, y25, ym, y75 - 0.8]
        hi_pts = (
            [(left_x(y) + 0.5, y) for y in hi_ys]
            + [(left_x(y) + (right_x(y) - left_x(y)) * 0.38, y) for y in reversed(hi_ys)]
        )
        p.poly(lit, *hi_pts)

    # Deep trailing-edge shadow to separate overlapping sail columns
    if right_shadow:
        rs_pts = (
            [(left_x(y) + (right_x(y) - left_x(y)) * 0.82, y) for y in ys]
            + [(right_x(y), y) for y in reversed(ys)]
        )
        p.poly(right_shadow, *rs_pts)

    # Horizontal cast shadow directly beneath the yardarm
    if top_shadow:
        ts_y1 = y0 + min(1.8, (y1 - y0) * 0.24)
        p.poly(
            top_shadow,
            (left_x(y0), y0),
            (right_x(y0), y0),
            (right_x(ts_y1), ts_y1),
            (left_x(ts_y1), ts_y1),
        )

    # Optional horizontal band following the billow
    if band:
        by0, by1, b_lit, b_dark = band
        bm = (by0 + by1) / 2.0
        bys = [by0, bm, by1]
        bpts = [(left_x(y), y) for y in bys] + [(right_x(y), y) for y in reversed(bys)]
        p.poly(b_lit, *bpts)
        bspts = (
            [(left_x(y) + (right_x(y) - left_x(y)) * 0.64, y) for y in bys]
            + [(right_x(y), y) for y in reversed(bys)]
        )
        p.poly(b_dark, *bspts)


def streamer(p, x0, y0, length, height, wave=1.2):
    """Streaming pennant/flag flying to the right in player colors."""
    xm = x0 + length * 0.5
    x1 = x0 + length
    p.poly(
        "TEAM0",
        (x0, y0),
        (xm, y0 - wave),
        (x1, y0 + height * 0.2),
        (x1 - 1.5, y0 + height * 0.55),
        (x1, y0 + height * 0.9),
        (xm, y0 + height - wave * 0.6),
        (x0, y0 + height),
    )
    p.poly(
        "TEAM0_DK",
        (x0, y0 + height * 0.58),
        (xm, y0 + height * 0.55 - wave * 0.4),
        (x1 - 1.2, y0 + height * 0.58),
        (x1, y0 + height * 0.9),
        (xm, y0 + height - wave * 0.6),
        (x0, y0 + height),
    )


def spoked_wheel(p, cx, cy, rx, ry, tire_col, rim_lit, rim_dark, spoke_lit, spoke_dark, hub_col):
    """Draw a solid-backed spoked wooden artillery wheel in 3/4 perspective."""
    # Outer iron tire
    p.oval(tire_col, cx - rx, cy - ry, cx + rx, cy + ry)
    # Wooden felloe rim
    frx, fry = rx - 1.3, ry - 1.4
    p.oval(rim_lit, cx - frx, cy - fry, cx + frx, cy + fry)
    p.poly(
        rim_dark,
        (cx + frx * 0.6, cy - fry * 0.75),
        (cx + frx, cy),
        (cx + frx * 0.6, cy + fry * 0.75),
        (cx, cy + fry),
        (cx - frx * 0.6, cy + fry * 0.75),
        (cx, cy),
    )
    # Solid dark interior backing (no sky/grass holes through the spokes)
    irx, iry = rx - 3.1, ry - 3.5
    p.oval("DARK_HAIR_DK", cx - irx, cy - iry, cx + irx, cy + iry)

    # Six crisp radiating wooden spokes
    for i in range(6):
        ang = radians(i * 60 + 25)
        sx = cx + cos(ang) * (irx + 0.7)
        sy = cy + sin(ang) * (iry + 0.7)
        col = spoke_lit if (cos(ang) < 0.25 and sin(ang) < 0.35) else spoke_dark
        p.line(col, 1.45, (cx, cy), (sx, sy))

    # Central wooden hub / nave & iron axle cap
    p.oval(rim_dark, cx - 2.6, cy - 2.9, cx + 2.6, cy + 2.9)
    p.oval(hub_col, cx - 2.1, cy - 2.3, cx + 1.5, cy + 1.6)
    p.oval(tire_col, cx - 1.0, cy - 1.1, cx + 1.0, cy + 1.1)


def war_galley(P):
    p = P("ICE", "OCEAN")

    # Mast & masthead war pennant
    p.box("WOOD", 24.0, 5.0, 26.8, 30.0)
    p.box("WOOD_DK", 25.5, 5.0, 26.8, 30.0)
    streamer(p, 26.5, 5.2, 10.5, 4.2, wave=0.8)

    # Yardarm & taut player-colored sail dropping cleanly behind the shields
    p.box("WOOD", 12.5, 9.5, 37.5, 11.4)
    p.box("WOOD_DK", 12.5, 10.5, 37.5, 11.5)
    billowing(
        p,
        14.0,
        11.0,
        36.0,
        29.5,
        3.4,
        lit=None,
        mid="TEAM0",
        dark="TEAM0_DK",
        band=(18.5, 22.0, "WALL", "WALL_DK"),
    )

    # Row of 6 oars emerging from hull and dipping cleanly into the sea
    for ox in (14.5, 19.0, 23.5, 28.0, 32.5, 37.0):
        p.line("WOOD_DK", 1.7, (ox + 0.5, 35.0), (ox + 3.5, 41.0))
        p.line("THATCH", 1.2, (ox, 35.0), (ox + 3.0, 40.8))

    # Long, low, sleek hull with sweeping prow & curled sternpost
    p.poly(
        "WOOD",
        (9.5, 23.5),
        (12.5, 24.0),
        (13.5, 29.5),
        (40.5, 29.5),
        (42.5, 22.0),
        (45.2, 22.5),
        (44.5, 32.0),
        (41.5, 37.2),
        (10.5, 37.2),
        (8.5, 32.0),
    )
    # Shaded lower/right hull
    p.poly(
        "WOOD_DK",
        (10.0, 32.5),
        (42.0, 32.5),
        (44.5, 24.0),
        (44.5, 32.0),
        (41.5, 37.2),
        (10.5, 37.2),
    )
    # Crisp timber wale line above dark oar-port band
    p.line("THATCH", 1.0, (11.0, 33.4), (41.5, 33.4))
    p.poly(
        "DARK_HAIR",
        (11.0, 34.5),
        (42.5, 34.5),
        (41.5, 37.2),
        (10.5, 37.2),
    )

    # Heavy bronze ram jutting aggressively to the left at waterline
    p.poly(
        "GOLD_HAIR",
        (2.5, 35.2),
        (10.5, 32.5),
        (12.5, 34.0),
        (11.8, 37.5),
        (4.5, 37.5),
    )
    p.poly(
        "GOLD_HAIR_DK",
        (2.5, 35.2),
        (12.2, 35.3),
        (11.8, 37.5),
        (4.5, 37.5),
    )
    # Bronze trim collar & prow eye
    p.box("GOLD_HAIR", 10.4, 30.0, 12.3, 31.8)
    p.box("DARK_HAIR", 10.9, 30.5, 11.7, 31.3)

    # Row of 5 overlapping bronze round shields along gunwale
    for sx in (16.0, 21.0, 26.0, 31.0, 36.0):
        p.oval("GOLD_HAIR_DK", sx - 2.9, 27.2, sx + 2.9, 32.8)
        p.oval("GOLD_HAIR", sx - 2.5, 27.4, sx + 1.8, 31.6)
        p.oval("TEAM0", sx - 1.0, 29.0, sx + 1.0, 31.0)

    # Un-outlined bow ram spray & oar-tip splash ripples
    surf(
        p,
        [
            (2, 9, 39, "SNOW"),
            (16, 20, 42, "SNOW"),
            (23, 27, 42, "ICE"),
            (30, 34, 42, "SNOW"),
            (37, 41, 42, "ICE"),
        ],
    )
    return p


def ironclad(P):
    p = P("ICE", "OCEAN")

    # Thick billowing coal smoke drifting up-right from the funnel
    p.oval("GRAY_HAIR_DK", 36.5, 3.0, 45.5, 11.2)
    p.oval("GRAY_HAIR", 36.0, 3.0, 43.2, 9.0)
    p.oval("GRAY_HAIR_DK", 31.5, 4.2, 40.5, 12.5)
    p.oval("GRAY_HAIR", 31.0, 4.0, 38.2, 10.2)
    p.oval("BUTTON_GRAY", 27.5, 6.8, 36.5, 13.8)
    p.oval("GRAY_HAIR_DK", 27.5, 6.5, 35.0, 12.2)
    p.oval("SNOW", 32.2, 4.8, 36.8, 8.2)
    p.oval("SNOW", 38.0, 3.6, 42.2, 6.5)

    # Tall iron smokestack / funnel with player-colored band
    p.box("FOG_LT", 28.0, 11.5, 35.0, 27.5)
    p.box("FOG", 31.8, 11.5, 35.0, 27.5)
    p.box("STEEL_DK", 27.5, 11.2, 35.5, 13.2)
    p.box("FOG_LT", 32.0, 11.2, 35.5, 13.2)
    p.box("TEAM0", 28.0, 15.0, 35.0, 19.8)
    p.box("TEAM0_DK", 31.8, 15.0, 35.0, 19.8)

    # Stern ensign staff & player-colored naval flag
    p.box("FOG_LT", 38.5, 22.5, 40.0, 32.5)
    streamer(p, 39.5, 22.8, 6.5, 5.2, wave=0.5)

    # Armored engine casemate / deckhouse bridging turret and funnel
    p.poly("STEEL", (23.5, 25.5), (38.0, 25.5), (39.5, 32.5), (23.5, 32.5))
    p.poly("STEEL_DK", (28.5, 25.5), (38.0, 25.5), (39.5, 32.5), (28.5, 32.5))
    p.box("FOG", 29.0, 27.2, 31.0, 29.6)
    p.box("FOG", 34.0, 27.2, 36.0, 29.6)

    # Prominent cylindrical armored gun turret
    p.oval("STEEL", 11.8, 20.8, 25.8, 25.4)
    p.oval("STEEL_DK", 18.8, 21.0, 25.8, 25.4)
    p.line("SNOW", 1.0, (13.2, 21.9), (18.4, 21.3))
    p.box("STEEL", 11.8, 23.0, 25.8, 32.5)
    p.box("STEEL_DK", 18.5, 23.0, 25.8, 32.5)
    p.box("BUTTON_GRAY", 22.8, 23.0, 25.8, 32.5)
    p.line("STEEL_DK", 1.1, (12.0, 23.5), (25.6, 23.5))
    p.box("FOG", 11.6, 24.8, 15.2, 28.8)

    # Heavy dark iron turret cannon barrel jutting left
    p.poly("FOG_LT", (4.0, 25.2), (13.8, 25.0), (13.8, 28.6), (4.0, 28.2))
    p.poly("FOG", (4.0, 26.8), (13.8, 26.8), (13.8, 28.6), (4.0, 28.2))
    p.line("STEEL", 1.0, (4.4, 25.6), (13.2, 25.5))

    # Low, squat, sloped gray iron warship hull with armored prow ram
    p.poly(
        "STEEL",
        (3.8, 36.2),
        (10.5, 31.0),
        (43.5, 31.0),
        (44.5, 36.5),
        (41.5, 40.0),
        (7.5, 40.0),
    )
    p.line("SNOW", 1.0, (5.8, 34.6), (10.6, 31.4))
    p.poly(
        "STEEL_DK",
        (5.5, 34.5),
        (44.0, 34.5),
        (44.5, 36.5),
        (41.5, 40.0),
        (7.5, 40.0),
    )
    p.poly(
        "BUTTON_GRAY",
        (6.8, 37.4),
        (43.2, 37.4),
        (41.5, 40.0),
        (7.5, 40.0),
    )
    # Horizontal armor plate seam & crisp portholes
    p.line("FOG_LT", 1.0, (7.0, 34.5), (43.5, 34.5))
    for px in (15.0, 22.0, 29.0, 36.0):
        p.box("FOG", px, 35.4, px + 2.0, 37.2)

    # Un-outlined bow surge & stern churn foam
    surf(
        p,
        [
            (3, 8, 40, "SNOW"),
            (10, 17, 41, "SNOW"),
            (21, 28, 41, "ICE"),
            (32, 39, 41, "SNOW"),
            (41, 45, 40, "SNOW"),
        ],
    )
    return p


def cannon(P):
    p = P("OCEAN_LT", "GRASS_DK")

    # 1. Far wheel (behind carriage, shifted left & higher in 3/4 view)
    spoked_wheel(
        p,
        12.8,
        32.0,
        7.4,
        10.0,
        tire_col="FOG_LT",
        rim_lit="WOOD_DK",
        rim_dark="DARK_HAIR_DK",
        spoke_lit="WOOD",
        spoke_dark="WOOD_DK",
        hub_col="WOOD_DK",
    )

    # 2. Heavy wooden axle tree bridging far and near wheels
    p.line("DARK_HAIR_DK", 4.2, (12.8, 32.0), (22.6, 35.0))
    p.line("WOOD_DK", 2.4, (12.8, 31.4), (22.6, 34.4))

    # 3. Far carriage cheek visible slightly behind barrel & breech
    p.poly(
        "TEAM0_DK",
        (13.5, 19.2),
        (21.5, 19.8),
        (28.5, 24.0),
        (35.5, 29.0),
        (45.2, 40.2),
        (42.5, 43.0),
        (25.5, 32.0),
        (13.5, 27.5),
    )

    # 4. Bold ca. 1700 cast-iron field gun barrel filling the upper-left frame
    # Breech cascabel knob
    p.oval("STEEL_DK", 33.2, 22.2, 38.4, 27.6)
    p.oval("STEEL", 33.5, 22.5, 36.8, 25.6)
    p.oval("SNOW", 34.0, 23.0, 35.4, 24.2)

    # Main tapered barrel body
    p.poly(
        "STEEL_DK",
        (8.2, 9.6),
        (12.2, 12.0),
        (22.8, 15.2),
        (34.4, 19.0),
        (31.6, 28.6),
        (20.4, 24.0),
        (10.2, 19.2),
        (5.8, 19.2),
    )
    # Upper-left sunlit top half of barrel
    p.poly(
        "STEEL",
        (8.2, 9.6),
        (12.2, 12.0),
        (22.8, 15.2),
        (34.4, 19.0),
        (33.0, 23.8),
        (21.6, 19.6),
        (11.2, 15.6),
        (7.0, 14.4),
    )
    # Crisp specular gleam along top of barrel
    p.line("SNOW", 1.2, (11.5, 13.0), (22.2, 16.4), (32.8, 20.0))
    # Shaded underside of barrel
    p.poly(
        "FOG_LT",
        (6.2, 17.6),
        (10.6, 17.8),
        (21.0, 22.0),
        (32.4, 26.2),
        (31.6, 28.6),
        (20.4, 24.0),
        (10.2, 19.2),
        (5.8, 19.2),
    )

    # Decorative 1700s reinforcing rings & astragals around the barrel
    for (x0, y0, x1, y1) in (
        (11.8, 11.6, 9.8, 19.4),
        (23.2, 15.0, 20.6, 24.2),
        (33.8, 18.8, 31.0, 28.4),
    ):
        p.line("FOG_LT", 1.25, (x0, y0), (x1, y1))
        p.line(
            "STEEL",
            1.1,
            (x0 - 0.8, y0 - 0.2),
            ((x0 + x1) * 0.5 - 0.7, (y0 + y1) * 0.5 - 0.2),
        )

    # Large flared muzzle face & unmistakable pitch-black dark bore
    p.oval("STEEL", 2.4, 9.0, 10.6, 19.6)
    p.oval("STEEL_DK", 4.6, 9.8, 10.6, 19.6)
    p.oval("SNOW", 3.4, 9.8, 5.8, 12.2)
    p.oval("INK", 3.8, 11.2, 8.8, 17.6)

    # 5. Wooden elevation quoin (wedge) tucked beneath the breech
    p.poly("THATCH", (25.5, 25.4), (32.5, 27.6), (31.6, 30.2), (25.0, 28.6))
    p.poly("WOOD", (26.5, 27.2), (32.5, 27.6), (31.6, 30.2), (25.6, 28.8))

    # 6. Near stepped wooden carriage cheek & trail reaching the grass behind
    p.poly(
        "TEAM0",
        (14.2, 20.6),
        (22.5, 21.2),
        (23.8, 24.8),
        (29.0, 26.0),
        (30.2, 29.2),
        (35.5, 31.0),
        (46.0, 41.2),
        (45.8, 44.5),
        (39.8, 44.5),
        (31.0, 36.2),
        (14.2, 29.5),
    )
    # Shaded lower side of near cheek & trail
    p.poly(
        "TEAM0_DK",
        (14.2, 26.2),
        (29.0, 31.2),
        (34.5, 33.4),
        (45.8, 42.8),
        (45.8, 44.5),
        (39.8, 44.5),
        (31.0, 36.2),
        (14.2, 29.5),
    )
    # Iron trail-foot shoe resting squarely on the grass & transom bolts
    p.poly("FOG_LT", (41.5, 40.6), (46.0, 41.2), (45.8, 44.5), (39.8, 44.5), (40.2, 42.2))
    p.line("STEEL_DK", 1.2, (41.6, 41.2), (45.6, 41.6))
    p.box("FOG_LT", 26.0, 28.0, 28.0, 30.0)
    p.box("FOG_LT", 33.2, 33.2, 35.2, 35.2)

    # 7. Trunnion resting on the carriage cheek with dark iron capsquare strap
    p.box("FOG_LT", 17.5, 19.2, 22.0, 25.0)
    p.oval("STEEL_DK", 17.9, 19.7, 21.8, 23.6)
    p.oval("STEEL", 18.0, 19.7, 20.6, 22.3)

    # 8. Near artillery wheel (large, bold, firmly grounded in front of carriage)
    spoked_wheel(
        p,
        22.6,
        35.0,
        8.6,
        10.4,
        tire_col="FOG_LT",
        rim_lit="WOOD",
        rim_dark="WOOD_DK",
        spoke_lit="THATCH",
        spoke_dark="WOOD",
        hub_col="WOOD",
    )
    p.oval("STEEL", 21.8, 34.1, 23.4, 35.8)

    return p
