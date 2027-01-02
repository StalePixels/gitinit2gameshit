#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

void sp_l2_320_scroll_set(uint16_t x, uint8_t y)
{
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, (uint8_t)x);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X_MSB, (uint8_t)(x >> 8));
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, y);
}
