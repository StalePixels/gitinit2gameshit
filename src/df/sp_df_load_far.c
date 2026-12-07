#include "df/df.h"

uint8_t sp_df_load_far(uint16_t id, uint8_t page, void *addr, uint16_t size)
{
    uint16_t a = (uint16_t)addr;

    if (!sp_df_req.ready || a < 0xC000 || size > (uint16_t)(0u - a))
        return 1;
    sp_df_req.id = id;
    sp_df_req.page = page;
    sp_df_req.buf = addr;
    sp_df_req.size = size;
    return sp_df_call(SP_DF_OP_FAR) != 0;
}
