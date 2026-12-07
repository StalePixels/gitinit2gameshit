#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

int16_t sp_l2_320_pixel_get(uint16_t x, uint8_t y)
{
    SP_L2_STATE;
    uint8_t pg;
    uint8_t value;

    pg = (uint8_t)(x >> 5);
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE);
    SP_L2_PAGE(pg);
    value = *SP_L2_VPTR(pg, ((uint16_t)((uint8_t)x & 31) << 8) | y);
    SP_L2_END();
    return value;
}
