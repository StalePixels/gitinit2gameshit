#include <stdint.h>
#include "clock/clock.h"

/* It goes from pass to pass, so p->at + the time never has to fit in 16 bits.
 * p->at is above the length only when the program made the length shorter. */
uint8_t sp_pass_step(sp_pass_t *p, uint8_t frames)
{
    uint16_t length = p->length;
    uint16_t at = p->at;
    uint16_t time = (uint16_t)frames * sp_clock_units;
    uint16_t left;
    uint8_t due = 0;

    for (;;) {
        if (at >= length) {
            at -= length;
        } else {
            left = length - at;
            if (time < left)
                break;
            time -= left;
            at = 0;
        }
        ++due;
    }
    p->at = at + time;
    return due;
}
