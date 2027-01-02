#include <stdint.h>
#include "clock/clock.h"

/* A tick is a frame at 50 Hz, SP_CLOCK_UNITS_50 units. */
void sp_clock_frame(void)
{
    ++sp_clock_frames;
    sp_clock_part += sp_clock_units;
    if (sp_clock_part >= SP_CLOCK_UNITS_50) {
        sp_clock_part -= SP_CLOCK_UNITS_50;
        ++sp_clock_ticks;
    }
}
