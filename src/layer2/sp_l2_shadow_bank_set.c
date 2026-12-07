#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

uint8_t sp_l2_shadow_bank_set(uint8_t bank)
{
    if (bank & 0x80)
        return SP_L2_EINVAL;

    ZXN_NEXTREGA(REG_LAYER_2_SHADOW_RAM_BANK, bank);
    return SP_L2_OK;
}
