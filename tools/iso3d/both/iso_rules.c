/* The rules: a walker goes round the area "walk" of the map. */
#include "iso.h"
#include "world.h"

#define STEP 2

#define RIGHT (WORLD_WALK_X + WORLD_WALK_XSIZE - WORLD_CELL)
#define DOWN  (WORLD_WALK_Y + WORLD_WALK_YSIZE - WORLD_CELL)

static const int16_t corners[4][2] = {
    { RIGHT, WORLD_WALK_Y }, { RIGHT, DOWN }, { WORLD_WALK_X, DOWN }, { WORLD_WALK_X, WORLD_WALK_Y }
};
static const int16_t *to;       /* the corner that it goes to */
static uint8_t left;            /* and how many come after it */

static void round_again(void)
{
    to = corners[0];
    left = 3;
}

void iso_rules_start(void)
{
    sp_iso_mover_t *m = iso_movers;

    m->x = WORLD_HERO_X;
    m->y = WORLD_HERO_Y;
    m->z = WORLD_HERO_Z;
    m->pic = PIC_WALKER;
    m->flags = 0;
    m->palette = 0;
    round_again();
}

static int16_t nearer(int16_t at, int16_t goal)
{
    return at < goal ? at + STEP : at > goal ? at - STEP : at;
}

void iso_rules(void)
{
    sp_iso_mover_t *m = iso_movers;
    int16_t x = to[0], y = to[1];

    if (m->x == x && m->y == y) {
        if (left) {
            --left;
            to += 2;
        } else
            round_again();
        return;
    }
    /* the picture looks to the right, which is more x or less y */
    m->flags = m->x > x || m->y < y ? SP_ISO_MIRROR : 0;
    m->x = nearer(m->x, x);
    m->y = nearer(m->y, y);
{follow_call}}
