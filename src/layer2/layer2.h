/*
 * layer2.h - Layer 2 display control and drawing.
 *
 * How these functions reach Layer 2 memory
 * ----------------------------------------
 * There are two methods. The program chooses one when it compiles the
 * library: with -Ddotn (a dot command, -subtype=dotn) or -DSP_L2_IRQ_ON
 * the MMU method, without both (a NEX) the port method. Both always reach
 * the active Layer 2, whose first 16K bank is read from the hardware
 * (NextReg 0x12), never the shadow Layer 2.
 *
 * Both methods:
 *   - save the interrupt state and disable interrupts while Layer 2 is
 *     mapped, then put the saved interrupt state back, unless the program
 *     defines SP_L2_IRQ_ON (see "Interrupts on" below);
 *   - put back what they changed (port 0x123B or the MMU slot) before they
 *     return.
 *
 * Port method (NEX, no dotn, no SP_L2_IRQ_ON)
 * --------------------------
 * The functions use the Layer 2 memory mapping of port 0x123B and change
 * no MMU slot. Layer 2 is handled as 16K parts: part 0 is the bank in
 * NextReg 0x12, part 1 the next bank, and so on. A function selects a part
 * with the port's 16K bank offset (a write with bit 4 set), then maps "the
 * first 16K of Layer 2" over 0x0000-0x3FFF for writes (bit 0) and, where it
 * must read, for reads (bit 2). The hardware adds the offset to the bank in
 * NextReg 0x12. A function reads port 0x123B first, writes that value back
 * at the end, and leaves the 16K bank offset at 0. One port write changes
 * the part, so this is the faster method.
 *
 * DivMMC memory takes priority over this mapping. While DivMMC is paged in
 * at 0x0000-0x3FFF (its conmem bit, or automap; a dot command runs with
 * DivMMC paged in), the port method does not reach Layer 2: writes to
 * 0x2000-0x3FFF land in DivMMC RAM, writes to 0x0000-0x1FFF are lost, and
 * reads come from DivMMC. Multiface memory, when paged in, also takes
 * priority. This is why a dot command must use the MMU method.
 *
 * Rules for the port method. While Layer 2 is mapped, CPU and DMA writes
 * to 0x0000-0x3FFF go to Layer 2, and in the functions that map reads,
 * reads from 0x0000-0x3FFF (including instruction fetches) come from
 * Layer 2, whether MMU slots 0 and 1 hold ROM or RAM. So:
 *   - do not call these functions while DivMMC or Multiface memory is
 *     paged in;
 *   - the stack, every buffer passed to these functions, the static data
 *     of the dma folder (used by the clear functions) and the static data
 *     of sp_l2_320_rect_fill_dma (the DMA reads the colour from it) must
 *     not lie in 0x0000-0x3FFF;
 *   - the functions that map reads (the pixel_get functions,
 *     sp_l2_256_fill_runs, the 640
 *     pixel_put, pixel_put_clip, rect_fill with z88dk's memset, and
 *     blit16_masked, and the zx7_load and zx7_load_page functions with
 *     z88dk's dzx7_standard) must not be linked in 0x0000-0x3FFF;
 *   - no interrupt handler may change port 0x123B.
 *
 * MMU method (dot command, -Ddotn; any build with -DSP_L2_IRQ_ON)
 * ---------------------------------------------------------------
 * The functions map the 8K page of Layer 2 they need into MMU slot
 * SP_L2_MMU_SLOT and put the slot's previous page back before they return.
 * The page is 2 * (NextReg 0x12) plus the 8K page index inside Layer 2. It
 * is a physical page number from the hardware, so it is used as it is,
 * never looked up in a page table. SP_L2_MMU_SLOT is 2 (0x4000-0x5FFF)
 * unless the program defines it with -DSP_L2_MMU_SLOT=n. In a dot command
 * the build stops for any value outside 2-5 (slots 0 and 1 are under
 * DivMMC in a dot command, slots 6 and 7 hold banked code). In a NEX with
 * SP_L2_IRQ_ON it stops for any value outside 2-7 (DivMMC memory takes
 * priority over slots 0 and 1). The zx7_load functions also use the slot
 * after it, so they stop the build when SP_L2_MMU_SLOT is the highest
 * value allowed: 5 in a dot command, 7 in a NEX. This method is slower:
 * an MMU write is needed every 8K instead of every 16K, and the clear
 * functions send twice as many DMA programs. It does not touch port
 * 0x123B.
 *
 * Rules for the MMU method:
 *   - the stack, every buffer passed to these functions, the static data
 *     of the dma folder (used by the clear functions) and of
 *     sp_l2_320_rect_fill_dma, the column passed to sp_l2_320_col_fill_dma,
 *     and the code of these functions and of sp_dma_fill, dzx7_standard
 *     and memset must not lie in the slot's 8K (for the zx7_load
 *     functions, in the 16K of the slot and the one after it);
 *   - no interrupt handler may change that MMU slot;
 *   - NextReg 0x12 must hold a bank whose whole Layer 2 lies in RAM.
 *
 * Interrupts on (SP_L2_IRQ_ON)
 * ----------------------------
 * With -DSP_L2_IRQ_ON, every build type uses the MMU method, a NEX too:
 * the port method maps Layer 2 over 0x0000-0x3FFF, where interrupt code
 * can be. The functions then leave the interrupt state as it is: no di,
 * and no save and restore of the interrupt state. The library must be
 * compiled with the same SP_L2_IRQ_ON setting as the program. An interrupt
 * can then come while Layer 2 is mapped, so in addition to the rules of
 * the MMU method:
 *   - the interrupt handler, its vector table, the code and data it uses,
 *     and the stack must not lie in the slot (for the zx7_load functions,
 *     in the slot and the one after it). The handler must not read or
 *     write that memory;
 *   - the interrupt handler must keep the NextReg selected at port 0x243B,
 *     as sp_irq_isr does: the functions select NextRegs there to read them;
 *   - the functions that program the zxnDMA (the clear functions through
 *     sp_dma_fill, sp_l2_256_shadow_rows_clear, and the _dma functions)
 *     send their program in parts; the interrupt handler must not use the
 *     zxnDMA.
 * sp_dma_fill, which the clear functions and sp_l2_256_shadow_rows_clear
 * call, still disables interrupts for each fill. In continuous mode the
 * zxnDMA holds the CPU until each transfer ends, so an interrupt waits for
 * the end of the current DMA transfer: one 8K page for a clear function,
 * one row or column for a _dma function.
 *
 * Memory order of the modes
 * -------------------------
 *   256x192, 8 bits per pixel: row order. Byte y*256 + x of Layer 2.
 *     Part y/64 holds 64 rows; 8K page y/32 holds 32 rows. Three parts.
 *   320x256, 8 bits per pixel: column order. Byte x*256 + y of Layer 2.
 *     Part x/64 holds 64 columns; 8K page x/32. Five parts.
 *   640x256, 4 bits per pixel: column order of bytes, two pixels per byte.
 *     Byte (x/2)*256 + y of Layer 2; even x is bits 7:4 (the left pixel),
 *     odd x is bits 3:0. Part x/128; 8K page x/64. Five parts. A pixel
 *     value is 0-15; the palette offset in NextReg 0x70 is added to the
 *     top four bits of the palette index.
 *
 * Coordinates and sizes
 * ---------------------
 * The pixel_get, rect_fill and blit16 functions take a uint8_t for every
 * value whose range fits in 8 bits: y in every mode, x and the width in
 * 256x192 mode, and the height. x and the width in 320x256 and 640x256
 * modes are uint16_t. A width or height that can be 256 is a uint8_t
 * where 0 means 256.
 *
 * The pixel_put functions take int16_t coordinates, so
 * sp_l2_256_pixel_put, sp_l2_320_pixel_put and sp_l2_640_pixel_put and
 * their _clip forms have the sp_draw_plot_t signature of "draw/draw.h"
 * and can be passed to the draw functions as they are.
 *
 * Where the checks are:
 *   - A function for one mode (sp_l2_256_*, sp_l2_320_*, sp_l2_640_*)
 *     checks no argument and does not clip. The caller keeps every
 *     argument in the range the function's entry gives. A value outside it
 *     writes to the wrong place, and can write to memory outside Layer 2.
 *   - Where a caller needs clipping, there are both forms: the unchecked
 *     function and its _clip form, which takes the same arguments and
 *     skips what is off the screen. sp_l2_256_pixel_put_clip,
 *     sp_l2_320_pixel_put_clip and sp_l2_640_pixel_put_clip accept any
 *     position; pass one of them to the draw functions for a shape that
 *     can leave the screen.
 *   - sp_l2_mode_set, sp_l2_bank_set, sp_l2_clip_set, sp_l2_zx7_load and
 *     sp_l2_zx7_load_page check their arguments and return SP_L2_EINVAL,
 *     with nothing written, for a value out of range. The zx7_load
 *     functions cannot check the decompressed length.
 *   - No function checks a src pointer or the size of its buffer.
 *
 * zsdcc, -clib=sdcc_iy. Uses z88dk's <arch/zxn.h>, <z80.h>, <intrinsic.h>
 * and <compress/zx7.h>.
 */

