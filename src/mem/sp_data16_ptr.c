#include <arch/zxn.h>
#include "mem/mem.h"

/* Must be linked in main memory: it replaces whatever is at 0xC000-0xFFFF,
 * and fn must be in main memory too.
 * A dot command's bank pages are translated through _z_page_table. */
void *sp_data16_ptr(sp_data16_ptr_fn_t fn, void *data, uint8_t page) __naked __preserves_regs(iyl,iyh) __z88dk_callee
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
    dec b
    inc a
    out (c),a
    inc b
    in a,(c)                    ; a = MMU7
    ld c,h                      ; c = page
    ld h,a
    ex (sp),hl                  ; hl = data; the old MMU6 and MMU7 on the stack
    push hl                     ; the argument of fn
#ifdef dotn
    ld hl,#__z_page_table
    ld a,c
    add hl,a
    ld a,(hl)
    nextreg __REG_MMU6,a
    inc hl
    ld a,(hl)
    nextreg __REG_MMU7,a
#else
    ld a,c
    nextreg __REG_MMU6,a
    inc a
    nextreg __REG_MMU7,a
#endif
    ex de,hl
    call sp_data16_ptr_call     ; hl = what fn returns
    pop af
    pop de
    ld a,e
    nextreg __REG_MMU6,a
    ld a,d
    nextreg __REG_MMU7,a
    ret

sp_data16_ptr_call:
    jp (hl)
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

void *sp_data16_ptr(sp_data16_ptr_fn_t fn, void *data, uint8_t page) __z88dk_callee
{
    uint8_t old6 = ZXN_READ_REG(REG_MMU6);
    uint8_t old7 = ZXN_READ_REG(REG_MMU7);
    void *result;

#ifdef dotn
    ZXN_WRITE_MMU6(_z_page_table[page]);
    ZXN_WRITE_MMU7(_z_page_table[page + 1]);
#else
    ZXN_WRITE_MMU6(page);
    ZXN_WRITE_MMU7(page + 1);
#endif
    result = fn(data);
    ZXN_WRITE_MMU6(old6);
    ZXN_WRITE_MMU7(old7);
    return result;
}
 */
