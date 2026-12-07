#include <stdint.h>
#include "palette/palette.h"

uint16_t sp_rgb333_to_9bit(uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t first;

    r &= 7;
    g &= 7;
    b &= 7;
    first = (uint8_t)((r << 5) | (g << 2) | (b >> 1));   /* RRRGGGBB */
    return (uint16_t)first | ((uint16_t)(b & 1) << 8);
}