#ifndef SP_LAYER2_H
#define SP_LAYER2_H

#include <stdint.h>

/* Return values. */
#define SP_L2_OK      0
#define SP_L2_EINVAL  1   /* an argument is out of range */

/* Modes for sp_l2_mode_set (NextReg 0x70 bits 5:4). */
#define SP_L2_MODE_256  0x00   /* 256x192, 8 bits per pixel */
#define SP_L2_MODE_320  0x10   /* 320x256, 8 bits per pixel */
#define SP_L2_MODE_640  0x20   /* 640x256, 4 bits per pixel */

/* Flip bits for sp_l2_320_blit16_masked_flip. Both together turn the
 * block by 180 degrees. */
#define SP_L2_FLIP_X  0x01   /* mirror left to right */
#define SP_L2_FLIP_Y  0x02   /* mirror top to bottom */

/* Run directions for sp_l2_256_fill_runs. */
#define SP_L2_RUN_LEFT   0
#define SP_L2_RUN_RIGHT  1
#define SP_L2_RUN_UP     2
#define SP_L2_RUN_DOWN   3

/* Port 0x123B bits that z88dk's <arch/zxn.h> has no name for. */
#define SP_L2_PORT_READ_ENABLE    0x04   /* map Layer 2 for memory reads */
#define SP_L2_PORT_OFFSET_SELECT  0x10   /* this write sets the 16K bank offset */

/* SP_L2_MMU_METHOD: defined when the functions use the MMU method. */
#if defined(dotn) || defined(SP_L2_IRQ_ON)
#define SP_L2_MMU_METHOD
#endif

#ifdef SP_L2_MMU_METHOD
#ifndef SP_L2_MMU_SLOT
#define SP_L2_MMU_SLOT  2
#endif
#ifdef dotn
#if SP_L2_MMU_SLOT < 2 || SP_L2_MMU_SLOT > 5
#error "SP_L2_MMU_SLOT must be 2, 3, 4 or 5: slots 0 and 1 are under DivMMC in a dot command, and slots 6 and 7 hold banked code"
#endif
#else
#if SP_L2_MMU_SLOT < 2 || SP_L2_MMU_SLOT > 7
#error "SP_L2_MMU_SLOT must be 2 to 7 in a NEX with SP_L2_IRQ_ON: DivMMC memory takes priority over slots 0 and 1"
#endif
#endif
#endif

