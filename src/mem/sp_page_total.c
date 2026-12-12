#include <arch/zxn.h>
#include "irq/irq.h"
#include "mem/mem.h"

/* The NextZXOS call IDE_BANK ($01BD), reason rc_bank_total, through the
 * esxDOS hook M_P3DOS ($94) with C = 7. The hook needs the system variables
 * page (page 10, the lower half of bank 5) in MMU2. In a NEX it also needs
 * the ROM (0xFF) in MMU0 and MMU1; a dot command runs with them in place
 * and keeps its own code at 0x2000. The call pages RAM bank 7 at 0xC000
 * and runs on the TSTACK, so this code and its stack must be in 0x6000 to
 * 0xBFFF, and MMU6 and MMU7 are put back afterwards.
 * It runs with interrupts off and, when hardware IM2 is on (NextReg 0xC0
 * bit 0), in IM 1 with that bit clear, as sp_dot_run does. Afterwards the
 * slots, NextReg 0xC0, IM 2 and the interrupt state are put back.
 * M_P3DOS keeps IX and IY; the other registers, the alternate set too,
 * change. */
uint8_t sp_page_total(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    call _sp_irq_save           ; l = the interrupt state; interrupts off
    push hl
    ld bc,#__IO_NEXTREG_REG
    ld a,#__REG_MMU6
    out (c),a
    inc b
    in e,(c)                    ; e = MMU6
    dec b
    inc a
    out (c),a
    inc b
    in d,(c)                    ; d = MMU7
    dec b
    push de
    ld a,#__REG_MMU2
    out (c),a
    inc b
    in e,(c)                    ; e = MMU2
    dec b
    ld a,#REG_INTERRUPT_CONTROL
    out (c),a
    inc b
    in d,(c)                    ; d = NextReg 0xC0
    dec b
    push de
    ld a,d
    and a,#RIC_MODE_HW_IM2
    jr z,sp_page_total_im
    ld a,d
    and a,#0xFF - RIC_MODE_HW_IM2
    nextreg REG_INTERRUPT_CONTROL,a
    im 1
sp_page_total_im:
#ifndef dotn
    ld a,#__REG_MMU0
    out (c),a
    inc b
    in e,(c)                    ; e = MMU0
    dec b
    inc a
    out (c),a
    inc b
    in d,(c)                    ; d = MMU1
    push de
    nextreg __REG_MMU0,#0xFF
    nextreg __REG_MMU1,#0xFF
#endif
    nextreg __REG_MMU2,#10
    ld hl,#__nextos_rc_banktype_zx * 256 + __nextos_rc_bank_total
    exx
    ld de,#__NEXTOS_IDE_BANK
    ld c,#7
    rst __ESX_RST_SYS
    defb __ESX_M_P3DOS
    ld h,e                      ; h = the number of pages
    jr c,sp_page_total_ok
    ld h,#0xFF                  ; no carry: the call failed
sp_page_total_ok:
    di
#ifndef dotn
    pop de
    ld a,e
    nextreg __REG_MMU0,a
    ld a,d
    nextreg __REG_MMU1,a
#endif
    pop de
    ld a,e
    nextreg __REG_MMU2,a
    ld a,d
    and a,#RIC_MODE_HW_IM2
    jr z,sp_page_total_slots
    ld a,d
    nextreg REG_INTERRUPT_CONTROL,a
    im 2
sp_page_total_slots:
    pop de
    ld a,e
    nextreg __REG_MMU6,a
    ld a,d
    nextreg __REG_MMU7,a
    ld a,h
    pop hl                      ; l = the interrupt state
    call _sp_irq_restore        ; keeps a
    ld l,a
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

#include <arch/zxn/esxdos.h>
#include <intrinsic.h>

uint8_t sp_page_total(void)
{
    uint8_t ints = sp_irq_save();
    uint8_t c0 = ZXN_READ_REG(REG_INTERRUPT_CONTROL);
    uint8_t mmu2 = ZXN_READ_REG(REG_MMU2);
    uint8_t mmu6 = ZXN_READ_REG(REG_MMU6);
    uint8_t mmu7 = ZXN_READ_REG(REG_MMU7);
#ifndef dotn
    uint8_t mmu0 = ZXN_READ_REG(REG_MMU0);
    uint8_t mmu1 = ZXN_READ_REG(REG_MMU1);
#endif
    uint8_t total;

    if (c0 & RIC_MODE_HW_IM2) {
        ZXN_NEXTREGA(REG_INTERRUPT_CONTROL, c0 & (uint8_t)~RIC_MODE_HW_IM2);
        intrinsic_im_1();
    }
#ifndef dotn
    ZXN_WRITE_MMU0(0xFF);
    ZXN_WRITE_MMU1(0xFF);
#endif
    ZXN_WRITE_MMU2(10);
    total = esx_ide_bank_total(ESX_BANKTYPE_RAM);
    intrinsic_di();
#ifndef dotn
    ZXN_WRITE_MMU0(mmu0);
    ZXN_WRITE_MMU1(mmu1);
#endif
    ZXN_WRITE_MMU2(mmu2);
    if (c0 & RIC_MODE_HW_IM2) {
        ZXN_NEXTREGA(REG_INTERRUPT_CONTROL, c0);
        intrinsic_im_2();
    }
    ZXN_WRITE_MMU6(mmu6);
    ZXN_WRITE_MMU7(mmu7);
    sp_irq_restore(ints);
    return total;
}
 */
