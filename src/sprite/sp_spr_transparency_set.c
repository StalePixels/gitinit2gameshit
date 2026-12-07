#include <arch/zxn.h>
#include "sprite/sprite.h"

void sp_spr_transparency_set(uint8_t index)
{
    ZXN_NEXTREGA(REG_SPRITE_TRANSPARENCY_INDEX, index);
}
