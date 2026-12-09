#include <arch/zxn.h>
#include "mem/mem.h"

/* Must be linked below 0xE000: in main memory, or in a CODE page. It
 * replaces whatever is at 0xE000-0xFFFF. MMU6 is not touched. A dot
 * command's bank pages are translated through _z_page_table. */
void *sp_data8_ptr(sp_data8_ptr_fn_t fn, void *data, uint8_t page) __naked __preserves_regs(iyl,iyh) __z88dk_callee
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
    ld a,#0x57
    out (c),a
    inc b
    in l,(c)                    ; l = MMU7
    ld a,h                      ; a = page
    ex (sp),hl                  ; hl = data; the old MMU7 on the stack
    push hl                     ; the argument of fn
#ifdef dotn
    ld hl,#__z_page_table
    add hl,a
    ld a,(hl)
#endif
    nextreg __REG_MMU7,a
    ex de,hl
    call sp_data8_ptr_call      ; hl = what fn returns
    pop af
    pop de
    ld a,e
    nextreg __REG_MMU7,a
    ret

sp_data8_ptr_call:
    jp (hl)
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void *sp_data8_ptr(sp_data8_ptr_fn_t fn, void *data, uint8_t page) __z88dk_callee
{
    uint8_t old7 = ZXN_READ_REG(REG_MMU7);
    void *result;

#ifdef dotn
    ZXN_WRITE_MMU7(_z_page_table[page]);
#else
    ZXN_WRITE_MMU7(page);
#endif
    result = fn(data);
    ZXN_WRITE_MMU7(old7);
    return result;
}
 */
