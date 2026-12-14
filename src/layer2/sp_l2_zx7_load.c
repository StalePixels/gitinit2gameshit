#define SP_L2_INTERNAL
#include <stdint.h>
#include <compress/zx7.h>
#include "layer2/layer2.h"

#ifdef SP_L2_MMU_METHOD
#if defined(dotn) && SP_L2_MMU_SLOT == 5
#error "sp_l2_zx7_load needs a 16K window (SP_L2_MMU_SLOT and the slot after it), so SP_L2_MMU_SLOT must be 2, 3 or 4"
#elif SP_L2_MMU_SLOT == 7
#error "sp_l2_zx7_load needs a 16K window (SP_L2_MMU_SLOT and the slot after it), so SP_L2_MMU_SLOT must be 2 to 6 in a NEX"
#elif SP_L2_MMU_SLOT == 2
#define SP_L2_MMU_REG_NEXT  REG_MMU3
#elif SP_L2_MMU_SLOT == 3
#define SP_L2_MMU_REG_NEXT  REG_MMU4
#elif SP_L2_MMU_SLOT == 4
#define SP_L2_MMU_REG_NEXT  REG_MMU5
#elif SP_L2_MMU_SLOT == 5
#define SP_L2_MMU_REG_NEXT  REG_MMU6
#else
#define SP_L2_MMU_REG_NEXT  REG_MMU7
#endif
#endif

uint8_t sp_l2_zx7_load(uint8_t part, const void *src)
{
    SP_L2_STATE;
    uint8_t parts;
    uint8_t pg;
#ifdef SP_L2_MMU_METHOD
    uint8_t saved_next;
#endif

    parts = (ZXN_READ_REG(REG_LAYER_2_CONTROL) & 0x30) ? 5 : 3;
    if (part >= parts)
        return SP_L2_EINVAL;

    /* zx7 copies repeated runs from its own output, so reads are mapped too. */
    pg = (uint8_t)(part << 1);
    SP_L2_BEGIN(SP_L2_PORT_READ_ENABLE | IL2C_ENABLE_LOWER_16K);
    SP_L2_PAGE(pg);
#ifdef SP_L2_MMU_METHOD
    saved_next = ZXN_READ_REG(SP_L2_MMU_REG_NEXT);
    ZXN_NEXTREGA(SP_L2_MMU_REG_NEXT, sp_base + pg + 1);
#endif
    dzx7_standard((void *)src, SP_L2_PTR(pg, 0));
#ifdef SP_L2_MMU_METHOD
    ZXN_NEXTREGA(SP_L2_MMU_REG_NEXT, saved_next);
#endif
    SP_L2_END();
    return SP_L2_OK;
}