#ifdef SP_L2_INTERNAL
/*
 * Used only by this folder's .c files, which define SP_L2_INTERNAL before
 * including this header. Layer 2 is addressed in 8K pages: pg is the page
 * index inside Layer 2 (0-9) and addr the offset inside that page
 * (0-0x1FFF). Each function declares SP_L2_STATE, brackets its accesses
 * with SP_L2_BEGIN and SP_L2_END, and calls SP_L2_PAGE(pg) before it uses
 * SP_L2_PTR(pg, addr) or SP_L2_VPTR(pg, addr). pg must be a plain variable.
 */
#include <arch/zxn.h>
#include <z80.h>
#include <intrinsic.h>
#include "mem/mem.h"

#ifdef SP_L2_MMU_METHOD

#if SP_L2_MMU_SLOT == 2
#define SP_L2_MMU_REG  REG_MMU2
#elif SP_L2_MMU_SLOT == 3
#define SP_L2_MMU_REG  REG_MMU3
#elif SP_L2_MMU_SLOT == 4
#define SP_L2_MMU_REG  REG_MMU4
#elif SP_L2_MMU_SLOT == 5
#define SP_L2_MMU_REG  REG_MMU5
#elif SP_L2_MMU_SLOT == 6
#define SP_L2_MMU_REG  REG_MMU6
#else
#define SP_L2_MMU_REG  REG_MMU7
#endif
#define SP_L2_WINDOW  ((uint16_t)SP_L2_MMU_SLOT << 13)

/* SP_L2_INTS_OFF and SP_L2_INTS_BACK are statements with their own
 * semicolons, and empty with SP_L2_IRQ_ON. */
#ifdef SP_L2_IRQ_ON
#define SP_L2_STATE  uint8_t sp_saved; uint8_t sp_cur; uint8_t sp_base
#define SP_L2_INTS_OFF
#define SP_L2_INTS_BACK
#else
#define SP_L2_STATE  uint8_t sp_ints; uint8_t sp_saved; uint8_t sp_cur; uint8_t sp_base
#define SP_L2_INTS_OFF   sp_ints = z80_get_int_state(); intrinsic_di();
#define SP_L2_INTS_BACK  z80_set_int_state(sp_ints);
#endif

#define SP_L2_BEGIN(flags) do { \
        SP_L2_INTS_OFF \
        sp_saved = ZXN_READ_REG(SP_L2_MMU_REG); \
        sp_base = (uint8_t)((ZXN_READ_REG(REG_LAYER_2_RAM_BANK) & 0x7F) << 1); \
        sp_cur = 0xFF; \
    } while (0)

#define SP_L2_PAGE(pg) do { \
        if ((uint8_t)(pg) != sp_cur) { \
            sp_cur = (uint8_t)(pg); \
            ZXN_NEXTREGA(SP_L2_MMU_REG, sp_base + sp_cur); \
        } \
    } while (0)

#define SP_L2_PTR(pg, addr)   SP_PTR(SP_L2_WINDOW | (uint16_t)(addr))
#define SP_L2_VPTR(pg, addr)  ((volatile uint8_t *)SP_PTR(SP_L2_WINDOW | (uint16_t)(addr)))

#define SP_L2_END() do { \
        ZXN_NEXTREGA(SP_L2_MMU_REG, sp_saved); \
        SP_L2_INTS_BACK \
    } while (0)

#else /* port method */

#define SP_L2_STATE  uint8_t sp_ints; uint8_t sp_saved; uint8_t sp_cur

/* flags: IL2C_ENABLE_LOWER_16K and/or SP_L2_PORT_READ_ENABLE. */
#define SP_L2_BEGIN(flags) do { \
        sp_ints = z80_get_int_state(); \
        intrinsic_di(); \
        sp_saved = IO_LAYER_2_CONFIG & 0xCF; \
        IO_LAYER_2_CONFIG = (sp_saved & IL2C_SHOW_LAYER_2) | (flags); \
        sp_cur = 0xFF; \
    } while (0)

/* One 16K part holds two 8K pages; the offset changes only with the part. */
#define SP_L2_PAGE(pg) do { \
        if ((uint8_t)((pg) >> 1) != sp_cur) { \
            sp_cur = (uint8_t)((pg) >> 1); \
            IO_LAYER_2_CONFIG = SP_L2_PORT_OFFSET_SELECT | sp_cur; \
        } \
    } while (0)

#define SP_L2_PTR(pg, addr)   ((uint8_t *)((((uint16_t)(pg) & 1) << 13) | (uint16_t)(addr)))
#define SP_L2_VPTR(pg, addr)  ((volatile uint8_t *)((((uint16_t)(pg) & 1) << 13) | (uint16_t)(addr)))

#define SP_L2_END() do { \
        IO_LAYER_2_CONFIG = SP_L2_PORT_OFFSET_SELECT; \
        IO_LAYER_2_CONFIG = sp_saved; \
        z80_set_int_state(sp_ints); \
    } while (0)

#endif /* SP_L2_MMU_METHOD */
#endif /* SP_L2_INTERNAL */

/*
 * sp_l2_mode_set
 * Sets the Layer 2 resolution and palette offset (NextReg 0x70).
 * mode: SP_L2_MODE_256, SP_L2_MODE_320 or SP_L2_MODE_640.
 * palette_offset: 0-15.
 * Returns SP_L2_OK, or SP_L2_EINVAL (nothing written) if an argument is
 * out of range.
 * MMU: none. Calls: none.
 */
uint8_t sp_l2_mode_set(uint8_t mode, uint8_t palette_offset);

/*
 * sp_l2_show
 * Turns the Layer 2 display on (port 0x123B bit 1). The port's other
 * settings are kept.
 * MMU: none. Calls: none.
 */
void sp_l2_show(void);

/*
 * sp_l2_hide
 * Turns the Layer 2 display off (port 0x123B bit 1). The port's other
 * settings are kept.
 * MMU: none. Calls: none.
 */
