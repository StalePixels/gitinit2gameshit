#include <stdint.h>
#include "room/sp_room_inner.h"

int16_t sp_room_near_x;
uint8_t sp_room_near_y;
uint8_t *sp_room_near_cell;
uint8_t sp_room_rows[64];

/* The distance from across and down, close to the true one: the larger, and
 * half of the smaller. */
static uint16_t length(uint16_t a, uint16_t b)
{
    return a > b ? a + (b >> 1) : b + (a >> 1);
}

uint8_t sp_room_near(int16_t x, uint8_t y, uint16_t map, uint8_t skip)
{
    static uint16_t best, across, down, n;
    static uint8_t row, r, side, i, best_row, best_column;
    static int8_t column, turn;
    static uint8_t *cells;
    static int16_t first;
    uint8_t v;

    if (x < 0)
        x = 0;
    else if (x > 319)
        x = 319;
    cells = SP_ROOM_CELL(map, x, y);
    v = *cells;
    if (v && v != skip) {
        sp_room_near_x = x;
        sp_room_near_y = y;
        sp_room_near_cell = cells;
        return 1;
    }
    best = 0xFFFF;
    for (r = 0; r != 64; ++r) {
        if (r > 1 && (uint16_t)(r - 1) << 2 >= best)
            break;                              /* every row from here on is further away */
        for (side = r ? 2 : 1; side; --side) {
            row = y >> 2;
            if (side == 1) {
                if (r > row)
                    continue;
                row -= r;
                down = r ? y - ((row << 2) | 3) : 0;
            } else {
                row += r;
                if (row > 63)
                    continue;
                down = (row << 2) - y;
            }
            if (down >= best || !sp_room_rows[row])
                continue;
            cells = SP_PTR(map + ((uint16_t)row << 6));
            for (turn = 1; turn >= -1; turn -= 2) {
                column = (int8_t)((uint16_t)x >> 3);
                across = 0;
                for (; (uint8_t)column < 40; column += turn) {
                    v = cells[(uint8_t)column];
                    if (v && v != skip) {
                        n = length(across, down);
                        if (n < best) {
                            best = n;
                            best_row = row;
                            best_column = column;
                        }
                        break;
                    }
                    across = across ? across + 8 : turn > 0 ? 8 - ((uint8_t)x & 7) : ((uint8_t)x & 7) + 1;
                    if (across >= best)
                        break;
                }
            }
        }
    }
    if (best == 0xFFFF)
        return 0;
    sp_room_near_cell = SP_PTR(map + ((uint16_t)best_row << 6) + best_column);
    sp_room_near_x = x;                         /* into the cell */
    first = (int16_t)best_column << 3;
    if (x < first)
        sp_room_near_x = first;
    first += 7;
    if (x > first)
        sp_room_near_x = first;
    i = best_row << 2;
    if (y < i)
        y = i;
    i |= 3;
    if (y > i)
        y = i;
    sp_room_near_y = y;
    return 1;
}
