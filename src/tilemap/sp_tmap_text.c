#include "tilemap/tilemap.h"

uint8_t sp_tmap_text(uint8_t row, uint8_t col, const char *s, uint8_t attr)
{
    uint8_t *p;
    uint8_t n = 0;

    if (row >= SP_TMAP_ROWS || col >= sp_tmap_state.columns) return 0;
    p = sp_tmap_state.map + ((uint16_t)row * sp_tmap_state.columns + col) * sp_tmap_state.cell;

    while (*s && *s != '\n' && col < sp_tmap_state.columns) {
        *p++ = (uint8_t)*s++;
        if (sp_tmap_state.cell == 2) *p++ = attr;
        col++;
        n++;
    }
    return n;
}
