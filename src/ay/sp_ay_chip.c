#include <stdint.h>
#include <arch/zxn.h>
#include "ay/ay.h"

void sp_ay_chip(uint8_t chip)
{
    /* The values of the three chips count down from chip 0. */
    IO_TURBOSOUND = (IT_ENABLE_LR | IT_SELECT_PSG_0) - chip;
}
