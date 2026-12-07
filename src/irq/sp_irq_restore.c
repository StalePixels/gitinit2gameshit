#include <z80.h>
#include "irq/irq.h"

/* state bit 0 is 1 when interrupts were enabled (sp_irq_save). */
void sp_irq_restore(uint8_t state) __naked __preserves_regs(a,b,c,d,e,h,l,iyl,iyh) __z88dk_fastcall
{
    (void)state;
__asm
    bit 0,l
    jr z,sp_irq_restore_off
    ei
    ret

sp_irq_restore_off:
    di
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void sp_irq_restore(uint8_t state) __z88dk_fastcall
{
    z80_set_int_state(state);
}
 */
