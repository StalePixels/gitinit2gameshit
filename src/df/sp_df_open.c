#include <string.h>
#include "df/df.h"

uint8_t sp_df_open(const sp_df_cfg_t *cfg)
{
    memcpy(&sp_df_req.cfg, cfg, sizeof(sp_df_cfg_t));
    sp_df_req.ready = 0;
    return (uint8_t)sp_df_call(SP_DF_OP_OPEN);
}
