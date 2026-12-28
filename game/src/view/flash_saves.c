#include "flash_saves.h"

_Static_assert(SLOT_BLOCK <= FLASH_COPY, "a copy does not fit in its sectors");

static FlashDriver flash;

static uint32_t place(uint32_t at) { return at / SLOT_BLOCK * FLASH_COPY + at % SLOT_BLOCK; }

static void read_flash(void *to, uint32_t at, uint32_t bytes) { flash.read(place(at), to, bytes); }

static void write_flash(const void *from, uint32_t at, uint32_t bytes)
{
    const uint8_t *data = from;
    uint32_t to = place(at);
    if (at % SLOT_BLOCK) {              // the packed game, which comes before its header
        uint32_t copy = to / FLASH_COPY * FLASH_COPY;
        for (uint32_t s = copy; s < to + bytes; s += FLASH_SECTOR) flash.erase(s);      // small games need only one
    }
    while (bytes) {
        uint32_t part = FLASH_PAGE - to % FLASH_PAGE;
        if (part > bytes) part = bytes;
        flash.program(to, data, part);
        to += part, data += part, bytes -= part;
    }
}

SaveMemory flash_saves(FlashDriver driver)
{
    flash = driver;
    return (SaveMemory){read_flash, write_flash};
}
