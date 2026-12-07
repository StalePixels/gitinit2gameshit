#include <input.h>
#include "input/input.h"

uint8_t sp_key_edge(uint8_t *last)
{
    uint8_t key = (uint8_t)in_inkey();

    if (key == *last) return 0;
    *last = key;
    return key;
}
