#include <arch/zxn.h>
#include "sprite/sprite.h"

/* The clip register takes four writes in the order X1, X2, Y1, Y2 from the
 * index that NextReg 0x1C resets. */
void sp_spr_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2)
{
    ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, RCWC_RESET_SPRITE_CLIP_INDEX);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, x1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, x2);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, y1);
    ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, y2);
}
