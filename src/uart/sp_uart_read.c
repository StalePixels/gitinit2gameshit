#include "uart/uart.h"

uint16_t sp_uart_read(void *dst, uint16_t n, uint16_t timeout)
{
    uint8_t *p = (uint8_t *)dst;
    uint16_t got = 0;
    int c;

    while (got != n) {
        c = sp_uart_getc(timeout);
        if (c < 0) break;
        p[got++] = (uint8_t)c;
    }
    return got;
}
