#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_shape_set(uint8_t n, uint8_t on)
{
    static sp_room_box_t b;
    sp_room_shape_t *s;
    SP_ROOM_KEEP;

    SP_ROOM_MAP(sp_room.data);
    s = SP_ROOM_AT(sp_room_shape_t, sp_room_data->shapes_at) + n;
    if (s->on != on) {
        s->on = on;
        if (s->base) {                  /* who stands behind it shows in another way */
            b.x0 = s->x;
            b.x1 = s->x + s->w - 1;
            b.y0 = s->y;
            b.y1 = s->y + s->h - 1;
            sp_room_change(&b);
        }
    }
    SP_ROOM_BACK_;
}
