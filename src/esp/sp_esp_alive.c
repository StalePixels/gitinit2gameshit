#include "uart/uart.h"
#include "esp/esp.h"

uint8_t sp_esp_alive(uint16_t timeout)
{
    sp_uart_drain();
    sp_esp_at_send("");
    return sp_esp_at_wait_ok(timeout);
}
