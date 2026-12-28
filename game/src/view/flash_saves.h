// Puts the save slots (view/slots.h) in NOR flash instead of SRAM. No N64 calls here.
//
// Each of the six copies gets its own two 4 KB sectors, so replacing one never touches
// another. Nothing uses this yet: it waits for a cartridge with flash and a driver for it.
// slots_write sends the packed game first and its header last: the first erases
// the copy, the second makes it count. A cut anywhere between leaves the other copy.
// It also reads each save back, so a driver that gives up need not say so.
#ifndef FLASH_SAVES_H
#define FLASH_SAVES_H

#include "slots.h"

#define FLASH_SECTOR 4096
#define FLASH_PAGE 256
#define FLASH_COPY (2 * FLASH_SECTOR)
#define FLASH_SAVES_BYTES (SLOTS * SLOT_COPIES * FLASH_COPY)     // 48 KB

// Offsets are from the start of the save area. The driver must refuse any outside it.
typedef struct {
    void (*read)(uint32_t at, void *to, uint32_t bytes);
    void (*erase)(uint32_t at);                                     // one sector
    void (*program)(uint32_t at, const void *from, uint32_t bytes); // within one page
} FlashDriver;

SaveMemory flash_saves(FlashDriver driver);

#endif
