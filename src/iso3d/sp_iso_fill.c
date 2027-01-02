#include <stdint.h>
#include <string.h>
#include "iso3d/sp_iso_inner.h"
#include "dma/dma.h"

void sp_iso_fill(void)
{
    uint8_t x = (uint8_t)(sp_iso_x0 - sp_iso_base_x), y = (uint8_t)(sp_iso_y0 - sp_iso_base_y);
    uint16_t n = (uint16_t)(sp_iso_x1 - sp_iso_x0);
    uint8_t rows = (uint8_t)(sp_iso_y1 - sp_iso_y0);
    uint8_t *to;

    for (; rows; --rows, ++y) {
        ZXN_WRITE_MMU1(sp_iso_target + (y >> 5));
        to = SP_PTR(0x2000 | (uint16_t)(y & 31) << 8 | x);
        if (n < 24)
            memset(to, sp_iso.back, n);         /* the DMA takes longer to start */
        else
            sp_dma_fill(to, n, sp_iso.back);
    }
}
