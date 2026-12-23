#include "save.h"

#include <libdragon.h>
#include <sram.h>
#include <string.h>
#include "../view/save_format.h"

#define GAME_AT 16                  // after the header

static bool present;

void save_init(void)
{
    sram_init();
    present = sram_detect() > 0;
    if (!present) debugf("no save memory\n");
}

void save_write(const Game *g)
{
    SaveHeader blank = {0}, header = save_header(g);
    if (!present) return;
    // The header goes last, so a save cut short is not mistaken for a good one.
    sram_write(&blank, 0, sizeof blank);
    sram_write(g, GAME_AT, SAVE_BYTES);
    sram_write(&header, 0, sizeof header);
}

bool save_read(Game *g)
{
    SaveHeader header = {0};
    memset(g, 0, sizeof *g);
    if (!present) return false;
    sram_read(&header, 0, sizeof header);
    sram_read(g, GAME_AT, SAVE_BYTES);
    if (save_matches(&header, g)) return true;
    memset(g, 0, sizeof *g);
    return false;
}
