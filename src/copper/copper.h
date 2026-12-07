/*
 * copper.h - the copper: building instructions, writing them to copper
 * memory, and setting its run mode.
 *
 * Copper memory holds 1024 16-bit instructions (2K bytes), high byte first.
 * An instruction list in Z80 memory is an array of uint16_t, one per
 * instruction, already in copper memory byte order: build each one with
 * SP_COPPER_WAIT, SP_COPPER_MOVE, SP_COPPER_NOOP or SP_COPPER_HALT, not
 * from the hardware word.
 *
 * sp_copper_load writes each instruction with NextReg 0x63, which puts all
 * 16 bits into copper memory at once. The copper therefore never reads half
 * of an old instruction and half of a new one. Which frame a change shows
 * in is the caller's choice: write the instructions for a line only while
 * the copper is past them in the current frame (see docs/copper.md).
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_COPPER_H
#define SP_COPPER_H

#include <stdint.h>

/* Number of instructions that copper memory holds. */
#define SP_COPPER_SIZE  1024

/*
 * Instructions, as stored in a uint16_t list (high byte of the hardware
 * word in the low byte of the uint16_t, so the bytes are in copper memory
 * order).
 *
 * SP_COPPER_WAIT(line, h): wait until the video line is `line` (0-511) and
 *   the horizontal position is at least `h` (0-63, in steps of 8 pixels of
 *   the 256-pixel ULA area). Hardware word 1HHHHHHV VVVVVVVV.
 * SP_COPPER_MOVE(reg, value): write `value` to NextReg `reg` (0x00-0x7F).
 *   Hardware word 0RRRRRRR DDDDDDDD.
 * SP_COPPER_NOOP: do nothing for one copper clock. Hardware word 0x0000.
 * SP_COPPER_HALT: wait for line 511, position 63, which never comes. Ends
 *   a list. Hardware word 0xFFFF.
 */
#define SP_COPPER_WAIT(line, h) \
    ((uint16_t)((((uint16_t)(line) & 0xFF) << 8) | 0x80 | (((h) & 0x3F) << 1) | (((uint16_t)(line) >> 8) & 0x01)))
#define SP_COPPER_MOVE(reg, value) \
    ((uint16_t)((((uint16_t)(value) & 0xFF) << 8) | ((reg) & 0x7F)))
#define SP_COPPER_NOOP  ((uint16_t)0x0000)
#define SP_COPPER_HALT  ((uint16_t)0xFFFF)

/* Run modes: NextReg 0x62 bits 7:6. */
#define SP_COPPER_STOP   0x00   /* stopped; the program counter is kept */
#define SP_COPPER_RESET  0x40   /* start at instruction 0 */
#define SP_COPPER_START  0x80   /* start at the kept program counter */
#define SP_COPPER_FRAME  0xC0   /* start at instruction 0, and go back to 0 at line 0, position 0 of each frame */

/*
 * sp_copper_load - write count instructions from list into copper memory,
 * from instruction index upwards.
 *   index: 0-1023. count: 0-65535; 0 writes nothing. Past instruction 1023
 *   the writes wrap to instruction 0. Not checked.
 *   Each instruction goes in with NextReg 0x63 (all 16 bits at once).
 *   Sets the copper memory address with NextRegs 0x61 and 0x62 and keeps
 *   the run mode in 0x62 bits 7:6, so a running copper is not stopped or
 *   restarted.
 *   Changes NextRegs 0x61, 0x62 bits 2:0, copper memory, and the NextReg
 *   selected at port 0x243B.
 *   MMU: none. Calls: none.
 */
void sp_copper_load(uint16_t index, const uint16_t *list, uint16_t count) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_copper_mode - write the run mode, one of SP_COPPER_STOP,
 * SP_COPPER_RESET, SP_COPPER_START, SP_COPPER_FRAME, to NextReg 0x62.
 *   Writing the mode the copper already has does nothing; to restart a
 *   list from instruction 0, write SP_COPPER_STOP first.
 *   Also sets copper memory address bits 10:8 to 0.
 *   Changes NextReg 0x62.
 *   MMU: none. Calls: none.
 */
void sp_copper_mode(uint8_t mode);

#endif
