# draw

Functions that draw lines, arcs, ellipses, rectangle outlines and brush stamps through a plot function that the caller gives.

Include the header with `-I` pointing at this repo's `src/` folder:

```c
#include "draw/draw.h"
```

## Hardware

None. The functions only calculate pixel positions. Every pixel is drawn by a call to the caller's plot function, so the same code works for every Layer 2 mode and for the ULA screen.

## The plot function

```c
typedef void (*sp_draw_plot_t)(int16_t x, int16_t y, uint8_t colour);
```

The plot function draws one pixel at (`x`, `y`) in `colour`. The pixel_put functions of the `layer2` folder have this type and can be passed directly:

- For a shape that is wholly on the screen, pass `sp_l2_256_pixel_put`, `sp_l2_320_pixel_put` or `sp_l2_640_pixel_put`. They do not check positions.
- For a shape that can leave the screen, pass `sp_l2_256_pixel_put_clip`, `sp_l2_320_pixel_put_clip` or `sp_l2_640_pixel_put_clip`. They skip positions off the screen.

## Checks and the caller

The draw functions check sizes, not positions. `sp_draw_ellipse` returns `SP_DRAW_EINVAL` and draws nothing when a radius is greater than `SP_DRAW_ELLIPSE_RADIUS_MAX`. A width, height, radius or count of 0 draws nothing, except in `sp_draw_rect8`, where a width or height of 0 is 256.

No function checks a coordinate or clips. Each one passes every position to the plot function, including positions off the screen. Either the whole shape is on the screen, or the plot function skips the positions off it: the pixel_put_clip functions of the `layer2` folder do, so the draw functions can take any position when they plot through them.

Keep every coordinate in -16384..16383. This also applies to a coordinate plus or minus a size or radius. The functions add coordinates as `int16_t`, and a sum outside that type wraps around, so pixels are plotted in the wrong place.

## Rules for the caller

- Each pixel of a line or rectangle is plotted once, so a plot function that inverts pixels gives a clean result there. `sp_draw_ellipse` and `sp_draw_arc8` plot some pixels more than once; see their sections.
- No function changes an MMU slot. `sp_draw_arc8` calls `sp_draw_line8`, so that function must be in the same bank or in main memory. The other functions call no library function. The plot function is called from wherever these functions are linked, so it must be in the same bank or in main memory.

## The 8-bit functions

```c
typedef void (*sp_draw_plot8_t)(uint8_t x, uint8_t y);
```

`sp_draw_line8`, `sp_draw_arc8` and `sp_draw_rect8` are for screens up to 256 pixels wide and 256 high: Layer 2 256x192 and the ULA screen. Their coordinates and sizes are `uint8_t`, and their plot function takes no colour, so it draws in its own colour. A program that knows its screen calls these, and its own plot function gets each pixel with no conversion between types.

They check nothing and do not clip. The caller keeps every position on the screen, so the plot function does not have to check positions. A coordinate past 255 wraps to 0.

Return values: `SP_DRAW_OK` (0) and `SP_DRAW_EINVAL` (1, an argument is out of range).

`SP_DRAW_ELLIPSE_RADIUS_MAX` (400) is the largest radius `sp_draw_ellipse` accepts. Above it, the 32-bit sums inside the function could overflow.

## sp_draw_line

```c
void sp_draw_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                  uint8_t colour, sp_draw_plot_t plot);
```

Draws a straight line from (`x0`, `y0`) to (`x1`, `y1`), including both ends, with Bresenham's integer method. It plots `max(|x1-x0|, |y1-y0|) + 1` pixels, in order from (`x0`, `y0`). The error term starts at half the longer axis length, rounded towards 0 (for a steeper line, minus half the Y length). Each step moves X when the error is greater than `-|x1-x0|` and moves Y when it is less than `|y1-y0|`, both tested on the error before the step. Where a line passes exactly between two pixels, this rule picks one of them, so the same ends always give the same pixels. Swapping the ends can give a different line.

The function checks no argument. The caller keeps the ends in range.

**Arguments**
- `x0`, `y0`: first end.
- `x1`, `y1`: second end. The distance between the ends must be at most 16383 on each axis.
- `colour`: passed to `plot` unchanged.
- `plot`: the plot function.

**Returns** nothing.

**Changes** nothing.

**Calls** none. It calls only `plot`.

**Since** `0.1.0`

## sp_draw_ellipse

```c
uint8_t sp_draw_ellipse(int16_t cx, int16_t cy, uint16_t rx, uint16_t ry,
                        uint8_t colour, sp_draw_plot_t plot);
```

Draws the outline of an ellipse with the integer midpoint method. When `rx` equals `ry` it draws a circle. When either radius is 0 it draws nothing.

It works in two passes over one quarter of the outline, and for each position (x, y) of the quarter it calls `plot` four times, in this order: (`cx - x`, `cy - y`), (`cx - x`, `cy + y`), (`cx + x`, `cy + y`), (`cx + x`, `cy - y`). The first pass starts at (`rx`, 0) and steps y up by one while the outline is steeper than 45 degrees, moving x in when the midpoint error is positive. The second pass starts at (0, `ry`) and steps x up by one while the outline is flatter, moving y in. So a position on an axis gets the same pixel plotted twice, and positions where the two passes meet can be plotted again. A `plot` function that inverts pixels is not suited to this function.

