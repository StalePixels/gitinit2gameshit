#include <string.h>
#include "file/file.h"
#include "df/df.h"

uint8_t sp_df_open_at(const sp_df_cfg_t *cfg, uint32_t base)
{
    memcpy(&sp_df_req.cfg, cfg, sizeof(sp_df_cfg_t));
    sp_df_req.ready = 0;
#ifdef dotn
    sp_dot_base = base;
#else
    sp_nex_base = base;
#endif
    return (uint8_t)sp_df_call(SP_DF_OP_OPEN_AT);
}
