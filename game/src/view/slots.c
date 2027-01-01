#include "slots.h"

#include <stddef.h>
#include <string.h>
#include "pack.h"
#include "../rules/city.h"
#include "../rules/map.h"
#include "../rules/players.h"
#include "save_format.h"

#define SLOT_MAGIC 0x48534C54
#define PARTS 7
#define FIRST_PARTS 5               // those that every save has; the rest came later, and may be missing
#define ROOM (SLOT_BLOCK - sizeof(SlotHeader))

_Static_assert(SLOT_AREAS * SLOT_BLOCK <= SAVE_SPACE, "the slots do not fit in the save memory");
_Static_assert(sizeof(SlotHeader) == 32 && sizeof(SlotHeader) % 16 == 0, "copies must start on even addresses");
_Static_assert(sizeof(Player_State) == 64, "games saved on cartridges could not be opened any more");
_Static_assert(sizeof(Player_State) <= PACK_RECORD && sizeof(City) <= PACK_RECORD && sizeof(Tile) <= PACK_RECORD
               && sizeof(Unit) <= PACK_RECORD && offsetof(Game, players) <= PACK_RECORD && sizeof ((Game *)0)->moments[0] <= PACK_RECORD, "a record is too big to pack");

// Each slot once had two copies in blocks of its own, too small for large worlds.
#define OLD_VERSION 1
#define OLD_BLOCK 5456
#define OLD_COPIES 2
static const uint8_t OLD_PLACE[SLOTS][OLD_COPIES] = {{5, 0}, {1, 3}, {2, 4}};
// The last area is past the end of a save from before there were slots, so that one can move there.
_Static_assert((SLOT_AREAS - 1) * SLOT_BLOCK >= sizeof(SaveHeader) + OLD_SAVE_BYTES_3, "moving an old save would overwrite it");

static uint8_t packed[ROOM] __attribute__((aligned(16)));

static uint32_t copy_at(int copy) { return copy * SLOT_BLOCK; }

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
    parts[5] = (PackPart){g->moments, sizeof g->moments[0], HISTORY_MOMENTS, 0};
    parts[6] = (PackPart){g->notes, sizeof(Note), HISTORY_NOTES, 0};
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

static bool load(const Slots *s, uint32_t at, uint32_t version, SlotHeader *h)       // the game into `packed`
{
    s->memory.read(h, at, sizeof *h);
    if (h->magic != SLOT_MAGIC || h->version != version || h->bytes > ROOM) return false;
    if (version == OLD_VERSION && h->bytes > OLD_BLOCK - sizeof *h) return false;
    s->memory.read(packed, at + sizeof *h, (h->bytes + 1) & ~1u);
    return h->sum == copy_sum(*h);
}

static bool load_copy(Slots *s, int copy)
{
    SlotHeader h;
    if (!load(s, copy_at(copy), SLOT_VERSION, &h) || h.slot >= SLOTS || h.later > PARTS - FIRST_PARTS) return false;
    s->copies[copy] = h;
    return true;
}

// Where the last save of a slot is, or the one `before` it, or -1.
static int pick_copy(const Slots *s, int slot, uint32_t before)
{
    int best = -1;
    for (int i = 0; i < SLOT_AREAS; i++) {
        const SlotHeader *h = &s->copies[i];
        if (h->order && h->slot == slot && h->order < before && (best < 0 || h->order > s->copies[best].order)) best = i;
    }
    return best;
}
#define NEWEST 0xFFFFFFFFu

// An area that no slot needs: an empty one, or the oldest.
static int spare_copy(const Slots *s)
{
    int best = -1;
    for (int i = SLOT_AREAS - 1; i >= 0; i--) {
        const SlotHeader *h = &s->copies[i];
        if (h->order && pick_copy(s, h->slot, NEWEST) == i) continue;
        if (best < 0 || h->order < s->copies[best].order) best = i;
    }
    return best;
}

// Sends what is in `packed`. The header goes last: until then the sum does not match, and the save before it counts.
static bool store(Slots *s, int copy, SlotHeader h)
{
    h.version = SLOT_VERSION;
    h.sum = copy_sum(h);
    s->memory.write(packed, copy_at(copy) + sizeof h, (h.bytes + 1) & ~1u);
    s->memory.write(&h, copy_at(copy), sizeof h);
    // Read it back. If it is not there, the next save must try here again and leave the good one alone.
    s->copies[copy] = (SlotHeader){0};
    return load_copy(s, copy) && !memcmp(&s->copies[copy], &h, sizeof h);
}

// Where the last save of a slot lies in the old blocks, if it has not moved yet, or -1. Its game is in `packed` then.
static int old_block(const Slots *s, int slot, SlotHeader *h)
{
    SlotHeader found[OLD_COPIES];
    int best = -1, now = pick_copy(s, slot, NEWEST);
    for (int i = 0; i < OLD_COPIES; i++)
        if (load(s, OLD_PLACE[slot][i] * OLD_BLOCK, OLD_VERSION, &found[i]) && (best < 0 || found[i].order > found[best].order)) best = i;
    if (best < 0 || (now >= 0 && s->copies[now].order >= found[best].order)) return -1;
    return load(s, OLD_PLACE[slot][best] * OLD_BLOCK, OLD_VERSION, h) ? OLD_PLACE[slot][best] : -1;
}

