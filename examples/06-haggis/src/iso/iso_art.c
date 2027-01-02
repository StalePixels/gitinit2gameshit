/* The pictures. make writes their pixels from the images in art/ (iso.mk), and the
 * .lst of each page has their order in the page.
 *
 * The place of a block is the far corner of its cell, on the floor. A tile of h
 * rows has that corner at pixel 16, h - 16, so that Tiled and the engine draw it
 * at the same place. */
#include <arch/zxn.h>

#include "iso.h"
#include "iso_pages.h"
#include "mem/mem.h"
#include "palette/palette.h"

#define TILE(page, n, w, h) { page, (n) * ((w) * (h)), w, h, -16, 16 - (h) }

#define GROUND(n)   TILE(ISO_ART_PAGE, n, 32, 24)
#define THING(n)    TILE(THINGS_PAGE, n, 32, 48)
#define BUILDING(n) TILE(BUILDINGS_PAGE, n, 32, 48)
#define HILLS(n)    TILE(HILLS_PAGE + (n), 0, 128, 64)

/* A mover has its feet in the middle of a cell, 8 pixels below the far corner. */
#define MAN(n)      { PIPER_PAGE, (n) * 1024, 32, 32, -16, -19 }
#define BEAST(n)    { BEASTS_PAGE, (n) * 384, 24, 16, -12, -4 }
#define MONSTER(n)  { BEASTS_PAGE, 1152 + (n) * 1280, 32, 40, -16, -28 }
#define TUNE(n)     { BEASTS_PAGE, 6272 + (n) * 256, 16, 16, -8, 0 }
#define CLOUD(n)    { BEASTS_PAGE, 7040 + (n) * 256, 16, 16, -8, 0 }

#define COLOURS_AT  (8 * 768)
#define SETS        8               /* of 16 colours */

const sp_iso_pic_t iso_pics[ISO_PICS] = {
    GROUND(0), GROUND(1), GROUND(2), GROUND(3), GROUND(4), GROUND(5), GROUND(6), GROUND(7),
    THING(0), THING(1), THING(2), THING(3), THING(4),
    BUILDING(0), BUILDING(1), BUILDING(2), BUILDING(3),
    HILLS(0), HILLS(1), HILLS(2), HILLS(3),
    MAN(0), MAN(1), MAN(2), MAN(3), MAN(4), MAN(5), MAN(6), MAN(7),
    BEAST(0), BEAST(1), BEAST(2),
    MONSTER(0), MONSTER(1), MONSTER(2), MONSTER(3),
    TUNE(0), TUNE(1), TUNE(2),
    CLOUD(0), CLOUD(1),
};

void iso_art(void)
{
    uint8_t n, old0 = ZXN_READ_MMU0();
    const uint8_t *colour;

    sp_pal_8bit_ramp(RPC_SELECT_LAYER_2_PALETTE_0, 0, 0);
    ZXN_WRITE_MMU0(ISO_ART_PAGE);
    /* As sp_pal_9bit_load, which is in the game's bank. */
    colour = SP_PTR(COLOURS_AT);
    ZXN_NEXTREGA(REG_PALETTE_CONTROL, (ZXN_READ_REG(REG_PALETTE_CONTROL) & 0x0F) | RPC_SELECT_SPRITES_PALETTE_0);
    ZXN_NEXTREG(REG_PALETTE_INDEX, 0);
    for (n = SETS * 16; n; --n) {
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *colour++);
        ZXN_NEXTREGA(REG_PALETTE_VALUE_16, *colour++);
    }
    ZXN_WRITE_MMU0(old0);
}
