/* The land: the blocks of art/map/world.tmx, in ISO_MAP_PAGE, and after them
 * the index that says where the blocks of each cell are. */
#include <arch/zxn.h>

#include "iso.h"
#include "iso_pages.h"
#include "mem/mem.h"
#include "world.h"

#define HIGH 32                 /* the top of the highest block, in pixels */

#if WORLD_BLOCKS * 8 + (WORLD_COLUMNS * WORLD_ROWS + 1) * 2 > 8192
#error "art/map/world.tmx and its index do not fit in one page"
#endif

/* The cells that can touch the rectangle. A cell's column - row is its place
 * across, in steps of 16 pixels, and its column + row is its place down, in
 * steps of 8. */
static void iso_blocks(int16_t x, int16_t y, uint16_t w, uint16_t h)
{
    static const sp_iso_block_t *blocks;
    static const uint16_t *index;
    static uint8_t first, count, lines, down;
    uint8_t column, row, n, more, old3 = ZXN_READ_MMU3();
    const sp_iso_block_t *b;
    const uint16_t *cell;

    ZXN_WRITE_MMU3(ISO_MAP_PAGE);
    blocks = (const sp_iso_block_t *)SP_PTR(0x6000);
    index = (const uint16_t *)(blocks + WORLD_BLOCKS);
    first = (uint8_t)((x - 15) >> 4);
    count = (uint8_t)((int16_t)(x + w + 15) >> 4) - first + 1;
    down = (uint8_t)((y - 15) >> 3);
    lines = (uint8_t)((int16_t)(y + h + HIGH - 1) >> 3) - down + 1;
    for (; lines; --lines, ++down) {
        /* A line has every second place across: where column and row are whole.
         * The next one is a column further, and a row back. */
        n = (first ^ down) & 1;
        column = (uint8_t)((int8_t)(down + first + n) >> 1);
        row = (uint8_t)((int8_t)(down - first - n) >> 1);
        more = (uint8_t)(count - n + 1) >> 1;
        for (; more; --more, ++column, --row) {
            if (column >= WORLD_COLUMNS || row >= WORLD_ROWS)
                continue;
            cell = index + (uint16_t)row * WORLD_COLUMNS + column;
            n = (uint8_t)cell[1] - (uint8_t)cell[0];
            if (n)
                for (b = blocks + cell[0]; n; --n, ++b)
                    sp_iso_block(b);
        }
    }
    ZXN_WRITE_MMU3(old3);
}

/* The walker stays in the middle of the window. */
void iso_follow(void)
{
    int16_t x, y;

    sp_iso_place(iso_movers[0].x, iso_movers[0].y, iso_movers[0].z, &x, &y);
    sp_iso.cam_x = x - 112;
    sp_iso.cam_y = y - 80;
}

void iso_world(void)
{
    /* across = x - y, down = (x + y) / 2 - z. Nearer: more x, y or z. */
    static const sp_iso_view_t view = { 2, -2, 1, 1, 2, 1, 1, 1, 1 };

    sp_iso.view = view;
    sp_iso.blocks = iso_blocks;
    sp_iso.before = 0;
    sp_iso.win_x = 16;
    sp_iso.win_y = 16;
    sp_iso.win_w = 224;
    sp_iso.win_h = 160;
    sp_iso.back = 0;
    iso_follow();
    sp_iso_scroll();
}
