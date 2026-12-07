#include "df/df.h"

uint16_t sp_df_rec(uint16_t id, uint16_t index, void *buf)
{
    if (!sp_df_req.ready || sp_df_buf_bad(buf, 1))
        return SP_DF_ERR;
    sp_df_req.id = id;
    sp_df_req.index = index;
    sp_df_req.buf = buf;
    return sp_df_call(SP_DF_OP_REC);
}
