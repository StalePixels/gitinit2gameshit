#include <arch/zxn.h>
#include "mem/mem.h"

/* Reading a NextReg selects it at port 0x243B. */
uint8_t sp_mmu_slot_get(uint8_t slot) __naked __preserves_regs(d,e,h,iyl,iyh) __z88dk_fastcall
{
    (void)slot;
__asm
    ld a,l
    cp a,#8
    jr nc,sp_mmu_slot_get_none
    add a,#0x50                 ; NextReg 0x50 + slot
    ld bc,#__IO_NEXTREG_REG
    out (c),a
    inc b
    in l,(c)
    ret

sp_mmu_slot_get_none:
    ld l,#0xFF                  ; SP_PAGE_NONE
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

uint8_t sp_mmu_slot_get(uint8_t slot) __z88dk_fastcall
{
    if (slot > 7) return SP_PAGE_NONE;
    return ZXN_READ_REG(REG_MMU0 + slot);
}
 */
