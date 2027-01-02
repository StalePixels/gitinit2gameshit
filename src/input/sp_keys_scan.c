#include <stdint.h>
#include "input/input.h"
#include "zxn/zxn.h"

/* Port 0xFE gives one half row for each 0 bit in the high byte of the port
   address, bits 4:0, active low (0 = down). They are inverted so that 1 = down. */
void sp_keys_scan(uint8_t *rows) __naked __preserves_regs(d,e,iyl,iyh) __z88dk_fastcall
{
    (void)rows;
__asm
    ld bc,#0xFE00 | __IO_FE     ; half row 0: bit 0 of b is 0
sp_keys_scan_row:
    in a,(c)
    cpl
    and a,#0x1F
    ld (hl),a
    inc hl
    rlc b                       ; the next half row; carry is clear after the last
    jr c,sp_keys_scan_row
    ret
__endasm;
}

/* The same routine in C, with the same argument and result, for reading and
 * for copying into a program. It is not compiled.

#include <z80.h>

void sp_keys_scan(uint8_t *rows) __z88dk_fastcall
{
    uint8_t row;

    for (row = 0; row < 8; ++row)
        rows[row] = (uint8_t)~z80_inp((uint16_t)(uint8_t)~(1 << row) << 8 | __IO_FE) & 0x1F;
}
 */
