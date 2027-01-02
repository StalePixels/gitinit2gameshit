/* The pictures, in ISO_ART_PAGE. make writes them from art/map/blocks.png and
 * art/walker.png (iso.mk), and isoart.lst has their order in the page.
 *
 * A block is 16 x 16 x 16 units. On the screen that is 32 x 32 pixels: a top of
 * 32 x 16, and two sides of 16 pixels high. The place of a block is its far
 * corner on the floor, which is pixel 16, 16 of its picture. */
#include <arch/zxn.h>

#include "iso.h"
#include "iso_pages.h"
#include "mem/mem.h"
#include "palette/palette.h"

#define BLOCK(n)    { ISO_ART_PAGE, (n) * 1024, 32, 32, -16, -16 }
#define WALKER_AT   (5 * 1024)
#define COLOURS_AT  (WALKER_AT + 24 * 32)

const sp_iso_pic_t iso_pics[ISO_PICS] = {
    BLOCK(0), BLOCK(1), BLOCK(2), BLOCK(3), BLOCK(4),
    /* its feet are in the middle of a cell, 8 pixels below the cell's far corner */
    { ISO_ART_PAGE, WALKER_AT, 24, 32, -12, -20 },
};

void iso_art(void)
{
    uint8_t n, old0 = ZXN_READ_MMU0();
    const uint8_t *colour;

    sp_pal_8bit_ramp(RPC_SELECT_LAYER_2_PALETTE_0, 0, 0);
    ZXN_WRITE_MMU0(ISO_ART_PAGE);
    /* As sp_pal_9bit_load, which a start-up in another bank can have. */
    colour = SP_PTR(COLOURS_AT);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, (ZXN_READ_REG(REG_PALETTE_CONTROL) & 0x0F) | RPC_SELECT_SPRITES_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    for (n = 32; n; --n)
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *colour++);
    ZXN_WRITE_MMU0(old0);
}
