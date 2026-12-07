#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"

void sp_l2_256_rect_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour)
{
    SP_L2_STATE;
    uint8_t pg;
    uint8_t n;
    uint8_t *p;

    /* Writes only. The port method maps Layer 2 for writes alone, so a fill
       that reads back what it wrote (memset copies from its own output)
       would read the memory under the mapping instead. */
    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    do {
        pg = y >> 5;
        SP_L2_PAGE(pg);
        p = SP_L2_PTR(pg, ((uint16_t)(y & 31) << 8) | x);
        n = w;                      /* 0 is 256: the loop runs until n wraps back to 0 */
        do {
            *p++ = colour;
        } while (--n);
        ++y;
    } while (--h);
    SP_L2_END();
}
