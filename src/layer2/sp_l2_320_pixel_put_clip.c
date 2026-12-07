#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

void sp_l2_320_pixel_put_clip(int16_t x, int16_t y, uint8_t colour)
{
    SP_L2_STATE;
    uint8_t pg;

    if ((uint16_t)x > 319 || (uint16_t)y > 255)
        return;

    pg = (uint8_t)(x >> 5);
    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    SP_L2_PAGE(pg);
    *SP_L2_PTR(pg, ((uint16_t)((uint8_t)x & 31) << 8) | (uint8_t)y) = colour;
    SP_L2_END();
}
