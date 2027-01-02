#include <stdint.h>
#include <string.h>
#include "room/sp_room_inner.h"

/* The room's walk map has a bit for each cell. Make a byte of each. */
static void walk_open(void)
{
    static uint8_t row[5];
    static uint8_t y;
    uint16_t at = sp_room_data->walk_at;
    uint8_t *to = SP_PTR(SP_ROOM_WALK_MAP);
    uint8_t i, n, bits;

    for (y = 0; y != 64; ++y) {
        SP_ROOM_MAP(sp_room.data);
        memcpy(row, SP_ROOM_AT(uint8_t, at), 5);
        at += 5;
        sp_room_rows[y] = row[0] | row[1] | row[2] | row[3] | row[4];
        SP_ROOM_MAP(sp_room.work);
        for (i = 0; i != 5; ++i) {
            bits = row[i];
            for (n = 8; n; --n) {
                *to++ = bits & 0x80 ? 0xFF : 0;
                bits <<= 1;
            }
        }
        to += 24;
    }
}

void sp_room_scene(void)
{
    uint8_t n;
    SP_ROOM_KEEP;

    SP_ROOM_MAP(sp_room.data);
    sp_room_edge.x0 = 0;
    sp_room_edge.x1 = 319;
    sp_room_edge.y0 = sp_room_data->top;
    sp_room_edge.y1 = sp_room_data->last;
    walk_open();
    SP_ROOM_BACK_;
    for (n = 0; n != SP_ROOM_CAST; ++n)
        sp_room_stop(n);
    for (n = 0; n != 2; ++n) {
        memset(sp_room_sides[n].drawn, 0, sizeof(sp_room_sides[n].drawn));
        sp_room_sides[n].changes_n = 0;
        sp_room_sides[n].stale = 1;
    }
}
