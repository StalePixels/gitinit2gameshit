/* The start and the turn of the main loop, in the bank. */
#include <arch/zxn.h>

#include "iso.h"
#include "iso_pages.h"
#include "sprite/sprite.h"

static sp_pass_t pass;

void *iso_bank_start(void)
{
    sp_iso.pics = iso_pics;
    sp_iso.bank[0] = ISO_LAYER2_A;
    sp_iso.bank[1] = ISO_LAYER2_B;
    sp_iso.work = ISO_WORK_PAGE;
    sp_iso.movers = iso_movers;
    sp_iso.count = ISO_MOVERS;
    iso_art();
    sp_iso_start();
    iso_rules_start();
    iso_world();
    sp_iso_pass();
    sp_iso_picture(0);
    ZXN_NEXTREG(REG_ULA_CONTROL, RUC_DISABLE_ULA_OUTPUT);  /* no ULA screen: what is round the window is black */
    ZXN_NEXTREG(REG_FALLBACK_COLOR, 0);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU);
    /* As sp_l2_show, which a start-up in another bank can have. A library
     * function is in one bank only, or in main memory. */
    IO_LAYER_2_CONFIG = (IO_LAYER_2_CONFIG & 0xCF) | IL2C_SHOW_LAYER_2;
    sp_pass_start(&pass, ISO_PASS);
    return 0;
}

void *iso_bank_frame(void)
{
    uint8_t n;

    for (n = sp_pass_step(&pass, sp_iso_wait()); n; --n) {
        iso_rules();
        sp_iso_pass();
    }
    sp_iso_picture(sp_pass_part(&pass));
    return 0;
}
