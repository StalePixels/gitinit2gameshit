#include <arch/zxn.h>
#include "irq/irq.h"

/* NextReg 0x03 bits 6:4 = 100 is Pentagon timing, which is always 50 Hz. */
uint8_t sp_video_is_60hz(void)
{
    if ((ZXN_READ_REG(REG_MACHINE_TYPE) & 0x70) == RMT_TIMING_PENTAGON) return 0;
    return (ZXN_READ_REG(REG_PERIPHERAL_1) & RP1_RATE_60) ? 1 : 0;
}
