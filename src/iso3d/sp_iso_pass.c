#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

static uint8_t jumps(int16_t a, int16_t b)
{
    a -= b;
    return a > SP_ISO_JUMP || a < -SP_ISO_JUMP;
}

static uint8_t same(const sp_iso_mover_t *a, const sp_iso_mover_t *b)
{
    return a->x == b->x && a->y == b->y && a->z == b->z && a->pic == b->pic && a->flags == b->flags;
}

/* It only takes the places. What they cost is paid by the next
 * sp_iso_picture, once, also after several passes. */
void sp_iso_pass(void)
{
    const sp_iso_mover_t *m = sp_iso.movers;
    sp_iso_mine_t *t;
    uint8_t n, old2 = ZXN_READ_MMU2();

    ZXN_WRITE_MMU2(sp_iso.work);
    t = sp_iso_mine;

    if (sp_iso_mode == SP_ISO_MODE_SCROLL) {
        sp_iso_cam_from_x = sp_iso_cam_to_x;
        sp_iso_cam_from_y = sp_iso_cam_to_y;
        sp_iso_cam_to_x = sp_iso.cam_x;
        sp_iso_cam_to_y = sp_iso.cam_y;
    }
    for (n = 0; n != SP_ISO_MOVERS; ++n, ++t, ++m) {
        if (n >= sp_iso.count || m->pic == SP_ISO_NONE) {
            t->now.pic = SP_ISO_NONE;
            continue;
        }
        t->was = t->now;
        t->from_x = t->to_x;
        t->from_y = t->to_y;
        t->depth[0] = t->depth[1];
        if (same(m, &t->now)) {
            t->now.palette = m->palette;
            continue;
        }
        t->find = 1;
        t->now = *m;
        sp_iso_of[0] = m->x;
        sp_iso_of[1] = m->y;
        sp_iso_of[2] = m->z;
        sp_iso_sum();
        t->to_x = sp_iso_at_x;
        t->to_y = sp_iso_at_y;
        t->depth[1] = sp_iso_sum_depth();
        if (t->was.pic == SP_ISO_NONE || jumps(t->from_x, t->to_x) || jumps(t->from_y, t->to_y)) {
            t->was = t->now;
            t->from_x = t->to_x;
            t->from_y = t->to_y;
            t->depth[0] = t->depth[1];
        }
    }
    sp_iso_due = 1;
    ZXN_WRITE_MMU2(old2);
}
