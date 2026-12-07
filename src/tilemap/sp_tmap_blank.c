#include "tilemap/tilemap.h"

uint8_t sp_tmap_blank(uint8_t row, uint8_t col, uint8_t count, uint8_t tile, uint8_t attr)
{
    uint8_t *p;
    uint8_t n = 0;

    if (row >= SP_TMAP_ROWS || col >= sp_tmap_state.columns) return 0;
    if (count > (uint8_t)(sp_tmap_state.columns - col)) count = sp_tmap_state.columns - col;
    p = sp_tmap_state.map + ((uint16_t)row * sp_tmap_state.columns + col) * sp_tmap_state.cell;

    while (n != count) {
        *p++ = tile;
        if (sp_tmap_state.cell == 2) *p++ = attr;
        n++;
    }
    return n;
}
