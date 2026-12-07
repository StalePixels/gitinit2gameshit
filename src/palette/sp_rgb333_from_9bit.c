#include <stdint.h>
#include "palette/palette.h"

void sp_rgb333_from_9bit(uint16_t colour, uint8_t *r, uint8_t *g, uint8_t *b)
{
    uint8_t first;

    first = (uint8_t)colour;                              /* RRRGGGBB */
    *r = first >> 5;
    *g = (first >> 2) & 7;
    *b = (uint8_t)(((first & 3) << 1) | ((colour >> 8) & 1));
}
