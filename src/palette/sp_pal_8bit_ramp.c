#include <stdint.h>
#include <arch/zxn.h>
#include "palette/palette.h"

uint8_t sp_pal_8bit_ramp(uint8_t palette, uint8_t first, uint8_t count)
{
    uint8_t control;
    uint8_t value;

    /* count 0 is 256: the last entry must not pass 255. */
    if ((uint8_t)(first + count - 1) < first)
        return SP_PAL_EINVAL;

    control = ZXN_READ_REG(REG_PALETTE_CONTROL);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, (control & 0x0F) | (palette & 0x70));
    ZXN_NEXTREGA(REG_PALETTE_INDEX, first);
    value = first;
    do {
        ZXN_NEXTREGA(REG_PALETTE_VALUE_8, value++);
    } while (--count);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, control);
    return SP_PAL_OK;
}
