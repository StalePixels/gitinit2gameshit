#include <stdint.h>
#include "room/sp_room_inner.h"

/* Goes from cell to cell along the line. `first` is below 0 when the line
 * leaves the cell across before it leaves it down. Through a corner exactly,
 * the cells on both sides count. */
uint8_t sp_room_sees(int16_t x0, uint8_t y0, int16_t x1, uint8_t y1)
{
    static uint16_t across, down;
    static int16_t first, add, take;
    static int8_t step_x, step_y;
    static uint8_t columns, rows;
    uint8_t *cell = SP_ROOM_CELL(SP_ROOM_WALK_MAP, x0, y0);

    columns = (uint8_t)((uint16_t)x1 >> 3) - (uint8_t)((uint16_t)x0 >> 3);
    if (x1 >= x0) {
        step_x = 1;
        across = x1 - x0;
        add = 8 - ((uint8_t)x0 & 7);
    } else {
        step_x = -1;
        across = x0 - x1;
        columns = -columns;
        add = (uint8_t)x0 & 7;
    }
    rows = (y1 >> 2) - (y0 >> 2);
    if (y1 >= y0) {
        step_y = 64;
        down = y1 - y0;
        take = 4 - (y0 & 3);
    } else {
        step_y = -64;
        down = y0 - y1;
        rows = -rows;
        take = y0 & 3;
    }
    first = add * down - take * across;
    add = down << 3;
    take = across << 2;
    for (;;) {
        if (!*cell)
            return 0;
        if (!columns) {
            if (!rows)
                return 1;
        } else if (!rows || first < 0) {
            cell += step_x;
            first += add;
            --columns;
            continue;
        } else if (!first) {
            if (!*(cell + step_x) || !*(cell + step_y))
                return 0;
            cell += step_x;
            first += add;
            --columns;
        }
        cell += step_y;
        first -= take;
        --rows;
    }
}
