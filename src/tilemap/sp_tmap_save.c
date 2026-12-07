#include <string.h>
#include "tilemap/tilemap.h"

uint16_t sp_tmap_save(void *buf)
{
    uint16_t size = (uint16_t)SP_TMAP_ROWS * sp_tmap_state.columns * sp_tmap_state.cell;

    memcpy(buf, sp_tmap_state.map, size);
    return size;
}
