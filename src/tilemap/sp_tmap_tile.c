#include "tilemap/tilemap.h"

/* The tile number is the first byte of a cell; a 2-byte cell's attribute
 * is left as it is. */
uint8_t sp_tmap_tile(uint8_t row, uint8_t col, uint8_t count, uint8_t tile)
{
    uint8_t *p;
    uint8_t n = 0;

    if (row >= SP_TMAP_ROWS || col >= sp_tmap_state.columns) return 0;
    if (count > (uint8_t)(sp_tmap_state.columns - col)) count = sp_tmap_state.columns - col;
    p = sp_tmap_state.map + ((uint16_t)row * sp_tmap_state.columns + col) * sp_tmap_state.cell;

    while (n != count) {
        *p = tile;
        p += sp_tmap_state.cell;
        n++;
    }
    return n;
}
