#include <arch/zxn/esxdos.h>
#include "mem/mem.h"

#ifndef dotn
#error "sp_page_free is for dot commands only (-Ddotn). A NEX owns all the RAM and plans its own pages: docs/mem.md, RAM in a NEX"
#endif

/* esx_ide_bank_free returns 0 on success. Every page is tried. */
int8_t sp_page_free(uint8_t n, const uint8_t *pages)
{
    int8_t result = 0;

    while (n) {
        n--;
        if (esx_ide_bank_free(ESX_BANKTYPE_RAM, pages[n]) != 0) result = -1;
    }
    return result;
}
