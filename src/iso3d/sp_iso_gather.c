#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

uint8_t sp_iso_items_n;
uint8_t sp_iso_covering;
int16_t sp_iso_low;
int16_t sp_iso_x0, sp_iso_y0, sp_iso_x1, sp_iso_y1;

void sp_iso_gather(void)
{
    sp_iso_items_n = 0;
    sp_iso.blocks(sp_iso_x0, sp_iso_y0, (uint16_t)(sp_iso_x1 - sp_iso_x0), (uint16_t)(sp_iso_y1 - sp_iso_y0));
}
