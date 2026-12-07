#include "mem/mem.h"

/* Two sp_peek calls, so a word that crosses an 8K page boundary is read from
 * both pages. */
uint16_t sp_peekw(uint16_t offset, uint8_t page)
{
    return sp_peek(offset, page) | ((uint16_t)sp_peek(offset + 1, page) << 8);
}
