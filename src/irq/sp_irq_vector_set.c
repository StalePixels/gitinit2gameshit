#include <stdint.h>
#include <arch/zxn.h>
#include "irq/irq.h"

/* The high byte of the vector table's address. */
static uint8_t i_read(void) __naked __preserves_regs(b,c,d,e,h,iyl,iyh)
{
__asm
    ld a,i
    ld l,a
    ret
__endasm;
}

/* The source is off while its entry changes. In hardware IM2 mode a request
 * that came while the source was on stays pending when the source goes off,
 * and runs the routine that the entry has then. */
uint8_t sp_irq_vector_set(uint8_t entry, void (*isr)(void))
{
    void (**vector)(void);
    uint8_t bit;
    uint8_t enabled;
    uint8_t state;

    if (entry == SP_IRQ_LINE)
        bit = RI0_LINE;
    else if (entry >= SP_IRQ_CTC(0) && entry <= SP_IRQ_CTC(7))
        bit = 1 << (entry - SP_IRQ_CTC(0));
    else
        return 1;

    state = sp_irq_save();
    vector = (void (**)(void))(((uint16_t)i_read() << 8)
        | (ZXN_READ_REG(REG_INTERRUPT_CONTROL) & RIC_IM2_VECTOR_MASK));
    vector += entry;

    if (entry == SP_IRQ_LINE) {
        enabled = ZXN_READ_REG(REG_INTERRUPT_ENABLE_0) & (uint8_t)~bit;
        ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_0, enabled);
        *vector = isr ? isr : sp_irq_spurious;
        if (isr) {
            ZXN_WRITE_REG(REG_INTERRUPT_STATUS_0, bit);
            ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_0, enabled | bit);
        }
    } else {
        enabled = ZXN_READ_REG(REG_INTERRUPT_ENABLE_1) & (uint8_t)~bit;
        ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_1, enabled);
        *vector = isr ? isr : sp_irq_spurious;
        if (isr) {
            ZXN_WRITE_REG(REG_INTERRUPT_STATUS_1, bit);
            ZXN_WRITE_REG(REG_INTERRUPT_ENABLE_1, enabled | bit);
        }
    }
    sp_irq_restore(state);
    return 0;
}
