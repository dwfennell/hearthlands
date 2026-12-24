#include "save.h"

#include <libdragon.h>
#include <sram.h>
#include <string.h>

static bool present;

static void read_memory(void *to, uint32_t at, uint32_t bytes)
{
    memset(to, 0, bytes);
    if (present) sram_read(to, at, bytes);
}

static void write_memory(const void *from, uint32_t at, uint32_t bytes)
{
    if (present) sram_write(from, at, bytes);
}

SaveMemory save_memory(void)
{
    sram_init();
    present = sram_detect() > 0;
    if (!present) debugf("no save memory\n");
    return (SaveMemory){read_memory, write_memory};
}
