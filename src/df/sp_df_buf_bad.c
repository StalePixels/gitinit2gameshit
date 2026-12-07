#include "df/df.h"

/* During a reader call 0x0000-0x3FFF is the ROM, 0x4000-0x5FFF the stage
 * and 0xC000-0xFFFF the reader, so a buffer must lie in 0x6000-0xBFFF. */
uint8_t sp_df_buf_bad(const void *buf, uint16_t size)
{
    uint16_t a = (uint16_t)buf;

    return a < 0x6000 || a >= 0xC000 || size > 0xC000 - a;
}
