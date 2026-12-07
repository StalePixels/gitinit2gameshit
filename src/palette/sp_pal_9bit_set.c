#include <stdint.h>
#include <arch/zxn.h>
#include "palette/palette.h"

void sp_pal_9bit_set(uint8_t palette, uint8_t index, uint16_t colour)
{
    uint8_t control;

    control = ZXN_READ_REG(REG_PALETTE_CONTROL);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, (control & 0x0F) | (palette & 0x70));
    ZXN_NEXTREGA(REG_PALETTE_INDEX, index);
    ZXN_NEXTREGA(REG_PALETTE_VALUE_16, (uint8_t)colour);
    ZXN_NEXTREGA(REG_PALETTE_VALUE_16, (uint8_t)(colour >> 8));
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, control);
}
