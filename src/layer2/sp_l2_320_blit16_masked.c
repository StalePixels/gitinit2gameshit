#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* One screen column: 16 source bytes, each 16 bytes after the one before,
   to 16 screen bytes in a row. A function of its own, so that zsdcc keeps
   its loop in registers. */
static void column(uint8_t *p, const uint8_t *s, uint8_t transparent)
{
    uint8_t r, t;

    t = transparent;
    for (r = 16; r; --r) {
        if (*s != t)
            *p = *s;
        s += 16;
        ++p;
    }
}

void sp_l2_320_blit16_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent)
{
    SP_L2_STATE;
    uint8_t c, pg;
    uint16_t px;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    /* Column by column, the screen's own memory order. */
    for (c = 0; c < 16; ++c) {
        px = x + c;
        pg = (uint8_t)(px >> 5);
        SP_L2_PAGE(pg);
        column(SP_L2_PTR(pg, ((uint16_t)((uint8_t)px & 31) << 8) | y), src + c, transparent);
    }
    SP_L2_END();
}
