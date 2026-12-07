#include <input.h>
#include "input/input.h"

uint8_t sp_key_wait_one_of(const char *keys)
{
    uint8_t key;
    const char *k;

    in_wait_nokey();
    for (;;) {
        key = (uint8_t)in_inkey();
        if (key) {
            for (k = keys; *k; k++) {
                if ((uint8_t)*k == key) return key;
            }
        }
    }
}
