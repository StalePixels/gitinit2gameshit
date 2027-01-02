/* {name} */
#include <stdint.h>
#include <arch/zxn.h>

#include "iso/iso.h"

int main(void)
{
    ZXN_NEXTREG(REG_TURBO_MODE, 3);     /* 28 MHz */
    sp_clock_start(iso_interrupt);
    iso_start();
    for (;;)
        iso_frame();
}
