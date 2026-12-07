#include <string.h>
#include "uart/uart.h"
#include "esp/esp.h"

void sp_esp_at_send(const char *cmd)
{
    sp_uart_write("AT", 2);
    sp_uart_write(cmd, strlen(cmd));
    sp_uart_write("\r\n", 2);
}
