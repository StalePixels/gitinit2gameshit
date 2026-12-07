#include <stdint.h>
#include "draw/draw.h"

/* Bresenham with the error term started at half the longer axis
 * (truncated towards 0) and compared without doubling. Pixels are plotted
 * from (x0, y0) to (x1, y1), one per step. */
void sp_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                  uint8_t colour, sp_draw_plot_t plot)
{
    int16_t dx, dy, sx, sy, err, e2;

    dx = x1 - x0;
    if (dx < 0) dx = -dx;
    dy = y1 - y0;
    if (dy < 0) dy = -dy;
    sx = x0 < x1 ? 1 : -1;
    sy = y0 < y1 ? 1 : -1;
    err = (dx > dy ? dx : -dy) / 2;

    for (;;) {
        plot(x0, y0, colour);
        if (x0 == x1 && y0 == y1)
            break;
        e2 = err;
        if (e2 > -dx) { err -= dy; x0 += sx; }
        if (e2 < dy) { err += dx; y0 += sy; }
    }
}
