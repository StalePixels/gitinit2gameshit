#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

int16_t sp_iso_between(int16_t from, int16_t to, uint8_t part)
{
    int16_t d = to - from;

    if (!d)
        return to;
    if (d > 0)
        return from + (uint8_t)((uint16_t)((uint8_t)d * part) >> 8);
    return from - (uint8_t)((uint16_t)((uint8_t)-d * part) >> 8);
}