// Each game goes to an area that touches no other game's last save, nor its own, so the power may go at any time.
// There always is one: a game from an old block fills no more than the first OLD_BLOCK bytes of an area, and
// those touch blocks 0, 1 and 2, 3, or 4 and 5, which the last saves of three slots never all take.
static void move_old_games(Slots *s)
{
    SlotHeader h;
    for (int slot = 0; slot < SLOTS; slot++) {
        int to = -1, blocks[SLOTS];
        for (int i = 0; i < SLOTS; i++) blocks[i] = old_block(s, i, &h);
        if (blocks[slot] < 0) continue;
        for (int a = 0; a < SLOT_AREAS && to < 0; a++) {
            bool free = !s->copies[a].order;
            for (int i = 0; i < SLOTS; i++)
                if (blocks[i] >= 0 && copy_at(a) < (blocks[i] + 1u) * OLD_BLOCK && blocks[i] * OLD_BLOCK < copy_at(a) + OLD_BLOCK) free = false;
            if (free) to = a;
        }
        if (to < 0 || old_block(s, slot, &h) < 0) return;
        h.slot = slot, h.later = 0;
        if (!store(s, to, h)) return;
    }
    // What is left of them must not come back once a game is deleted.
    for (int slot = 0; slot < SLOTS; slot++)
        for (int i = 0; i < OLD_COPIES; i++)
            if (load(s, OLD_PLACE[slot][i] * OLD_BLOCK, OLD_VERSION, &h)) s->memory.write(&(SlotHeader){0}, OLD_PLACE[slot][i] * OLD_BLOCK, sizeof h);
}

void slots_open(Slots *s, SaveMemory memory, Game *scratch)
{
    *s = (Slots){.memory = memory};
    for (int i = 0; i < SLOT_AREAS; i++) load_copy(s, i);
    move_old_games(s);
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
    game_parts((Game *)g, map_across(g), g->city_count, g->unit_count, parts);     // packing leaves the game as it is
    size_t bytes = pack(parts, PARTS, packed, sizeof packed);
    if (!bytes) return false;
    SlotHeader h = {.magic = SLOT_MAGIC, .order = 1, .bytes = bytes, .later = PARTS - FIRST_PARTS, .slot = slot};
    h.info = (SlotInfo){.turn = g->turn, .used = true, .ended = g->win_kind != WIN_NONE, .world = g->world,
                        .difficulty = g->difficulty, .rivals = g->player_count - 1, .people = g->players[0].people, .size = g->size};
    for (int i = 0; i < SLOT_AREAS; i++) if (s->copies[i].order >= h.order) h.order = s->copies[i].order + 1;
    return store(s, spare_copy(s), h);
}

bool slots_read(Slots *s, int slot, Game *g)
{
    int copy;
    for (uint32_t before = NEWEST; (copy = pick_copy(s, slot, before)) >= 0; before = s->copies[copy].order) {
        PackPart parts[PARTS];
        memset(g, 0, sizeof *g);
        if (!load_copy(s, copy)) continue;
        int across = s->copies[copy].info.size ? s->copies[copy].info.size : MAP_SIZE;
        if (across > MAP_MAX) continue;
        game_parts(g, across, MAX_CITIES, MAX_UNITS, parts);
        if (!unpack(parts, FIRST_PARTS + s->copies[copy].later, packed, s->copies[copy].bytes)) continue;
        map_use(g);
        add_goods(g);
        move_exhibition(g);
        return true;
    }
    memset(g, 0, sizeof *g);
    return false;
}

// Older ones go first, so if the power is cut an earlier turn cannot come back.
bool slots_delete(Slots *s, int slot)
{
    for (int left = SLOT_AREAS; left > 0; left--) {
        int copy = -1;
        for (int i = 0; i < SLOT_AREAS; i++)
            if (s->copies[i].order && s->copies[i].slot == slot && (copy < 0 || s->copies[i].order < s->copies[copy].order)) copy = i;
        if (copy < 0) break;
        SlotHeader none = {0};
        s->memory.write(&none, copy_at(copy), sizeof none);
        s->copies[copy] = none;
        if (load_copy(s, copy)) return false;
    }
    return true;
}

SlotInfo slots_info(const Slots *s, int slot)
{
    int copy = pick_copy(s, slot, NEWEST);
    return copy < 0 ? (SlotInfo){0} : s->copies[copy].info;
}

int slots_newest(const Slots *s)
{
    int best = -1;
    for (int i = 0; i < SLOT_AREAS; i++) if (s->copies[i].order && (best < 0 || s->copies[i].order > s->copies[best].order)) best = i;
    return best < 0 ? -1 : s->copies[best].slot;
}
