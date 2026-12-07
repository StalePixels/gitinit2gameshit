#include <stdint.h>
#include <arch/zxn.h>
#include "tilemap/tilemap.h"

/* NextReg 0x1B is the tilemap clip window, and NextReg 0x1C bit 3 resets
 * its write index. */
#define SP_TMAP_REG_CLIP          0x1B
#define SP_TMAP_CLIP_INDEX_RESET  0x08

void sp_tmap_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2)
{
    ZXN_NEXTREGA(REG_CLIP_WINDOW_CONTROL, SP_TMAP_CLIP_INDEX_RESET);
    ZXN_NEXTREGA(SP_TMAP_REG_CLIP, x1);
    ZXN_NEXTREGA(SP_TMAP_REG_CLIP, x2);
    ZXN_NEXTREGA(SP_TMAP_REG_CLIP, y1);
    ZXN_NEXTREGA(SP_TMAP_REG_CLIP, y2);
}
