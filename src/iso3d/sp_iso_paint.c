#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

int16_t sp_iso_base_x, sp_iso_base_y;
uint8_t sp_iso_target;

static const uint8_t *put_from;     /* in MMU0 */
static uint8_t *put_to;             /* in MMU1 */
static uint8_t put_rows;
static uint16_t put_n, put_step;    /* pixels of a row, and from its end to the start of the next */

/* put_rows rows of put_n pixels to rows that are 256 apart. SP_ISO_CLEAR
 * leaves what is there. put_from is then at the next row. */
static void rows_put(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,(_put_rows)
    ex af,af
    ld a,#SP_ISO_CLEAR
    ld hl,(_put_from)
    ld de,(_put_to)
rows_put_row:
    push de
    ld bc,(_put_n)
    ldirx
    pop de
    inc d
    ld bc,(_put_step)
    add hl,bc
    ex af,af
    dec a
    jr z,rows_put_end
    ex af,af
    jp rows_put_row
rows_put_end:
    ld (_put_from),hl
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void rows_put(void)
{
    uint16_t n;

    for (; put_rows; --put_rows) {
        for (n = 0; n != put_n; ++n)
            if (*(put_from + n) != SP_ISO_CLEAR)
                put_to[n] = *(put_from + n);
        put_from += put_n + (int16_t)put_step;
        put_to += 256;
    }
}
 */

/* The same from right to left: put_from is the last pixel of the row. */
static void rows_put_mirror(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,(_put_rows)
    ex af,af
    ld a,#SP_ISO_CLEAR
    ld hl,(_put_from)
    ld de,(_put_to)
rows_mirror_row:
    push de
    ld bc,(_put_n)
    lddrx
    pop de
    inc d
    ld bc,(_put_step)
    add hl,bc
    ex af,af
    dec a
    jr z,rows_mirror_end
    ex af,af
    jp rows_mirror_row
rows_mirror_end:
    ld (_put_from),hl
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void rows_put_mirror(void)
{
    uint16_t n;

    for (; put_rows; --put_rows) {
        for (n = 0; n != put_n; ++n)
            if (*(put_from - n) != SP_ISO_CLEAR)
                put_to[n] = *(put_from - n);
        put_from += (int16_t)put_step - (int16_t)put_n;
        put_to += 256;
    }
}
 */

static void item_paint(const sp_iso_item_t *i)
{
    const sp_iso_pic_t *p;
    static int16_t x0, x1, y0, y1;
    static uint8_t y, left, mirror;
    static uint16_t at, w;
    uint8_t n;

    mirror = i->b.flags & SP_ISO_MIRROR;
    w = i->w;
    x0 = i->x;
    x1 = x0 + w;
    y0 = i->y;
    y1 = y0 + i->h;
    if (x0 < sp_iso_x0)
        x0 = sp_iso_x0;
    if (x1 > sp_iso_x1)
        x1 = sp_iso_x1;
    if (y0 < sp_iso_y0)
        y0 = sp_iso_y0;
    if (y1 > sp_iso_y1)
        y1 = sp_iso_y1;
    if (x0 >= x1 || y0 >= y1)
        return;
    p = &sp_iso.pics[i->b.pic];
    ZXN_WRITE_MMU0(p->page);
    put_n = (uint16_t)(x1 - x0);
    at = p->ofs + (uint16_t)(uint8_t)((uint8_t)y0 - (uint8_t)i->y) * i->w;
    if (mirror) {
        at += w - 1 - (uint8_t)((uint8_t)x0 - (uint8_t)i->x);
        put_step = w + put_n;
    } else {
        at += (uint8_t)((uint8_t)x0 - (uint8_t)i->x);
        put_step = w - put_n;
    }
    put_from = SP_PTR(at);
    y = (uint8_t)(y0 - sp_iso_base_y);
    left = (uint8_t)(y1 - y0);
    do {
        n = 32 - (y & 31);
        if (n > left)
            n = left;
        ZXN_WRITE_MMU1(sp_iso_target + (y >> 5));
        put_to = SP_PTR(0x2000 | (uint16_t)(y & 31) << 8 | (uint8_t)(x0 - sp_iso_base_x));
        put_rows = n;
        if (mirror)
            rows_put_mirror();
        else
            rows_put();
        y += n;
        left -= n;
    } while (left);
}

void sp_iso_paint(void)
{
    const uint8_t *order = SP_PTR(SP_ISO_ORDER);
    uint8_t n;

    for (n = sp_iso_items_n; n; --n, ++order)
        item_paint(SP_ISO_ITEM(*order));
}
