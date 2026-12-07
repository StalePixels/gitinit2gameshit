/* Drawing code for bank ART_BANK. It runs at 0xC000 and calls the plot
 * function and sp_l2_256_clear in main memory.
 */
#include <stdint.h>

#include "layer2/layer2.h"
#include "draw/draw.h"
#include "art.h"

/* Both ends are mouse positions, which sp_mouse_read keeps on the
 * screen, so the whole line is on it: the unchecked plot function. */
void *art_line(void)
{
    sp_draw_line(art_cmd.x0, art_cmd.y0, art_cmd.x1, art_cmd.y1,
                 art_cmd.colour, sp_l2_256_pixel_put);
    return 0;
}

/* The ellipse is round the mouse, so it can go off the screen near an
 * edge: its plot function is the _clip form, which skips those pixels. */
void *art_ellipse(void)
{
    sp_draw_ellipse(art_cmd.x0, art_cmd.y0, art_cmd.rx, art_cmd.ry,
                    art_cmd.colour, sp_l2_256_pixel_put_clip);
    return 0;
}

void *art_clear(void)
{
    sp_l2_256_clear(0);
    return 0;
}
