/*
 * ay.h - register writes to the Next's three AY chips (ports 0xFFFD and
 * 0xBFFD).
 *
 * The chosen chip
 * ---------------
 * Port 0xFFFD chooses a chip and a register of it, and port 0xBFFD writes the
 * register. The choice stays until the next one and every program part shares
 * it: sp_ay_write writes the chip that the last sp_ay_chip chose.
 *
 * Chips 1 and 2 need turbosound, NextReg 0x08 bit 1 (RP3_ENABLE_TURBOSOUND).
 * With it off the hardware ignores sp_ay_chip, and every write goes to the
 * chip that was chosen before. No function here changes NextReg 0x08.
 *
 * Interrupts
 * ----------
 * The functions do not disable interrupts. When an interrupt also writes the
 * AY chips, the rest of the program calls sp_ay_chip and the writes that
 * belong to it with interrupts off. With the tracker folder, nothing else
 * writes the chips (docs/tracker.md): a program changes sp_trk_chip in its
 * effects function instead.
 *
 * Plain C. No function here changes an MMU slot. Works in a NEX and in a dot
 * command.
 *
 * Checks: no argument is checked.
 */

#ifndef SP_AY_H
#define SP_AY_H

#include <stdint.h>

/*
 * sp_ay_chip: choose the chip that sp_ay_write writes, and turn both its
 * sides, left and right, on.
 *   chip: 0 to 2. Not checked.
 * Changes: the chip chosen at port 0xFFFD. MMU: none.
 * Calls: none.
 */
void sp_ay_chip(uint8_t chip);

/*
 * sp_ay_write: write a register of the chosen chip.
 *   reg:   0 to 15. Not checked: a higher number can choose another chip.
 *   value: the byte.
 * Changes: the register, and the register chosen at port 0xFFFD. MMU: none.
 * Calls: none.
 */
void sp_ay_write(uint8_t reg, uint8_t value);

/*
 * sp_ay_silence: on all three chips, set the three volumes to 0 and turn tone
 * and noise off on every channel (register 7 = 0x3F). The other registers
 * stay. Chip 0 is chosen at the end, and both sides of every chip are on.
 * Changes: registers 7 to 10 of each chip, and the chip and register chosen
 * at port 0xFFFD. MMU: none.
 * Calls: sp_ay_chip, sp_ay_write.
 */
void sp_ay_silence(void);

#endif
