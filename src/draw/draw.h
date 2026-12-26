/*
 * draw.h - lines, arcs, ellipses, rectangle outlines and brush stamps drawn
 * through a plot callback.
 *
 * The functions only compute pixel positions; every pixel is drawn by
 * calling the caller's plot function, so the same code serves every Layer 2
 * mode and the ULA screen. The pixel_put functions of "layer2/layer2.h"
 * have this signature and can be passed directly: sp_l2_256_pixel_put,
 * sp_l2_320_pixel_put or sp_l2_640_pixel_put for a shape that is wholly
 * on the screen (they do not check positions), and their _clip forms
 * (sp_l2_256_pixel_put_clip and so on) for a shape that can leave the
 * screen (they skip positions off it).
 *
 * Checks: the functions check sizes, not positions. sp_draw_ellipse
 * returns SP_DRAW_EINVAL for a radius over SP_DRAW_ELLIPSE_RADIUS_MAX, and
 * a width, height, radius or count of 0 draws nothing. No function checks
 * a coordinate or clips: every position goes to plot, including positions
 * off the screen. Either the whole shape is on the screen, or the plot
 * function skips those positions.
 *
 * Each pixel of a line or rectangle is plotted once, so a plot function
 * that inverts pixels gives a clean result there. sp_draw_ellipse and
 * sp_draw_arc8 plot some pixels more than once, and sp_draw_brush plots a
 * position as often as the brush lists it.
 *
 * Coordinates are int16_t. Keep every coordinate, and every coordinate
 * plus or minus a size or radius, in -16384..16383. Sums are int16_t and
 * wrap around outside that type, so pixels are plotted in the wrong place.
 *
 * No function here changes an MMU slot. sp_draw_arc8 calls sp_draw_line8;
 * no other function here calls a library function.
 * The plot function is called from wherever these functions are linked, so
 * it must be callable from there (in the same bank or in main memory).
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_DRAW_H
#define SP_DRAW_H

#include <stdint.h>

/* Return values. */
#define SP_DRAW_OK      0
#define SP_DRAW_EINVAL  1   /* an argument is out of range */

/* Largest radius sp_draw_ellipse accepts (its 32-bit sums stay in range). */
#define SP_DRAW_ELLIPSE_RADIUS_MAX  400

/* Draws one pixel at (x, y) in colour. It must skip positions off the
 * screen, unless every shape it is given is wholly on the screen. */
typedef void (*sp_draw_plot_t)(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_draw_line
 * Draws a straight line from (x0, y0) to (x1, y1), both ends included,
 * with Bresenham's integer method, from (x0, y0). The error term starts at
 * half the longer axis length, rounded towards 0.
 * The distance between the ends must be at most 16383 on each axis.
 * Checks no argument.
 * MMU: none. Calls: none (only plot).
 */
void sp_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                  uint8_t colour, sp_draw_plot_t plot);

/*
 * sp_draw_ellipse
 * Draws the outline of an ellipse with centre (cx, cy), horizontal radius
 * rx and vertical radius ry, with the integer midpoint method. rx == ry
 * draws a circle. A radius of 0 draws nothing. Each position of the
 * quarter outline is plotted at (cx-x, cy-y), (cx-x, cy+y), (cx+x, cy+y),
 * (cx+x, cy-y) in that order, so positions on an axis are plotted twice.
 * rx, ry: 0-SP_DRAW_ELLIPSE_RADIUS_MAX.
 * Returns SP_DRAW_OK, or SP_DRAW_EINVAL (nothing drawn) if a radius is
 * too large.
 * MMU: none. Calls: none (only plot).
 */
uint8_t sp_draw_ellipse(int16_t cx, int16_t cy, uint16_t rx, uint16_t ry,
                        uint8_t colour, sp_draw_plot_t plot);

/*
 * sp_draw_rect
 * Draws the outline of a rectangle w pixels wide and h pixels high, with
 * its top left corner at (x, y). A width or height of 0 draws nothing.
 * That is its only check: x + w and y + h are not checked.
 * MMU: none. Calls: none (only plot).
 */
void sp_draw_rect(int16_t x, int16_t y, uint16_t w, uint16_t h,
                  uint8_t colour, sp_draw_plot_t plot);

/*
 * 8-bit versions for screens up to 256 pixels wide and 256 high: Layer 2
 * 256x192 and the ULA screen. Coordinates and sizes are uint8_t, and the
 * plot function takes no colour: it draws in its own colour. They check
 * nothing and do not clip: the caller keeps every position on the screen.
 * A coordinate past 255 wraps to 0.
 */

/* Draws one pixel at (x, y). Gets only positions the caller allows. */
typedef void (*sp_draw_plot8_t)(uint8_t x, uint8_t y);

/*
 * sp_draw_line8
 * As sp_draw_line, with 8-bit coordinates: the same pixels, in the same
 * order. Both ends must be on the screen; every pixel between them then is.
 * MMU: none. Calls: none (only plot).
 */
void sp_draw_line8(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, sp_draw_plot8_t plot);

/*
 * sp_draw_arc8
 * Draws a part of a circle from (x0, y0) to (x1, y1), both ends included,
 * as a chain of 1 to 64 lines with sp_draw_line8. angle is the turn from
 * the start to the end in 1/1024 of a circle, -768 to 768: positive turns
 * anticlockwise on the screen, negative clockwise. 0 draws a line. The
 * pixels where two lines meet are plotted twice.
 * Checks nothing: the whole arc must be on the screen.
 * MMU: none. Calls: sp_draw_line8, and plot.
 */
void sp_draw_arc8(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, int16_t angle, sp_draw_plot8_t plot);

/*
 * sp_draw_rect8
 * As sp_draw_rect, with 8-bit coordinates and sizes. w, h: 1-255, or 0 for
 * 256. x + w and y + h at most 256; past that the outline wraps to the
 * other edge.
 * MMU: none. Calls: none (only plot).
 */
void sp_draw_rect8(uint8_t x, uint8_t y, uint8_t w, uint8_t h, sp_draw_plot8_t plot);

/*
 * sp_draw_brush
 * Stamps a brush: plots (x + dx, y + dy) for each offset pair.
 * offsets: count pairs of signed bytes, dx then dy, so 2 * count bytes.
 * count: number of pairs, 0-65535. 0 draws nothing.
 * Checks no argument: it reads 2 * count bytes from offsets.
 * Pixels are plotted once per pair, so a brush that lists a position
 * twice plots it twice.
 * MMU: none. Calls: none (only plot).
 */
void sp_draw_brush(int16_t x, int16_t y, const int8_t *offsets, uint16_t count,
                   uint8_t colour, sp_draw_plot_t plot);

#endif
