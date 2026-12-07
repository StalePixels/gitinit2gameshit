#include <stdlib.h>
#include "rand/rand.h"

void sp_shuffle_sattolo_u8(uint8_t *buf, uint8_t n)
{
    uint8_t i;
    uint8_t j;
    uint8_t kept;

    if (n < 2) return;

    /* Each place from the end takes a byte from a place before it, never from itself */
    for (i = n - 1; i; i--) {
        j = (uint8_t)(rand() % i);
        kept = buf[i];
        buf[i] = buf[j];
        buf[j] = kept;
    }
}
