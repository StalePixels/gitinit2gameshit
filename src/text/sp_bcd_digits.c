#include "text/text.h"

uint8_t sp_bcd_digits(char *to, const uint8_t *bcd, uint8_t bytes, char pad)
{
    uint8_t left = bytes << 1, digits = 0, d;

    bcd += bytes;
    while (left) {
        if (left & 1)
            d = *bcd & 0x0F;
        else
            d = *--bcd >> 4;
        if (!digits && (d || left == 1))
            digits = left;
        *to++ = digits ? '0' + d : pad;
        --left;
    }
    return digits;
}
