#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

uint8_t sp_l2_mode_set(uint8_t mode, uint8_t palette_offset)
{
    if ((mode != SP_L2_MODE_256 && mode != SP_L2_MODE_320 && mode != SP_L2_MODE_640)
        || palette_offset > RL2C_PALETTE_OFFSET_MASK)
        return SP_L2_EINVAL;

    ZXN_NEXTREGA(REG_LAYER_2_CONTROL, mode | palette_offset);
    return SP_L2_OK;
}
