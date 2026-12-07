#ifndef SP_TILEMAP_H
#define SP_TILEMAP_H

#include <stdint.h>

/*
 * Tilemap writers for the hardware tilemap: 40x32 or 80x32 cells.
 *
 * Each cell is two bytes (tile number, then attribute: bits 7:4 palette
 * offset, bit 3 X mirror, bit 2 Y mirror, bit 1 rotate, bit 0 ULA over
 * tilemap, or bit 8 of the tile number in 512-tile mode), or one byte (tile number only) when NextReg 0x6B bit 5 is set,
 * in which case every cell takes its attribute from NextReg 0x6C.
 * Cells are stored row by row: cell (row, col) is at map + (row * columns
 * + col) * cell size.
 *
 * sp_tmap_setup stores the map address, the column count and the cell size
 * in sp_tmap_state, which sp_tmap_state.c defines. Every function here that
 * writes map cells, and sp_tmap_save and sp_tmap_restore, read
 * sp_tmap_state, so link sp_tmap_state.c in main memory or in the same bank
 * as sp_tmap_setup and every tilemap function the program uses.
 * sp_tmap_setup runs once, at setup: link it in main memory or in any bank
 * that can reach sp_tmap_state.
 *
 * The functions write through the CPU address given to sp_tmap_setup and do
 * not change any MMU slot (except sp_font_rom_copy, see below): the caller
 * keeps the map mapped there when it calls them. Text functions write character codes as tile numbers, so tile
 * n should show character n.
 *
 * Checks: the cell writers (text, blank, attr, tile, uint_right) check row
 * and column on every call, return 0 with nothing written when either is
 * outside the map, and stop at the end of the row. They do not check that
 * sp_tmap_setup has run. sp_tmap_save and sp_tmap_restore check nothing:
 * the buffer must hold the whole map. The register writers write their
 * arguments unchecked, and sp_font_rom_copy does not check defs.
 */

#define SP_TMAP_ROWS 32

/* Largest map: 80 columns, 32 rows, 2 bytes per cell. */
#define SP_TMAP_BYTES_MAX 5120

typedef struct {
    uint8_t *map;      /* CPU address of cell (0, 0) */
    uint8_t columns;   /* 40 or 80 */
    uint8_t cell;      /* bytes per cell: 1 or 2 */
} sp_tmap_t;

extern sp_tmap_t sp_tmap_state;

/*
 * sp_tmap_setup - set up the tilemap registers and the library's state.
 *   map:       CPU address where the program reads and writes the map.
 *   map_base:  NextReg 0x6E value: bits 5:0 the map's offset in bank 5 in
 *              256-byte steps, bit 7 = 1 for bank 7 instead. Bit 6 is
 *              reserved and is cleared, so a value written as the address
 *              MSB in 0x40-0x7F gives the same offset.
 *   defs_base: NextReg 0x6F value for the tile definitions, same form.
 *   attr:      NextReg 0x6C value, the attribute used by every cell when
 *              control bit 5 is set.
 *   control:   NextReg 0x6B value. Build it from z88dk's RTC_* names:
 *              RTC_ENABLE_TILEMAP (bit 7), RTC_80x32_MODE (bit 6; clear for
 *              40x32), RTC_ELIMINATE_ATTRIBUTE_BYTE (bit 5), RTC_SELECT_
 *              PALETTE_1 (bit 4), RTC_ACTIVATE_TEXT_MODE (bit 3),
 *              RTC_ACTIVATE_512_TILE_MODE (bit 1), RTC_FORCE_TILEMAP_OVER_
 *              ULA (bit 0).
 *   With 4-bit tiles each definition is 32 bytes at defs_base + 32 * tile.
 *   sp_tmap_setup writes no tile definitions; sp_font_rom_copy can fill
 *   them in the text-mode format.
 *   Writes 0x6E, 0x6F, 0x6C, then 0x6B.
 *   MMU: none. Calls: none (writes sp_tmap_state, which sp_tmap_state.c
 *   defines; link it too).
 */
void sp_tmap_setup(void *map, uint8_t map_base, uint8_t defs_base, uint8_t attr, uint8_t control);

