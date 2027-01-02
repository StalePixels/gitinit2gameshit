#include <stdint.h>
#include "room/sp_room_inner.h"

/* n passes for a distance: whole pixels in a pass, rounded down, and what is
 * left in parts of n. So the place is always the true one rounded down, which
 * is in a cell that sp_room_sees has looked at. */
static int16_t whole;
static uint16_t part;

static void share(int16_t distance, uint16_t n)
{
    uint16_t d;

    if (distance >= 0) {
        whole = (uint16_t)distance / n;
        part = (uint16_t)distance - (uint16_t)whole * n;
        return;
    }
    d = ((uint16_t)-distance + n - 1) / n;
    whole = -(int16_t)d;
    part = d * n - (uint16_t)-distance;
}

void sp_room_leg(uint8_t n)
{
    sp_room_way_t *w = &sp_room_ways[n];
    sp_room_char_t *c = &sp_room_cast[n];
    static int16_t dx, dy;
    static uint16_t ax, ay, passes, down;
    uint8_t facing;

    for (; w->at != w->count; ++w->at) {
        dx = w->x[w->at] - c->x;
        dy = (int16_t)w->y[w->at] - c->y;
        if (dx || dy)
            break;
    }
    if (w->at == w->count) {
        if (w->more && (w->goal_x != c->x || w->goal_y != c->y))
            sp_room_walk(n, w->goal_x, w->goal_y);
        else if (c->walking || c->action == SP_ROOM_WALK)
            sp_room_stop(n);
        else
            c->walking = 0;
        return;
    }
    ax = dx < 0 ? -dx : dx;
    ay = dy < 0 ? -dy : dy;
    passes = (ax + c->speed_x - 1) / c->speed_x;
    down = (ay + c->speed_y - 1) / c->speed_y;
    if (down > passes)
        passes = down;
    w->passes = w->left = passes;
    share(dx, passes);
    w->step_x = whole;
    w->part_x = part;
    share(dy, passes);
    w->step_y = whole;
    w->part_y = part;
    w->sum_x = w->sum_y = 0;
    if (ax >= ay)
        facing = dx < 0 ? SP_ROOM_LEFT : SP_ROOM_RIGHT;
    else
        facing = dy < 0 ? SP_ROOM_BACK : SP_ROOM_FRONT;
    if (c->action != SP_ROOM_WALK)
        sp_room_act(n, SP_ROOM_WALK, facing);
    c->facing = facing;             /* a walk that goes on keeps its step */
    c->walking = 1;
}
