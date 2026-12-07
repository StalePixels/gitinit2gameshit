#include "uart/uart.h"

void sp_uart_write(const void *buf, uint16_t len)
{
    const uint8_t *p = (const uint8_t *)buf;

    while (len--) sp_uart_putc(*p++);
}
