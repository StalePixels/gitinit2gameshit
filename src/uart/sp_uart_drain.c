#include <arch/zxn.h>
#include "uart/uart.h"

void sp_uart_drain(void)
{
    while (IO_UART_STATUS & IUS_RX_AVAIL) (void)IO_UART_RX;
}
