#include <stdint.h>
#include <z80.h>
#include <intrinsic.h>
#include "layer2/layer2.h"

/* Draws n cells of a row, at least 1, from column on. x and y are the place of the first. */
static void cells(sp_l2_ring_cell_t cell, uint16_t column, uint16_t row, uint8_t n, uint16_t x, uint8_t y)
{
    do {
        cell(column, row, x, y);
        ++column;
        x += 8;
        if (x == 320)
            x = 0;
    } while (--n);
}

/* A row that the old window did not have is drawn whole. In the other rows,
 * the cells to draw are those left of the old window's first column and those
 * right of its last one. */
void sp_l2_320_ring_move(sp_l2_ring_t *r, uint16_t x, uint16_t y)
{
    uint16_t first = x >> 3, last = (x + r->width - 1) >> 3;
    uint16_t old_first = r->x >> 3, old_last = (r->x + r->width - 1) >> 3;
    uint16_t row = y >> 3, row_last = (y + r->height - 1) >> 3;
    uint16_t old_row = r->y >> 3, old_row_last = (r->y + r->height - 1) >> 3;
    uint16_t right, left_x, right_x, place_x;
    uint8_t place_y, ly, all, left_n, right_n, ints;

    place_x = x % 320;
    place_y = (uint8_t)y;                   /* modulo 256 */
    left_x = place_x & 0xFFF8;
    ly = place_y & 0xF8;
    all = (uint8_t)(last - first) + 1;

    left_n = 0;
    if (first < old_first)
        left_n = last < old_first ? all : (uint8_t)(old_first - first);
    right_n = 0;
    right = first;
    right_x = left_x;
    if (last > old_last) {
        if (first <= old_last)
            right = old_last + 1;
        right_n = (uint8_t)(last - right) + 1;
        right_x = left_x + ((right - first) << 3);
        if (right_x >= 320)
            right_x -= 320;
    }

    if (left_n || right_n || row < old_row || row_last > old_row_last) {
        for (; row <= row_last; ++row) {
            if (row < old_row || row > old_row_last) {
                cells(r->cell, first, row, all, left_x, ly);
            } else {
                if (left_n)
                    cells(r->cell, first, row, left_n, left_x, ly);
                if (right_n)
                    cells(r->cell, right, row, right_n, right_x, ly);
            }
            ly += 8;                            /* modulo 256 */
        }
    }

    r->x = x;
    r->y = y;
    /* An interrupt must not read half of a new place. */
    ints = z80_get_int_state();
    intrinsic_di();
    r->scroll_x = place_x;
    r->scroll_y = place_y;
    z80_set_int_state(ints);
}