void sp_l2_hide(void);

/*
 * sp_l2_bank_set
 * Sets the 16K RAM bank where the active Layer 2 starts (NextReg 0x12).
 * bank: 16K bank number, 0-127.
 * Returns SP_L2_OK, or SP_L2_EINVAL (nothing written) if bank > 127.
 * MMU: none. Calls: none.
 */
uint8_t sp_l2_bank_set(uint8_t bank);

/*
 * sp_l2_clip_set
 * Sets the Layer 2 clip window (NextReg 0x18) in pixels of the current
 * mode, read from NextReg 0x70, so call it after sp_l2_mode_set. Edges
 * are inclusive. It resets the Layer 2 clip index (NextReg 0x1C bit 0),
 * then writes the four values.
 * The hardware holds X in units of 1 pixel in 256x192 mode, 2 pixels in
 * 320x256 mode and 4 pixels in 640x256 mode. In the wide modes x1 is
 * rounded down to the start of its unit and x2 is rounded up to the end
 * of its unit.
 * x1, x2: 0-255, 0-319 or 0-639 for the mode.
 * y1, y2: 0-255 (0-191 is the visible range in 256x192 mode).
 * Returns SP_L2_OK, or SP_L2_EINVAL (nothing written) if x1 or x2 is out
 * of range for the mode.
 * MMU: none. Calls: none.
 */
uint8_t sp_l2_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2);

/*
 * sp_l2_clear
 * Fills all of the active Layer 2 with one colour, with the DMA. It reads
 * the resolution from NextReg 0x70: three 16K parts for 256x192, five for
 * 320x256 and 640x256, one 16K DMA fill per part with the port method and
 * one 8K fill per page with the MMU method. For 640x256 a byte holds two pixels, so the caller
 * passes the byte to repeat (both pixels).
 * colour: the byte written to every byte of Layer 2.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: sp_dma_fill.
 */
void sp_l2_clear(uint8_t colour);

/*
 * sp_l2_256_clip_set
 * As sp_l2_clip_set, for 256x192 mode, without reading NextReg 0x70.
 * The hardware holds X in units of 1 pixel in this mode. X is in pixels.
 * x1, x2: 0-255.
 * y1, y2: 0-255 (0-191 is the visible range).
 * Checks no argument: every value of its uint8_t arguments is valid.
 * MMU: none. Calls: none.
 */
void sp_l2_256_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2);

/*
 * sp_l2_256_clear
 * As sp_l2_clear, for 256x192 mode, without reading NextReg 0x70: fills
 * the three 16K parts of the active Layer 2.
 * colour: the byte written to every byte of those parts.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: sp_dma_fill.
 */
void sp_l2_256_clear(uint8_t colour);

/*
 * sp_l2_320_clip_set
 * As sp_l2_clip_set, for 320x256 mode, without reading NextReg 0x70.
 * The hardware holds X in units of 2 pixels in this mode. x1 is
 * rounded down to the start of its unit and x2 is rounded up to the
 * end of its unit.
 * x1, x2: 0-319.
 * y1, y2: 0-255.
 * Arguments are not checked: values outside these ranges are not handled.
 * MMU: none. Calls: none.
 */
void sp_l2_320_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2);

/*
 * sp_l2_320_clear
 * As sp_l2_clear, for 320x256 mode, without reading NextReg 0x70: fills
 * the five 16K parts of the active Layer 2.
 * colour: the byte written to every byte of those parts.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: sp_dma_fill.
 */
void sp_l2_320_clear(uint8_t colour);

/*
 * sp_l2_640_clip_set
 * As sp_l2_clip_set, for 640x256 mode, without reading NextReg 0x70.
 * The hardware holds X in units of 4 pixels in this mode. x1 is
 * rounded down to the start of its unit and x2 is rounded up to the
 * end of its unit.
 * x1, x2: 0-639.
 * y1, y2: 0-255.
 * Arguments are not checked: values outside these ranges are not handled.
 * MMU: none. Calls: none.
 */
void sp_l2_640_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2);

/*
 * sp_l2_640_clear
 * As sp_l2_clear, for 640x256 mode, without reading NextReg 0x70: fills
 * the five 16K parts of the active Layer 2. A byte holds two pixels, so
 * the caller passes the byte to repeat.
 * colour: the byte written to every byte of those parts.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: sp_dma_fill.
 */
void sp_l2_640_clear(uint8_t colour);

