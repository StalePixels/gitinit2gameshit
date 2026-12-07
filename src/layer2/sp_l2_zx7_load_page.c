#define SP_L2_INTERNAL
#include <stdint.h>
#include <compress/zx7.h>
#include "layer2/layer2.h"

uint8_t sp_l2_zx7_load_page(uint8_t page, const void *src)
{
    SP_L2_STATE;
    uint8_t pages;

    pages = (ZXN_READ_REG(REG_LAYER_2_CONTROL) & 0x30) ? 10 : 6;
    if (page >= pages)
        return SP_L2_EINVAL;

    /* zx7 copies repeated runs from its own output, so reads are mapped too. */
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE | IL2C_ENABLE_LOWER_16K);
    SP_L2_PAGE(page);
    dzx7_standard((void *)src, SP_L2_PTR(page, 0));
    SP_L2_END();
    return SP_L2_OK;
}
