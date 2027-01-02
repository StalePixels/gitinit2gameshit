#include <stdint.h>
#include <intrinsic.h>
#include "clock/clock.h"

void sp_clock_start(sp_irq_handler_t handler)
{
    intrinsic_di();
    sp_clock_frames = 0;
    sp_clock_ticks = 0;
    sp_clock_part = 0;
    sp_clock_seen = 0;
    sp_clock_units = sp_video_is_60hz() ? SP_CLOCK_UNITS_60 : SP_CLOCK_UNITS_50;

    /* The first address in sp_clock_table with its low 5 bits 0.
     * sp_irq_im2_on enables interrupts. */
    sp_irq_im2_on((void *)(((uintptr_t)sp_clock_table + 31) & ~(uintptr_t)31),
        handler ? handler : sp_clock_frame);
}