/*
 * sp_l2_256_pixel_put
 * Writes one pixel in 256x192 mode. The pixel is not checked: the caller
 * keeps it on the screen.
 * x: 0-255, y: 0-191; values outside these are not handled.
 * colour: palette index.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_256_pixel_put(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_l2_256_pixel_put_clip
 * As sp_l2_256_pixel_put, for any position: it checks x and y and writes
 * nothing for a pixel off the screen. Pass it to the draw functions for a
 * shape that can leave the screen.
 * x, y: any value; 0-255 and 0-191 are on the screen.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_256_pixel_put_clip(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_l2_256_pixel_get
 * Reads one pixel in 256x192 mode.
 * x: 0-255. y: 0-191.
 * Checks no argument: with y 192-255 it reads the 16K bank after Layer 2.
 * Returns the palette index 0-255.
 * Maps Layer 2 for reads: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
int16_t sp_l2_256_pixel_get(uint8_t x, uint8_t y);

/*
 * sp_l2_256_rect_fill
 * Fills a rectangle in 256x192 mode. It checks no argument and does not
 * clip: the caller keeps the whole rectangle on the screen.
 * x: 0-255, y: 0-191, top left corner.
 * w: width in pixels, 1-255, or 0 for 256; x + w at most 256.
 * h: height in pixels, 1-192; y + h at most 192. 0 is not allowed.
 * colour: palette index.
 * Out of range: with x + w over 256 a row goes on at the left edge of the
 * next row, and at the end of an 8K page (rows 31, 63, ...) can go to
 * memory outside Layer 2. Rows 192-255 are written to the 16K bank after
 * Layer 2; past row 255 the rows go on from row 0. h 0 fills 256 rows.
 * Rows go to Layer 2 with a loop that only writes. The port method selects
 * the 16K part once, and again at each 64-row boundary; the MMU method maps
 * the 8K page once, and again at each 32-row boundary.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_256_rect_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour);

/*
 * sp_l2_256_fill_runs
 * Fills an area in 256x192 mode with straight runs of pixels. A run goes
 * from its start pixel in the direction dir. It ends at the first pixel
 * that is not background, or at the edge of the screen. The next run starts
 * one row up for runs to the left and right, and one column to the right
 * for runs up and down. The fill ends when that start pixel is off the
 * screen or is not background. When the first start pixel is not
 * background, the first run is empty and the fill goes on to the next.
 * x: 0-255, y: 0-191. Values outside these are not handled.
 * dir: SP_L2_RUN_LEFT, SP_L2_RUN_RIGHT, SP_L2_RUN_UP or SP_L2_RUN_DOWN.
 * colour: must not be the same as background.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_256_fill_runs(uint8_t x, uint8_t y, uint8_t dir, uint8_t colour, uint8_t background) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_256_blit8_1bit
 * Draws an 8x8 block of 1-bit pixels in one colour in 256x192 mode. Bits
 * that are 0 are not drawn. The block is not checked or clipped: the caller
 * keeps it on the screen.
 * x: 0-248, y: 0-184 (top left corner). Values outside these are not
 *   handled.
 * src: 8 bytes, one for each row, the leftmost pixel in bit 7.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_256_blit8_1bit(uint8_t x, uint8_t y, const uint8_t *src, uint8_t colour) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_256_blit16_masked
 * Draws a 16x16 block in 256x192 mode, skipping source pixels equal to
 * transparent. The block is not checked or clipped: the caller keeps it
 * on the screen.
 * x: 0-240, y: 0-176 (top left corner). Values outside these are not
 *   handled.
 * src: 256 bytes, one byte per pixel, row by row: byte r*16 + c is the
 *   pixel in row r, column c (the 8-bit sprite pattern order).
 * transparent: the source value that is not drawn.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_256_blit16_masked(uint8_t x, uint8_t y, const uint8_t *src, uint8_t transparent);

/*
 * sp_l2_256_blit16
 * Draws a 16x16 block in 256x192 mode, every source pixel. Each screen
 * row of the block is one run of 16 source bytes, copied with LDI. The
 * block is not checked or clipped: the caller keeps it on the screen.
 * x: 0-240, y: 0-176 (top left corner). Values outside these are not
 *   handled.
 * src: 256 bytes, one byte per pixel, row by row, as for
 *   sp_l2_256_blit16_masked.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_256_blit16(uint8_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_256_blit16_dma
 * Programs the zxnDMA (port 0x6B): it disables any transfer in progress,
 * and leaves the DMA disabled with this function's program in its
 * registers. Otherwise as sp_l2_256_blit16, with the same arguments and
 * the same pixels: each screen row of the block is one zxnDMA transfer of
 * 16 bytes in continuous mode.
 * In hardware IM2 mode, the DMA interrupt enables (NextRegs 0xCC-0xCE)
 * must be 0: a DMA that gives the bus back to the CPU for an interrupt
 * would receive the next row while it still copies the current one.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_256_blit16_dma(uint8_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_256_blit16_dma_lg
 * sp_l2_256_blit16_dma with its 16 rows written out in the code: the same
 * arguments, pixels, DMA program and rules, faster and larger.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_256_blit16_dma_lg(uint8_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_320_pixel_put
 * Writes one pixel in 320x256 mode. The pixel is not checked: the caller
 * keeps it on the screen.
 * x: 0-319, y: 0-255; values outside these are not handled.
 * colour: palette index.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_pixel_put(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_l2_320_pixel_put_clip
 * As sp_l2_320_pixel_put, for any position: it checks x and y and writes
 * nothing for a pixel off the screen. Pass it to the draw functions for a
 * shape that can leave the screen.
 * x, y: any value; 0-319 and 0-255 are on the screen.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_pixel_put_clip(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_l2_320_pixel_get
 * Reads one pixel in 320x256 mode.
 * x: 0-319. y: 0-255.
 * Checks no argument: with x over 319 it reads memory outside Layer 2.
 * Returns the palette index 0-255.
 * Maps Layer 2 for reads: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
int16_t sp_l2_320_pixel_get(uint16_t x, uint8_t y);

/*
 * sp_l2_320_rect_fill
 * Fills a rectangle in 320x256 mode, column by column. It checks no
 * argument and does not clip: the caller keeps the whole rectangle on the
 * screen.
 * x: 0-319, y: 0-255, top left corner.
 * w: width in pixels, 1 to 320 - x.
 * h: height in pixels, 1-255, or 0 for 256; y + h at most 256.
 * colour: palette index.
 * Out of range: with y + h over 256 a column goes on at the top of the
 * next column. Columns past 319 are written to the memory after Layer 2.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_rect_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour);

/*
 * sp_l2_320_rect_fill_dma
 * sp_l2_320_rect_fill with the zxnDMA (port 0x6B): the same arguments, the
 * same rules and the same pixels. Each column is one DMA fill of h bytes in
 * continuous mode. It disables any transfer in progress, and leaves the DMA
 * disabled with this function's program in its registers.
 * In hardware IM2 mode, the DMA interrupt enables (NextRegs 0xCC-0xCE)
 * must be 0.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_rect_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour);

/*
 * sp_l2_320_col_fill_dma
 * Writes the same column of h bytes, col, into each of the w columns of a
 * rectangle in 320x256 mode, with the zxnDMA: byte i of col goes to row
 * y + i. One DMA copy a column, as sp_l2_320_rect_fill_dma, with the same
 * rules, and col must not be in 0x0000-0x3FFF (nor, with the MMU method, in slot
 * SP_L2_MMU_SLOT). It leaves the DMA disabled with this function's program
 * in its registers.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_col_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, const uint8_t *col);

/*
 * sp_l2_320_blit16_masked
 * Draws a 16x16 block in 320x256 mode, skipping source pixels equal to
 * transparent. The block is not checked or clipped: the caller keeps it
 * on the screen.
 * x: 0-304, y: 0-240 (top left corner). Values outside these are not
 *   handled.
 * src: 256 bytes, one byte per pixel, row by row: byte r*16 + c is the
 *   pixel in row r, column c (the 8-bit sprite pattern order; the same
 *   layout as sp_l2_256_blit16_masked).
 * transparent: the source value that is not drawn.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_blit16_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent);

/*
 * sp_l2_320_blit16_masked_flip
 * As sp_l2_320_blit16_masked, with the block mirrored. Not checked or
 * clipped: x 0-304, y 0-240.
 * flip: 0, SP_L2_FLIP_X, SP_L2_FLIP_Y, or both (a 180-degree turn).
 *   With SP_L2_FLIP_X, screen column c shows source column 15 - c; with
 *   SP_L2_FLIP_Y, screen row r shows source row 15 - r. 0 draws the same
 *   as sp_l2_320_blit16_masked.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_320_blit16_masked_flip(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent, uint8_t flip);

/*
 * sp_l2_320_block16_to_cols
 * Converts one 16x16 block of 8-bit pixels from row order to column order,
 * the memory order of 320x256 mode: dst[c*16 + r] = src[r*16 + c].
 * dst: 256 bytes. src: 256 bytes, row by row (the 8-bit sprite pattern
 *   order). dst and src must not overlap.
 * MMU: none. Calls: none.
 */
