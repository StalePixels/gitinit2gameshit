#include <stdint.h>
#include "room/sp_room_inner.h"

/* 1 when the shape has the pixel. MMU2 and MMU3 have the room's data. */
static uint8_t has(const sp_room_shape_t *s, int16_t x, uint8_t y)
{
    const uint8_t *run;

    if (x < s->x || y < s->y)
        return 0;
    x -= s->x;
    y -= s->y;
    if ((uint16_t)x >= s->w || y >= s->h)
        return 0;
    if (!s->mask_at)
        return 1;
    run = SP_ROOM_AT(const uint8_t, *(SP_ROOM_AT(const uint16_t, s->mask_at) + (uint16_t)x));
    for (; *run; run += 2)
        if (y >= run[1] && (uint8_t)(y - run[1]) < run[0])
            return 1;
    return 0;
}

/* 1 when the character has a pixel there, or above and below it: between the
 * arm and the body, for example. */
static uint8_t stands(const sp_room_drawn_t *d, int16_t x, uint8_t y)
{
    const uint8_t *picture, *run;

    if (!d->on || x < d->box.x0 || x > d->box.x1 || y < d->box.y0 || y > d->box.y1)
        return 0;
    x -= d->x;
    if (d->mirror)
        x = d->w - 1 - x;
    y -= (uint8_t)d->y;
    SP_ROOM_MAP(d->page);
    picture = SP_PTR(SP_ROOM_DATA + d->ofs);
    run = picture + *((const uint16_t *)picture + (uint16_t)x);
    if (!*run || y < run[1])
        return 0;
    for (; *run; run += *run + 2)
        if (y < (uint8_t)(run[1] + *run))
            return 1;
    return 0;
}

uint8_t sp_room_at(int16_t x, uint8_t y)
{
    static sp_room_drawn_t d;
    static uint8_t found, base, n;
    const sp_room_shape_t *s;
    SP_ROOM_KEEP;

    found = SP_ROOM_NOTHING;
    base = 0;
    SP_ROOM_MAP(sp_room.data);
    s = SP_ROOM_AT(const sp_room_shape_t, sp_room_data->shapes_at);
    for (n = sp_room_data->shapes; n; --n, ++s)
        if (s->on && s->base >= base && has(s, x, y)) {
            found = s->name;
            base = s->base;
        }
    for (n = 0; n != SP_ROOM_CAST; ++n) {
        if (!sp_room_cast[n].figure || sp_room_cast[n].y < base)
            continue;                           /* behind what is there already */
        sp_room_look(n, &d);
        if (stands(&d, x, y)) {
            found = SP_ROOM_SOMEBODY | n;
            base = d.feet;
        }
    }
    SP_ROOM_BACK_;
    return found;
}
