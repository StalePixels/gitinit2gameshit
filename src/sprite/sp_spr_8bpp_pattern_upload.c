#include <arch/zxn.h>
#include <z80.h>
#include "sprite/sprite.h"

/* Port 0x5B advances the pattern address after each byte, so consecutive
 * patterns are one stream from the selected start. z80_otir with a count of
 * 0 sends 256 bytes. */
int8_t sp_spr_8bpp_pattern_upload(uint8_t first, uint8_t count, const uint8_t *src)
{
    uint8_t *p = (uint8_t *)src;

    if (first > 63 || count == 0 || count > (uint8_t)(64 - first)) return -1;

    IO_SPRITE_SLOT = first;
    while (count) {
        p = z80_otir(p, __IO_SPRITE_PATTERN, 0);
        count--;
    }
    return 0;
}
