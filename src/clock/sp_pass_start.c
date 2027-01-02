#include <stdint.h>
#include "clock/clock.h"

void sp_pass_start(sp_pass_t *p, uint16_t length)
{
    p->length = length;
    p->at = 0;
}
