#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

/* One screen column from the top down: 16 source bytes, each 16 bytes
   after the one before (down) or before it (up), to 16 screen bytes in a
   row. Functions of their own, so that zsdcc keeps their loops in
   registers. */
static void column_down(uint8_t *p, const uint8_t *s, uint8_t transparent)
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

static void column_up(uint8_t *p, const uint8_t *s, uint8_t transparent)
{
    uint8_t r, t;

    t = transparent;
    for (r = 16; r; --r) {
        if (*s != t)
            *p = *s;
        s -= 16;
        ++p;
    }
}

void sp_l2_320_blit16_masked_flip(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent, uint8_t flip)
{
    SP_L2_STATE;
    uint8_t c, sc, pg;
    uint16_t px;
    uint8_t *p;

    /* With SP_L2_FLIP_Y a column starts at source row 15 and goes up. */
    if (flip & SP_L2_FLIP_Y)
        src += 240;
    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    /* Column by column, the screen's own memory order. Screen column c
       shows source column 15 - c with SP_L2_FLIP_X. */
    for (c = 0; c < 16; ++c) {
        px = x + c;
        pg = (uint8_t)(px >> 5);
        SP_L2_PAGE(pg);
        p = SP_L2_PTR(pg, ((uint16_t)((uint8_t)px & 31) << 8) | y);
        sc = (flip & SP_L2_FLIP_X) ? (uint8_t)(15 - c) : c;
        if (flip & SP_L2_FLIP_Y)
            column_up(p, src + sc, transparent);
        else
            column_down(p, src + sc, transparent);
    }
    SP_L2_END();
}
