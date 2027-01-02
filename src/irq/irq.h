#ifndef SP_IRQ_H
#define SP_IRQ_H

#include <stdint.h>

/*
 * Interrupts and video timing.
 *
 * sp_irq_isr.asm (sp_irq_isr, sp_irq_spurious and the handler pointer) is
 * assembly in SECTION code_user and bss_user, so it stays in main memory.
 * The handler that sp_irq_isr calls, and the vector table, must be in main
 * memory too: an interrupt can arrive while any bank is mapped.
 * sp_irq_im2_on and sp_irq_vector_set are setup code: link them in main
 * memory or in a bank, as the program chooses.
 */

/* The line sp_frame_wait counts: the first line after the 192 ULA pixel
 * rows. The active line count is 0 at ULA pixel row 0 (NextReg 0x64). */
#define SP_FRAME_LINE 192

/* A C interrupt handler. It runs with interrupts disabled; it must not
 * enable them. */
typedef void (*sp_irq_handler_t)(void);

/*
 * sp_irq_im2_on - start hardware IM2 mode with the ULA frame interrupt only.
 *   table:   address of a 32-byte vector table. Its low 5 bits must be 0
 *            (32-byte aligned): the hardware vector takes bits 7:5 from
 *            NextReg 0xC0 and bits 4:1 from the interrupt source.
 *            Entry 11 (the ULA) is set to sp_irq_isr, the other 15 to
 *            sp_irq_spurious, which only does ei and reti.
 *   handler: the C function sp_irq_isr calls, or 0 for none.
 *   Sets I to the table's high byte, NextReg 0xC0 to hardware IM2 with the
 *   table's bits 7:5 (bit 3, the stackless NMI setting, is kept), NextReg
 *   0xC4 to the ULA interrupt only, 0xC5 and 0xC6 to 0, clears the status
 *   bits in 0xC8-0xCA, executes im 2, and enables interrupts. Changes the
 *   NextReg selected at port 0x243B.
 *   Returns 0, or 1 when table is not 32-byte aligned (nothing is changed).
 *   MMU: none. Calls: sp_irq_isr (by address; link sp_irq_isr.asm, which
 *   also holds sp_irq_spurious and the handler pointer).
 */
uint8_t sp_irq_im2_on(void *table, sp_irq_handler_t handler) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_irq_isr - the interrupt routine sp_irq_im2_on puts at vector 11.
 *   Not called from C. Saves AF, BC, DE, HL, their alternates, IX and IY,
 *   and the NextReg number selected at port 0x243B; calls the handler given
 *   to sp_irq_im2_on (if not 0); restores all of them; then ei and reti.
 *   A read of port 0x243B returns the selected NextReg number, and in
 *   hardware IM2 mode the reti is what ends the pending ULA interrupt.
 *   A program that builds its own table can put this address in it, after
 *   sp_irq_im2_on has stored the handler.
 *   MMU: none. Calls: the handler.
 */
void sp_irq_isr(void) __preserves_regs(a,b,c,d,e,h,l,iyl,iyh);

/*
 * sp_irq_spurious - the routine sp_irq_im2_on puts at the other 15 vectors:
 *   ei and reti. Not called from C. It is in sp_irq_isr.asm.
 */
void sp_irq_spurious(void) __preserves_regs(a,b,c,d,e,h,l,iyl,iyh);

/* The entries of the vector table that sp_irq_vector_set sets. */
#define SP_IRQ_LINE    0                       /* the line interrupt */
#define SP_IRQ_CTC(n)  ((uint8_t)(3 + (n)))    /* CTC channel n, 0 to 7 */

/*
 * sp_irq_vector_set - give the line interrupt or a CTC channel a routine of
 * its own, or take it away. Call it after sp_irq_im2_on.
 *   entry: SP_IRQ_LINE or SP_IRQ_CTC(n).
 *   isr:   the interrupt routine, in main memory, or 0. The hardware calls
 *          it, not sp_irq_isr: it saves every register that it uses, and
 *          the NextReg selected at port 0x243B if it selects another, and
 *          it ends with ei and reti.
 *   Finds the table from I and NextReg 0xC0 and sets the entry. With an isr,
 *   clears the source's status (NextReg 0xC8 or 0xC9) and enables it (0xC4
 *   or 0xC5). With 0, disables the source and puts sp_irq_spurious in the
 *   entry. The other sources keep their settings.
 *   It does not set the line (NextRegs 0x22 and 0x23) or start the CTC.
 *   Interrupts can be on: they are off during the call, and then as they were.
 *   Changes the NextReg selected at port 0x243B.
 *   Returns 0, or 1 for an entry that is neither (nothing is changed).
 *   MMU: none. Calls: sp_irq_save, sp_irq_restore, sp_irq_isr (link
 *   sp_irq_isr.asm, which holds sp_irq_spurious).
 */
uint8_t sp_irq_vector_set(uint8_t entry, void (*isr)(void));

/*
 * sp_irq_save - disable interrupts and return the previous state.
 *   Returns a value for sp_irq_restore.
 *   MMU: none. Calls: none.
 */
uint8_t sp_irq_save(void) __preserves_regs(b,c,d,e,iyl,iyh);

/*
 * sp_irq_restore - put back the interrupt state from sp_irq_save
 * (enables interrupts only if they were enabled then).
 *   MMU: none. Calls: none.
 */
void sp_irq_restore(uint8_t state) __preserves_regs(a,b,c,d,e,h,l,iyl,iyh) __z88dk_fastcall;

/*
 * sp_scanline_wait - wait until the active video line (NextRegs 0x1E/0x1F)
 * reaches `line`.
 *   line: 0 to 511, and a line the current video mode has. Lines 0-191 are
 *         the ULA pixel rows; SP_FRAME_LINE is always there.
 *         Not checked: a line the mode does not have never comes, and
 *         the function never returns.
 *   Returns at the first read that finds the line at or past `line` after
 *   having been before it (or after the count wrapped to 0), so a short
 *   miss of the exact line does not lose a frame. If the beam is at `line`
 *   when called, it waits for the next frame.
 *   Polls, so it works at any CPU speed and with interrupts off.
 *   Changes the NextReg selected at port 0x243B.
 *   MMU: none. Calls: none.
 */
void sp_scanline_wait(uint16_t line);

/*
 * sp_frame_wait - wait for n frame boundaries (arrivals at SP_FRAME_LINE).
 *   n: 0 to 65535; 0 returns at once.
 *   The first boundary can come at once if the beam is just before
 *   SP_FRAME_LINE, so the wait is between n-1 and n frames.
 *   Works at any CPU speed and with interrupts off.
 *   Changes the NextReg selected at port 0x243B.
 *   MMU: none. Calls: sp_scanline_wait.
 */
void sp_frame_wait(uint16_t n);

/*
 * sp_video_is_60hz - 1 when the video runs at 60 Hz, else 0.
 *   Reads NextReg 0x05 bit 2. Pentagon timing (NextReg 0x03 bits 6:4 = 100)
 *   is always 50 Hz, so it returns 0 there.
 *   Changes the NextReg selected at port 0x243B.
 *   MMU: none. Calls: none.
 */
uint8_t sp_video_is_60hz(void);

#endif