**Arguments**
- `cx`, `cy`: centre.
- `rx`: horizontal radius, 0-`SP_DRAW_ELLIPSE_RADIUS_MAX`. 0 draws nothing.
- `ry`: vertical radius, 0-`SP_DRAW_ELLIPSE_RADIUS_MAX`. 0 draws nothing.
- `colour`: passed to `plot` unchanged.
- `plot`: the plot function.

**Returns** `SP_DRAW_OK`, or `SP_DRAW_EINVAL` if a radius is greater than `SP_DRAW_ELLIPSE_RADIUS_MAX`. In that case nothing is drawn.

**Changes** nothing.

**Calls** none. It calls only `plot`.

**Since** `0.1.0`

## sp_draw_rect

```c
void sp_draw_rect(int16_t x, int16_t y, uint16_t w, uint16_t h,
                  uint8_t colour, sp_draw_plot_t plot);
```

Draws the outline of a rectangle `w` pixels wide and `h` pixels high, with its top left corner at (`x`, `y`). The function checks only for a width or height of 0. It does not check the corner or that `x + w` and `y + h` stay in range.

**Arguments**
- `x`, `y`: top left corner.
- `w`, `h`: width and height in pixels. 0 draws nothing.
- `colour`: passed to `plot` unchanged.
- `plot`: the plot function.

**Returns** nothing.

**Changes** nothing.

**Calls** none. It calls only `plot`.

**Since** `0.1.0`

## sp_draw_line8

```c
void sp_draw_line8(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, sp_draw_plot8_t plot);
```

Draws the same pixels as `sp_draw_line`, in the same order, with 8-bit coordinates. When both ends are on the screen, every pixel between them is too. The function checks no argument.

**Arguments**
- `x0`, `y0`: the start, plotted first.
- `x1`, `y1`: the end, plotted last.
- `plot`: the plot function.

**Returns** nothing.

**Changes** nothing.

**Calls** none. It calls only `plot`.

**Since** `0.1.0`

## sp_draw_arc8

```c
void sp_draw_arc8(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, int16_t angle, sp_draw_plot8_t plot);
```

Draws a part of a circle from (`x0`, `y0`) to (`x1`, `y1`), including both ends. The two ends and the angle give the circle, so the caller needs no centre and no radius.

The function cuts the arc into 1 to 64 pieces and draws each piece with `sp_draw_line8`. It cuts a piece in half until the middle of the piece is less than half a pixel from its chord on both axes. The pixel where two pieces meet is plotted twice, so a `plot` function that inverts pixels is not suited to this function.

The function checks no argument. The caller keeps the whole arc on the screen, not only its ends: an arc of half a circle goes half the distance between its ends away from the line between them.

**Arguments**
- `x0`, `y0`: the start, plotted first.
- `x1`, `y1`: the end, plotted last.
- `angle`: the turn from the start to the end, in 1/1024 of a circle, -768 to 768. 256 is a quarter of a circle. A positive angle turns anticlockwise on the screen, a negative angle clockwise. 0 draws a straight line.
- `plot`: the plot function.

**Returns** nothing.

**Changes** nothing.

**Calls** `sp_draw_line8`. It also calls `plot`.

**Since** `0.3.1`

## sp_draw_rect8

```c
void sp_draw_rect8(uint8_t x, uint8_t y, uint8_t w, uint8_t h, sp_draw_plot8_t plot);
```

Draws the same outline as `sp_draw_rect`, with 8-bit coordinates and sizes. Each pixel is plotted once. The function checks no argument.

**Arguments**
- `x`, `y`: top left corner.
- `w`, `h`: width and height in pixels, 1-255, or 0 for 256. Keep `x + w` and `y + h` at most 256; past that, the outline wraps to the other edge.
- `plot`: the plot function.

**Returns** nothing.

**Changes** nothing.

**Calls** none. It calls only `plot`.

**Since** `0.1.0`

## sp_draw_brush

```c
void sp_draw_brush(int16_t x, int16_t y, const int8_t *offsets, uint16_t count,
                   uint8_t colour, sp_draw_plot_t plot);
```

Stamps a brush: it plots (`x + dx`, `y + dy`) for each pair of offsets. If a brush lists a position twice, that position is plotted twice. The function checks no argument. It reads `2 * count` bytes from `offsets`, whatever they hold.

**Arguments**
- `x`, `y`: the brush origin.
- `offsets`: `count` pairs of signed bytes, `dx` then `dy`, so `2 * count` bytes. Each offset is -128..127.
- `count`: number of pairs, 0-65535. 0 draws nothing.
- `colour`: passed to `plot` unchanged.
- `plot`: the plot function.

**Returns** nothing.

**Changes** nothing.

**Calls** none. It calls only `plot`.

**Since** `0.1.0`
