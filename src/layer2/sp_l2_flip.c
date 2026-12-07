#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

void sp_l2_flip(void)
{
    uint8_t active;

    /* The display shows NextReg 0x12, so the first write is the one
       that changes the picture. */
    active = ZXN_READ_REG(REG_LAYER_2_RAM_BANK);
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, ZXN_READ_REG(REG_LAYER_2_SHADOW_RAM_BANK));
    ZXN_NEXTREGA(REG_LAYER_2_SHADOW_RAM_BANK, active);
}
