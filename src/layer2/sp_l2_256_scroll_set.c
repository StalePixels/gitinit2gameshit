#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

void sp_l2_256_scroll_set(uint8_t x, uint8_t y)
{
    /* The hardware uses 8 bits of X in this mode: NextReg 0x71 has no effect. */
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, x);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, y);
}
