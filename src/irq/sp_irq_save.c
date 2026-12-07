#include <z80.h>
#include <intrinsic.h>
#include "irq/irq.h"

/* The state is the flags that z88dk's z80_get_int_state returns: bit 0
 * (carry) is 1 when interrupts were enabled. ld a,i can read P/V as 0 when
 * an interrupt is accepted during it, so a zero word is put below the
 * stack first: an interrupt overwrites it with its return address. */
uint8_t sp_irq_save(void) __naked __preserves_regs(b,c,d,e,iyl,iyh)
{
__asm
    ld hl,#0
    push hl
    pop hl                      ; a zero word below the stack
    scf
    ld a,i
    jp pe,sp_irq_save_ints      ; enabled: carry set
    dec sp
    dec sp
    pop hl                      ; the word below the stack
    ld a,h
    or a,l
    jr z,sp_irq_save_ints       ; no interrupt came: disabled, carry clear
    scf                         ; an interrupt came during ld a,i: enabled
sp_irq_save_ints:
    push af
    pop hl                      ; l = the flags
    di
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_irq_save(void)
{
    uint8_t state = z80_get_int_state();

    intrinsic_di();
    return state;
}
 */
