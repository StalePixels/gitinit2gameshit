/* The glen: every block of art/map/glen.tmx, in ISO_MAP_PAGE. */
#include <arch/zxn.h>

#include "iso.h"
#include "iso_pages.h"
#include "mem/mem.h"

#if GLEN_BLOCKS > SP_ISO_BLOCKS
#error "art/map/glen.tmx has more blocks than a fixed scene can have"
#endif

/* The glen has few blocks, so the engine gets all of them. */
static void iso_blocks(int16_t x, int16_t y, uint16_t w, uint16_t h)
{
    uint8_t n, old3 = ZXN_READ_MMU3();
    const sp_iso_block_t *b;

    (void)x;
    (void)y;
    (void)w;
    (void)h;
    ZXN_WRITE_MMU3(ISO_MAP_PAGE);
    b = (const sp_iso_block_t *)SP_PTR(0x6000);
    for (n = GLEN_BLOCKS; n; --n, ++b)
        sp_iso_block(b);
    ZXN_WRITE_MMU3(old3);
}

void iso_world(void)
{
    /* across = x - y, down = (x + y) / 2 - z. Nearer: more x or y. The height does not
     * count: everybody here stands on the ground, and a note high up is still behind
     * a stone that is in front of it. iso.mk has the same three numbers. */
    static const sp_iso_view_t view = { 2, -2, 1, 1, 2, 1, 1, 1, 0 };

    sp_iso.view = view;
    sp_iso.blocks = iso_blocks;
    sp_iso.before = 0;
    sp_iso.win_x = 0;
    sp_iso.win_y = 0;
    sp_iso.win_w = 256;
    sp_iso.win_h = 192;
    sp_iso.cam_x = -128;        /* the far corner of the glen is at 128, 56 */
    sp_iso.cam_y = -56;
    sp_iso.back = 0x21;         /* as the panel: REG_FALLBACK_COLOR in game/panel.c */
    sp_iso_scene();
}
