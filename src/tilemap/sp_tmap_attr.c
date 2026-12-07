#include "tilemap/tilemap.h"

/* The attribute is the second byte of a 2-byte cell. */
uint8_t sp_tmap_attr(uint8_t row, uint8_t col, uint8_t count, uint8_t attr)
{
    uint8_t *p;
    uint8_t n = 0;

    if (sp_tmap_state.cell != 2) return 0;
    if (row >= SP_TMAP_ROWS || col >= sp_tmap_state.columns) return 0;
    if (count > (uint8_t)(sp_tmap_state.columns - col)) count = sp_tmap_state.columns - col;
    p = sp_tmap_state.map + ((uint16_t)row * sp_tmap_state.columns + col) * 2 + 1;

    while (n != count) {
        *p = attr;
        p += 2;
        n++;
    }
    return n;
}
