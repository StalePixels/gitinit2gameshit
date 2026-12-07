#include <arch/zxn.h>
#include "sprite/sprite.h"

/* Four bytes with byte 3 bit 6 clear move the port to the next slot, per
 * the hardware, so cleared slots run on without reselecting. */
void sp_spr_hide_all(uint8_t keep_first, uint8_t keep_count)
{
    uint8_t slot;
    uint8_t selected = 0;
    uint8_t keep_end = keep_first + keep_count;

    IO_SPRITE_SLOT = 0;
    for (slot = 0; slot != SP_SPR_SLOTS; slot++) {
        if (keep_count && slot >= keep_first && slot < keep_end) {
            selected = 0;
            continue;
        }
        if (!selected) {
            IO_SPRITE_SLOT = slot;
            selected = 1;
        }
        IO_SPRITE_ATTRIBUTE = 0;
        IO_SPRITE_ATTRIBUTE = 0;
        IO_SPRITE_ATTRIBUTE = 0;
        IO_SPRITE_ATTRIBUTE = 0;
    }
}
