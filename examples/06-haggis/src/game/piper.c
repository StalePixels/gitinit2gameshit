/* The piper: you. */
#include "input/input.h"
#include "../iso/iso.h"
#include "../shared.h"
#include "game.h"

#define SIZE AT(5)                  /* from his middle to his side */

int16_t piper_x, piper_y;
uint8_t tammy;

static uint8_t passes;
static uint8_t back;                /* 1 while you see his back */

void piper_start(void)
{
    piper_x = AT(GLEN_PIPER_X);
    piper_y = AT(GLEN_PIPER_Y);
    tammy = 1;
    back = 0;
    look(PIPER, 1);
}

/* A direction on the screen is a diagonal in the world: to the right is more x and less y. */
void piper_pass(uint8_t held)
{
    static const uint8_t walk[4] = { 0, 1, 0, 2 };
    int8_t across = 0, down = 0;
    int16_t dx, dy;
    uint8_t speed, pic, plays = held & SP_JOY_FIRE1 && !midged;

    if (held & SP_JOY_RIGHT)
        ++across;
    if (held & SP_JOY_LEFT)
        --across;
    if (held & SP_JOY_DOWN)
        ++down;
    if (held & SP_JOY_UP)
        --down;
    if (pipes && !plays)
        sound = midged ? SOUND_MIDGES : SOUND_SIGH;
    pipes = plays;

    speed = plays ? GLEN_PIPER_SLOW : GLEN_PIPER_SPEED;
    dx = (down + across) * speed;
    dy = (down - across) * speed;
    if (is_free(piper_x + dx, piper_y + dy, SIZE, HARD)) {
        piper_x += dx;
        piper_y += dy;
    } else if (is_free(piper_x + dx, piper_y, SIZE, HARD))      /* along the wall */
        piper_x += dx;
    else if (is_free(piper_x, piper_y + dy, SIZE, HARD))
        piper_y += dy;

    ++passes;
    look(PIPER, across);
    if (down)
        back = down < 0;
    else if (across)
        back = 0;
    if (!across && !down)
        pic = plays ? PIC_PIPER_PLAYS + (passes >> 2 & 1) : back ? PIC_PIPER_BACK : PIC_PIPER;
    else if (plays && !back)
        pic = PIC_PIPER_PLAYS + (passes >> 1 & 1);
    else
        pic = (back ? PIC_PIPER_BACK : PIC_PIPER) + walk[passes >> 1 & 3];
    show(PIPER, piper_x, piper_y, 0, pic);
    /* without his tammy, the same pixels have other colours: the blue ones are hair */
    iso_movers[PIPER].palette = tammy ? SET_PIPER : SET_BARE;
}
