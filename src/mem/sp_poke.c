#include <arch/zxn.h>
#include "mem/mem.h"

/* Must be linked below 0xE000: in main memory, or in a CODE page.
 * It maps the byte's page in MMU7 for one write, uses no stack while that
 * page is mapped, and puts the old MMU7 back. A dot command's bank pages are
 * translated through _z_page_table. */
void sp_poke(uint16_t offset, uint8_t value, uint8_t page) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)offset;
    (void)value;
    (void)page;
__asm
    pop de                      ; de = the return address
    pop hl                      ; hl = offset
    pop bc                      ; c = value, b = page
    push de
    ld a,h
    rlca
    rlca
    rlca
    and a,#7
    add a,b                     ; a = page + offset / 8192
#ifdef dotn
    ld de,#__z_page_table
    add de,a
    ld a,(de)
#endif
    ld e,a                      ; e = the page to map
    ld a,h
    or a,#0xE0
    ld h,a                      ; hl = the byte in MMU7
    ld d,c                      ; d = value
    ld bc,#__IO_NEXTREG_REG
    ld a,#0x57
    out (c),a
    inc b
    in b,(c)                    ; b = MMU7
    ld a,e
    nextreg __REG_MMU7,a
    ld (hl),d
    ld a,b
    nextreg __REG_MMU7,a
    ret
__endasm;
}

/* The same routine in C, with the same arguments, for reading and for
 * copying into a program. It is not compiled.

void sp_poke(uint16_t offset, uint8_t value, uint8_t page) __z88dk_callee
{
    uint8_t old7 = ZXN_READ_REG(REG_MMU7);

    page += (uint8_t)(offset >> 13);
#ifdef dotn
    ZXN_WRITE_MMU7(_z_page_table[page]);
#else
    ZXN_WRITE_MMU7(page);
#endif
    *(volatile uint8_t *)SP_PTR(0xE000u | (offset & 0x1FFFu)) = value;
    ZXN_WRITE_MMU7(old7);
}
 */
