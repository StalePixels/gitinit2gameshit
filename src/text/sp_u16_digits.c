#include "text/text.h"

static const uint16_t powers[5] = { 10000, 1000, 100, 10, 1 };

uint8_t sp_u16_digits(char *to, uint16_t value, uint8_t width, char pad)
{
    uint8_t i, digits = 0;
    uint16_t power;
    char c;

    for (; width > 5; --width)
        *to++ = pad;
    for (i = 0; i < 5; ++i) {
        power = powers[i];
        c = '0';
        while (value >= power) {
            value -= power;
            ++c;
        }
        if (!digits && (c != '0' || i == 4))
            digits = 5 - i;
        if ((uint8_t)(5 - i) <= width)
            *to++ = digits ? c : pad;
    }
    return digits;
}
