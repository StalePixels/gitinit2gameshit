/*
 * palette.h - reading and writing the Next palettes (NextRegs 0x40, 0x41,
 * 0x43, 0x44).
 *
 * The palette argument
 * --------------------
 * Every function takes the palette to work on as a NextReg 0x43 "select"
 * value: one of z88dk's RPC_SELECT_* names from <arch/zxn.h>, for example
 * RPC_SELECT_LAYER_2_PALETTE_0 or RPC_SELECT_SPRITES_PALETTE_1. Only bits
 * 6:4 of it are used. The function reads NextReg 0x43, sets bits 6:4 to
 * this palette and bit 7 to 0 (index auto-increment on), keeps bits 3:0
 * (which palettes are shown, ULANext), and writes NextReg 0x43 back as it
 * was before it returns.
 *
 * Entries and counts
 * ------------------
 * first and index are palette indexes 0-255. count is 1-255, or 0 for 256,
 * so a whole palette can be passed in one call; first + count must be at
 * most 256.
 *
 * The 9-bit form
 * --------------
 * A 9-bit colour is the two bytes NextReg 0x44 takes, in the order it
 * takes them:
 *   1st byte: RRRGGGBB, the top eight bits of the colour
 *   2nd byte: bit 0 = the lowest blue bit; for a Layer 2 palette, bit 7 = 1
 *             makes the entry a Layer 2 priority colour; other bits 0.
 * In a byte buffer, entry n is bytes 2n and 2n+1. As a uint16_t, the
 * 1st byte is the low byte and the 2nd byte the high byte, so a uint16_t
 * array in Z80 memory has the same layout as the byte buffer.
 *
 * Checks: each function that takes first and count checks the range once,
 * before any entry, and returns SP_PAL_EINVAL for first + count > 256.
 * palette uses bits 6:4 only. Colour bytes are written as they are, except
 * for the levels that sp_pal_9bit_fade changes. src and dst are not checked.
 *
 * All functions leave NextReg 0x40 (the palette index) changed. None
 * changes an MMU slot or calls another library function.
 *
 * zsdcc, -clib=sdcc_iy. Uses z88dk's <arch/zxn.h>.
 */

#ifndef SP_PALETTE_H
#define SP_PALETTE_H

#include <stdint.h>

/* Return values. */
#define SP_PAL_OK      0
#define SP_PAL_EINVAL  1   /* an argument is out of range */

/*
 * sp_pal_8bit_load
 * Writes count 8-bit colours (RRRGGGBB, one byte each) from src to the
 * palette, from index first (NextReg 0x41). The hardware makes the lowest
 * blue bit the OR of the two blue bits, and clears the priority bit.
 * Returns SP_PAL_OK, or SP_PAL_EINVAL (nothing written) if
 * first + count > 256.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
uint8_t sp_pal_8bit_load(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count);

/*
 * sp_pal_9bit_load
 * Writes count 9-bit colours (two bytes each, see above) from src to the
 * palette, from index first (NextReg 0x44).
 * Returns SP_PAL_OK, or SP_PAL_EINVAL (nothing written) if
 * first + count > 256.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
uint8_t sp_pal_9bit_load(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count);

/*
 * sp_pal_9bit_fade
 * Writes count 9-bit colours from src to the palette, from index first, with
 * R, G and B each times level / 8, rounded to the nearest (a half goes up).
 * Level 0 is black and level 8 writes the colours as they are. Bits 7:1 of
 * the 2nd byte, with the priority bit, stay.
 * An entry with a 1st byte equal to the global transparent colour (NextReg
 * 0x14) is written as it is, except in a sprite palette. Another colour can become the
 * transparent one on its way to black: docs/palette.md says when.
 * level: 0-8. Not checked: a higher level writes wrong colours.
 * Returns SP_PAL_OK, or SP_PAL_EINVAL (nothing written) if
 * first + count > 256.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
uint8_t sp_pal_9bit_fade(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count, uint8_t level);

/*
 * sp_pal_8bit_fill
 * Writes one 8-bit colour (RRRGGGBB) to count entries from index first.
 * Returns SP_PAL_OK, or SP_PAL_EINVAL (nothing written) if
 * first + count > 256.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
uint8_t sp_pal_8bit_fill(uint8_t palette, uint8_t first, uint8_t value, uint8_t count);

/*
 * sp_pal_8bit_ramp
 * Writes each entry's own index as its 8-bit colour, for count entries
 * from index first: entry n gets RRRGGGBB = n. With first 0 and count 0 (256)
 * this is the standard palette, where a pixel value is its own colour.
 * Returns SP_PAL_OK, or SP_PAL_EINVAL (nothing written) if
 * first + count > 256.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
uint8_t sp_pal_8bit_ramp(uint8_t palette, uint8_t first, uint8_t count);

/*
 * sp_pal_9bit_save
 * Reads count entries from index first into dst, in the 9-bit form (two
 * bytes each, see above; dst needs 2 * count bytes, 512 for a count of
 * 0). The 1st byte is read from NextReg 0x41 and the 2nd from NextReg
 * 0x44.
 * Returns SP_PAL_OK, or SP_PAL_EINVAL (nothing read) if
 * first + count > 256.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
uint8_t sp_pal_9bit_save(uint8_t palette, uint8_t first, uint8_t *dst, uint8_t count);

/*
 * sp_pal_9bit_set
 * Writes one 9-bit colour (see above) to entry index. Both bytes are
 * written as they are; nothing is checked.
 * Changes: NextReg 0x40. MMU: none. Calls: none.
 */
void sp_pal_9bit_set(uint8_t palette, uint8_t index, uint16_t colour);

/*
 * sp_rgb333_to_9bit
 * Builds the 9-bit form from three 3-bit levels.
 * r, g, b: 0-7; higher bits are ignored.
 * Returns the colour as a uint16_t (see above), priority bit 0.
 * MMU: none. Calls: none.
 */
uint16_t sp_rgb333_to_9bit(uint8_t r, uint8_t g, uint8_t b);

/*
 * sp_rgb333_from_9bit
 * Splits the 9-bit form into three 3-bit levels, 0-7 each. The priority
 * bit is ignored.
 * colour: as returned by sp_rgb333_to_9bit, or two bytes read by
 *   sp_pal_9bit_save.
 * r, g, b: where the levels are stored.
 * MMU: none. Calls: none.
 */
void sp_rgb333_from_9bit(uint16_t colour, uint8_t *r, uint8_t *g, uint8_t *b);

#endif
