#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

/* In a fixed scene the blocks of the whole window are gathered. In a
 * scrolling one the program is asked for those on the mover's way. The blocks
 * are in order, so the search starts at the nearest and ends at the first
 * that is behind the mover, or at the floor when the program has an order of
 * its own. */
void sp_iso_cover(uint8_t m)
{
    static int16_t x0, y0, x1, y1;
    sp_iso_mine_t *t = &sp_iso_mine[m];
    const sp_iso_pic_t *p = &sp_iso.pics[t->now.pic];
    const sp_iso_item_t *i;
    const uint8_t *order;
    static sp_iso_cover_t *c;
    uint8_t n, flags;

    c = SP_ISO_COVER(m);
    t->find = 0;
    t->cut = 0;
    t->covers = 0;
    if (t->from_x < t->to_x) {
        x0 = t->from_x;
        x1 = t->to_x;
    } else {
        x0 = t->to_x;
        x1 = t->from_x;
    }
    if (t->from_y < t->to_y) {
        y0 = t->from_y;
        y1 = t->to_y;
    } else {
        y0 = t->to_y;
        y1 = t->from_y;
    }
    x0 += p->left;
    x1 += p->left + (int16_t)p->w;
    y0 += p->up;
    y1 += p->up + (int16_t)p->h;
    sp_iso_low = SP_ISO_FLOOR_DEPTH;
    if (!sp_iso.before)
        sp_iso_low = t->depth[0] < t->depth[1] ? t->depth[0] : t->depth[1];
    if (sp_iso_mode == SP_ISO_MODE_SCROLL) {
        sp_iso_x0 = x0;
        sp_iso_x1 = x1;
        sp_iso_y0 = y0;
        sp_iso_y1 = y1;
        sp_iso_covering = 1;
        sp_iso_gather();
        sp_iso_covering = 0;
    }
    order = SP_PTR(SP_ISO_ORDER) + sp_iso_items_n;
    for (n = sp_iso_items_n; n; --n) {
        --order;
        i = SP_ISO_ITEM(*order);
        if (i->depth <= sp_iso_low)
            break;
        if (i->x >= x1 || i->y >= y1 || i->x + i->w <= x0 || i->y + i->h <= y0)
            continue;
        flags = i->b.flags & SP_ISO_MIRROR;
        if (sp_iso.before ? sp_iso.before(&t->was, &i->b) : i->depth > t->depth[0])
            flags |= SP_ISO_FRONT_OLD;
        if (sp_iso.before ? sp_iso.before(&t->now, &i->b) : i->depth > t->depth[1])
            flags |= SP_ISO_FRONT_NEW;
        if (!(flags & (SP_ISO_FRONT_OLD | SP_ISO_FRONT_NEW)))
            continue;
        if (t->covers == SP_ISO_COVERS) {
            sp_iso.lost |= SP_ISO_LOST_COVERS;
            break;
        }
        ++t->covers;
        c->x = i->x;
        c->y = i->y;
        c->pic = i->b.pic;
        c->flags = flags;
        ++c;
    }
}
