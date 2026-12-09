#include <stdint.h>
#include <arch/zxn.h>
#include "tilemap/tilemap.h"

/* The index is bits 3:0; bits 7:4 are reserved and written as 0. */
void sp_tmap_transparency_set(uint8_t index)
{
    ZXN_NEXTREGA(REG_TILEMAP_TRANSPARENCY_INDEX, index & 0x0F);
}
