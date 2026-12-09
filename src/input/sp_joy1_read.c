#include <stdint.h>
#include "input/input.h"
#include "zxn/zxn.h"

/* Port 0x1F gives pad 1's stick and buttons active high (1 = down). B is 0: the
   port decodes the low byte only. */
uint8_t sp_joy1_read(void) __naked __preserves_regs(d,e,iyl,iyh)
{
__asm
    ld bc,#SP_IO_KEMPSTON_1
    in l,(c)                    ; SP_JOY_* bits, 1 = down
    ret
__endasm;
}

/* The same routine in C, with the same result, for reading and for copying into a
 * program. It is not compiled.

#include <z80.h>

uint8_t sp_joy1_read(void)
{
    return z80_inp(SP_IO_KEMPSTON_1);
}
 */
