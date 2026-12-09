#include <arch/zxn.h>
#include "mem/mem.h"

/* Must be linked in main memory: it replaces whatever is at 0xC000-0xDFFF.
 * MMU7 is not touched. A dot command's bank pages are translated through
 * _z_page_table. */
void *sp_far8_ptr(sp_far8_ptr_fn_t fn, void *data, uint8_t page) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)fn;
    (void)data;
    (void)page;
__asm
    pop hl
    pop de                      ; de = fn
    pop bc                      ; bc = data
    dec sp
    ex (sp),hl                  ; h = page; the return address goes back
    push bc
    ld bc,#__IO_NEXTREG_REG
    ld a,#0x56
    out (c),a
    inc b
    in l,(c)                    ; l = MMU6
    ld a,h                      ; a = page
    ex (sp),hl                  ; hl = data; the old MMU6 on the stack
    push hl                     ; the argument of fn
#ifdef dotn
    ld hl,#__z_page_table
    add hl,a
    ld a,(hl)
#endif
    nextreg __REG_MMU6,a
    ex de,hl
    call sp_far8_ptr_call       ; hl = what fn returns
    pop af
    pop de
    ld a,e
    nextreg __REG_MMU6,a
    ret

sp_far8_ptr_call:
    jp (hl)
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void *sp_far8_ptr(sp_far8_ptr_fn_t fn, void *data, uint8_t page) __z88dk_callee
{
    uint8_t old6 = ZXN_READ_REG(REG_MMU6);
    void *result;

#ifdef dotn
    ZXN_WRITE_MMU6(_z_page_table[page]);
#else
    ZXN_WRITE_MMU6(page);
#endif
    result = fn(data);
    ZXN_WRITE_MMU6(old6);
    return result;
}
 */
