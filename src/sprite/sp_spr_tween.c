#include "sprite/sprite.h"

/* Step i of n is at start + delta * i / n, so the steps are even along
 * both axes and step n is the end point. */
int8_t sp_spr_tween(uint8_t slot, uint8_t pattern, uint8_t flags, uint8_t ext,
                    int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t step,
                    sp_spr_tween_fn_t each, void *user)
{
    int16_t dx = x2 - x1;
    int16_t dy = y2 - y1;
    uint16_t dist;
    uint16_t n;
    uint16_t i;
    int16_t x;
    int16_t y;

    if (x1 < 0 || x1 > 511 || y1 < 0 || y1 > 511) return -1;
    if (x2 < 0 || x2 > 511 || y2 < 0 || y2 > 511) return -1;
    if (step == 0 || each == 0) return -1;
    if (sp_spr_attr5_set(slot, (uint16_t)x1, (uint16_t)y1, pattern, flags, ext) != 0) return -1;

    dist = (uint16_t)(dx < 0 ? -dx : dx);
    if ((uint16_t)(dy < 0 ? -dy : dy) > dist) dist = (uint16_t)(dy < 0 ? -dy : dy);
    n = (dist + step - 1) / step;
    if (n == 0) n = 1;

    for (i = 1; i <= n; i++) {
        x = x1 + (int16_t)(((int32_t)dx * i) / (int32_t)n);
        y = y1 + (int16_t)(((int32_t)dy * i) / (int32_t)n);
        sp_spr_attr5_set(slot, (uint16_t)x, (uint16_t)y, pattern, flags, ext);
        each(x, y, user);
    }
    return 0;
}
