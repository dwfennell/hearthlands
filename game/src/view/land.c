#include "land.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "names.h"
#include "../rules/combat.h"
#include "../rules/map.h"
#include "../rules/players.h"
#include "../rules/rules.h"
#include "../rules/units.h"

bool land_for_houses(const Game *g, Point at)
{
    for (int i = 0; i < g->city_count; i++) if (city_middle(&g->cities[i], at.x, at.y)) return true;
    return false;
}

bool land_needs_work(const Game *g, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    return t->worked && !t->density && !(t->improved || t->fort) && t->city != NO_CITY && g->cities[t->city].owner == g->now && !land_for_houses(g, at);
}

LandMark land_mark(const Game *g, LandView v, int x, int y)
{
    const Tile *t = &g->tiles[y][x];
    if (v.mode == LAND_CITY) return t->worked && !t->density && t->city == v.city ? MARK_WORKED : MARK_NONE;
    if (v.mode == LAND_WORK) return land_needs_work(g, (Point){x, y}) ? MARK_TO_DO : MARK_NONE;
    if (v.mode != LAND_SETTLE) return MARK_NONE;
    int away = abs(x - v.around.x) > abs(y - v.around.y) ? abs(x - v.around.x) : abs(y - v.around.y);
    if (!away || !(t->seen >> g->now & 1) || t->density) return MARK_NONE;      // houses go where they stand
    return away <= FIELD_RANGE ? MARK_GIVES : MARK_GIVES_FAR;
}

Yield land_dots(const Game *g, LandView v, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    return v.mode == LAND_WORK ? improve_yield(g, g->now, t, false) : tile_yield(g, g->now, t);
}

int land_user(const Game *g, Point at)
{
    const Tile *t = &g->tiles[at.y][at.x];
    return (t->seen >> g->now & 1) && t->worked && !t->density && t->city != NO_CITY ? t->city : -1;
}

bool land_card(const Game *g, Point at, TileCard *out)
{
    const Tile *t = &g->tiles[at.y][at.x];
    memset(out, 0, sizeof *out);
    if (!(t->seen >> g->now & 1)) return false;
    int good = good_seen(g, g->now, t);
    snprintf(out->name, sizeof out->name, "%s%s%s%s", terrain_name(t), t->river ? ", river" : "", good ? ", " : "", good_name(good));
    const char *built = t->density ? "" : t->castle ? "castle" : t->fort ? "fort" : t->camp ? "raider camp" : t->hut ? "village" : t->improved ? built_name(t) : "";
    snprintf(out->built, sizeof out->built, "%s%s%s", built, built[0] && t->road ? ", " : "", t->rail ? "railroad" : t->road ? "road" : "");
    out->built[0] = toupper((unsigned char)out->built[0]);
    if (t->density) snprintf(out->built, sizeof out->built, "%s, size %d", city_name(g, t->city), g->cities[t->city].population);
    if (t->density && g->cities[t->city].owner != g->now) snprintf(out->user, sizeof out->user, "City of the %s", player_name(g, g->cities[t->city].owner));
    else if (t->density && g->cities[t->city].center.x == at.x && g->cities[t->city].center.y == at.y) {
        int guard = unit_soldier_at(g, at);
        snprintf(out->user, sizeof out->user, "%s%s", guard < 0 ? "No soldiers here" : "Held by ", guard < 0 ? "" : unit_info(g, g->now, g->units[guard].type)->name);
    }
    else if (land_user(g, at) >= 0) snprintf(out->user, sizeof out->user, "Worked by %s", city_name(g, t->city));
    else {
        int city = city_reaching(g, at.x, at.y);
        if (city != NO_CITY && g->cities[city].owner == g->now) snprintf(out->user, sizeof out->user, "In reach of %s", city_name(g, city));
    }
    if (!t->density && (map_buildable(g, at.x, at.y) || t->terrain == T_COAST)) out->gives = tile_yield(g, g->now, t);
    if (!t->sea) out->cover = combat_cover(t) + (t->density ? HOUSES_PERCENT : 0);
    return true;
}
