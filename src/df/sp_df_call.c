#include <arch/zxn.h>
#include "mem/mem.h"
#include "df/df.h"

/* Must be linked in main memory: it maps the reader's CODE page at 0xC000.
 * The ROM goes in MMU0 and MMU1 for the NextZXOS file calls, and the pages
 * that were there come back after the call. */
uint16_t sp_df_call(uint8_t op)
{
    uint8_t mmu0 = ZXN_READ_REG(REG_MMU0);
    uint8_t mmu1 = ZXN_READ_REG(REG_MMU1);

    sp_df_req.op = op;
    ZXN_WRITE_MMU0(0xFF);
    ZXN_WRITE_MMU1(0xFF);
    sp_far8((sp_far8_fn_t)sp_df_dispatch, sp_df_req.cfg.code_page);
    ZXN_WRITE_MMU0(mmu0);
    ZXN_WRITE_MMU1(mmu1);
    return sp_df_req.result;
}
