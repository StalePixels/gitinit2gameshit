#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

void sp_l2_640_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2)
{
    /* The hardware compares X in units of 4 pixels in this mode. */
    ZXN_NEXTREGA(REG_CLIP_WINDOW_CONTROL, RCWC_RESET_LAYER_2_CLIP_INDEX);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (uint8_t)(x1 >> 2));
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (uint8_t)(x2 >> 2));
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, y1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, y2);
}
