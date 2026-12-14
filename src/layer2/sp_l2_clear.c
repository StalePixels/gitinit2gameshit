#define SP_L2_INTERNAL
#include <stdint.h>
#include "layer2/layer2.h"
#include "dma/dma.h"

#ifdef SP_L2_MMU_METHOD
#define SP_L2_CLEAR_STEP   1        /* one 8K page per DMA fill */
#define SP_L2_CLEAR_BYTES  0x2000
#else
#define SP_L2_CLEAR_STEP   2        /* one 16K part per DMA fill */
#define SP_L2_CLEAR_BYTES  0x4000
#endif

void sp_l2_clear(uint8_t colour)
{
    SP_L2_STATE;
    uint8_t pages;
    uint8_t pg;

    pages = (ZXN_READ_REG(REG_LAYER_2_CONTROL) & 0x30) ? 10 : 6;

    /* Writes only: the DMA reads its fill byte from normal memory. */
    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    for (pg = 0; pg < pages; pg += SP_L2_CLEAR_STEP) {
        SP_L2_PAGE(pg);
        sp_dma_fill(SP_L2_PTR(pg, 0), SP_L2_CLEAR_BYTES, colour);
    }
    SP_L2_END();
}
