#include <arch/zxn.h>
#include "sprite/sprite.h"

/* Anchor byte 4: bit 7 4-bit, bit 6 N6, bit 5 unified, bits 4:1 scale,
 * bit 0 Y bit 8. A 4-bit pattern n is byte 3 = n / 2 and N6 = n odd. */
int8_t sp_spr_attr5_set(uint8_t slot, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext)
{
    uint8_t a3;
    uint8_t a4;

    if (slot >= SP_SPR_SLOTS || x > 511 || y > 511) return -1;
    if (ext & SP_SPR_4BPP) {
        if (pattern > 127) return -1;
        a3 = pattern >> 1;
        a4 = (uint8_t)(0x80 | ((pattern & 0x01) << 6));
    } else {
        if (pattern > 63) return -1;
        a3 = pattern;
        a4 = 0;
    }
    a3 |= 0x40;
    if (flags & SP_SPR_VISIBLE) a3 |= 0x80;
    a4 |= ext & (SP_SPR_UNIFIED | 0x1E);
    a4 |= (uint8_t)((y >> 8) & 0x01);

    IO_SPRITE_SLOT = slot;
    IO_SPRITE_ATTRIBUTE = (uint8_t)x;
    IO_SPRITE_ATTRIBUTE = (uint8_t)y;
    IO_SPRITE_ATTRIBUTE = (uint8_t)((flags & 0xFE) | ((x >> 8) & 0x01));
    IO_SPRITE_ATTRIBUTE = a3;
    IO_SPRITE_ATTRIBUTE = a4;
    return 0;
}
