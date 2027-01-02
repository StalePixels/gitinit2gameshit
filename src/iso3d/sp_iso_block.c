#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

/* A block goes into the order behind every block of the same depth that came
 * before it. So blocks that come from back to front need no move. */
void sp_iso_block(const sp_iso_block_t *b)
{
    static int16_t depth;
    static const sp_iso_pic_t *p;
    static sp_iso_item_t *i;
    uint8_t *order;
    uint8_t n;

    if (sp_iso_covering && b->flags & SP_ISO_FLOOR)
        return;
    sp_iso_of[0] = b->x;
    sp_iso_of[1] = b->y;
    sp_iso_of[2] = b->z;
    if (b->flags & SP_ISO_FLOOR) {
        depth = SP_ISO_FLOOR_DEPTH;
    } else {
        depth = sp_iso_sum_depth();
        if (sp_iso_covering && depth <= sp_iso_low)
            return;
    }
    sp_iso_sum();
    p = &sp_iso.pics[b->pic];
    sp_iso_at_x += p->left;
    if (sp_iso_at_x >= sp_iso_x1 || sp_iso_at_x + p->w <= sp_iso_x0)
        return;
    sp_iso_at_y += p->up;
    if (sp_iso_at_y >= sp_iso_y1 || sp_iso_at_y + p->h <= sp_iso_y0)
        return;
    n = sp_iso_items_n;
    if (n == SP_ISO_BLOCKS) {
        sp_iso.lost |= SP_ISO_LOST_BLOCKS;
        return;
    }
    i = SP_ISO_ITEM(n);
    i->b = *b;
    i->x = sp_iso_at_x;
    i->y = sp_iso_at_y;
    i->depth = depth;
    i->w = p->w;
    i->h = p->h;
    ++sp_iso_items_n;
    for (order = SP_PTR(SP_ISO_ORDER) + n; n && SP_ISO_ITEM(order[-1])->depth > depth; --n, --order)
        *order = order[-1];
    *order = sp_iso_items_n - 1;
}
