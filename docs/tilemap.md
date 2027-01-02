# tilemap

Writers for the hardware tilemap, in 40x32 or 80x32 cells: setup, text, blank cells, tile numbers, attributes, right-aligned numbers, the clip window and the transparency index, save and restore of the whole map, and a copy of the ROM font into tile definitions.

```c
#include "tilemap/tilemap.h"
```

To change tiles, sprite patterns or palettes between scenes without tearing, see [Changing a scene](getting-started.md#changing-a-scene).

Compile with `-I` pointing at this repo's `src/` folder.

Hardware: NextReg 0x6B (tilemap control), 0x6C (default tilemap attribute), 0x6E (tilemap base address), 0x6F (tile definitions base address), 0x1B (tilemap clip window), 0x1C (clip window control) and 0x4C (tilemap transparency index).

Each cell is two bytes: the tile number, then the attribute. Attribute bits 7:4 are the palette offset, bit 3 X mirror, bit 2 Y mirror, bit 1 rotate, and bit 0 ULA over tilemap (bit 8 of the tile number in 512-tile mode). When NextReg 0x6B bit 5 is set, each cell is one byte, the tile number only, and every cell takes its attribute from NextReg 0x6C. Cells are stored row by row: cell (row, col) is at `map + (row * columns + col) * cell size`.

**Rows 0 and 31 do not show at 60 Hz.** The tilemap has 256 lines, and a 60 Hz display shows 240: lines 8 to 247, which are rows 1 to 30. At 50 Hz all 32 rows show. Keep text, scores and buttons in rows 1 to 30, and use rows 0 and 31 only for a background that can be lost.

In text mode (NextReg 0x6B bit 3, `RTC_ACTIVATE_TEXT_MODE`) a tile definition is 8 bytes, one bit per pixel, and the attribute is read differently:

- Attribute bits 7:1 are the palette offset and the pixel is bit 0 of the palette index: index = `(attr & 0xFE) | pixel`. A cell with attribute `2n` shows entry `2n` where its pixel is 0 (paper) and entry `2n + 1` where its pixel is 1 (ink). The tilemap palette therefore holds up to 128 paper and ink pairs.
- There is no X mirror, Y mirror or rotate. Bit 0 keeps its meaning (ULA over tilemap, or tile number bit 8).
- A text-mode pixel is transparent when its palette colour is the global transparent colour, NextReg 0x14 (the top eight bits of the 9-bit colour are compared). The tilemap transparency index, NextReg 0x4C, is used only outside text mode, where a 4-bit pixel equal to it is transparent.

The tilemap palette:

- No function here writes the tilemap palette, and the program cannot rely on what it holds at start. Load the entries the cells use before the tilemap is shown, for example with `sp_pal_8bit_load(RPC_SELECT_TILEMAP_PALETTE_0, ...)` (see `docs/palette.md`). With `RTC_SELECT_PALETTE_1` in the control value the tilemap shows the second palette, `RPC_SELECT_TILEMAP_PALETTE_1`.
- Outside text mode a pixel shows entry `(attr & 0xF0) | pixel`, so palette offset o uses entries `16 * o` to `16 * o + 15`.

Where the map and the definitions go: NextReg 0x6E and 0x6F can only point into bank 5 (CPU 0x4000-0x7FFF when bank 5 is mapped there, as it is at start) or the first half of bank 7 (page 14). Bit 7 selects the bank (1 is bank 7, 0 is bank 5), bit 6 is reserved and bits 5:0 are the high byte of the address within the bank. In bank 5, 0x4000-0x5AFF is the ULA screen, which shows whatever the map holds there while the ULA is on.

The suggested layout for a NEX is the map in the upper page of bank 5 and the definitions in page 14:

- Map at 0x6000: NextReg 0x6E = 0x20. An 80x32 map with 2-byte cells takes 5120 bytes. The ULA screen at 0x4000-0x5AFF stays free for other use, because the tilemap does not use it. The map is in main memory, so the program keeps its code, data and stack out of 0x6000-0x73FF; code and stack that start at 0x8000 or above do.
- Definitions at offset 0 of page 14: NextReg 0x6F = 0x80, bit 7 set for bank 7 and address byte 0. Page 14 holds 256 tiles of 32 bytes at 4 bits per pixel, or 1024 tiles of 8 bytes in text mode.
- The tilemap reads block RAM, and so does the CPU through the MMU, so the CPU writes the definitions with the page mapped into a slot. `sp_mmu_slot_map(7, 14)` maps page 14 at 0xE000, and the program maps the old page back with `sp_mmu_slot_get` and `sp_mmu_slot_map` when it is done (see `docs/mem.md`). The window must not hold the stack or the code that is running. A NEX owns all the RAM, and bank 7 is not main memory, so page 14 is free unless a bank in the program's `banks.mk` uses bank 7. Bank 7 also holds NextZXOS data, which a NextZXOS call needs ([Memory that NextZXOS uses](mem.md#memory-that-nextzxos-uses)).

In a dot command, bank 5 from 0x5B00 holds the NextZXOS system variables and the BASIC program, so a dot command must not put the map or the definitions there.

MMU slots: no function here changes an MMU slot, except that `sp_font_rom_copy` can leave the ROM in MMU0 and MMU1 (see its section). The map functions write through the CPU address given to `sp_tmap_setup`, and the caller keeps the map mapped at that address when it calls them.

Rules for the caller:

- `sp_tmap_setup` stores the map address, the column count and the cell size in `sp_tmap_state`, which `sp_tmap_state.c` defines. Every function here that writes map cells, and `sp_tmap_save` and `sp_tmap_restore`, reads `sp_tmap_state`, so link `sp_tmap_state.c` in main memory, or in the same bank as `sp_tmap_setup` and every tilemap function the program uses.
- `sp_tmap_setup` runs once, at setup. Link `sp_tmap_setup.c` in main memory or in any bank that can reach `sp_tmap_state`.
- Text functions write character codes as tile numbers, so tile n should show character n.
- Only `sp_font_rom_copy` writes tile definitions. `sp_tmap_setup`, `sp_tmap_clip_set` and `sp_tmap_transparency_set` write registers. The other functions write map cells.

Macros and types:

- `SP_TMAP_ROWS` (32): rows in the map.
- `SP_TMAP_BYTES_MAX` (5120): the largest map, 80 columns by 32 rows by 2 bytes. A buffer of this size fits any `sp_tmap_save`.
- `sp_tmap_t` and `sp_tmap_state`:

```c
typedef struct {
    uint8_t *map;      /* CPU address of cell (0, 0) */
    uint8_t columns;   /* 40 or 80 */
    uint8_t cell;      /* bytes per cell: 1 or 2 */
} sp_tmap_t;

extern sp_tmap_t sp_tmap_state;
```

## Checks and the caller

The functions that write map cells check their position on every call. `sp_tmap_text`, `sp_tmap_blank`, `sp_tmap_attr`, `sp_tmap_tile` and `sp_tmap_uint_right` return 0 and write nothing when the row or column is outside the map, and stop at the end of the row, so they never write past the row they start in. They take the map address, column count and cell size from `sp_tmap_state` and do not check that `sp_tmap_setup` has run.

`sp_tmap_save` and `sp_tmap_restore` check nothing: the caller gives a buffer that holds the whole map. `sp_tmap_setup`, `sp_tmap_clip_set` and `sp_tmap_transparency_set` write their arguments to the NextRegs without a check; `sp_tmap_setup` clears bit 6 of the base addresses, and `sp_tmap_transparency_set` clears bits 7:4. `sp_font_rom_copy` does not check `defs`.

## sp_tmap_setup

```c
void sp_tmap_setup(void *map, uint8_t map_base, uint8_t defs_base, uint8_t attr, uint8_t control);
```

Sets up the tilemap registers and the library's state. It writes NextReg 0x6E, 0x6F, 0x6C, and last 0x6B, so the tilemap is switched on after its addresses are set. The column count (40 or 80) and the cell size (1 or 2 bytes) come from `control`.

It runs once, at setup, so `sp_tmap_setup.c` can be linked in main memory or in a bank. `sp_tmap_state.c` must then be in main memory, or in that same bank with every tilemap function the program uses.

**Arguments**

- `map`: the CPU address where the program reads and writes the map.
- `map_base`: the NextReg 0x6E value. Bits 5:0 are the map's offset in bank 5 in 256-byte steps; bit 7 = 1 selects bank 7 instead. Bit 6 is reserved and is cleared, so the address MSB in 0x40 to 0x7F gives the same offset.
- `defs_base`: the NextReg 0x6F value for the tile definitions, in the same form. With 4-bit tiles each definition is 32 bytes, at `defs_base + 32 * tile`. In text mode (`RTC_ACTIVATE_TEXT_MODE`) each definition is 8 bytes; `sp_font_rom_copy` writes that format.
- `attr`: the NextReg 0x6C value, the attribute every cell uses when `control` bit 5 is set.
- `control`: the NextReg 0x6B value. Build it from z88dk's `RTC_*` names in `<arch/zxn.h>`: `RTC_ENABLE_TILEMAP` (bit 7), `RTC_80x32_MODE` (bit 6; leave it clear for 40x32), `RTC_ELIMINATE_ATTRIBUTE_BYTE` (bit 5), `RTC_SELECT_PALETTE_1` (bit 4), `RTC_ACTIVATE_TEXT_MODE` (bit 3), `RTC_ACTIVATE_512_TILE_MODE` (bit 1), `RTC_FORCE_TILEMAP_OVER_ULA` (bit 0).

**Returns** nothing.

**Changes** NextReg 0x6E, 0x6F, 0x6C and 0x6B, and `sp_tmap_state`.

**Calls** `sp_tmap_state`. The function calls no library function, but it writes `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_text

```c
uint8_t sp_tmap_text(uint8_t row, uint8_t col, const char *s, uint8_t attr);
```

Writes a string into one row. It stops at a 0 byte, at `'\n'`, or at the end of the row.

**Arguments**

- `row`: 0 to 31.
- `col`: 0 to `columns - 1`.
- `s`: the characters.
- `attr`: the attribute for each cell. It is ignored with 1-byte cells.

**Returns** the number of cells written, or 0 if `row` or `col` is out of range.

**Changes** the map cells written.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_blank

```c
uint8_t sp_tmap_blank(uint8_t row, uint8_t col, uint8_t count, uint8_t tile, uint8_t attr);
```

Fills `count` cells of one row with one tile and one attribute. It stops at the end of the row.

**Arguments**

- `row`: 0 to 31.
- `col`: 0 to `columns - 1`.
- `count`: number of cells.
- `tile`: the tile number to write.
- `attr`: the attribute. It is ignored with 1-byte cells.

**Returns** the number of cells written, or 0 if `row` or `col` is out of range.

**Changes** the map cells written.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_attr

```c
uint8_t sp_tmap_attr(uint8_t row, uint8_t col, uint8_t count, uint8_t attr);
```

Sets the attribute of `count` cells of one row and keeps their tiles. It stops at the end of the row.

**Arguments**

- `row`: 0 to 31.
- `col`: 0 to `columns - 1`.
- `count`: number of cells.
- `attr`: the new attribute.

**Returns** the number of cells changed. It is 0 with 1-byte cells, which have no attribute byte, and 0 if `row` or `col` is out of range.

**Changes** the attribute bytes written.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_tile

```c
uint8_t sp_tmap_tile(uint8_t row, uint8_t col, uint8_t count, uint8_t tile);
```

Sets the tile number of `count` cells of one row and keeps their attributes. It stops at the end of the row.

**Arguments**

- `row`: 0 to 31.
- `col`: 0 to `columns - 1`.
- `count`: number of cells.
- `tile`: the tile number to write.

**Returns** the number of cells written, or 0 if `row` or `col` is out of range.

**Changes** the tile bytes written.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_uint_right

```c
uint8_t sp_tmap_uint_right(uint8_t row, uint8_t right, uint16_t value, uint8_t width, uint8_t attr);
```

Writes an unsigned number right-aligned in a field of `width` cells that ends at column `right`. Cells to the left of the digits are written as `' '` (32).

**Arguments**

- `row`: 0 to 31.
- `right`: the column of the last digit, 0 to `columns - 1`.
- `value`: 0 to 65535.
- `width`: field width in cells, 1 to 5. The field is columns `right - width + 1` to `right`.
- `attr`: the attribute. It is ignored with 1-byte cells.

**Returns** `width`, or 0 when `row` or `right` is out of range, `width` is 0 or more than 5, the number has more digits than `width`, or the field does not fit in the row. Nothing is written on 0.

**Changes** the map cells of the field.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_clip_set

```c
void sp_tmap_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2);
```

Sets the tilemap clip window. Only the part of the tilemap inside the window is shown. The window includes its edges, and its origin is the top left corner of the 320x256 tilemap area, 32 pixels left of and 32 pixels above the 256x192 ULA area. The function first resets the tilemap clip index (NextReg 0x1C bit 3), then writes X1, X2, Y1 and Y2 to NextReg 0x1B. The window after reset is X 0 to 159 and Y 0 to 255, the whole area.

**Arguments**

- `x1`, `x2`: 0 to 255, left and right edge in units of 2 pixels. The window runs from pixel `x1 * 2` to pixel `x2 * 2 + 1` of a 320-pixel line, so 159 is the last unit on the line.
- `y1`, `y2`: 0 to 255, top and bottom edge in pixels.

**Returns** nothing.

**Changes** NextReg 0x1B (the tilemap clip window) and the tilemap clip index.

**Calls** none.

**Since** `0.1.0`

## sp_tmap_transparency_set

```c
void sp_tmap_transparency_set(uint8_t index);
```

Sets the tilemap transparency index, NextReg 0x4C. Outside text mode a 4-bit tile pixel equal to it is transparent. Text mode does not use it (see the start of this doc). The index after reset is 0x0F.

**Arguments**

- `index`: 0 to 15. Bits 7:4 of the register are reserved and are written as 0.

**Returns** nothing.

**Changes** NextReg 0x4C.

**Calls** none.

**Since** `0.1.0`

## sp_tmap_save

```c
uint16_t sp_tmap_save(void *buf);
```

Copies the whole map into `buf`: 32 rows by `columns` by the cell size, at most `SP_TMAP_BYTES_MAX` bytes.

**Arguments**

- `buf`: room for the map. The function does not check it.

**Returns** the number of bytes copied.

**Changes** nothing outside `buf`.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_tmap_restore

```c
uint16_t sp_tmap_restore(const void *buf);
```

Copies a map saved by `sp_tmap_save` back into the map. The same `sp_tmap_setup` must be in force as when it was saved.

**Arguments**

- `buf`: the saved map. The function does not check it, and copies as many bytes as the current setup's map holds.

**Returns** the number of bytes copied.

**Changes** the whole map.

**Calls** `sp_tmap_state`. The function calls no library function, but it reads `sp_tmap_state`, which `sp_tmap_state.c` defines, so that file must be linked too.

**Since** `0.1.0`

## sp_font_rom_copy

```c
void sp_font_rom_copy(void *defs) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

