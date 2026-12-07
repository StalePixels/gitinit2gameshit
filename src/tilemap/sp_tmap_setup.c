#include <arch/zxn.h>
#include "tilemap/tilemap.h"

/* NextReg 0x6E/0x6F bit 6 is reserved and written as 0. */
void sp_tmap_setup(void *map, uint8_t map_base, uint8_t defs_base, uint8_t attr, uint8_t control)
{
    sp_tmap_state.map = (uint8_t *)map;
    sp_tmap_state.columns = (control & RTC_80x32_MODE) ? 80 : 40;
    sp_tmap_state.cell = (control & RTC_ELIMINATE_ATTRIBUTE_BYTE) ? 1 : 2;

    ZXN_NEXTREGA(REG_TILEMAP_BASE_ADDRESS, map_base & 0xBF);
    ZXN_NEXTREGA(REG_TILE_DEFINITIONS_BASE_ADDRESS, defs_base & 0xBF);
    ZXN_NEXTREGA(REG_DEFAULT_TILEMAP_ATTRIBUTE, attr);
    ZXN_NEXTREGA(REG_TILEMAP_CONTROL, control);
}
