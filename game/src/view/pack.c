#include "pack.h"

#include <string.h>

// Range coding with chances that learn, as in LZMA: a well-guessed yes or no
// takes a small part of a bit.
#define CHANCE_BITS 11
#define EVEN (1 << (CHANCE_BITS - 1))
#define LEARN 4
#define FULL_RANGE (1u << 24)
#define TAIL 5                      // bytes at the end of the stream, and skipped at its start
#define PART_HEADER 4

typedef struct {
    bool writing, failed;
    uint8_t *out;
    const uint8_t *in;
    size_t at, end;
    uint64_t low;
    uint32_t range, code, held;     // held: bytes waiting to see if they carry
    uint8_t cache;
} Coder;

// What was learned about the records of one part, for each byte of a record.
static struct {
    uint16_t as_before[2][2], as_above, bits[256];      // as_before: [the one above agrees][the last byte was as before]
} chances[PACK_RECORD];

static void put(Coder *c, uint8_t byte)
{
    if (c->at < c->end) c->out[c->at++] = byte;
    else c->failed = true;
}

static uint8_t take(Coder *c)
{
    if (c->at < c->end) return c->in[c->at++];
    c->failed = true;
    return 0;
}

static void shift_low(Coder *c)
{
    if (c->low < 0xFF000000u || c->low > 0xFFFFFFFFu) {
        uint8_t carry = c->low >> 32;
        for (uint8_t byte = c->cache; c->held; c->held--, byte = 0xFF) put(c, byte + carry);
        c->cache = c->low >> 24;
    }
    c->held++;
    c->low = (c->low & 0x00FFFFFF) << 8;
}

// Writes the bit, or reads and returns one.
static bool code_bit(Coder *c, uint16_t *chance, bool bit)
{
    uint32_t split = (c->range >> CHANCE_BITS) * *chance;
    if (!c->writing) bit = c->code >= split;
    if (bit) {
        if (c->writing) c->low += split;
        else c->code -= split;
        c->range -= split;
        *chance -= *chance >> LEARN;
    } else {
        c->range = split;
        *chance += ((1 << CHANCE_BITS) - *chance) >> LEARN;
    }
    while (c->range < FULL_RANGE) {
        c->range <<= 8;
        if (c->writing) shift_low(c);
        else c->code = c->code << 8 | take(c);
    }
    return bit;
}

static void code_records(Coder *c, uint8_t *data, int size, int stride, int count, int row, int skip)
{
    static const uint8_t NOTHING[PACK_RECORD];
    for (int k = 0; k < size; k++) {
        uint16_t *all = (uint16_t *)&chances[k];
        for (size_t i = 0; i < sizeof chances[k] / sizeof *all; i++) all[i] = EVEN;
    }
    const uint8_t *before = NOTHING;
    for (int i = 0; i < count && !c->failed; i++, before = data, data += stride) {
        if (row && i && i % row == 0) data += skip * stride;
        const uint8_t *above = row && i >= row ? data - (row + skip) * stride : NOTHING;
        bool same = true;
        for (int k = 0; k < size; k++) {
            uint8_t byte = data[k];
            same = !code_bit(c, &chances[k].as_before[before[k] == above[k]][same], byte != before[k]);
            if (same) { data[k] = before[k]; continue; }
            if (row && above[k] != before[k] && !code_bit(c, &chances[k].as_above, byte != above[k])) { data[k] = above[k]; continue; }
            int seen = 1;
            for (int bit = 7; bit >= 0; bit--) seen = seen << 1 | code_bit(c, &chances[k].bits[seen], byte >> bit & 1);
            data[k] = seen;
        }
    }
}

size_t pack(const PackPart *parts, int n, uint8_t *out, size_t room)
{
    Coder c = {.writing = true, .out = out, .end = room, .range = 0xFFFFFFFFu, .held = 1};
    for (int i = 0; i < n; i++) {
        put(&c, parts[i].size >> 8), put(&c, parts[i].size);
        put(&c, parts[i].count >> 8), put(&c, parts[i].count);
    }
    // Writing stores each byte back as it was.
    for (int i = 0; i < n; i++) code_records(&c, parts[i].data, parts[i].size, parts[i].size, parts[i].count, parts[i].row, parts[i].skip);
    for (int i = 0; i < TAIL; i++) shift_low(&c);
    return c.failed ? 0 : c.at;
}

bool unpack(const PackPart *parts, int n, const uint8_t *in, size_t bytes)
{
    const uint8_t *sizes = in;
    Coder c = {.in = in, .at = n * PART_HEADER, .end = bytes, .range = 0xFFFFFFFFu};
    if (bytes < c.at + TAIL) return false;
    for (int i = 0; i < TAIL; i++) c.code = c.code << 8 | take(&c);
    for (int i = 0; i < n; i++, sizes += PART_HEADER) {
        int size = sizes[0] << 8 | sizes[1], count = sizes[2] << 8 | sizes[3];
        if (size > parts[i].size || count > parts[i].count) return false;
        code_records(&c, parts[i].data, size, parts[i].size, count, parts[i].row, parts[i].skip);
    }
    return !c.failed;
}
