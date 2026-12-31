#include "slots.h"

#include <stddef.h>
#include <string.h>
#include "pack.h"
#include "../rules/city.h"
#include "../rules/map.h"
#include "../rules/players.h"
#include "save_format.h"

#define SLOT_MAGIC 0x48534C54
#define PARTS 5
#define ROOM (SLOT_BLOCK - sizeof(SlotHeader))
#define COUNT(list) (int)(sizeof (list) / sizeof *(list))

_Static_assert(SLOTS * SLOT_COPIES * SLOT_BLOCK <= SAVE_SPACE, "the slots do not fit in the save memory");
_Static_assert(sizeof(SlotHeader) == 32 && sizeof(SlotHeader) % 16 == 0, "copies must start on even addresses");
_Static_assert(sizeof(Player_State) == 64, "games saved on cartridges could not be opened any more");
_Static_assert(sizeof(Player_State) <= PACK_RECORD && sizeof(City) <= PACK_RECORD && sizeof(Tile) <= PACK_RECORD
               && sizeof(Unit) <= PACK_RECORD && offsetof(Game, players) <= PACK_RECORD, "a record is too big to pack");

// Where each copy goes. The first slot starts past the end of an old save, so
// that one can be moved here without ever being the only half-written copy.
static const uint8_t PLACE[SLOTS * SLOT_COPIES] = {5, 0, 1, 3, 2, 4};
_Static_assert(5 * SLOT_BLOCK >= sizeof(SaveHeader) + OLD_SAVE_BYTES_3, "moving an old save would overwrite it");

static uint8_t packed[ROOM] __attribute__((aligned(16)));

static uint32_t copy_at(int copy) { return PLACE[copy] * SLOT_BLOCK; }

static uint32_t add_up(uint32_t sum, const void *data, size_t bytes)
{
    for (size_t i = 0; i < bytes; i++) sum = (sum ^ ((const uint8_t *)data)[i]) * 16777619u;
    return sum;
}

static uint32_t copy_sum(SlotHeader h)
{
    h.sum = 0;
    return add_up(add_up(2166136261u, &h, sizeof h), packed, h.bytes);
}

// Everything worth keeping. Cities and units past the last one are left out.
static void game_parts(Game *g, int across, int cities, int units, PackPart parts[PARTS])
{
    parts[0] = (PackPart){g, offsetof(Game, players), 1, 0};
    parts[1] = (PackPart){g->players, sizeof(Player_State), SEATS, 0};
    parts[2] = (PackPart){g->tiles, sizeof(Tile), across * across, across, MAP_MAX - across};
    parts[3] = (PackPart){g->cities, sizeof(City), cities, 0};
    parts[4] = (PackPart){g->units, sizeof(Unit), units, 0};
}

// Games saved before there was wheat, horses and iron, or before coal and oil, have none, so they get some.
static void add_goods(Game *g)
{
    bool good = false, late = false;
    for (int y = 0; y < map_size; y++) for (int x = 0; x < map_size; x++) good |= g->tiles[y][x].good != 0, late |= g->tiles[y][x].late != 0;
    if (!good) map_place_goods(g);
    if (!late) map_place_late(g);
}

// The Great Exhibition once won the game, and had the number that the launch site has now.
static void move_exhibition(Game *g)
{
    for (int i = 0; i < g->city_count; i++) {
        City *c = &g->cities[i];
        if (tech_known(g, c->owner, K_ROCKETRY)) continue;
        city_lose(c, B_LAUNCH);
        if (c->item == ITEM_BUILDING(B_LAUNCH)) c->item = ITEM_WONDER(W_EXHIBITION);
    }
}

static bool load_copy(Slots *s, int copy)       // into `packed`
{
    SlotHeader h;
    s->memory.read(&h, copy_at(copy), sizeof h);
    if (h.magic != SLOT_MAGIC || h.version != SLOT_VERSION || h.bytes > ROOM) return false;
    s->memory.read(packed, copy_at(copy) + sizeof h, (h.bytes + 1) & ~1u);
    if (h.sum != copy_sum(h)) return false;
    s->copies[copy] = h;
    return true;
}

