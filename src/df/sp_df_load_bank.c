#include "df/df.h"

uint8_t sp_df_load_bank(uint16_t id, uint8_t bank)
{
    if (!sp_df_req.ready)
        return 1;
    sp_df_req.id = id;
    sp_df_req.page = (uint8_t)(bank << 1);
    sp_df_req.buf = (void *)0xC000;
    sp_df_req.size = 0x4000;
    return sp_df_call(SP_DF_OP_FAR) != 0;
}
