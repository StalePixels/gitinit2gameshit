#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

uint8_t sp_l2_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2)
{
    uint8_t mode;
    uint8_t shift;
    uint16_t xmax;

    /* The hardware compares X in units of 1, 2 or 4 pixels of the mode. */
    mode = ZXN_READ_REG(REG_LAYER_2_CONTROL) & 0x30;
    if (mode == SP_L2_MODE_256) {
        shift = 0;
        xmax = 255;
    } else if (mode == SP_L2_MODE_320) {
        shift = 1;
        xmax = 319;
    } else {
        shift = 2;
        xmax = 639;
    }
    if (x1 > xmax || x2 > xmax)
        return SP_L2_EINVAL;

    ZXN_NEXTREGA(REG_CLIP_WINDOW_CONTROL, RCWC_RESET_LAYER_2_CLIP_INDEX);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (uint8_t)(x1 >> shift));
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (uint8_t)(x2 >> shift));
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, y1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, y2);
    return SP_L2_OK;
}
