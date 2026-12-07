#include <arch/zxn.h>
#include "sprite/sprite.h"

/* Byte 3 with bit 6 clear ends the sprite after four bytes, per the
 * hardware; byte 2 bit 0 carries X bit 8. */
int8_t sp_spr_attr4_set(uint8_t slot, uint16_t x, uint8_t y, uint8_t pattern, uint8_t flags)
{
    uint8_t a3;

    if (slot >= SP_SPR_SLOTS || x > 511 || pattern > 63) return -1;
    a3 = pattern;
    if (flags & SP_SPR_VISIBLE) a3 |= 0x80;

    IO_SPRITE_SLOT = slot;
    IO_SPRITE_ATTRIBUTE = (uint8_t)x;
    IO_SPRITE_ATTRIBUTE = y;
    IO_SPRITE_ATTRIBUTE = (uint8_t)((flags & 0xFE) | ((x >> 8) & 0x01));
    IO_SPRITE_ATTRIBUTE = a3;
    return 0;
}
