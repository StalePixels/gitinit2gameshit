#include <arch/zxn.h>
#include "uart/uart.h"

void sp_uart_putc(uint8_t c)
{
    while (IO_UART_STATUS & IUS_TX_BUSY);
    IO_UART_TX = c;
}
