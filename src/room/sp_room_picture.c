#include <stdint.h>
#include <string.h>
#include "room/sp_room_inner.h"

uint8_t sp_room_order[SP_ROOM_CAST];

static sp_room_drawn_t now[SP_ROOM_CAST];
static uint8_t again[SP_ROOM_CAST];         /* 1: draw this one */
static sp_room_side_t *side;
static uint8_t count;                       /* the characters after this many are not there */

static uint8_t touch(const sp_room_box_t *a, const sp_room_box_t *b)
{
    return a->x0 <= b->x1 && b->x0 <= a->x1 && a->y0 <= b->y1 && b->y0 <= a->y1;
}

/* Finds how each character is drawn now, which of them have changed since this
 * side was drawn, and the order from back to front. Who touches one that has
 * changed is drawn again too. */
void sp_room_find(void)
{
    static uint8_t i, j, n, more;
    sp_room_drawn_t *a, *b;

    count = 0;
    for (i = 0; i != SP_ROOM_CAST; ++i) {
        a = &now[i];
        b = &side->drawn[i];
        again[i] = 0;
        if (!sp_room_cast[i].figure && !b->on) {
            a->on = 0;
            continue;
        }
        count = i + 1;
        sp_room_look(i, a);
        again[i] = a->on != b->on || (a->on && (a->x != b->x || a->y != b->y || a->ofs != b->ofs
            || a->page != b->page || a->mirror != b->mirror || a->feet != b->feet));
    }
    for (i = 0; i != side->changes_n; ++i)
        for (j = 0; j != count; ++j)
            if (!again[j] && now[j].on && touch(&side->changes[i], &now[j].box))
                again[j] = 1;
    do {
        more = 0;
        for (i = 0; i != count; ++i) {
            if (again[i] || !now[i].on)
                continue;
            for (j = 0; j != count; ++j) {
                if (!again[j])
                    continue;
                if ((now[j].on && touch(&now[i].box, &now[j].box))
                    || (side->drawn[j].on && touch(&now[i].box, &side->drawn[j].box))) {
                    again[i] = more = 1;
                    break;
                }
            }
        }
    } while (more);
    for (i = 0; i != count; ++i) {
        n = now[i].feet;
        for (j = i; j && now[sp_room_order[j - 1]].feet > n; --j)
            sp_room_order[j] = sp_room_order[j - 1];
        sp_room_order[j] = i;
    }
}

/* Takes away what has changed: the clean picture comes back there. */
void sp_room_erase(void)
{
    static const sp_room_box_t all = { 0, 319, 0, 255 };
    uint8_t i;

    if (side->stale) {
        sp_room_copy(&all);
        side->stale = 0;
        side->changes_n = 0;
        return;
    }
    for (i = 0; i != side->changes_n; ++i)
        sp_room_copy(&side->changes[i]);
    side->changes_n = 0;
    for (i = 0; i != count; ++i)
        if (again[i] && side->drawn[i].on)
            sp_room_copy(&side->drawn[i].box);
}

/* Draws the characters from back to front, and after each one the scenery in
 * front of it. */
void sp_room_draw(void)
{
    static uint8_t i, n, k;
    const sp_room_shape_t *s;
    sp_room_drawn_t *d;

    for (i = 0; i != count; ++i) {
        n = sp_room_order[i];
        d = &now[n];
        if (!again[n] || !d->on)
            continue;
        sp_room_paint(d);
        SP_ROOM_MAP(sp_room.data);
        s = SP_ROOM_AT(const sp_room_shape_t, sp_room_data->shapes_at);
        for (k = sp_room_data->shapes; k; --k, ++s)
            if (s->base > d->feet && s->on && s->x <= d->box.x1)
                sp_room_cover(s, &d->box);
    }
    memcpy(side->drawn, now, sizeof(now));
}

void sp_room_picture(void)
{
    uint8_t old0, old1;
    SP_ROOM_KEEP;

    while (sp_room_ready)
        ;
    old0 = ZXN_READ_MMU0();
    old1 = ZXN_READ_MMU1();
    side = &sp_room_sides[sp_room_side];
    sp_room_page = SP_BANK16(sp_room.bank[sp_room_side]);
    sp_room_find();
    sp_room_erase();
    sp_room_draw();
    ZXN_WRITE_MMU0(old0);
    ZXN_WRITE_MMU1(old1);
    SP_ROOM_BACK_;
    sp_room_next = sp_room.bank[sp_room_side];
    sp_room_side ^= 1;
    sp_room_ready = 1;
}
