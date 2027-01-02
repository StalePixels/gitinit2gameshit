#include <stdint.h>
#include "room/sp_room_inner.h"

static void animate(sp_room_char_t *c)
{
    const sp_room_move_t *m;

    SP_ROOM_MAP(c->figure);
    m = &sp_room_figure->move[(uint8_t)(c->action << 2) + c->facing];
    if (c->step >= m->count)
        c->step = 0;                /* it has turned, and has fewer steps this way */
    if (!c->left)
        c->left = (SP_ROOM_AT(const sp_room_step_t, m->steps_at) + c->step)->passes;
    if (--c->left)
        return;
    if (c->step + 1 != m->count)
        ++c->step;
    else if (m->flags & SP_ROOM_MOVE_REPEAT)
        c->step = 0;
    else
        c->playing = 0;
}

void sp_room_pass(void)
{
    static uint8_t n;
    sp_room_char_t *c = sp_room_cast;
    sp_room_way_t *w = sp_room_ways;
    SP_ROOM_KEEP;

    for (n = 0; n != SP_ROOM_CAST; ++n, ++c, ++w) {
        if (!c->figure)
            continue;
        animate(c);
        if (!c->walking)
            continue;
        c->x += w->step_x;
        w->sum_x += w->part_x;
        if (w->sum_x >= w->passes) {
            w->sum_x -= w->passes;
            ++c->x;
        }
        c->y += (uint8_t)w->step_y;
        w->sum_y += w->part_y;
        if (w->sum_y >= w->passes) {
            w->sum_y -= w->passes;
            ++c->y;
        }
        if (!--w->left)
            sp_room_leg(n);
    }
    SP_ROOM_BACK_;
}
