#include "text/text.h"

uint8_t sp_sum8(const void *buf, uint16_t len)
{
    const uint8_t *p = (const uint8_t *)buf;
    uint8_t sum = 0;

    while (len--) sum += *p++;
    return sum;
}
