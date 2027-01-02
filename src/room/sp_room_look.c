#include <stdint.h>
#include "room/sp_room_inner.h"

void sp_room_look(uint8_t n, sp_room_drawn_t *d)
{
    const sp_room_char_t *c = &sp_room_cast[n];
    const sp_room_move_t *m;
    const sp_room_step_t *s;
    const sp_room_pic_t *p;
    static int16_t x, y;

    d->on = 0;
    if (!c->figure)
        return;
    SP_ROOM_MAP(c->figure);
    m = &sp_room_figure->move[(uint8_t)(c->action << 2) + c->facing];
    s = SP_ROOM_AT(const sp_room_step_t, m->steps_at) + c->step;
    p = SP_ROOM_AT(const sp_room_pic_t, sp_room_figure->pics_at) + s->pic;
    d->mirror = m->flags & SP_ROOM_MOVE_MIRROR;
    d->page = c->figure + p->page;
    d->ofs = p->ofs;
    d->w = p->w;
    d->h = p->h;
    x = c->x - (d->mirror ? (uint8_t)(p->w - 1 - p->left) : p->left);
    y = (int16_t)c->y - p->up;
    d->x = x;
    d->y = y;
    d->feet = c->y;
    d->box.x0 = x;
    d->box.x1 = x + p->w - 1;
    if (y > 255)
        return;
    d->box.y0 = y < 0 ? 0 : (uint8_t)y;
    y += p->h - 1;
    if (y < 0)
        return;
    d->box.y1 = y > 255 ? 255 : (uint8_t)y;
    d->on = sp_room_cut(&d->box, &sp_room_edge);
}
