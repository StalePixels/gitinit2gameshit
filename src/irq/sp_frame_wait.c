#include "irq/irq.h"

void sp_frame_wait(uint16_t n)
{
    while (n) {
        sp_scanline_wait(SP_FRAME_LINE);
        n--;
    }
}
