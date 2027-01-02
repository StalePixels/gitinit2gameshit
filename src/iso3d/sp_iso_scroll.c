#include <stdint.h>
#include <intrinsic.h>
#include "iso3d/sp_iso_inner.h"
#include "layer2/layer2.h"

/* A scrolling scene shows one Layer 2 picture, and the ring of the layer2
 * folder says which cells of 8x8 pixels come in. The cells are put together
 * to rectangles, because the blocks are larger than a cell.
 *
 * The ring is larger than the window. It holds all that the window can show on
 * its way through a pass, and some cells more, so that most strips come in
 * before they show. Those are drawn one for each picture. */

/* The ring counts from 0. Added to a place on the picture of the world: a
 * multiple of 256, and one of 192. */
#define RING_X  16384
#define RING_Y  15360

/* The most that one call of blocks covers. A strip of THIN pixels goes the
 * whole way: it has no more blocks than such a part. */
#define CHUNK_W 128
#define CHUNK_H 64
#define THIN    16

int16_t sp_iso_cam_from_x, sp_iso_cam_from_y, sp_iso_cam_to_x, sp_iso_cam_to_y;

typedef struct { uint16_t x0, x1, y0, y1; } cells_t;    /* cells. x1 and y1 are after the last */
#define AREAS 6

static sp_l2_ring_t ring;
static uint8_t room_x, room_y;  /* how far the window can go in a pass */
static uint8_t lead_x, lead_y;  /* how far the ring begins before it */
/* WORKAROUND(z88dk #3217): the plain form is  static cells_t areas[AREAS];
 * z80asm warns of an integer range where the high byte of the address of an
 * array in a bank is taken. */
static cells_t areas_room[AREAS];
static cells_t *areas = areas_room;
static uint8_t areas_n;
static cells_t run;             /* the cells of a row that came in up to now */

/* Puts the run under an area of the same width, or starts a new area. */
static void run_end(void)
{
    cells_t *a = areas;
    uint8_t n;

    if (run.x0 == run.x1)
        return;
    for (n = areas_n; n; --n, ++a)
        if (a->x0 == run.x0 && a->x1 == run.x1 && a->y1 == run.y0) {
            ++a->y1;
            return;
        }
    *a = run;
    ++areas_n;
}

static void cell(uint16_t column, uint16_t row, uint16_t x, uint8_t y)
{
    (void)x;
    (void)y;
    if (column != run.x1 || row != run.y0) {
        run_end();
        run.x0 = column;
        run.y0 = row;
        run.y1 = row + 1;
    }
    run.x1 = column + 1;
}

/* Draws pixels x0 to x1 and y0 to y1 of the ring's world, in parts that do
 * not go over an edge of Layer 2. */
static void area_draw(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
    static uint16_t x, xe, ye;
    static uint8_t ly, chunk_h;
    static uint16_t chunk_w;
    uint8_t n;

    chunk_h = x1 - x0 > THIN ? CHUNK_H : 192;
    chunk_w = y1 - y0 > THIN ? CHUNK_W : 256;
    for (; y0 < y1; y0 = ye) {
        ly = (uint8_t)(y0 % 192);
        n = 192 - ly;
        ye = y0 + (n < chunk_h ? n : chunk_h);
        if (ye > y1)
            ye = y1;
        sp_iso_y0 = y0 - RING_Y;
        sp_iso_y1 = ye - RING_Y;
        sp_iso_base_y = sp_iso_y0 - ly;
        for (x = x0; x < x1; x = xe) {
            xe = (x & (uint16_t)~(chunk_w - 1)) + chunk_w;
            if (xe > x1)
                xe = x1;
            sp_iso_x0 = x - RING_X;
            sp_iso_x1 = xe - RING_X;
            sp_iso_base_x = sp_iso_x0 - (uint8_t)x;
            sp_iso_gather();
            sp_iso_fill();
            sp_iso_paint();
        }
    }
}

/* Draws the last area of the list. */
void sp_iso_ring_more(void)
{
    const cells_t *a = areas;

    if (!areas_n)
        return;
    a += --areas_n;
    area_draw(a->x0 << 3, a->y0 << 3, a->x1 << 3, a->y1 << 3);
}

static void areas_draw(void)
{
    while (areas_n)
        sp_iso_ring_more();
}

/* Draws the areas that the window can show in this pass. x, y: where it is at
 * its leftmost and highest. The other end is as far from there as the sum of
 * both ends says. */
static void areas_draw_seen(int16_t x, int16_t y)
{
    static uint16_t x0, x1, y0, y1;
    cells_t *a = areas;
    uint8_t n, keep = 0;

    x0 = (uint16_t)(x + RING_X) >> 3;
    x1 = (uint16_t)(sp_iso_cam_from_x + sp_iso_cam_to_x - x + RING_X + sp_iso.win_w + 7) >> 3;
    y0 = (uint16_t)(y + RING_Y) >> 3;
    y1 = (uint16_t)(sp_iso_cam_from_y + sp_iso_cam_to_y - y + RING_Y + sp_iso.win_h + 7) >> 3;
    for (n = areas_n; n; --n, ++a) {
        if (a->x0 < x1 && a->x1 > x0 && a->y0 < y1 && a->y1 > y0)
            area_draw(a->x0 << 3, a->y0 << 3, a->x1 << 3, a->y1 << 3);
        else {
            if (a != areas + keep)
                *(areas + keep) = *a;
            ++keep;
        }
    }
    areas_n = keep;
}

