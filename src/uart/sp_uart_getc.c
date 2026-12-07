#include <arch/zxn.h>
#include "uart/uart.h"

int sp_uart_getc(uint16_t timeout)
{
    bool late = false;

    for (;;) {
        if (IO_UART_STATUS & IUS_RX_AVAIL) return IO_UART_RX;

        /* A frame ends where the active video line wraps: its bit 8 falls to 0 */
        if (ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1) {
            late = true;
        } else if (late) {
            late = false;
            if (!timeout--) return -1;
        }
    }
}
