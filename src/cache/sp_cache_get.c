#include <stdint.h>
#include "cache/cache.h"

uint8_t sp_cache_get(uint32_t off, uint8_t page, uint16_t ofs, uint16_t len)
{
    uint32_t ram = SP_CACHE_PAGE_ADDR(page, ofs);

    if (off + len > SP_CACHE_SIZE || ram + len > SP_CACHE_RAM_END)
        return SP_CACHE_EINVAL;
    return sp_cache_copy(SP_CACHE_BASE + off, ram, len);
}