/* 1: the window at x, y of the picture of the world shows no cell that the
 * ring at to_x, to_y draws on. */
static uint8_t apart(int16_t x, int16_t y, int16_t to_x, int16_t to_y)
{
    int16_t a, b;

    a = x < to_x ? x : to_x;
    b = x + (int16_t)sp_iso.win_w;
    if (b < to_x + (int16_t)ring.width)
        b = to_x + (int16_t)ring.width;
    if (((b + 7) & ~7) - (a & ~7) > 256)
        return 0;
    a = y < to_y ? y : to_y;
    b = y + sp_iso.win_h;
    if (b < to_y + ring.height)
        b = to_y + ring.height;
    return ((b + 7) & ~7) - (a & ~7) <= 192;
}

/* Waits until no picture that shows or waits has a cell that is drawn on.
 * Returns 0 when that cannot be: the program is late, and the window has gone
 * too far since the picture that shows. */
static uint8_t wait_apart(int16_t to_x, int16_t to_y)
{
    const sp_iso_frame_t *f;
    uint8_t n, i, good, left;

    for (;;) {
        intrinsic_di();
        n = sp_iso_ready;
        i = sp_iso_out;
        intrinsic_ei();
        left = n;
        good = 1;
        for (++n, i = i ? i - 1 : SP_ISO_LISTS - 1; n; --n) {
            f = &sp_iso_frames[i];
            if (!apart(f->cam_x, f->cam_y, to_x, to_y))
                good = 0;
            i = i == SP_ISO_LISTS - 1 ? 0 : i + 1;
        }
        if (good || !left)
            return good;
    }
}

void sp_iso_ring_to(void)
{
    int16_t x = sp_iso_cam_from_x < sp_iso_cam_to_x ? sp_iso_cam_from_x : sp_iso_cam_to_x;
    int16_t y = sp_iso_cam_from_y < sp_iso_cam_to_y ? sp_iso_cam_from_y : sp_iso_cam_to_y;

    areas_draw();                       /* from the last move */
    if ((uint16_t)(x + RING_X - lead_x) == ring.x && (uint16_t)(y + RING_Y - lead_y) == ring.y)
        return;
    if (!wait_apart(x - lead_x, y - lead_y)) {
        sp_iso_cam_from_x = sp_iso_cam_to_x;
        sp_iso_cam_from_y = sp_iso_cam_to_y;
        sp_iso_ring_new();
        return;
    }
    run.x0 = run.x1 = 0;
    sp_l2_256_ring_move(&ring, (uint16_t)(x + RING_X - lead_x), (uint16_t)(y + RING_Y - lead_y));
    run_end();
    areas_draw_seen(x, y);
}

void sp_iso_ring_again(const sp_iso_rect_t *r)
{
    uint16_t x0 = r->x + RING_X, y0 = r->y + RING_Y, x1 = x0 + r->w, y1 = y0 + r->h;
    uint16_t a;

    a = ring.x & 0xFFF8;
    if (x0 < a)
        x0 = a;
    a = (ring.x + ring.width + 7) & 0xFFF8;
    if (x1 > a)
        x1 = a;
    a = ring.y & 0xFFF8;
    if (y0 < a)
        y0 = a;
    a = (ring.y + ring.height + 7) & 0xFFF8;
    if (y1 > a)
        y1 = a;
    if (x0 < x1)
        area_draw(x0, y0, x1, y1);
}

uint8_t sp_iso_ring_far(void)
{
    int16_t x = sp_iso_cam_to_x - sp_iso_cam_from_x, y = sp_iso_cam_to_y - sp_iso_cam_from_y;

    return x > room_x || x < -(int16_t)room_x || y > room_y || y < -(int16_t)room_y;
}

void sp_iso_ring_new(void)
{
    room_x = (uint8_t)(248 - sp_iso.win_w) >> 1;
    room_y = (uint8_t)(184 - sp_iso.win_h) >> 1;
    lead_x = room_x >> 1;
    lead_y = room_y >> 1;
    ring.width = sp_iso.win_w + room_x + lead_x;
    ring.height = sp_iso.win_h + room_y + lead_y;
    ring.cell = cell;
    sp_iso_front ^= 1;
    sp_iso_target = sp_iso.bank[sp_iso_front] << 1;
    areas_n = 0;
    run.x0 = run.x1 = 0;
    sp_l2_256_ring_start(&ring, (uint16_t)(sp_iso_cam_from_x + RING_X - lead_x), (uint16_t)(sp_iso_cam_from_y + RING_Y - lead_y));
    run_end();
    areas_draw();
}

void sp_iso_scroll(void)
{
    SP_ISO_MMU_KEEP;

    ZXN_WRITE_MMU2(sp_iso.work);
    sp_iso_forget();
    sp_iso_mode = SP_ISO_MODE_SCROLL;
    sp_iso_cam_from_x = sp_iso_cam_to_x = sp_iso.cam_x;
    sp_iso_cam_from_y = sp_iso_cam_to_y = sp_iso.cam_y;
    sp_iso_ring_new();
    SP_ISO_MMU_BACK;
}
