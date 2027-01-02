#include <stdint.h>
#include "ay/ay.h"

void sp_ay_silence(void)
{
    uint8_t chip = 3;

    do {
        sp_ay_chip(--chip);
        sp_ay_write(8, 0);
        sp_ay_write(9, 0);
        sp_ay_write(10, 0);
        sp_ay_write(7, 0x3F);       /* tone and noise off on A, B and C */
    } while (chip);
}
