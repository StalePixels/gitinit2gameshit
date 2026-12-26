#include <stdint.h>
#include "draw/draw.h"

/* The arc is cut in half, and each half again, until the middle of a piece
 * is less than half a pixel from its chord. For a piece with the chord
 * (dx, dy) and the angle t, the middle of the arc is (-dy, dx) * tan(t/4) / 2
 * from the middle of the chord. Points are in 1/16 pixel, so that the pieces
 * meet on the arc and not on the pixels next to it. */

#define ARC_LEVELS  6

/* tangents[k]: the tangent of a quarter of the angle of a piece cut k times,
 * times 32768. The last entry is 0 and ends the cutting. */
static int32_t tangents[ARC_LEVELS + 1];
static sp_draw_plot8_t arc_plot;

static uint8_t pixel(int16_t v)
{
    return (uint8_t)((v + 8) >> 4);
}

static void piece(int16_t ax, int16_t ay, int16_t bx, int16_t by, const int32_t *tangent)
{
    int16_t ox, oy;

    if (*tangent) {
        ox = (int16_t)((*tangent * (ay - by)) >> 16);
        oy = (int16_t)((*tangent * (bx - ax)) >> 16);
        if (ox > 7 || ox < -7 || oy > 7 || oy < -7) {
            ox += (ax + bx) >> 1;
            oy += (ay + by) >> 1;
            ++tangent;
            piece(ax, ay, ox, oy, tangent);
            piece(ox, oy, bx, by, tangent);
            return;
        }
    }
    sp_draw_line8(pixel(ax), pixel(ay), pixel(bx), pixel(by), arc_plot);
}

void sp_draw_arc8(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, int16_t angle, sp_draw_plot8_t plot)
{
    int32_t t;
    int32_t *p = tangents + ARC_LEVELS;
    uint8_t k = ARC_LEVELS;

    /* The smallest piece has a quarter angle of angle / 128. It is so small
       that its tangent is the angle in radians: 2 * PI / 1024 / 128 * 32768,
       or 402 / 256, for each unit. The tangent of the double angle,
       2t / (1 - t * t), gives each larger piece. */
    t = ((int32_t)angle * 402) >> 8;
    for (;;) {
        *--p = t;
        if (--k == 0)
            break;
        t = (t << 16) / (32768L - ((t * t) >> 15));
    }
    arc_plot = plot;
    piece((int16_t)x0 << 4, (int16_t)y0 << 4, (int16_t)x1 << 4, (int16_t)y1 << 4, p);
}
