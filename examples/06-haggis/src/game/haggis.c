/* The wild haggis. Its legs are shorter on one side, so it can turn one way only. */
#include "../iso/iso.h"
#include "../shared.h"
#include "game.h"

#define SIZE    AT(4)
#define CLOSE   17                  /* units: it comes no nearer to the piper */
#define BACK    (3 * ISO_SECOND)    /* until there is another haggis for the one that Nessie had */
#define FASTEST 50
#define ROUND   8                   /* passes that it goes on after it meets something, before it turns to the noise */

static const int16_t places[GLEN_HAGGIS_COUNT][3] = { GLEN_HAGGIS_LIST };
static const uint8_t speeds[GLEN_HAGGIS_COUNT] = { GLEN_HAGGIS_SPEED_LIST };

/* The eight ways, clockwise as you look at the glen, in 1/16 of a step. */
static const int8_t way_x[8] = { 16, 11, 0, -11, -16, -11, 0, 11 };
static const int8_t way_y[8] = { 0, 11, 16, 11, 0, -11, -16, -11 };

haggis_t haggis[GLEN_HAGGIS_COUNT];
static uint8_t passes;

static void place(uint8_t n)
{
    haggis_t *h = haggis + n;

    h->x = AT(places[n][0]);
    h->y = AT(places[n][1]);
    h->mode = WILD;
    h->way = n * 3 & 7;
    h->wait = 15 + n;
    h->round = 0;
}

void haggis_start(void)
{
    uint8_t n;

    for (n = 0; n != GLEN_HAGGIS_COUNT; ++n) {
        place(n);
        iso_movers[HAGGIS + n].palette = SET_HAGGIS;
    }
}

void haggis_eaten(haggis_t *h)
{
    h->mode = GONE;
    h->wait = BACK;
}

/* The way from a haggis to the piper. */
static uint8_t way_to(int16_t dx, int16_t dy)
{
    int16_t x = dx < 0 ? -dx : dx, y = dy < 0 ? -dy : dy;
    uint8_t way;

    way = y > x << 1 ? 2 : x > y << 1 ? 0 : 1;      /* as if it is to more x and more y */
    if (dx < 0)
        way = 4 - way;
    if (dy < 0)
        way = -way & 7;
    return way;
}

static int16_t closer(int16_t from, int16_t to, int16_t step)
{
    if (from < to - step)
        return from + step;
    if (from > to + step)
        return from - step;
    return to;
}

static void penned_pass(haggis_t *h)
{
    h->x = closer(h->x, AT(GLEN_PEN_X + 8) + (h->slot & 1 ? AT(GLEN_PEN_XSIZE - 16) : 0), 26);
    h->y = closer(h->y, AT(GLEN_PEN_Y + 8) + (h->slot & 2 ? AT(GLEN_PEN_YSIZE - 16) : 0), 26);
}

/* WORKAROUND(z88dk mixed-sign-mul-operands): plain is a uint8_t speed. Times an int8_t, the product would lose its sign. */
static void walk(haggis_t *h, int16_t speed, uint8_t not)
{
    int16_t dx = way_x[h->way] * speed >> 4, dy = way_y[h->way] * speed >> 4;

    if (is_free(h->x + dx, h->y + dy, SIZE, not)) {
        h->x += dx;
        h->y += dy;
    } else {
        h->way = (h->way + 1) & 7;
        h->round = ROUND;
    }
}

void haggis_pass(void)
{
    static const uint8_t hop[8] = { 0, 2, 4, 5, 5, 4, 2, 0 };
    haggis_t *h = haggis;
    uint8_t n, speed, pic, high, step, off;

    ++passes;
    for (n = 0; n != GLEN_HAGGIS_COUNT; ++n, ++h) {
        if (h->mode == GONE) {
            hide(HAGGIS + n);
            if (!--h->wait)
                place(n);
            continue;
        }
        step = passes + (n << 1);
        pic = PIC_HAGGIS + (step >> 1 & 1);
        high = 0;
        if (h->mode == PENNED) {
            penned_pass(h);
            pic = PIC_HAGGIS_HAPPY;
            high = hop[step & 7];
        } else {
            speed = speeds[n] + (round_now - 1) * 3;
            if (speed > FASTEST)
                speed = FASTEST;
            h->mode = pipes && is_near(h->x, h->y, piper_x, piper_y, GLEN_PIPER_HEAR) ? FOLLOWS : WILD;
            if (h->mode == FOLLOWS) {
                if (h->round)
                    --h->round;         /* past the stone first */
                else {
                    off = way_to(piper_x - h->x, piper_y - h->y) - h->way & 7;
                    if (off > 1 && off < 7)     /* one step beside the noise is good enough */
                        h->way = (h->way + 1) & 7;
                }
                if (is_near(h->x, h->y, piper_x, piper_y, CLOSE)) {    /* it dances */
                    pic = PIC_HAGGIS_HAPPY;
                    high = hop[step & 7];
                } else
                    walk(h, speed, HARD);
                if (state == PLAY && h->x >= AT(GLEN_PEN_X) && h->x < AT(GLEN_PEN_X + GLEN_PEN_XSIZE)
                    && h->y >= AT(GLEN_PEN_Y) && h->y < AT(GLEN_PEN_Y + GLEN_PEN_YSIZE)) {
                    h->mode = PENNED;
                    h->slot = penned++;
                    if (++score > best)
                        best = score;
                    sound = SOUND_PEN;
                    panel_numbers();
                    panel_say("THAT'S A HAGGIS IN THE PEN!");
                }
            } else {
                if (!--h->wait) {
                    h->wait = 12 + (chance() & 15);
                    h->way = (h->way + 1) & 7;
                }
                walk(h, speed, HARD | PEN);
            }
        }
        look(HAGGIS + n, way_x[h->way] - way_y[h->way]);
        show(HAGGIS + n, h->x, h->y, high, pic);
    }
}
