#include <stdint.h>
#include "clock/clock.h"

/* It polls. With a halt, a frame that came between the test and the halt
 * would be waited for a second time. */
uint8_t sp_clock_wait(void)
{
    uint8_t n;

    do
        n = sp_clock_frames - sp_clock_seen;
    while (!n);
    sp_clock_seen += n;
    return n;
}
