#include <stdint.h>
#include "draw/draw.h"

/* sp_draw_rect with 8-bit coordinates and sizes; a width or height of 0 is 256. */
void sp_draw_rect8(uint8_t x, uint8_t y, uint8_t w, uint8_t h, sp_draw_plot8_t plot)
{
    uint8_t right, bottom, i;

    right = x + (uint8_t)(w - 1);
    bottom = y + (uint8_t)(h - 1);

    /* Top and bottom rows. */
    for (i = x; ; ++i) {
        plot(i, y);
        if (bottom != y)
            plot(i, bottom);
        if (i == right)
            break;
    }

    /* Left and right columns, without the corners already drawn. */
    if (bottom != y) {
        for (i = y + 1; i != bottom; ++i) {
            plot(x, i);
            if (right != x)
                plot(right, i);
        }
    }
}