void sp_l2_320_block16_to_cols(uint8_t *dst, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_320_blocks16_to_cols
 * As sp_l2_320_block16_to_cols, for count blocks of 256 bytes that follow
 * each other in src and in dst, for example a bank of sprite patterns.
 * count: 1-255; 0 is not handled. dst and src must not overlap.
 * MMU: none. Calls: none.
 */
void sp_l2_320_blocks16_to_cols(uint8_t *dst, const uint8_t *src, uint8_t count) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_320_blit16_cols_masked
 * Draws a 16x16 block in column order (from sp_l2_320_block16_to_cols)
 * in 320x256 mode, skipping source bytes equal to transparent. Each
 * screen column is one run of 16 source bytes, copied with the Z80N
 * LDIX. The block is not checked or clipped: the caller keeps it on the
 * screen.
 * x: 0-304, y: 0-240 (top left corner). Values outside these are not
 *   handled.
 * src: 256 bytes; byte c*16 + r is the pixel in row r, column c.
 * transparent: the source value that is not drawn.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_320_blit16_cols_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_320_blit16_cols_masked_180
 * As sp_l2_320_blit16_cols_masked, with the block turned by 180 degrees:
 * the 256 source bytes are read from the last to the first (Z80N LDDX),
 * so screen column c, row r shows source column 15 - c, row 15 - r.
 * x: 0-304, y: 0-240. Not checked or clipped.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_320_blit16_cols_masked_180(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_320_blit16_dma
 * Draws a 16x16 block in column order in 320x256 mode, every source
 * pixel, with the zxnDMA (port 0x6B): each screen column of the block is
 * one zxnDMA transfer of 16 bytes in continuous mode. It disables any
 * transfer in progress, and leaves the DMA disabled with this function's
 * program in its registers. The block is not checked or clipped: the
 * caller keeps it on the screen.
 * x: 0-304, y: 0-240 (top left corner). Values outside these are not
 *   handled.
 * src: 256 bytes; byte c*16 + r is the pixel in row r, column c.
 * In hardware IM2 mode, the DMA interrupt enables (NextRegs 0xCC-0xCE)
 * must be 0: a DMA that gives the bus back to the CPU for an interrupt
 * would receive the next column while it still copies the current one.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (z88dk's z80_get_int_state and z80_set_int_state, not
 * with SP_L2_IRQ_ON).
 */
void sp_l2_320_blit16_dma(uint16_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_l2_640_pixel_put
 * Writes one pixel in 640x256 mode. The pixel is not checked: the caller
 * keeps it on the screen.
 * The other pixel in the same byte is kept.
 * x: 0-639, y: 0-255; values outside these are not handled.
 * colour: 0-15; higher bits are ignored.
 * Maps Layer 2 for reads and writes: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_640_pixel_put(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_l2_640_pixel_put_clip
 * As sp_l2_640_pixel_put, for any position: it checks x and y and writes
 * nothing for a pixel off the screen. Pass it to the draw functions for a
 * shape that can leave the screen.
 * x, y: any value; 0-639 and 0-255 are on the screen.
 * Maps Layer 2 for reads and writes: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_640_pixel_put_clip(int16_t x, int16_t y, uint8_t colour);

/*
 * sp_l2_640_pixel_get
 * Reads one pixel in 640x256 mode.
 * x: 0-639. y: 0-255.
 * Checks no argument: with x over 639 it reads memory outside Layer 2.
 * Returns the pixel value 0-15.
 * Maps Layer 2 for reads: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
int16_t sp_l2_640_pixel_get(uint16_t x, uint8_t y);

/*
 * sp_l2_640_rect_fill
 * Fills a rectangle in 640x256 mode. It checks no argument and does not
 * clip: the caller keeps the whole rectangle on the screen. Where an edge
 * of the rectangle falls inside a byte, the other pixel of that byte is
 * kept.
 * x: 0-639, y: 0-255, top left corner.
 * w: width in pixels, 1 to 640 - x.
 * h: height in pixels, 1-255, or 0 for 256; y + h at most 256.
 * colour: 0-15; higher bits are ignored.
 * Out of range: with y + h over 256 a byte column goes on at the top of
 * the next one. Columns past 639 are written to the memory after Layer 2.
 * Maps Layer 2 for reads and writes: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_640_rect_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour);

/*
 * sp_l2_640_blit16_masked
 * Draws a 16x16 block in 640x256 mode, skipping source pixels equal to
 * transparent. The block is not checked or clipped: the caller keeps it
 * on the screen.
 * x: 0-624, y: 0-240 (top left corner). Values outside these are not
 *   handled.
 * src: 128 bytes, two pixels per byte, row by row: byte r*8 + c/2 holds
 *   the pixel in row r, column c, in bits 7:4 for even c and bits 3:0 for
 *   odd c (the same nibble order as the screen).
 * transparent: the source value 0-15 that is not drawn; higher bits are
 *   ignored.
 * Maps Layer 2 for reads and writes: see the rules above.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none.
 */
void sp_l2_640_blit16_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent);

/*
 * sp_l2_zx7_load
 * Decompresses one zx7 stream into one 16K part of the active Layer 2,
 * from its first byte, with z88dk's dzx7_standard. zx7 copies repeated
 * runs from its own output, so the whole 16K is mapped for reads and
 * writes: with the port method at 0x0000-0x3FFF, with the MMU method in
 * SP_L2_MMU_SLOT and the slot after it (the build stops if
 * SP_L2_MMU_SLOT is 5 in a dot command or 7 in a NEX with SP_L2_IRQ_ON).
 * part: 0-2 in 256x192 mode, 0-4 in 320x256 and 640x256 modes (read from
 *   NextReg 0x70).
 * src: the compressed stream. It must not lie in the mapped 16K, and it
 *   must decompress to at most 16384 bytes: the function cannot check
 *   this, and more would be written to the memory after the mapped 16K.
 * Returns SP_L2_OK, or SP_L2_EINVAL (nothing written) if part is out of
 * range.
 * dzx7_standard runs while the 16K is mapped, so it must not be linked
 * there either.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT and the
 * slot after it, both restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
uint8_t sp_l2_zx7_load(uint8_t part, const void *src);

/*
 * sp_l2_zx7_load_page
 * Decompresses one zx7 stream into one 8K page of the active Layer 2,
 * from its first byte, with z88dk's dzx7_standard. Reads and writes are
 * mapped: with the port method the page's 16K part at 0x0000-0x3FFF (an
 * odd page is at 0x2000), with the MMU method the page in SP_L2_MMU_SLOT.
 * page: 0-5 in 256x192 mode, 0-9 in 320x256 and 640x256 modes (read from
 *   NextReg 0x70).
 * src: the compressed stream. It must not lie in the mapped memory, and it
 *   must decompress to at most 8192 bytes: the function cannot check
 *   this, and more would be written to the memory after the page.
 * Returns SP_L2_OK, or SP_L2_EINVAL (nothing written) if page is out of
 * range.
 * dzx7_standard runs while Layer 2 is mapped, so it must not be linked
 * there either.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
uint8_t sp_l2_zx7_load_page(uint8_t page, const void *src);

/*
 * sp_l2_256_zx7_load
 * As sp_l2_zx7_load, for 256x192 mode, without reading NextReg 0x70.
 * part: 0-2. The build stops if SP_L2_MMU_SLOT is 5 in a dot command
 * or 7 in a NEX with SP_L2_IRQ_ON.
 * part is not checked: values outside 0-2 are not handled.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT and the
 * slot after it, both restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
void sp_l2_256_zx7_load(uint8_t part, const void *src);

/*
 * sp_l2_256_zx7_load_page
 * As sp_l2_zx7_load_page, for 256x192 mode, without reading NextReg 0x70.
 * page: 0-5.
 * page is not checked: values outside 0-5 are not handled.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
void sp_l2_256_zx7_load_page(uint8_t page, const void *src);

/*
 * sp_l2_320_zx7_load
 * As sp_l2_zx7_load, for 320x256 mode, without reading NextReg 0x70.
 * part: 0-4. The build stops if SP_L2_MMU_SLOT is 5 in a dot command
 * or 7 in a NEX with SP_L2_IRQ_ON.
 * part is not checked: values outside 0-4 are not handled.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT and the
 * slot after it, both restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
void sp_l2_320_zx7_load(uint8_t part, const void *src);

/*
 * sp_l2_320_zx7_load_page
 * As sp_l2_zx7_load_page, for 320x256 mode, without reading NextReg 0x70.
 * page: 0-9.
 * page is not checked: values outside 0-9 are not handled.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
void sp_l2_320_zx7_load_page(uint8_t page, const void *src);

/*
 * sp_l2_640_zx7_load
 * As sp_l2_zx7_load, for 640x256 mode, without reading NextReg 0x70.
 * part: 0-4. The build stops if SP_L2_MMU_SLOT is 5 in a dot command
 * or 7 in a NEX with SP_L2_IRQ_ON.
 * part is not checked: values outside 0-4 are not handled.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT and the
 * slot after it, both restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
void sp_l2_640_zx7_load(uint8_t part, const void *src);

/*
 * sp_l2_640_zx7_load_page
 * As sp_l2_zx7_load_page, for 640x256 mode, without reading NextReg 0x70.
 * page: 0-9.
 * page is not checked: values outside 0-9 are not handled.
 * MMU: none with the port method; with the MMU method, SP_L2_MMU_SLOT, restored.
 * Calls: none (dzx7_standard is z88dk's).
 */
void sp_l2_640_zx7_load_page(uint8_t page, const void *src);

/*
 * Double buffering. The display shows the bank in NextReg 0x12. The
 * shadow Layer 2 is the bank in NextReg 0x13. The other functions in this
 * folder always draw on the shown Layer 2.
 */

/*
 * sp_l2_shadow_bank_set
 * Sets the 16K RAM bank where the shadow Layer 2 starts (NextReg 0x13).
 * bank: 16K bank number, 0-127.
 * Returns SP_L2_OK, or SP_L2_EINVAL (nothing written) if bank > 127.
 * MMU: none. Calls: none.
 */
uint8_t sp_l2_shadow_bank_set(uint8_t bank);

/*
 * sp_l2_flip
 * Swaps NextRegs 0x12 and 0x13: the shadow Layer 2 is shown, and the
 * shown one becomes the shadow. Call it straight after sp_frame_wait for
 * a flip with no tearing.
 * MMU: none. Calls: none.
 */
void sp_l2_flip(void);

/*
 * sp_l2_draw_shadow
 * Sets port 0x123B bit 3, so the program's own Layer 2 write mapping
 * through port 0x123B maps the shadow Layer 2. The port's other settings
 * are kept. With the port method, the other functions in this folder clear
 * the bit while they run and put the port back after.
 * MMU: none. Calls: none.
 */
void sp_l2_draw_shadow(void);

/*
 * sp_l2_draw_active
 * Clears port 0x123B bit 3, so the port's write mapping maps the shown
 * Layer 2 again. The port's other settings are kept.
 * MMU: none. Calls: none.
 */
void sp_l2_draw_active(void);

/*
 * sp_l2_256_shadow_rows_clear
 * Fills rows y to y+h-1 of the shadow Layer 2 in 256x192 mode with one
 * byte, using the DMA. y + h must not be more than 192. h = 0 writes
 * nothing.
 * MMU: port method: none, port 0x123B and the interrupt state are
 * restored. MMU method: SP_L2_MMU_SLOT, restored.
 * Calls: sp_dma_fill.
 */
void sp_l2_256_shadow_rows_clear(uint8_t y, uint8_t h, uint8_t colour);

/*
 * sp_l2_256_scroll_set
 * Sets the scroll of Layer 2 in 256x192 mode (NextRegs 0x16 and 0x17): the
 * pixel of Layer 2 at x, y is shown at the top left of the screen, and the
 * picture wraps at its edges.
 * x: 0-255.
 * y: 0-191. Not checked: the hardware has no more rows in this mode.
 * MMU: none. Calls: none.
 */
void sp_l2_256_scroll_set(uint8_t x, uint8_t y);

/*
 * sp_l2_320_scroll_set
 * As sp_l2_256_scroll_set, for 320x256 mode. X has 9 bits, in NextRegs 0x16
 * and 0x71, which are written one after the other.
 * x: 0-319. Not checked.
 * y: 0-255.
 * MMU: none. Calls: none.
 */
void sp_l2_320_scroll_set(uint16_t x, uint8_t y);

/*
 * The ring: a window on a world that is larger than Layer 2
 * ---------------------------------------------------------
 * The world is made of cells of 8x8 pixels. World pixel X, Y is always at
 * X modulo the width and Y modulo the height of Layer 2, so a move of the
 * window draws only the cells that come in, over cells that went out.
 * docs/layer2.md has an example, and the window size that hides the drawing.
 */

/* Draws cell column, row of the world with its top left pixel at Layer 2
 * x, y. x and y are multiples of 8, and the whole cell is inside Layer 2. */
typedef void (*sp_l2_ring_cell_t)(uint16_t column, uint16_t row, uint16_t x, uint8_t y);

/* The program sets width, height and cell before ring_start, and calls
 * ring_start again when it changes one of them. The functions set the rest. */
typedef struct {
    uint16_t width;             /* of the window in pixels: 1-248 in 256x192 mode, 1-312 in 320x256 mode */
    uint8_t height;             /* 1-184 in 256x192 mode, 1-248 in 320x256 mode */
    sp_l2_ring_cell_t cell;
    uint16_t x, y;              /* the world pixel at the top left of the window */
    uint16_t scroll_x;          /* for sp_l2_256_scroll_set or sp_l2_320_scroll_set: */
    uint8_t scroll_y;           /* the place of that pixel in Layer 2 */
} sp_l2_ring_t;

/*
 * sp_l2_256_ring_start
 * Puts the window at world pixel x, y and draws every cell that it touches,
 * in 256x192 mode.
 * r: width, height and cell are set.
 * x, y: x + width and y + height must not be more than 65536. Not checked.
 * Writes no scroll register.
 * MMU: none. Calls: sp_l2_256_ring_move, and r->cell.
 */
void sp_l2_256_ring_start(sp_l2_ring_t *r, uint16_t x, uint16_t y);

/*
 * sp_l2_256_ring_move
 * Moves the window to world pixel x, y, any distance away, and calls r->cell
 * once for each cell that the window touches now and did not touch before.
 * r: as sp_l2_256_ring_start left it.
 * x, y: as for sp_l2_256_ring_start.
 * scroll_x and scroll_y change after the cells are drawn, both with
 * interrupts off, so an interrupt never reads half of a new place. The
 * interrupt state is restored. Writes no scroll register.
 * MMU: none. Calls: r->cell.
 */
void sp_l2_256_ring_move(sp_l2_ring_t *r, uint16_t x, uint16_t y);

/*
 * sp_l2_320_ring_start
 * As sp_l2_256_ring_start, for 320x256 mode.
 * MMU: none. Calls: sp_l2_320_ring_move, and r->cell.
 */
void sp_l2_320_ring_start(sp_l2_ring_t *r, uint16_t x, uint16_t y);

/*
 * sp_l2_320_ring_move
 * As sp_l2_256_ring_move, for 320x256 mode.
 * MMU: none. Calls: r->cell.
 */
void sp_l2_320_ring_move(sp_l2_ring_t *r, uint16_t x, uint16_t y);

#endif