Copies the 96 characters of the ROM 3 font (codes 32 to 127, 768 bytes from 0x3D00) into tile definitions 32 to 127. It writes the 1-bit text-mode format: 8 bytes per tile, one byte per pixel row, leftmost pixel in bit 7. Use it with `RTC_ACTIVATE_TEXT_MODE` in `sp_tmap_setup`. Tiles 0 to 31 are not written.

In a dot command DivMMC is over the ROM. In every build, the function reads NextReg 0x8E and port 0xE3, selects ROM 3 through NextReg 0x8E (normal paging, MMU6 and MMU7 unchanged), clears port 0xE3 bit 7, copies the font, then writes port 0xE3 and NextReg 0x8E back.

The caller provides the page layout:

- The destination must be mapped and writable before the call, at 0x4000 or above.
- While the copy runs, 0x0000 to 0x3FFF shows the ROM instead of DivMMC RAM. Never link `sp_font_rom_copy` at 0x0000 to 0x3FFF: it would unmap itself. The normal use is a bank at 0xC000: compile `sp_font_rom_copy.c` with that bank's `--codesegBANK_NN`, like any other library file.
- The stack, and any interrupt routine that can run during the copy, must be at 0x4000 or above.

**Arguments**

- `defs`: the CPU address of tile 0's definition. The function writes `defs + 32 * 8` to `defs + 128 * 8 - 1`.

**Returns** nothing.

**Changes** the tile definitions written and the NextReg selected at port 0x243B. A NextReg 0x8E write acts as a write to the 128K paging ports, which put the ROM in MMU0 and MMU1, so RAM pages that were in those slots before the call are not restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_font_rom_copy.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`
