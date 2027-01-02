#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

void sp_iso_place(int16_t x, int16_t y, int16_t z, int16_t *across, int16_t *down)
{
    sp_iso_of[0] = x;
    sp_iso_of[1] = y;
    sp_iso_of[2] = z;
    sp_iso_sum();
    *across = sp_iso_at_x;
    *down = sp_iso_at_y;
}
