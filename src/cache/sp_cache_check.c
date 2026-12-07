#include <stdint.h>
#include "mem/mem.h"
#include "cache/cache.h"

/* On a board without the top 2 MB, the SRAM drops address bit 21, so cache
 * offset a is physical a: the byte buf[0] itself when a is buf's own physical
 * address. The check writes buf[1] to that cache byte. If buf[0] changes, the
 * address wrapped. If it does not, it reads the cache byte back into buf[0],
 * which must then hold the value written. Two values, so a byte that reads
 * the same whatever is written does not pass. */
uint8_t sp_cache_check(void *buf)
{
    static const uint8_t value[2] = { 0xA5, 0x5A };
    volatile uint8_t *b = (volatile uint8_t *)buf;
    uint16_t addr = (uint16_t)buf;
    uint32_t phys;
    uint8_t page;
    uint8_t i;

    if ((addr & 0x1FFF) == 0x1FFF)
        return SP_CACHE_EINVAL;               /* buf[1] is in the next slot */
    page = sp_mmu_slot_get((uint8_t)(addr >> 13));
    if (page >= 224 || page == 10 || page == 11 || page == 14)
        return SP_CACHE_EINVAL;               /* ROM, no RAM page, or block RAM */
    phys = SP_CACHE_PAGE_ADDR(page, addr & 0x1FFF);

    for (i = 0; i < 2; ++i) {
        b[0] = (uint8_t)~value[i];
        b[1] = value[i];
        sp_cache_copy(phys + 1, SP_CACHE_BASE + phys, 1);
        if (b[0] != (uint8_t)~value[i])
            return SP_CACHE_ENOMEM;
        sp_cache_copy(SP_CACHE_BASE + phys, phys, 1);
        if (b[0] != value[i])
            return SP_CACHE_ENOMEM;
    }
    return SP_CACHE_OK;
}
