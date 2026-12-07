#include <string.h>
#include "uart/uart.h"
#include "esp/esp.h"

/* Longest final line, "SEND FAIL" */
#define LINE_MAX 9

uint8_t sp_esp_at_wait_ok(uint16_t timeout)
{
    char line[LINE_MAX + 1];
    uint8_t len = 0;        /* LINE_MAX + 1 marks a line too long to be final */
    int c;

    for (;;) {
        c = sp_uart_getc(timeout);
        if (c < 0) return SP_ESP_TIMEOUT;

        if (c == '\r') continue;

        if (c == '\n') {
            if (len <= LINE_MAX) {
                line[len] = 0;
                if (!strcmp(line, "OK") || !strcmp(line, "SEND OK")) return SP_ESP_OK;
                if (!strcmp(line, "ERROR")) return SP_ESP_ERROR;
                if (!strcmp(line, "FAIL") || !strcmp(line, "SEND FAIL")) return SP_ESP_FAIL;
            }
            len = 0;
            continue;
        }

        if (len < LINE_MAX) line[len] = (char)c;
        if (len <= LINE_MAX) len++;
    }
}
