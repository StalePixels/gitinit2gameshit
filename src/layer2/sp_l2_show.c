#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"

void sp_l2_show(void)
{
    /* Bits 5:4 must be written as 0 in this form of the port. */
    IO_LAYER_2_CONFIG = (IO_LAYER_2_CONFIG & 0xCF) | IL2C_SHOW_LAYER_2;
}
