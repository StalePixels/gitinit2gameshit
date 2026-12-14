#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"
#include "dma/dma.h"

#ifdef SP_L2_MMU_METHOD
#define SP_L2_ROWS_STEP  32         /* rows in one 8K page: one DMA fill per page */
#else
#define SP_L2_ROWS_STEP  64         /* rows in one 16K part: one DMA fill per part */
#endif

void sp_l2_256_shadow_rows_clear(uint8_t y, uint8_t h, uint8_t colour)
{
    SP_L2_STATE;
    uint8_t pg;
    uint8_t n;

    if (h == 0)
        return;

    /* Writes only: the DMA reads its fill byte from normal memory. */
#ifdef SP_L2_MMU_METHOD
    SP_L2_BEGIN(0);
    /* Map the shadow buffer's pages (NextReg 0x13) in place of the shown ones. */
    sp_base = (uint8_t)((ZXN_READ_REG(REG_LAYER_2_SHADOW_RAM_BANK) & 0x7F) << 1);
#else
    /* Port 0x123B bit 3 maps the shadow buffer for this write mapping;
       SP_L2_END puts the port back as it was. */
    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K | IL2C_SELECT_SHADOW_BUFFER);
#endif
    do {
        pg = y >> 5;
        SP_L2_PAGE(pg);
        n = SP_L2_ROWS_STEP - (y & (SP_L2_ROWS_STEP - 1));   /* rows left in this page or part */
        if (n > h)
            n = h;
        sp_dma_fill(SP_L2_PTR(pg, (uint16_t)(y & 31) << 8), (uint16_t)n << 8, colour);
        y += n;
        h -= n;
    } while (h);
    SP_L2_END();
}
