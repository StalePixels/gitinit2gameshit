#include <stdlib.h>
#include <string.h>
#include "uart/uart.h"
#include "esp/esp.h"

uint8_t sp_esp_tcp_open(const char *host, uint16_t port, uint16_t timeout)
{
    char digits[6];

    utoa(port, digits, 10);

    sp_uart_write("AT+CIPSTART=\"TCP\",\"", 19);
    sp_uart_write(host, strlen(host));
    sp_uart_write("\",", 2);
    sp_uart_write(digits, strlen(digits));
    sp_uart_write("\r\n", 2);

    return sp_esp_at_wait_ok(timeout);
}
