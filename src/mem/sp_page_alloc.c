#include <arch/zxn/esxdos.h>
#include "mem/mem.h"

#ifndef dotn
#error "sp_page_alloc is for dot commands only (-Ddotn). A NEX owns all the RAM and plans its own pages: docs/mem.md, RAM in a NEX"
#endif

/* esx_ide_bank_alloc returns 0xFF on failure; no RAM page has that number. */
int8_t sp_page_alloc(uint8_t n, uint8_t *out)
{
    uint8_t got;
    uint8_t page;

    for (got = 0; got != n; got++) {
        page = esx_ide_bank_alloc(ESX_BANKTYPE_RAM);
        if (page == 0xFF) {
            while (got) {
                got--;
                esx_ide_bank_free(ESX_BANKTYPE_RAM, out[got]);
            }
            return -1;
        }
        out[got] = page;
    }
    return 0;
}
