#include "df/df.h"

uint16_t sp_df_text(uint16_t id, uint16_t index, char *buf, uint16_t size)
{
    if (!sp_df_req.ready || sp_df_buf_bad(buf, size))
        return SP_DF_ERR;
    sp_df_req.id = id;
    sp_df_req.index = index;
    sp_df_req.buf = buf;
    sp_df_req.size = size;
    return sp_df_call(SP_DF_OP_TEXT);
}
