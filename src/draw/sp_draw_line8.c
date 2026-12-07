#include <stdint.h>
#include "draw/draw.h"

/* sp_draw_line with 8-bit coordinates: the same pixels, in the same order. */
void sp_draw_line8(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, sp_draw_plot8_t plot)
{
    uint8_t dx, dy;
    int8_t sx, sy;
    int16_t err, e2;

    if (x0 < x1) { dx = x1 - x0; sx = 1; } else { dx = x0 - x1; sx = -1; }
    if (y0 < y1) { dy = y1 - y0; sy = 1; } else { dy = y0 - y1; sy = -1; }
    err = (dx > dy ? (int16_t)dx : -(int16_t)dy) / 2;

    for (;;) {
        plot(x0, y0);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = err;
        if (e2 > -(int16_t)dx) { err -= dy; x0 += sx; }
        if (e2 < (int16_t)dy) { err += dx; y0 += sy; }
    }
}
