#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

int16_t sp_l2_256_pixel_get(uint8_t x, uint8_t y)
{
    SP_L2_STATE;
    uint8_t pg;
    uint8_t value;

    pg = y >> 5;
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE);
    SP_L2_PAGE(pg);
    value = *SP_L2_VPTR(pg, ((uint16_t)(y & 31) << 8) | x);
    SP_L2_END();
    return value;
}
