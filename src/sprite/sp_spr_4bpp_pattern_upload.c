#include <arch/zxn.h>
#include <z80.h>
#include "sprite/sprite.h"

/* Port 0x303B: bits 5:0 select a 256-byte pattern, bit 7 starts 128 bytes
 * into it. Port 0x5B advances the address after each byte. */
int8_t sp_spr_4bpp_pattern_upload(uint8_t first, uint8_t count, const uint8_t *src)
{
    uint8_t *p = (uint8_t *)src;

    if (first > 127 || count == 0 || count > (uint8_t)(128 - first)) return -1;

    IO_SPRITE_SLOT = (uint8_t)((first >> 1) | ((first & 1) << 7));
    while (count) {
        p = z80_otir(p, __IO_SPRITE_PATTERN, 128);
        count--;
    }
    return 0;
}
