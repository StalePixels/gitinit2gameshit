#include <stdint.h>
#include "iso3d/sp_iso_inner.h"
#include "dma/dma.h"

/* A fixed scene has two Layer 2 pictures. A change is drawn on the one that
 * does not show, and the next sp_iso_picture shows it. The other then misses
 * that change: it gets the same rectangles before the next one. */

uint8_t sp_iso_front;

static sp_iso_rect_t missed[SP_ISO_RECTS];      /* what the picture that does not show misses */
static uint8_t missed_n;

static void whole(sp_iso_rect_t *r)
{
    r->x = sp_iso.cam_x;
    r->y = sp_iso.cam_y;
    r->w = sp_iso.win_w;
    r->h = sp_iso.win_h;
}

/* The part of r that is in the window. Returns 0 when there is none. */
static uint8_t clip(const sp_iso_rect_t *r)
{
    sp_iso_x0 = r->x;
    sp_iso_y0 = r->y;
    sp_iso_x1 = r->x + r->w;
    sp_iso_y1 = r->y + r->h;
    if (sp_iso_x0 < sp_iso.cam_x)
        sp_iso_x0 = sp_iso.cam_x;
    if (sp_iso_y0 < sp_iso.cam_y)
        sp_iso_y0 = sp_iso.cam_y;
    if (sp_iso_x1 > sp_iso.cam_x + (int16_t)sp_iso.win_w)
        sp_iso_x1 = sp_iso.cam_x + (int16_t)sp_iso.win_w;
    if (sp_iso_y1 > sp_iso.cam_y + sp_iso.win_h)
        sp_iso_y1 = sp_iso.cam_y + sp_iso.win_h;
    return sp_iso_x0 < sp_iso_x1 && sp_iso_y0 < sp_iso_y1;
}

/* The rectangle from the picture that shows to the other. */
static void rect_copy(uint8_t from, uint8_t to)
{
    uint8_t x = (uint8_t)(sp_iso_x0 - sp_iso_base_x), y = (uint8_t)(sp_iso_y0 - sp_iso_base_y);
    uint16_t at, n = (uint16_t)(sp_iso_x1 - sp_iso_x0);
    uint8_t rows = (uint8_t)(sp_iso_y1 - sp_iso_y0);

    for (; rows; --rows, ++y) {
        ZXN_WRITE_MMU0(from + (y >> 5));
        ZXN_WRITE_MMU1(to + (y >> 5));
        at = (uint16_t)(y & 31) << 8 | x;
        sp_dma_copy(SP_PTR(at), SP_PTR(0x2000 | at), n);
    }
}

/* The blocks of the whole window stay gathered: sp_iso_cover reads them. */
static void gather_all(void)
{
    sp_iso_rect_t r;

    whole(&r);
    clip(&r);
    sp_iso_gather();
}

/* Draws the n rectangles on sp_iso_target. */
static void draw(const sp_iso_rect_t *r, uint8_t n)
{
    for (; n; --n, ++r)
        if (clip(r)) {
            sp_iso_fill();
            sp_iso_paint();
        }
}

void sp_iso_background(void)
{
    uint8_t n, from;

    if (!sp_iso_rects_n)
        return;
    if (sp_iso_rects_n > SP_ISO_RECTS) {
        whole(sp_iso_rects);
        sp_iso_rects_n = 1;
    }
    sp_iso_base_x = sp_iso.cam_x - sp_iso.win_x;
    sp_iso_base_y = sp_iso.cam_y - sp_iso.win_y;
    from = sp_iso.bank[sp_iso_front];
    if (sp_iso_on) {
        while (sp_iso_shown != from)
            ;
        sp_iso_front ^= 1;
        sp_iso_target = sp_iso.bank[sp_iso_front] << 1;
        for (n = 0; n != missed_n; ++n)
            if (clip(missed + n))
                rect_copy(from << 1, sp_iso_target);
        for (n = 0; n != sp_iso_rects_n; ++n)
            missed[n] = sp_iso_rects[n];
        missed_n = sp_iso_rects_n;
    }
    gather_all();
    draw(sp_iso_rects, sp_iso_rects_n);
    sp_iso_rects_n = 0;
    for (n = 0; n != SP_ISO_MOVERS; ++n)
        sp_iso_mine[n].find = 1;
}

void sp_iso_scene(void)
{
    SP_ISO_MMU_KEEP;

    ZXN_WRITE_MMU2(sp_iso.work);
    sp_iso_forget();
    sp_iso_mode = SP_ISO_MODE_FIXED;
    sp_iso_base_x = sp_iso.cam_x - sp_iso.win_x;
    sp_iso_base_y = sp_iso.cam_y - sp_iso.win_y;
    sp_iso_front ^= 1;
    sp_iso_target = sp_iso.bank[sp_iso_front] << 1;
    whole(missed);
    missed_n = 1;
    gather_all();
    draw(missed, 1);
    SP_ISO_MMU_BACK;
}
