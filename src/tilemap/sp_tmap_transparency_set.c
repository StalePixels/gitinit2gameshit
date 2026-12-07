#include <stdint.h>
#include <arch/zxn.h>
#include "tilemap/tilemap.h"

/* NextReg 0x4C bits 3:0; bits 7:4 are reserved and written as 0. */
#define SP_TMAP_REG_TRANSPARENCY  0x4C

void sp_tmap_transparency_set(uint8_t index)
{
    ZXN_NEXTREGA(SP_TMAP_REG_TRANSPARENCY, index & 0x0F);
}
