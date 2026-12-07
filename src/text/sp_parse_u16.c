#include "text/text.h"

bool sp_parse_u16(const char *str, uint16_t *out)
{
    uint32_t value = 0;

    if (!*str) return false;
    for (; *str; str++) {
        if (*str < '0' || *str > '9') return false;
        value = value * 10 + (uint8_t)(*str - '0');
        if (value > 65535UL) return false;
    }
    *out = (uint16_t)value;
    return true;
}
