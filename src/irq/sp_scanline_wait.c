#include <arch/zxn.h>
#include "irq/irq.h"

/* The 9-bit active line is two NextRegs. The MSB is read before and after
 * the LSB, and the read is repeated if it changed in between. */
static uint16_t line_read(void)
{
    uint8_t hi;
    uint8_t lo;

    do {
        hi = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 0x01;
        lo = ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_L);
    } while (hi != (ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 0x01));
    return ((uint16_t)hi << 8) | lo;
}

void sp_scanline_wait(uint16_t line)
{
    uint16_t prev = line_read();
    uint16_t cur;

    for (;;) {
        cur = line_read();
        if (cur >= line && (prev < line || cur < prev)) return;
        prev = cur;
    }
}
