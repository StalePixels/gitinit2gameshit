#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

int16_t sp_l2_640_pixel_get(uint16_t x, uint8_t y)
{
    SP_L2_STATE;
    uint8_t pg, col;
    uint8_t value;

    pg = (uint8_t)(x >> 6);
    col = (uint8_t)(x >> 1) & 31;   /* byte column inside the 8K page */
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE);
    SP_L2_PAGE(pg);
    value = *SP_L2_VPTR(pg, ((uint16_t)col << 8) | y);
    SP_L2_END();
    return ((uint8_t)x & 1) ? (value & 0x0F) : (value >> 4);
}
