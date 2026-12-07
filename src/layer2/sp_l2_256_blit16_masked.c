#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* One row: 16 source bytes to 16 screen bytes. A function of its own, so
   that zsdcc keeps its loop in registers. */
static void row(uint8_t *p, const uint8_t *s, uint8_t transparent)
{
    uint8_t c, t;

    t = transparent;
    for (c = 16; c; --c) {
        if (*s != t)
            *p = *s;
        ++s;
        ++p;
    }
}

void sp_l2_256_blit16_masked(uint8_t x, uint8_t y, const uint8_t *src, uint8_t transparent)
{
    SP_L2_STATE;
    uint8_t r, pg, py;

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    for (r = 0; r < 16; ++r) {
        py = y + r;
        pg = py >> 5;
        SP_L2_PAGE(pg);
        row(SP_L2_PTR(pg, ((uint16_t)(py & 31) << 8) | x), src, transparent);
        src += 16;
    }
    SP_L2_END();
}
