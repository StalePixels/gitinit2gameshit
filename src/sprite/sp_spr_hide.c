#include <arch/zxn.h>
#include "sprite/sprite.h"

/* NextReg 0x34 selects the sprite for NextRegs 0x35-0x39; 0x38 is byte 3. */
void sp_spr_hide(uint8_t slot)
{
    if (slot >= SP_SPR_SLOTS) return;
    ZXN_NEXTREGA(REG_SPRITE_NUMBER, slot);
    ZXN_NEXTREG(REG_SPRITE_ATTR3, 0);
}
