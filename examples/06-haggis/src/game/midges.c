/* A cloud of midges. Nobody can play the pipes in one. */
#include "../iso/iso.h"
#include "../shared.h"
#include "game.h"

#define REACH   11
#define END     AT(GLEN_COLUMNS * GLEN_CELL - 8)
#define BOTTOM  AT(GLEN_ROWS * GLEN_CELL - 8)

uint8_t midged;
static int16_t x, y;
static int8_t dx, dy;
static uint8_t passes;

void midges_start(void)
{
    x = AT(GLEN_MIDGES_X);
    y = AT(GLEN_MIDGES_Y);
    dx = -GLEN_MIDGES_SPEED;
    dy = -GLEN_MIDGES_SPEED * 2 / 3;
    midged = 0;
    iso_movers[MIDGES].palette = SET_MIDGES;
}

void midges_pass(void)
{
    uint8_t on;

    ++passes;
    if (x + dx < AT(8) || x + dx > END)
        dx = -dx;
    if (y + dy < AT(8) || y + dy > BOTTOM)
        dy = -dy;
    x += dx;
    y += dy;
    show(MIDGES, x, y, 14 + (passes >> 3 & 1), PIC_MIDGES + (passes & 1));
    on = state == PLAY && is_near(x, y, piper_x, piper_y, REACH);
    if (on && !midged)
        panel_say("MIDGES! NOBODY CAN PLAY IN THIS!");
    midged = on;
}
