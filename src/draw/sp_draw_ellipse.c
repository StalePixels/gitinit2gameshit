#include <stdint.h>
#include "draw/draw.h"

/* Plots the four mirror images of (x, y) in this order: (-x, -y), (-x, +y),
 * (+x, +y), (+x, -y). A position on an axis is plotted twice. */
static void plot4(int16_t cx, int16_t cy, int16_t x, int16_t y,
                  uint8_t colour, sp_draw_plot_t plot)
{
    plot(cx - x, cy - y, colour);
    plot(cx - x, cy + y, colour);
    plot(cx + x, cy + y, colour);
    plot(cx + x, cy - y, colour);
}

/*
 * Integer midpoint ellipse in two passes. The first pass starts at (rx, 0)
 * and steps y up while the slope is steeper than -1; the second starts at
 * (0, ry) and steps x up. Where the passes meet, some positions are
 * plotted by both. All sums are 32-bit; SP_DRAW_ELLIPSE_RADIUS_MAX keeps
 * them in range.
 */
uint8_t sp_draw_ellipse(int16_t cx, int16_t cy, uint16_t rx, uint16_t ry,
                        uint8_t colour, sp_draw_plot_t plot)
{
    int16_t x, y;
    int32_t x_change, y_change, error;
    int32_t two_a_sq, two_b_sq, stop_x, stop_y;

    if (rx > SP_DRAW_ELLIPSE_RADIUS_MAX || ry > SP_DRAW_ELLIPSE_RADIUS_MAX)
        return SP_DRAW_EINVAL;
    if (rx == 0 || ry == 0)
        return SP_DRAW_OK;

    two_a_sq = 2 * (int32_t)rx * rx;
    two_b_sq = 2 * (int32_t)ry * ry;

    /* First pass. */
    x = (int16_t)rx;
    y = 0;
    x_change = (int32_t)ry * ry * (1 - 2 * (int32_t)rx);
    y_change = (int32_t)rx * rx;
    error = 0;
    stop_x = two_b_sq * rx;
    stop_y = 0;
    while (stop_x >= stop_y) {
        plot4(cx, cy, x, y, colour, plot);
        ++y;
        stop_y += two_a_sq;
        error += y_change;
        y_change += two_a_sq;
        if ((error + x_change) + (error + x_change) > 0) {
            --x;
            stop_x -= two_b_sq;
            error += x_change;
            x_change += two_b_sq;
        }
    }

    /* Second pass. */
    x = 0;
    y = (int16_t)ry;
    x_change = (int32_t)ry * ry;
    y_change = (int32_t)rx * rx * (1 - 2 * (int32_t)ry);
    error = 0;
    stop_x = 0;
    stop_y = two_a_sq * ry;
    while (stop_x <= stop_y) {
        plot4(cx, cy, x, y, colour, plot);
        ++x;
        stop_x += two_b_sq;
        error += x_change;
        x_change += two_b_sq;
        if (2 * error + y_change > 0) {
            --y;
            stop_y -= two_a_sq;
            error += y_change;
            y_change += two_a_sq;
        }
    }
    return SP_DRAW_OK;
}
