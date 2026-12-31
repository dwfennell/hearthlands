// Every color in the game, as 0xRRGGBB. art/make_sprites.py reads this file, so
// keep one "#define PAL_NAME 0xRRGGBB" per line. A sprite can use 15 of them.
#ifndef PALETTE_H
#define PALETTE_H

#define PAL_GRASS      0x7D9B4E
#define PAL_GRASS_DK   0x6B8843
#define PAL_GRASS_LT   0x90AC5C
#define PAL_PLAINS     0xB5A45C
#define PAL_PLAINS_DK  0xA08F4C
#define PAL_OCEAN      0x3C6178
#define PAL_OCEAN_LT   0x4D768C
#define PAL_SAND       0xD3BD8A
#define PAL_SAND_DK    0xBDA673
#define PAL_FOREST     0x3F6238
#define PAL_FOREST_DK  0x2F4C2D
#define PAL_FOREST_LT  0x4D7044
#define PAL_HILL       0x8F8A56
#define PAL_HILL_DK    0x736D45
#define PAL_ROCK       0x8A8378
#define PAL_ROCK_DK    0x665F58
#define PAL_SNOW       0xE6E2D6
#define PAL_RIVER      0x4F87A0
#define PAL_RIVER_LT   0x74A8BA
#define PAL_FIELD      0xC9B04F
#define PAL_FIELD_DK   0x8E9A45
#define PAL_WOOD       0x8A6340
#define PAL_WOOD_DK    0x664729
#define PAL_THATCH     0xC2A05C
#define PAL_THATCH_DK  0x9A7C42
#define PAL_WALL       0xE6D8B8
#define PAL_WALL_DK    0xB9A684
#define PAL_STONE      0xB0A794
#define PAL_STONE_DK   0x837A6C
#define PAL_FOG        0x2A2E38
#define PAL_FOG_LT     0x343944
#define PAL_ROAD       0xEAD9AE
#define PAL_ROAD_DK    0x5E4830
// Each player's color, lit and in shade: bright for soldiers and flags...
#define PAL_TEAM0      0xDC4630
#define PAL_TEAM0_DK   0x96301F
#define PAL_TEAM1      0x3E7CE4
#define PAL_TEAM1_DK   0x2B529C
#define PAL_TEAM2      0xB05CD8
#define PAL_TEAM2_DK   0x743C90
#define PAL_TEAM3      0x1FBCA2
#define PAL_TEAM3_DK   0x167A6A
// ...and weathered for roofs, so that soldiers stand out in a town.
#define PAL_ROOF0      0xB0704E
#define PAL_ROOF0_DK   0x80503A
#define PAL_ROOF1      0x6680A8
#define PAL_ROOF1_DK   0x485C7E
#define PAL_ROOF2      0x8E709E
#define PAL_ROOF2_DK   0x655072
#define PAL_ROOF3      0x5C968A
#define PAL_ROOF3_DK   0x406C63
// Raiders.
#define PAL_TEAM4      0x4C4650
#define PAL_TEAM4_DK   0x2C2830
#define PAL_SKIN       0xE0AE82
#define PAL_SKIN_DK    0xB07E58
#define PAL_BRICK      0xA05444
#define PAL_BRICK_DK   0x70382E
#define PAL_STEEL      0xC4CBD2
#define PAL_STEEL_DK   0x7C8791
#define PAL_HORSE      0x9C6B45
#define PAL_HORSE_DK   0x6B4530
#define PAL_SHADOW     0x4A5636
#define PAL_INK        0x211D1A
#define PAL_CURSOR     0xFFF3B0
#define PAL_MARK       0xFFC83C
#define PAL_FOOD       0xA9CF86
#define PAL_PRODUCTION 0xDDA272
#define PAL_TRADE      0xE6D28C
#define PAL_BANNER     0xD8412F
#define PAL_SOFT       0xE8D9B0   // the second part of a line in a list
#define PAL_FAINT      0xA29C90
#define PAL_LOCKED     0xCEC7BA   // an idea that is still out of reach
// The line of a list that is chosen, and its edge.
#define PAL_CHOSEN     0x5A3A1A
#define PAL_CHOSEN_LT  0xB07A2C
// The buttons of the controller.
#define PAL_BUTTON_A   0x2F5FD0
#define PAL_BUTTON_B   0x26833C
#define PAL_BUTTON_C   0xF2C230
#define PAL_BUTTON_START 0xC22E22
#define PAL_BUTTON_GRAY 0x6C6A72

#endif
