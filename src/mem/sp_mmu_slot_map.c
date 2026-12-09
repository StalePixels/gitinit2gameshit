#include <arch/zxn.h>
#include "mem/mem.h"

/* Slot 6 is refused: sp_far8 and sp_far16 run called code there. */
int8_t sp_mmu_slot_map(uint8_t slot, uint8_t page) __naked __preserves_regs(d,e,iyl,iyh) __z88dk_callee
{
    (void)slot;
    (void)page;
__asm
    pop hl
    ex (sp),hl                  ; l = slot, h = page; the return address goes back
    ld a,l
    cp a,#8
    jr nc,sp_mmu_slot_map_refuse
    cp a,#6
    jr z,sp_mmu_slot_map_refuse
    add a,#0x50                 ; NextReg 0x50 + slot
    ld bc,#__IO_NEXTREG_REG
    out (c),a
    inc b
    out (c),h
    ld l,#0
    ret

sp_mmu_slot_map_refuse:
    ld l,#0xFF                  ; -1
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

int8_t sp_mmu_slot_map(uint8_t slot, uint8_t page) __z88dk_callee
{
    if (slot > 7 || slot == 6) return -1;
    ZXN_WRITE_REG(REG_MMU0 + slot, page);
    return 0;
}
 */
