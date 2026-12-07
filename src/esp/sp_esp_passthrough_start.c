#include "uart/uart.h"
#include "esp/esp.h"

uint8_t sp_esp_passthrough_start(uint16_t timeout)
{
    uint8_t result;
    uint8_t tries;
    int c;

    sp_esp_at_send("+CIPMODE=1");
    result = sp_esp_at_wait_ok(timeout);
    if (result != SP_ESP_OK) return result;

    sp_esp_at_send("+CIPSEND");
    result = sp_esp_at_wait_ok(timeout);
    if (result != SP_ESP_OK) return result;

    /* The prompt '>' follows the OK */
    for (tries = 255; tries; tries--) {
        c = sp_uart_getc(timeout);
        if (c < 0) break;
        if (c == '>') return SP_ESP_OK;
    }
    return SP_ESP_TIMEOUT;
}
