#include <stdint.h>
#include "layer2/layer2.h"

void sp_l2_256_ring_start(sp_l2_ring_t *r, uint16_t x, uint16_t y)
{
    /* As a move from a window in the same rows that shares no column with the
     * new one, so every cell comes in. */
    r->x = (x & 0x8000) ? x - 0x4000 : x + 0x4000;
    r->y = y;
    sp_l2_256_ring_move(r, x, y);
}
