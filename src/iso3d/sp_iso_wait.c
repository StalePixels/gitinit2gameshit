#include <stdint.h>
#include <intrinsic.h>
#include "iso3d/sp_iso_inner.h"

uint8_t sp_iso_wait(void)
{
    uint8_t n;

    while (sp_iso_ready >= SP_ISO_LISTS - 1)
        ;
    intrinsic_di();
    n = sp_iso_missed;
    sp_iso_missed = 0;
    intrinsic_ei();
    return n == 255 ? 255 : n + 1;
}
