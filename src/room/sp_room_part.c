#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_part(uint8_t n)
{
    static sp_room_drawn_t d;
    const sp_room_part_t *p;
    uint8_t old0 = ZXN_READ_MMU0();
    SP_ROOM_KEEP;

    SP_ROOM_MAP(sp_room.data);
    p = SP_ROOM_AT(const sp_room_part_t, sp_room_data->parts_at) + n;
    d.mirror = 0;
    d.page = sp_room.data + p->pic.page;
    d.ofs = p->pic.ofs;
    d.w = p->pic.w;
    d.h = p->pic.h;
    d.x = d.box.x0 = p->x;
    d.box.x1 = p->x + p->pic.w - 1;
    d.y = d.box.y0 = p->y;
    d.box.y1 = p->y + p->pic.h - 1;
    sp_room_page = sp_room.clean;
    sp_room_paint(&d);
    ZXN_WRITE_MMU0(old0);
    SP_ROOM_BACK_;
    sp_room_change(&d.box);
}
