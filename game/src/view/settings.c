#include "settings.h"

#include "save_format.h"

#define SETTINGS_AT (SLOTS * SLOT_COPIES * SLOT_BLOCK)
#define SETTINGS_MAGIC 0x504F5354

typedef struct { uint32_t magic; Settings settings; uint16_t check; uint32_t unused[2]; } Kept;
_Static_assert(SETTINGS_AT + sizeof(Kept) <= SAVE_SPACE && sizeof(Kept) == 16, "no room for the settings after the saved games");

Settings settings;

static uint16_t check_of(Settings s) { return ~(s.no_music << 8 | s.no_sounds); }

void settings_load(SaveMemory memory)
{
    static Kept kept __attribute__((aligned(16)));
    memory.read(&kept, SETTINGS_AT, sizeof kept);
    settings = kept.magic == SETTINGS_MAGIC && kept.check == check_of(kept.settings) ? kept.settings : (Settings){0};
}

void settings_keep(SaveMemory memory)
{
    static Kept kept __attribute__((aligned(16)));
    kept = (Kept){.magic = SETTINGS_MAGIC, .settings = settings, .check = check_of(settings)};
    memory.write(&kept, SETTINGS_AT, sizeof kept);
}
