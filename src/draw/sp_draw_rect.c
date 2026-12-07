#include <stdint.h>
#include "draw/draw.h"

void sp_draw_rect(int16_t x, int16_t y, uint16_t w, uint16_t h,
                  uint8_t colour, sp_draw_plot_t plot)
{
    int16_t right, bottom, i;

    if (w == 0 || h == 0)
        return;

    right = x + (int16_t)(w - 1);
    bottom = y + (int16_t)(h - 1);

    /* Top and bottom rows. */
    for (i = x; ; ++i) {
        plot(i, y, colour);
        if (bottom != y)
            plot(i, bottom, colour);
        if (i == right)
            break;
    }

    /* Left and right columns, without the corners already drawn. */
    for (i = y + 1; i < bottom; ++i) {
        plot(x, i, colour);
        if (right != x)
            plot(right, i, colour);
    }
}
