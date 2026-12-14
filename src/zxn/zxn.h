#ifndef SP_ZXN_H
#define SP_ZXN_H

#include <arch/zxn.h>
#include <arch/zxn/sysvar.h>
#include <stdint.h>
#include <stdio.h>

/*
 * General Next names that z88dk does not give: a 16-bit view of a system
 * variable, print control codes, and NextReg values with no z88dk name.
 *
 * It includes z88dk's <arch/zxn.h> and <arch/zxn/sysvar.h>, so a file that
 * includes it also has z88dk's port, NextReg and system variable names
 * (__IO_*, REG_*, __REG_*, SYSVAR_*). Use those for every name z88dk has.
 *
 * Assembly files (.asm) get z88dk's names with
 *     INCLUDE "config_zxn_private.inc"
 * which defines them as constants local to the file.
 */

/* Ports that z88dk has no name for */
#define SP_IO_KEMPSTON_1      0x1F     /* Kempston joystick 1, MD pad 1 */
#define SP_IO_KEMPSTON_2      0x37     /* Kempston joystick 2, MD pad 2 */
#define SP_IO_MOUSE_X         0xFBDF   /* Kempston mouse X */
#define SP_IO_MOUSE_Y         0xFFDF   /* Kempston mouse Y */
#define SP_IO_MOUSE_BUTTONS   0xFADF   /* Kempston mouse wheel and buttons */
#define SP_IO_UART_SELECT     0x153B   /* UART select */
#define SP_IO_CTC_0           0x183B   /* CTC channel 0 */
#define SP_IO_CTC_1           0x193B   /* CTC channel 1 */
#define SP_IO_CTC_2           0x1A3B   /* CTC channel 2 */

/* System variables */

/* FRAMES, the 50 Hz frame counter: its low 16 bits. z88dk's SYSVAR_FRAMES
 * is the whole 3-byte counter as an array. */
#define SP_SYSVAR_FRAMES  (*(uint16_t *)(__SYSVAR_FRAMES))

/* Print control codes, sent with printf. Each one changes the attribute or
 * the position for the text printed after it. */

#define SP_PRINT_INK(k)                 printf("\x10%c", '0'+k)
#define SP_PRINT_PAPER(k)               printf("\x11%c", '0'+k)
#define SP_PRINT_FLASH(k)               printf("\x12%c",30+k)
#define SP_PRINT_FLASH_ON()             printf("\x12\x31")
#define SP_PRINT_FLASH_OFF()            printf("\x12\x30")
#define SP_PRINT_BRIGHT(k)              printf("\x13%d", k)
#define SP_PRINT_BRIGHT_ON()            printf("\x13""1")
#define SP_PRINT_BRIGHT_OFF()           printf("\x13""0")
#define SP_PRINT_AT(row, col)           printf("\x16%c%c", col, row)
#define SP_PRINT_AT_STR(row, col, ...)  printf("\x16%c%c%s", col, row, __VA_ARGS__)

/* NextReg 0x15 (REG_SPRITE_LAYER_SYSTEM), bits 4:2: the two blend layer
 * orders. z88dk names the other six (RSLS_LAYER_PRIORITY_*). */
#define SP_RSLS_LAYER_PRIORITY_BLEND    0x18   /* (U|T) S (T|U) (B+L), colours clamped to 0-7 */
#define SP_RSLS_LAYER_PRIORITY_BLEND_5  0x1C   /* (U|T) S (T|U) (B+L-5), colours clamped to 0-7 */

/* NextReg 0x6C (REG_DEFAULT_TILEMAP_ATTRIBUTE): the palette offset is
 * bits 7:4 (RDTA_PALETTE_OFFSET_MASK). */
#define SP_RDTA_PALETTE_OFFSET_SHIFT  4

/* Port 0x303B (__IO_SPRITE_SLOT): the sprite slot is bits 5:0. */
#define SP_SPR_SLOT_MASK  0x3F

/* Sprite attributes 0 and 2: a 9-bit X is its low 8 bits in attribute 0
 * and bit 8 in bit 0 of attribute 2. */
#define SP_SPR_X_LSB(x)  ((uint8_t)((x) & 0x00FF))
#define SP_SPR_X_MSB(x)  ((uint8_t)(((x) & 0x0100) >> 8))

#endif
