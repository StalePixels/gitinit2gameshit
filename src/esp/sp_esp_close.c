#include <arch/zxn.h>
#include <stdbool.h>
#include "uart/uart.h"
#include "esp/esp.h"

/* The module needs 20 ms with no input before "+++" and 1 s after it */
#define GUARD_BEFORE    4
#define GUARD_AFTER     60

/* Waits at least frames whole frames: the first wrap of the video line can come at once */
static void frames_wait(uint8_t frames)
{
    bool late = false;

    frames++;
    while (frames) {
        if (ZXN_READ_REG(REG_ACTIVE_VIDEO_LINE_H) & 1) {
            late = true;
        } else if (late) {
            late = false;
            frames--;
        }
    }
}

uint8_t sp_esp_close(uint16_t timeout)
{
    frames_wait(GUARD_BEFORE);
    sp_uart_write("+++", 3);
    frames_wait(GUARD_AFTER);
    sp_uart_drain();

    sp_esp_at_send("+CIPMODE=0");
    (void)sp_esp_at_wait_ok(timeout);

    sp_esp_at_send("+CIPCLOSE");
    return sp_esp_at_wait_ok(timeout);
}
