#include <stdint.h>
#include "room/sp_room_inner.h"

static sp_room_way_t *way;
static int16_t at_x, to_x, cell_x;
static uint8_t at_y, to_y, cell_y;

static void corner(int16_t x, uint8_t y)
{
    if (way->count == SP_ROOM_POINTS) {
        way->more = 1;
        return;
    }
    way->x[way->count] = x;
    way->y[way->count] = y;
    ++way->count;
    at_x = x;
    at_y = y;
}

#define TRACE ((uint8_t **)SP_PTR(SP_ROOM_TRACE))

/* The path from `from` to `to` in the distances of the search, from its end.
 * Returns the number of its last cell, which is `from`. */
static uint8_t trace(const uint8_t *from, uint8_t *to)
{
    uint8_t **path = TRACE;
    uint8_t n = 0, v, left, right, up, down;
    uint8_t *cell = to;

    for (;;) {
        *path++ = cell;
        if (cell == from)
            return n;
        ++n;
        v = *cell - 1;
        up = *(cell - 64);
        down = *(cell + 64);
        if (up == v) {
            cell -= 64;
            continue;
        }
        if (down == v) {
            cell += 64;
            continue;
        }
        --v;
        left = *(cell - 1);
        right = *(cell + 1);
        if (left == v)
            --cell;
        else if (right == v)
            ++cell;
        else if (up && left && *(cell - 65) == v)
            cell -= 65;
        else if (up && right && *(cell - 63) == v)
            cell -= 63;
        else if (down && left && *(cell + 63) == v)
            cell += 63;
        else
            cell += 65;
    }
}

/* Cell n of the path: its middle, and for the last one the place itself. */
static void middle(uint8_t n)
{
    uint16_t cell;

    if (!n) {
        cell_x = to_x;
        cell_y = to_y;
        return;
    }
    cell = (uint16_t)(TRACE[n] - SP_PTR(SP_ROOM_FAR_MAP));
    cell_x = ((uint16_t)((uint8_t)cell & 63) << 3) + 4;
    cell_y = ((uint8_t)(cell >> 6) << 2) + 2;
}

/* The corners of the path: each time the furthest cell in a straight line. */
static void corners(uint8_t last)
{
    static uint8_t shut, open, n;

    while (!way->more) {
        shut = 0;
        open = last ? last - 1 : 0;
        middle(0);
        if (!open || sp_room_sees(at_x, at_y, cell_x, cell_y)) {
            corner(cell_x, cell_y);
            return;
        }
        while (open - shut > 1) {
            n = (uint8_t)(open + shut) >> 1;
            middle(n);
            if (sp_room_sees(at_x, at_y, cell_x, cell_y))
                open = n;
            else
                shut = n;
        }
        middle(open);
        corner(cell_x, cell_y);
        last = open;
    }
}

uint8_t sp_room_walk(uint8_t n, int16_t x, uint8_t y)
{
    sp_room_char_t *c = &sp_room_cast[n];
    static uint8_t *from;
    static uint8_t found;
    SP_ROOM_KEEP;

    way = &sp_room_ways[n];
    way->count = way->at = way->more = 0;
    way->goal_x = x;
    way->goal_y = y;
    SP_ROOM_MAP(sp_room.work);
    found = sp_room_near(c->x, c->y, SP_ROOM_WALK_MAP, 0);
    if (found) {
        from = sp_room_near_cell + (SP_ROOM_FAR_MAP - SP_ROOM_WALK_MAP);
        at_x = sp_room_near_x;
        at_y = sp_room_near_y;
        if (at_x != c->x || at_y != c->y)
            corner(at_x, at_y);                 /* first to where it can walk */
        sp_room_near(x, y, SP_ROOM_WALK_MAP, 0);
        to_x = sp_room_near_x;
        to_y = sp_room_near_y;
        if (sp_room_sees(at_x, at_y, to_x, to_y)) {
            corner(to_x, to_y);
        } else {
            sp_room_near_cell += SP_ROOM_FAR_MAP - SP_ROOM_WALK_MAP;
            sp_room_search(from, sp_room_near_cell);
            if (*sp_room_near_cell == 0xFF) {   /* no path goes there */
                sp_room_near(x, y, SP_ROOM_FAR_MAP, 0xFF);
                to_x = sp_room_near_x;
                to_y = sp_room_near_y;
            }
            corners(trace(from, sp_room_near_cell));
        }
    }
    SP_ROOM_BACK_;
    sp_room_leg(n);
    return c->walking;
}
