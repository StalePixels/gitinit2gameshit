#include <stdint.h>
#include <arch/zxn.h>
#include "copper/copper.h"

/* NextReg 0x62 bits 7:6 are the run mode and bits 2:0 the copper memory
 * address bits 10:8. Bits 5:3 are 0. */
void sp_copper_mode(uint8_t mode)
{
    ZXN_NEXTREGA(REG_COPPER_CONTROL_H, mode & 0xC0);
}
