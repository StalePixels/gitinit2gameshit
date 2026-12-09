#include <stdint.h>
#include <arch/zxn.h>
#include "irq/irq.h"

/* The handler pointer that sp_irq_isr calls, in sp_irq_isr.asm. */
extern sp_irq_handler_t sp_irq_handler;

/* Hardware IM2 with the ULA frame interrupt only. It runs once, at setup,
 * so it can be linked in a bank; the vector table points at sp_irq_isr and
 * sp_irq_spurious, which sp_irq_isr.asm keeps in main memory.
 * NextReg 0xC0 is interrupt control, 0xC4-0xC6 the interrupt enables and
 * 0xC8-0xCA the interrupt status. */
uint8_t sp_irq_im2_on(void *table, sp_irq_handler_t handler) __naked __preserves_regs(iyl,iyh) __z88dk_callee
{
    (void)table;
    (void)handler;
__asm
    pop bc                      ; bc = return address
    pop de                      ; de = table
    pop hl                      ; hl = handler
    push bc                     ; callee: the arguments are gone

    ld a,e
    and a,#0x1F                 ; the vector supplies bits 4:0 of the address
    jr z,sp_irq_im2_on_aligned
    ld l,#1
    ret

sp_irq_im2_on_aligned:
    di
    ld (_sp_irq_handler),hl

    ; every entry to sp_irq_spurious, then entry 11 (ULA) to sp_irq_isr
    ld h,d
    ld l,e
    ld bc,#_sp_irq_spurious
    ld a,#16
sp_irq_im2_on_fill:
    ld (hl),c
    inc hl
    ld (hl),b
    inc hl
    dec a
    jr nz,sp_irq_im2_on_fill

    ld hl,#22                   ; entry 11, 2 bytes per entry
    add hl,de
    ld bc,#_sp_irq_isr
    ld (hl),c
    inc hl
    ld (hl),b

    ld a,d
    ld i,a

    ; NextReg 0xC0: bits 7:5 vector, bit 3 stackless nmi kept, bit 0 = hw im2
    ld bc,#__IO_NEXTREG_REG
    ld a,#REG_INTERRUPT_CONTROL
    out (c),a
    inc b
    in a,(c)
    and a,#RIC_ENABLE_STACKLESS_NMI
    or a,e
    or a,#RIC_MODE_HW_IM2
    nextreg REG_INTERRUPT_CONTROL,a

    nextreg REG_INTERRUPT_ENABLE_0,#RI0_ULA ; ULA interrupt only
    nextreg REG_INTERRUPT_ENABLE_1,#0x00 ; no ctc interrupts
    nextreg REG_INTERRUPT_ENABLE_2,#0x00 ; no uart interrupts
    nextreg REG_INTERRUPT_STATUS_0,#RI0_LINE | RI0_ULA ; clear status: line, ula
    nextreg REG_INTERRUPT_STATUS_1,#0xFF ; clear status: ctc 0-7
    nextreg REG_INTERRUPT_STATUS_2,#0x77 ; clear status: uart 0 and 1

    im 2
    ei
    ld l,#0
    ret
__endasm;
}

/* The same routine in C, with the same arguments and result, for reading and
 * for copying into a program. It is not compiled.

#include <arch/zxn.h>
#include <intrinsic.h>
#include <im2.h>

uint8_t sp_irq_im2_on(void *table, sp_irq_handler_t handler) __z88dk_callee
{
    uint16_t *entry = table;
    uint8_t i;

    if ((uint16_t)table & 0x1F)          // the vector supplies bits 4:0 of the address
        return 1;
    intrinsic_di();
    sp_irq_handler = handler;
    for (i = 0; i < 16; ++i)
        entry[i] = (uint16_t)sp_irq_spurious;
    entry[11] = (uint16_t)sp_irq_isr;    // entry 11 is the ULA
    im2_init(table);                     // I = table's high byte, IM 2

    // bits 7:5 vector, bit 3 stackless NMI kept, bit 0 hardware IM2
    ZXN_WRITE_REG(REG_INTERRUPT_CONTROL, (ZXN_READ_REG(REG_INTERRUPT_CONTROL) & RIC_ENABLE_STACKLESS_NMI) | (uint8_t)(uint16_t)table | RIC_MODE_HW_IM2);
    ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_0, RI0_ULA);   // ULA interrupt only
    ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_1, 0x00);   // no CTC interrupts
    ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_2, 0x00);   // no UART interrupts
    ZXN_WRITE_REG(REG_INTERRUPT_STATUS_0, RI0_LINE | RI0_ULA);   // clear status: line, ULA
    ZXN_WRITE_REG(REG_INTERRUPT_STATUS_1, 0xFF);   // clear status: CTC 0-7
    ZXN_WRITE_REG(REG_INTERRUPT_STATUS_2, 0x77);   // clear status: UART 0 and 1
    intrinsic_ei();
    return 0;
}
 */
