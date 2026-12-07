#include <stdint.h>
#include "draw/draw.h"

void sp_draw_brush(int16_t x, int16_t y, const int8_t *offsets, uint16_t count,
                   uint8_t colour, sp_draw_plot_t plot)
{
    int16_t dx, dy;

    while (count--) {
        /* Read both offsets before the call: argument order is not fixed. */
        dx = *offsets++;
        dy = *offsets++;
        plot(x + dx, y + dy, colour);
    }
}
