#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

void sp_iso_forget(void)
{
    uint8_t n;

    while (sp_iso_ready)
        ;
    sp_iso_on = 0;
    sp_iso_missed = 0;
    sp_iso_rects_n = 0;
    sp_iso_due = 0;
    for (n = 0; n != SP_ISO_MOVERS; ++n) {
        sp_iso_mine[n].now.pic = SP_ISO_NONE;
        sp_iso_mine[n].cut = 0;
        sp_iso_orders[0][n] = sp_iso_orders[1][n] = n;
    }
}
