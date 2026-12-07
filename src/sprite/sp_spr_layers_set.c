#include <arch/zxn.h>
#include "sprite/sprite.h"

void sp_spr_layers_set(uint8_t value)
{
    ZXN_NEXTREGA(REG_SPRITE_LAYER_SYSTEM, value);
}
