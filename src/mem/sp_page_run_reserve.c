#include <arch/zxn/esxdos.h>
#include "mem/mem.h"

#ifndef dotn
#error "sp_page_run_reserve is for dot commands only (-Ddotn). A NEX owns all the RAM and plans its own pages: docs/mem.md, RAM in a NEX"
#endif

/* Tries each even start page from the highest that fits down to page 0.
 * esx_ide_bank_reserve returns 0 on success. */
uint8_t sp_page_run_reserve(uint8_t n)
{
    uint8_t total = esx_ide_bank_total(ESX_BANKTYPE_RAM);
    uint8_t start;
    uint8_t count;

    if (n == 0 || total == 0xFF || n > total) return SP_PAGE_NONE;

    for (start = (total - n) & 0xFE; ; start -= 2) {
        for (count = 0; count != n; count++) {
            if (esx_ide_bank_reserve(ESX_BANKTYPE_RAM, (uint8_t)(start + count)) != 0) break;
        }
        if (count == n) return start;
        while (count) {
            count--;
            esx_ide_bank_free(ESX_BANKTYPE_RAM, (uint8_t)(start + count));
        }
        if (start == 0) break;
    }
    return SP_PAGE_NONE;
}
