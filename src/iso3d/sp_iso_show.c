#include <stdint.h>
#include "iso3d/sp_iso_inner.h"

void sp_iso_show(void)
{
    const sp_iso_frame_t *f;
    uint8_t n, old2;

    if (!sp_iso_ready) {
        if (sp_iso_on && sp_iso_missed != 255)
            ++sp_iso_missed;
        return;
    }
    n = sp_iso_out;
    f = &sp_iso_frames[n];
    ZXN_NEXTREGA(REG_LAYER_2_RAM_BANK, f->bank);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_X, f->scroll_x);
    ZXN_NEXTREGA(REG_LAYER_2_OFFSET_Y, f->scroll_y);
    sp_iso_shown = f->bank;
    if (f->clip) {
        ZXN_NEXTREG(REG_CLIP_WINDOW_CONTROL, 3);    /* the index of both to 0 */
        ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, sp_iso.win_x);
        ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, (uint8_t)(sp_iso.win_x + sp_iso.win_w - 1));
        ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, sp_iso.win_y);
        ZXN_NEXTREGA(REG_CLIP_WINDOW_SPRITES, sp_iso.win_y + sp_iso.win_h - 1);
        if (sp_iso_mode == SP_ISO_MODE_SCROLL) {
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, sp_iso.win_x);
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, (uint8_t)(sp_iso.win_x + sp_iso.win_w - 1));
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, sp_iso.win_y);
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, sp_iso.win_y + sp_iso.win_h - 1);
        } else {
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, 0);
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, 255);
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, 0);
            ZXN_NEXTREGA(REG_CLIP_WINDOW_LAYER_2, 191);
        }
    }
    old2 = ZXN_READ_MMU2();
    ZXN_WRITE_MMU2(sp_iso.work);
    sp_spr_list_send(SP_ISO_LIST(n));
    ZXN_WRITE_MMU2(old2);
    sp_iso_out = n == SP_ISO_LISTS - 1 ? 0 : n + 1;
    --sp_iso_ready;
}
