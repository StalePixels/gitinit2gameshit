#include <stdint.h>
#include "room/sp_room_inner.h"

uint8_t sp_room_cut(sp_room_box_t *a, const sp_room_box_t *b)
{
    if (a->x0 < b->x0)
        a->x0 = b->x0;
    if (a->x1 > b->x1)
        a->x1 = b->x1;
    if (a->x0 > a->x1)
        return 0;
    if (a->y0 < b->y0)
        a->y0 = b->y0;
    if (a->y1 > b->y1)
        a->y1 = b->y1;
    return a->y0 <= a->y1;
}

void sp_room_change(const sp_room_box_t *b) __z88dk_fastcall
{
    sp_room_side_t *s = sp_room_sides;
    sp_room_box_t *last;
    uint8_t n;

    for (n = 2; n; --n, ++s) {
        if (s->changes_n != SP_ROOM_CHANGES) {
            s->changes[s->changes_n++] = *b;
            continue;
        }
        last = &s->changes[SP_ROOM_CHANGES - 1];    /* no room: one that holds both */
        if (last->x0 > b->x0)
            last->x0 = b->x0;
        if (last->x1 < b->x1)
            last->x1 = b->x1;
        if (last->y0 > b->y0)
            last->y0 = b->y0;
        if (last->y1 < b->y1)
            last->y1 = b->y1;
    }
}
