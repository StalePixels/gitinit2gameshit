#include "mem/mem.h"

/* Two sp_poke calls, so a word that crosses an 8K page boundary is written to
 * both pages. */
void sp_pokew(uint16_t offset, uint16_t value, uint8_t page)
{
    sp_poke(offset, (uint8_t)value, page);
    sp_poke(offset + 1, (uint8_t)(value >> 8), page);
}
