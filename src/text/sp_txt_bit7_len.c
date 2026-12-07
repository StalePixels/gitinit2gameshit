#include "text/text.h"

uint16_t sp_txt_bit7_len(const char *str)
{
    const uint8_t *p = (const uint8_t *)str;
    uint16_t len = 0;

    while (p[len]) {
        if (p[len++] & 0x80) break;
    }
    return len;
}
