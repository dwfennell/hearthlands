#include "settings.h"

#include "save_format.h"

#define SETTINGS_AT (SLOT_AREAS * SLOT_BLOCK)
#define SETTINGS_MAGIC 0x504F5354
#define NO_SOUNDS 1
#define NO_HINTS 2

// Whatever was added later is zero in what older games have kept, and has to mean the usual.
typedef struct { uint32_t magic; uint8_t no_music, off; uint16_t check, told[MAX_PLAYERS]; } Kept;
_Static_assert(SETTINGS_AT + sizeof(Kept) <= SAVE_SPACE && sizeof(Kept) == 16, "no room for the settings after the saved games");

Settings settings;

static uint16_t check_of(const Kept *k)
{
    uint16_t sum = k->no_music << 8 | k->off;
    for (int p = 0; p < MAX_PLAYERS; p++) sum ^= k->told[p] << p | k->told[p] >> (16 - p);
    return ~sum;
}

void settings_load(SaveMemory memory)
{
    static Kept kept __attribute__((aligned(16)));
    memory.read(&kept, SETTINGS_AT, sizeof kept);
    settings = (Settings){.hints = true};
    if (kept.magic != SETTINGS_MAGIC || kept.check != check_of(&kept)) return;
    settings = (Settings){.no_music = kept.no_music, .no_sounds = kept.off & NO_SOUNDS, .hints = !(kept.off & NO_HINTS)};
    for (int p = 0; p < MAX_PLAYERS; p++) settings.told[p] = kept.told[p];
}

void settings_keep(SaveMemory memory)
{
    static Kept kept __attribute__((aligned(16)));
    kept = (Kept){.magic = SETTINGS_MAGIC, .no_music = settings.no_music, .off = (settings.no_sounds ? NO_SOUNDS : 0) | (settings.hints ? 0 : NO_HINTS)};
    for (int p = 0; p < MAX_PLAYERS; p++) kept.told[p] = settings.told[p];
    kept.check = check_of(&kept);
    memory.write(&kept, SETTINGS_AT, sizeof kept);
}
