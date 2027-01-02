#include <stdint.h>
#include "input/input.h"

uint8_t sp_keys_first(const uint8_t *rows) __z88dk_fastcall
{
    uint8_t key;
    uint8_t keys;

    for (key = 0; key != SP_KEY(8, 0); key += SP_KEY(1, 0)) {
        keys = *rows++;
        if (keys) {
            while (!(keys & 1)) {
                keys >>= 1;
                ++key;
            }
            return key;
        }
    }
    return SP_KEY_NONE;
}
