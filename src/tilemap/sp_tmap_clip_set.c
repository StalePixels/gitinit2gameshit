#include <stdint.h>
#include <arch/zxn.h>
#include "tilemap/tilemap.h"

void sp_tmap_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2)
{
    ZXN_NEXTREGA(REG_CLIP_WINDOW_CONTROL, RCWC_RESET_TILEMAP_CLIP_INDEX);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_TILEMAP, x1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_TILEMAP, x2);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_TILEMAP, y1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_TILEMAP, y2);
}
