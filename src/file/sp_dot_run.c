#include <stdint.h>
#include <arch/zxn.h>
#include <arch/zxn/esxdos.h>
#include <intrinsic.h>
#include "file/file.h"
#include "irq/irq.h"

#ifdef dotn
#error "sp_dot_run is for a NEX only: NextZXOS does not let a dot command run another one (M_EXECCMD)"
#endif

/* Runs a dot command with M_EXECCMD (z88dk's esx_m_execcmd).
 * The call needs the ROM in MMU0 and MMU1 and the system variables page
 * (page 10, the lower half of bank 5) in MMU2, so the function maps them
 * for the call and puts the old pages back afterwards.
 * A dot command can map its own pages at 0x8000-0xBFFF, where the NEX keeps
 * its IM2 vector table and interrupt routine, and can return with IM 1 and
 * interrupts enabled. So the call runs with interrupts disabled and, when
 * hardware IM2 is on (NextReg 0xC0 bit 0), in IM 1 with that bit clear.
 * Afterwards IM 2, NextReg 0xC0 and the interrupt state are put back. */
uint16_t sp_dot_run(char *cmdline)
{
    uint8_t ints = sp_irq_save();
    uint8_t c0 = ZXN_READ_REG(REG_INTERRUPT_CONTROL);
    uint8_t mmu0 = ZXN_READ_REG(REG_MMU0);
    uint8_t mmu1 = ZXN_READ_REG(REG_MMU1);
    uint8_t mmu2 = ZXN_READ_REG(REG_MMU2);
    uint16_t r;

    ZXN_WRITE_MMU0(0xFF);
    ZXN_WRITE_MMU1(0xFF);
    ZXN_WRITE_MMU2(10);

    if (c0 & 1) {
        ZXN_NEXTREGA(REG_INTERRUPT_CONTROL, c0 & (uint8_t)~RIC_MODE_HW_IM2);
        intrinsic_im_1();
    }
    r = esx_m_execcmd(cmdline);
    intrinsic_di();
    ZXN_WRITE_MMU0(mmu0);
    ZXN_WRITE_MMU1(mmu1);
    ZXN_WRITE_MMU2(mmu2);
    if (c0 & 1) {
        ZXN_NEXTREGA(REG_INTERRUPT_CONTROL, c0);
        intrinsic_im_2();
    }
    sp_irq_restore(ints);
    return r;
}
