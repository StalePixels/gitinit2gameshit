#include "tilemap/tilemap.h"

uint8_t sp_tmap_uint_right(uint8_t row, uint8_t right, uint16_t value, uint8_t width, uint8_t attr)
{
    uint8_t digits[5];
    uint8_t len = 0;
    uint8_t i;
    uint8_t *p;

    if (row >= SP_TMAP_ROWS || right >= sp_tmap_state.columns) return 0;
    if (width == 0 || width > 5 || width > (uint8_t)(right + 1)) return 0;

    do {
        digits[len++] = (uint8_t)('0' + value % 10);
        value /= 10;
    } while (value);
    if (len > width) return 0;

    p = sp_tmap_state.map + ((uint16_t)row * sp_tmap_state.columns + (right + 1 - width)) * sp_tmap_state.cell;
    for (i = width; i; i--) {
        *p++ = (i > len) ? ' ' : digits[i - 1];
        if (sp_tmap_state.cell == 2) *p++ = attr;
    }
    return width;
}