// Which copy of a slot is newer, or which is older. With none, it is the first.
static int pick_copy(const Slots *s, int slot, bool newer)
{
    const SlotHeader *h = &s->copies[slot * SLOT_COPIES];
    return slot * SLOT_COPIES + (newer ? h[1].order > h[0].order : h[1].order < h[0].order);
}

void slots_open(Slots *s, SaveMemory memory, Game *scratch)
{
    *s = (Slots){.memory = memory};
    for (int i = 0; i < COUNT(s->copies); i++) load_copy(s, i);
    if (slots_info(s, 0).used) return;
    SaveHeader old;
    memory.read(&old, 0, sizeof old);
    if (old.magic != SAVE_MAGIC) return;
    memset(scratch, 0, sizeof *scratch);
    memory.read(scratch, sizeof old, OLD_SAVE_BYTES_3);
    if (!save_open(&old, scratch) || !slots_write(s, 0, scratch)) return;
    memset(&old, 0, sizeof old);
    memory.write(&old, 0, sizeof old);
}

bool slots_write(Slots *s, int slot, const Game *g)
{
    PackPart parts[PARTS];
    int copy = pick_copy(s, slot, false);
    game_parts((Game *)g, map_across(g), g->city_count, g->unit_count, parts);     // packing leaves the game as it is
    size_t bytes = pack(parts, PARTS, packed, sizeof packed);
    if (!bytes) return false;
    SlotHeader h = {.magic = SLOT_MAGIC, .version = SLOT_VERSION, .order = 1, .bytes = bytes};
    h.info = (SlotInfo){.turn = g->turn, .used = true, .ended = g->win_kind != WIN_NONE, .world = g->world,
                        .difficulty = g->difficulty, .rivals = g->player_count - 1, .people = g->players[0].people, .size = g->size};
    for (int i = 0; i < COUNT(s->copies); i++) if (s->copies[i].order >= h.order) h.order = s->copies[i].order + 1;
    h.sum = copy_sum(h);
    // The header goes last: until then the sum does not match, and the other copy counts.
    s->memory.write(packed, copy_at(copy) + sizeof h, (bytes + 1) & ~1u);
    s->memory.write(&h, copy_at(copy), sizeof h);
    // Read it back. If it is not there, the next save must try here again and leave the good copy alone.
    SlotHeader wrote = h;
    s->copies[copy] = (SlotHeader){0};
    return load_copy(s, copy) && !memcmp(&s->copies[copy], &wrote, sizeof wrote);
}

bool slots_read(Slots *s, int slot, Game *g)
{
    for (int i = 0; i < SLOT_COPIES; i++) {
        PackPart parts[PARTS];
        int copy = pick_copy(s, slot, i == 0);
        memset(g, 0, sizeof *g);
        if (!s->copies[copy].order || !load_copy(s, copy)) continue;
        int across = s->copies[copy].info.size ? s->copies[copy].info.size : MAP_SIZE;
        if (across > MAP_MAX) continue;
        game_parts(g, across, MAX_CITIES, MAX_UNITS, parts);
        if ( !unpack(parts, PARTS, packed, s->copies[copy].bytes)) continue;
        map_use(g);
        add_goods(g);
        move_exhibition(g);
        return true;
    }
    memset(g, 0, sizeof *g);
    return false;
}

// The older copy goes first, so if the power is cut an earlier turn cannot come back.
bool slots_delete(Slots *s, int slot)
{
    int first = pick_copy(s, slot, false), both = slot * SLOT_COPIES * 2 + 1;
    for (int i = 0; i < SLOT_COPIES; i++) {
        int copy = i ? both - first : first;
        SlotHeader none = {0};
        s->memory.write(&none, copy_at(copy), sizeof none);
        s->copies[copy] = none;
        if (load_copy(s, copy)) return false;
    }
    return true;
}

SlotInfo slots_info(const Slots *s, int slot) { return s->copies[pick_copy(s, slot, true)].info; }

int slots_newest(const Slots *s)
{
    int best = -1;
    for (int i = 0; i < SLOTS; i++)
        if (slots_info(s, i).used && (best < 0 || s->copies[pick_copy(s, i, true)].order > s->copies[pick_copy(s, best, true)].order)) best = i;
    return best;
}
