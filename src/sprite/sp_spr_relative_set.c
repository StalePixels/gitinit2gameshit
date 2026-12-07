#include <arch/zxn.h>
#include "sprite/sprite.h"

/* Relative byte 4: bits 7:6 = 01, bit 5 N6, bits 4:1 scale, bit 0 pattern
 * added to the anchor's. Byte 2 bit 0 adds the palette offset to the
 * anchor's. Bytes 0 and 1 are signed offsets. */
int8_t sp_spr_relative_set(uint8_t slot, int8_t dx, int8_t dy, uint8_t pattern, uint8_t flags, uint8_t ext)
{
    uint8_t a3;
    uint8_t a4 = 0x40;

    if (slot == 0 || slot >= SP_SPR_SLOTS) return -1;
    if (ext & SP_SPR_4BPP) {
        if (pattern > 127) return -1;
        a3 = pattern >> 1;
        a4 |= (uint8_t)((pattern & 0x01) << 5);
    } else {
        if (pattern > 63) return -1;
        a3 = pattern;
    }
    a3 |= 0x40;
    if (flags & SP_SPR_VISIBLE) a3 |= 0x80;
    a4 |= ext & (0x1E | SP_SPR_REL_PATTERN);

    IO_SPRITE_SLOT = slot;
    IO_SPRITE_ATTRIBUTE = (uint8_t)dx;
    IO_SPRITE_ATTRIBUTE = (uint8_t)dy;
    IO_SPRITE_ATTRIBUTE = (uint8_t)((flags & 0xFE) | ((ext & SP_SPR_REL_PALETTE) ? 0x01 : 0x00));
    IO_SPRITE_ATTRIBUTE = a3;
    IO_SPRITE_ATTRIBUTE = a4;
    return 0;
}
