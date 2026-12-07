#include "df/df.h"

uint16_t sp_df_count(uint16_t id)
{
    if (!sp_df_req.ready)
        return 0;
    sp_df_req.id = id;
    return sp_df_call(SP_DF_OP_COUNT);
}
