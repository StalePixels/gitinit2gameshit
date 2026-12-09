#include <arch/zxn.h>
#include "mem/mem.h"

/* The pair may lie in slots 0-5 only; slots 6 and 7 hold banked code. */
int8_t sp_mmu_pair_map(uint8_t slot, uint8_t page_lo, uint8_t page_hi) __naked __preserves_regs(d,e,iyl,iyh) __z88dk_callee
{
    (void)slot;
    (void)page_lo;
    (void)page_hi;
__asm
    pop hl
    pop bc                      ; c = slot, b = page_lo
    dec sp
    ex (sp),hl                  ; h = page_hi; the return address goes back
    ld a,c
    cp a,#5
    jr nc,sp_mmu_pair_map_refuse
    ld l,b
    add a,#0x50                 ; NextReg 0x50 + slot
    ld bc,#__IO_NEXTREG_REG
    out (c),a
    inc b
    out (c),l
    dec b
    inc a                       ; NextReg 0x50 + slot + 1
    out (c),a
    inc b
    out (c),h
    ld l,#0
    ret

sp_mmu_pair_map_refuse:
    ld l,#0xFF                  ; -1
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

int8_t sp_mmu_pair_map(uint8_t slot, uint8_t page_lo, uint8_t page_hi) __z88dk_callee
{
    if (slot > 4) return -1;
    ZXN_WRITE_REG(REG_MMU0 + slot, page_lo);
    ZXN_WRITE_REG(REG_MMU0 + slot + 1, page_hi);
    return 0;
}
 */
