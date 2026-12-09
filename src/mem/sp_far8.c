#include <arch/zxn.h>
#include "mem/mem.h"

/* Must be linked in main memory: it replaces whatever is at 0xC000-0xDFFF.
 * MMU7 is not touched. A dot command's bank pages are translated through
 * _z_page_table. */
void *sp_far8(sp_far8_fn_t fn, uint8_t page) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)fn;
    (void)page;
__asm
    pop hl
    pop de                      ; de = fn
    dec sp
    ex (sp),hl                  ; h = page; the return address goes back
    ld bc,#__IO_NEXTREG_REG
    ld a,#0x56
    out (c),a
    inc b
    in l,(c)                    ; l = MMU6
    push hl                     ; the old MMU6
    ld a,h
#ifdef dotn
    ld hl,#__z_page_table
    add hl,a
    ld a,(hl)
#endif
    nextreg __REG_MMU6,a
    ex de,hl
    call sp_far8_call           ; hl = what fn returns
    pop de
    ld a,e
    nextreg __REG_MMU6,a
    ret

sp_far8_call:
    jp (hl)
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void *sp_far8(sp_far8_fn_t fn, uint8_t page) __z88dk_callee
{
    uint8_t old6 = ZXN_READ_REG(REG_MMU6);
    void *result;

#ifdef dotn
    ZXN_WRITE_MMU6(_z_page_table[page]);
#else
    ZXN_WRITE_MMU6(page);
#endif
    result = fn();
    ZXN_WRITE_MMU6(old6);
    return result;
}
 */
