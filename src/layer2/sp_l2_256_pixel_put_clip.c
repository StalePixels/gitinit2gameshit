#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

void sp_l2_256_pixel_put_clip(int16_t x, int16_t y, uint8_t colour)
{
    SP_L2_STATE;
    uint8_t pg;

    if ((uint16_t)x > 255 || (uint16_t)y > 191)
        return;

    /* On the screen, so both fit in 8 bits. */
    pg = (uint8_t)y >> 5;
    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    SP_L2_PAGE(pg);
    *SP_L2_PTR(pg, ((uint16_t)((uint8_t)y & 31) << 8) | (uint8_t)x) = colour;
    SP_L2_END();
}
