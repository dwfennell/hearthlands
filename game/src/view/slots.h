// Three saved games in the cartridge's 32 KB of save memory. No N64 calls here.
//
// There is one area more than there are slots. A save goes to one that holds no
// slot's last save, so if the power switch cuts it short, that is still there.
#ifndef SLOTS_H
#define SLOTS_H

#include "../rules/types.h"

#define SLOTS 3
#define SLOT_AREAS (SLOTS + 1)
#define SLOT_BLOCK 8184             // bytes for one area
#define SLOT_VERSION 2              // see pack.h for when this must change

typedef struct {
    void (*read)(void *to, uint32_t at, uint32_t bytes);
    void (*write)(const void *from, uint32_t at, uint32_t bytes);
} SaveMemory;

// What the title says about a saved game. people: as in Player_State; size: as in Game.
typedef struct { uint16_t turn; uint8_t used, ended, world, difficulty, rivals, people, size; } SlotInfo;

typedef struct {
    uint32_t magic, version, order, bytes, sum;     // order: higher is newer, over all slots
    SlotInfo info;
    uint8_t later, slot;                            // later: parts that games did not have at first. Together one number once, so this was 0
} SlotHeader;

typedef struct {
    SaveMemory memory;
    SlotHeader copies[SLOT_AREAS];                  // all zero where there is no good save
} Slots;

void slots_open(Slots *s, SaveMemory memory, Game *scratch);    // moves games that were saved another way
bool slots_write(Slots *s, int slot, const Game *g);            // false: it did not fit or did not arrive, and the last save is still there
bool slots_read(Slots *s, int slot, Game *g);                   // false, with g cleared, if there is no good save
bool slots_delete(Slots *s, int slot);                          // false: it could not be wiped, and may still be there
SlotInfo slots_info(const Slots *s, int slot);
int slots_newest(const Slots *s);                               // -1 if all are empty

#endif
