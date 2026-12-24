#include <stdint.h>
#include <arch/zxn.h>
#include "irq/irq.h"
#include "tracker/tracker.h"

/* The chips keep the user's choice of YM or AY sound, NextReg 0x06. */
void sp_trk_init(uint8_t page, sp_trk_fx_t fx)
{
    /* Three chips, with A left, B in the middle and C right. */
    ZXN_WRITE_REG(REG_PERIPHERAL_3, (ZXN_READ_REG(REG_PERIPHERAL_3) & 0xDF) | RP3_ENABLE_TURBOSOUND);
    ZXN_WRITE_REG(REG_PERIPHERAL_4, ZXN_READ_REG(REG_PERIPHERAL_4) & 0x1F);     /* no chip in mono */
    sp_trk_page = page;
    sp_trk_fx = fx;
    sp_trk_60hz = sp_video_is_60hz();
}
