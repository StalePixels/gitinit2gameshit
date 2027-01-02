#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

void sp_iso_redraw(const sp_iso_rect_t *r)
{
    if (sp_iso_rects_n < SP_ISO_RECTS)
        sp_iso_rects[sp_iso_rects_n] = *r;
    if (sp_iso_rects_n <= SP_ISO_RECTS)
        ++sp_iso_rects_n;
}
