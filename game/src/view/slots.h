// Three saved games in the cartridge's 32 KB of save memory. No N64 calls here.
//
// Each slot has two copies and a save replaces the older one, so a save cut
// short by the power switch leaves the one before it.
#ifndef SLOTS_H
#define SLOTS_H

#include "../rules/types.h"

#define SLOTS 3
#define SLOT_COPIES 2
#define SLOT_BLOCK 5456             // bytes for one copy
#define SLOT_VERSION 1              // see pack.h for when this must change

typedef struct {
    void (*read)(void *to, uint32_t at, uint32_t bytes);
    void (*write)(const void *from, uint32_t at, uint32_t bytes);
} SaveMemory;

// What the title says about a saved game. people: as in Player_State; size: as in Game.
typedef struct { uint16_t turn; uint8_t used, ended, world, difficulty, rivals, people, size; } SlotInfo;

typedef struct {
    uint32_t magic, version, order, bytes, sum;     // order: higher is newer, over all slots
    SlotInfo info;
    uint16_t unused;
} SlotHeader;

typedef struct {
    SaveMemory memory;
    SlotHeader copies[SLOTS * SLOT_COPIES];         // all zero where there is no good save
} Slots;

void slots_open(Slots *s, SaveMemory memory, Game *scratch);    // moves a game from before there were slots to the first
bool slots_write(Slots *s, int slot, const Game *g);            // false: it did not fit or did not arrive, and the last save is still there
bool slots_read(Slots *s, int slot, Game *g);                   // false, with g cleared, if there is no good save
bool slots_delete(Slots *s, int slot);                          // false: it could not be wiped, and may still be there
SlotInfo slots_info(const Slots *s, int slot);
int slots_newest(const Slots *s);                               // -1 if all are empty

#endif
