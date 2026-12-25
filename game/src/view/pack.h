// Packs lists of records small, without losing anything. No N64 calls here.
//
// Nothing here knows what a record means: each byte is guessed from the record
// before it (and, on a map, the one above), and only the surprises take room.
// To add a field, put it at the END of its struct: older saves then still open,
// with the new field zero. Moving or removing fields needs a new SLOT_VERSION.
#ifndef PACK_H
#define PACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PACK_RECORD 64              // bytes in the biggest record

typedef struct {
    void *data;
    int size, count;                // bytes in a record; records (when unpacking: how many there is room for)
    int row;                        // records in a row of a map, or 0
    int skip;                       // records of room between one row and the next
} PackPart;

size_t pack(const PackPart *parts, int n, uint8_t *out, size_t room);      // bytes used, or 0 if it does not fit
bool unpack(const PackPart *parts, int n, const uint8_t *in, size_t bytes);    // parts must start out zero

#endif
