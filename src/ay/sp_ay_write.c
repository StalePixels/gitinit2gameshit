#include <stdint.h>
#include <arch/zxn.h>
#include "ay/ay.h"

void sp_ay_write(uint8_t reg, uint8_t value)
{
    IO_AY_REG = reg;
    IO_AY_DAT = value;
}
