#include <stdint.h>
#include <intrinsic.h>
#include "iso3d/sp_iso_inner.h"

/* The cache keeps the patterns of the picture that it is asked for and of the
 * one before. Here one more can be in use: one shows, one waits, and the next
 * is made. So two pictures count as one for the cache. */
static uint8_t odd;

static void frame_make(sp_iso_frame_t *f, int16_t cam_x, int16_t cam_y)
{
    f->cam_x = cam_x;
    f->cam_y = cam_y;
    f->bank = sp_iso.bank[sp_iso_front];
    if (sp_iso_mode == SP_ISO_MODE_SCROLL) {
        f->scroll_x = (uint8_t)(cam_x - sp_iso.win_x);
        /* 15360 is a multiple of 192 */
        f->scroll_y = (uint8_t)((uint16_t)(cam_y - sp_iso.win_y + 15360) % 192);
    } else {
        f->scroll_x = f->scroll_y = 0;
    }
    f->clip = !sp_iso_on;
}

void sp_iso_picture(uint8_t part)
{
    sp_iso_mine_t *t;
    sp_spr_list_t *list;
    const uint8_t *order;
    int16_t cam_x = sp_iso.cam_x, cam_y = sp_iso.cam_y;
    uint8_t n;
    SP_ISO_MMU_KEEP;

    if (!sp_iso_mode)
        return;
    while (sp_iso_ready >= SP_ISO_LISTS - 1)
        ;
    ZXN_WRITE_MMU2(sp_iso.work);

    if (sp_iso_mode == SP_ISO_MODE_SCROLL) {
        if (sp_iso_due) {
            if (sp_iso_ring_far()) {
                /* too far: as a new scene, on the other Layer 2 picture */
                sp_iso_cam_from_x = sp_iso_cam_to_x;
                sp_iso_cam_from_y = sp_iso_cam_to_y;
                while (sp_iso_shown != sp_iso.bank[sp_iso_front] && sp_iso_ready)
                    ;
                sp_iso_ring_new();
                sp_iso_rects_n = 0;
            } else
                sp_iso_ring_to();
        } else
            sp_iso_ring_more();
        if (sp_iso_rects_n) {
            if (sp_iso_rects_n > SP_ISO_RECTS) {
                sp_iso_rects[0].x = sp_iso_cam_to_x - 64;
                sp_iso_rects[0].y = sp_iso_cam_to_y - 64;
                sp_iso_rects[0].w = sp_iso_rects[0].h = 384;
                sp_iso_rects_n = 1;
            }
            for (n = 0; n != sp_iso_rects_n; ++n)
                sp_iso_ring_again(&sp_iso_rects[n]);
            sp_iso_rects_n = 0;
            for (n = 0; n != SP_ISO_MOVERS; ++n)
                sp_iso_mine[n].find = 1;
        }
        cam_x = sp_iso_between(sp_iso_cam_from_x, sp_iso_cam_to_x, part);
        cam_y = sp_iso_between(sp_iso_cam_from_y, sp_iso_cam_to_y, part);
    } else
        sp_iso_background();

    if (sp_iso_due)
        sp_iso_sort();
    sp_iso_due = 0;

    odd ^= 1;
    if (!odd)
        sp_spr_cache_next(sp_iso_cache);
    list = SP_ISO_LIST(sp_iso_in);
    sp_spr_list_clear(list);
    order = sp_iso_orders[part >= 128];
    for (n = SP_ISO_MOVERS; n; --n, ++order) {
        t = &sp_iso_mine[*order];
        if (t->now.pic == SP_ISO_NONE)
            continue;
        if (t->find)
            sp_iso_cover(*order);
        sp_iso_sprites(*order, part, cam_x, cam_y, list);
    }

    frame_make(&sp_iso_frames[sp_iso_in], cam_x, cam_y);
    if (++sp_iso_in == SP_ISO_LISTS)
        sp_iso_in = 0;
    sp_iso_on = 1;
    intrinsic_di();
    ++sp_iso_ready;
    intrinsic_ei();
    SP_ISO_MMU_BACK;
}
