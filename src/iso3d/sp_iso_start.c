#include <stdint.h>
#include <z80.h>
#include <intrinsic.h>
#include "iso3d/sp_iso_inner.h"

void sp_iso_start(void)
{
    uint8_t old2 = ZXN_READ_MMU2(), ints = z80_get_int_state();

    intrinsic_di();
    sp_iso_ready = sp_iso_in = sp_iso_out = 0;
    sp_iso_mode = SP_ISO_MODE_NONE;
    sp_iso_front = 0;
    sp_iso_shown = sp_iso.bank[0];
    sp_iso.lost = 0;
    ZXN_NEXTREG(REG_LAYER_2_CONTROL, 0);        /* 256x192, palette offset 0 */
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, sp_iso_shown);
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_X, 0);
    ZXN_NEXTREG(REG_LAYER_2_OFFSET_Y, 0);
    sp_spr_hide_all(0, 0);
    sp_spr_transparency_set(SP_ISO_CLEAR & 15);
    ZXN_WRITE_MMU2(sp_iso.work);
    sp_iso_forget();
    sp_spr_cache_init(sp_iso_cache, SP_PTR(SP_ISO_PLACES), SP_ISO_TILES_ALL, 0, 128);
    ZXN_WRITE_MMU2(old2);
    z80_set_int_state(ints);
}
