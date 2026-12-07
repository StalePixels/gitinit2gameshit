#define SP_L2_INTERNAL
#include <stdint.h>
#include <string.h>
#include "layer2/layer2.h"

void sp_l2_640_rect_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour)
{
    SP_L2_STATE;
    uint16_t col, first, last, end, height;
    uint8_t n, pg, both, keep, set;
    volatile uint8_t *p;

    end = x + w;                    /* exclusive */
    height = h ? h : 256;           /* h 0 is 256 rows */

    colour &= 0x0F;
    both = (uint8_t)((colour << 4) | colour);
    first = x >> 1;                 /* byte columns */
    last = (end - 1) >> 1;

    /* Edge columns are read back, so reads are mapped too. */
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE | IL2C_ENABLE_LOWER_16K);
    for (col = first; col <= last; ++col) {
        pg = (uint8_t)(col >> 5);
        SP_L2_PAGE(pg);
        p = SP_L2_VPTR(pg, ((uint16_t)((uint8_t)col & 31) << 8) | y);

        /* Which nibbles of this byte column are outside the rectangle. */
        keep = 0x00;
        if (col == first && ((uint8_t)x & 1))
            keep |= 0xF0;           /* left pixel (bits 7:4) is outside */
        if (col == last && ((uint8_t)end & 1))
            keep |= 0x0F;           /* right pixel (bits 3:0) is outside */

        if (keep == 0x00) {
            memset((uint8_t *)p, both, height);
        } else {
            set = both & (uint8_t)~keep;
            n = h;                  /* 0 is 256: the loop runs until n wraps back to 0 */
            do {
                *p = (*p & keep) | set;
                ++p;
            } while (--n);
        }
    }
    SP_L2_END();
}
