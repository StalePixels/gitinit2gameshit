#include "sprite/sprite.h"

/* The first pixel of each byte is in bits 7:4. */
void sp_spr_4bpp_pack(uint8_t *dst, const uint8_t *src, uint16_t stride)
{
    const uint8_t *p;
    uint8_t row, n;

    for (row = 16; row; --row) {
        p = src;
        for (n = 8; n; --n) {
            *dst = *p++ << 4;
            *dst++ |= *p++ & 0x0F;
        }
        src += stride;
    }
}