/*
 * sp_tmap_text - write a string into one row.
 *   row: 0 to 31. col: 0 to columns-1.
 *   s:   characters; stops at a 0 byte, at '\n', or at the end of the row.
 *   attr: attribute byte for each cell (ignored with 1-byte cells).
 *   Returns the number of cells written (0 if row or col is out of range).
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint8_t sp_tmap_text(uint8_t row, uint8_t col, const char *s, uint8_t attr);

/*
 * sp_tmap_blank - fill count cells of one row with one tile and attribute.
 *   row: 0 to 31. col: 0 to columns-1. count: cells; stops at the row end.
 *   tile: tile number to write. attr: ignored with 1-byte cells.
 *   Returns the number of cells written (0 if row or col is out of range).
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint8_t sp_tmap_blank(uint8_t row, uint8_t col, uint8_t count, uint8_t tile, uint8_t attr);

/*
 * sp_tmap_attr - set the attribute of count cells of one row, keeping
 * their tiles.
 *   row: 0 to 31. col: 0 to columns-1. count: cells; stops at the row end.
 *   Returns the number of cells changed; 0 with 1-byte cells, which have
 *   no attribute byte, or if row or col is out of range.
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint8_t sp_tmap_attr(uint8_t row, uint8_t col, uint8_t count, uint8_t attr);

/*
 * sp_tmap_tile - set the tile number of count cells of one row, keeping
 * their attributes.
 *   row: 0 to 31. col: 0 to columns-1. count: cells; stops at the row end.
 *   tile: tile number to write.
 *   Returns the number of cells written (0 if row or col is out of range).
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint8_t sp_tmap_tile(uint8_t row, uint8_t col, uint8_t count, uint8_t tile);

/*
 * sp_tmap_clip_set - set the tilemap clip window (NextReg 0x1B), after
 * resetting its write index (NextReg 0x1C bit 3). The window includes its
 * edges and counts from the top left of the 320x256 tilemap area.
 *   x1, x2: 0 to 255, in units of 2 pixels: the window runs from pixel
 *           x1 * 2 to pixel x2 * 2 + 1. 159 is the last unit of a
 *           320-pixel line.
 *   y1, y2: 0 to 255, in pixels.
 *   Changes NextReg 0x1B and the tilemap clip index.
 *   MMU: none. Calls: none.
 */
void sp_tmap_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2);

/*
 * sp_tmap_transparency_set - set the tilemap transparency index
 * (NextReg 0x4C). Outside text mode, a 4-bit tile pixel equal to it is
 * transparent.
 *   index: 0 to 15. Bits 7:4 are written as 0.
 *   MMU: none. Calls: none.
 */
void sp_tmap_transparency_set(uint8_t index);

/*
 * sp_tmap_uint_right - write an unsigned number right-aligned in a field.
 *   row:   0 to 31.
 *   right: column of the last digit, 0 to columns-1.
 *   value: 0 to 65535.
 *   width: field width in cells, 1 to 5; the field is right-width+1 to
 *          right. Cells left of the digits are written as ' ' (32).
 *   attr:  ignored with 1-byte cells.
 *   Returns width, or 0 when row or right is out of range, width is 0 or
 *   over 5, the number has more digits than width, or the field does not
 *   fit in the row (nothing is written).
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint8_t sp_tmap_uint_right(uint8_t row, uint8_t right, uint16_t value, uint8_t width, uint8_t attr);

/*
 * sp_tmap_save - copy the whole map (32 rows * columns * cell size bytes,
 * at most SP_TMAP_BYTES_MAX) into buf. buf is not checked.
 *   Returns the number of bytes copied.
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint16_t sp_tmap_save(void *buf);

/*
 * sp_tmap_restore - copy a map saved by sp_tmap_save back, with the same
 * sp_tmap_setup in force. buf is not checked.
 *   Returns the number of bytes copied.
 *   MMU: none. Calls: none (reads sp_tmap_state,
 *   which sp_tmap_state.c defines; link it too).
 */
uint16_t sp_tmap_restore(const void *buf);

/*
 * sp_font_rom_copy - copy the ROM 3 font into tile definitions, in the
 * 1-bit text-mode format (NextReg 0x6B bit 3, RTC_ACTIVATE_TEXT_MODE):
 * 8 bytes per tile, one byte per row, leftmost pixel in bit 7.
 *   defs: CPU address of tile 0's definition. The 96 ROM characters, codes
 *         32 to 127, go to tiles 32 to 127, at defs + 32 * 8 to
 *         defs + 128 * 8 - 1. Tiles 0-31 are not written.
 *   The caller maps the destination and makes sure it is writable before
 *   the call, and keeps it at 0x4000 or above.
 *   In a dot command DivMMC is over the ROM: the function reads NextReg
 *   0x8E and port 0xE3, selects ROM 3 through NextReg 0x8E (normal
 *   paging, MMU6/7 unchanged), clears port 0xE3 bit 7, copies 768 bytes
 *   from 0x3D00, then writes port 0xE3 and NextReg 0x8E back.
 *   While it copies, 0x0000-0x3FFF shows the ROM instead of DivMMC RAM.
 *   Never link it at 0x0000-0x3FFF: it would unmap itself. The normal use
 *   is a bank at 0xC000 (compile it with the bank's --codesegBANK_NN, like
 *   any library file). Its stack and any interrupt routine that can run
 *   must also be at 0x4000 or above.
 *   Changes the NextReg selected at port 0x243B. A NextReg 0x8E write
 *   acts as a write to the 128K paging ports, which put the ROM in MMU0
 *   and MMU1; any RAM pages there before the call are not restored.
 *   MMU: no other slot. Calls: none.
 */
void sp_font_rom_copy(void *defs) __preserves_regs(iyl,iyh) __z88dk_fastcall;

#endif
