# layer2

Functions that control the Layer 2 display and draw on it in the 256x192 and 320x256 modes (8 bits per pixel) and the 640x256 mode (4 bits per pixel).

Include the header with `-I` pointing at this repo's `src/` folder:

```c
#include "layer2/layer2.h"
```

A dot command compiles these files with `-Ddotn`, and may add `-DSP_L2_MMU_SLOT=n` (2-5). A NEX passes neither, or passes `-DSP_L2_IRQ_ON` and may add `-DSP_L2_MMU_SLOT=n` (2-7). See "How these functions reach Layer 2 memory" and "Interrupts on: `SP_L2_IRQ_ON`".

## Hardware

- NextReg 0x70 (Layer 2 control): resolution and palette offset.
- NextReg 0x12 (Layer 2 active RAM bank): the 16K bank where Layer 2 starts.
- NextReg 0x18 and 0x1C: the Layer 2 clip window.
- NextRegs 0x16, 0x17 and 0x71: the Layer 2 scroll.
- Port 0x123B (Layer 2 control): the display bit, and the Layer 2 memory mapping used by the port method.
- MMU slot `SP_L2_MMU_SLOT` (NextRegs 0x52-0x55, and 0x56-0x57 in a NEX with `SP_L2_IRQ_ON`), used by the MMU method.
- The zxnDMA, through `sp_dma_fill`, for `sp_l2_clear` and the per-mode clear functions.
- The zxnDMA, programmed directly, for `sp_l2_256_blit16_dma`, `sp_l2_256_blit16_dma_lg`, `sp_l2_320_blit16_dma`, `sp_l2_320_rect_fill_dma` and `sp_l2_320_col_fill_dma`.

## What shows at 60 Hz

The 320x256 and 640x256 modes have 256 lines, and a 60 Hz display shows 240: lines 8 to 247. Lines 0 to 7 and 248 to 255 do not show. At 50 Hz all of them show. Draw the background over the whole screen, and keep everything that the player needs in lines 8 to 247. The 256x192 mode shows completely at both rates. The tilemap has the same limit ([tilemap.md](tilemap.md)).

## How these functions reach Layer 2 memory

There are two methods. The program chooses one when it compiles the library:

- **Port method:** a NEX, compiled without `dotn` and without `SP_L2_IRQ_ON`.
- **MMU method:** a dot command (`-subtype=dotn`), compiled with `-Ddotn`; or any build compiled with `-DSP_L2_IRQ_ON`, a NEX included.

Both methods reach the active Layer 2. Its first 16K bank is read from the hardware (NextReg 0x12), and the functions never use the shadow Layer 2. Both methods save the interrupt state and disable interrupts while Layer 2 is mapped, and restore the saved state afterwards, unless the program defines `SP_L2_IRQ_ON`. Both put back what they changed (port 0x123B or the MMU slot) before they return.

### Port method (NEX without `SP_L2_IRQ_ON`)

The functions use the Layer 2 memory mapping of port 0x123B, and they do not change any MMU slot. Layer 2 is handled in 16K parts. Part 0 is the bank in NextReg 0x12, part 1 is the next bank, and so on. A function selects a part with the port's 16K bank offset (a port write with bit 4 set). It then maps the first 16K of Layer 2 over 0x0000-0x3FFF: for writes (bit 0), and for reads (bit 2) when it must read. The hardware adds the offset to the bank in NextReg 0x12.

Each function reads port 0x123B at the start and writes that value back at the end, and leaves the 16K bank offset at 0. One port write changes the 16K part, so this is the faster method.

### Why a dot command needs the MMU method

DivMMC memory takes priority over the port 0x123B mapping, for reads and for writes. DivMMC is paged in at 0x0000-0x3FFF while its conmem bit or automap is on, and a dot command runs with DivMMC paged in. At those times the port method does not reach Layer 2: writes to 0x2000-0x3FFF land in DivMMC RAM, which holds the dot command itself, writes to 0x0000-0x1FFF are lost, and reads come from DivMMC. Multiface memory, when it is paged in, also takes priority. MMU slots 2-5 are not affected by DivMMC.

### MMU method (dot command, `-Ddotn`; any build with `-DSP_L2_IRQ_ON`)

The functions map the 8K page of Layer 2 that they need into MMU slot `SP_L2_MMU_SLOT`. Before they return, they put the slot's previous page back. The page number is 2 × (NextReg 0x12) plus the 8K page index inside Layer 2. It is a physical page number from the hardware, so it is used unchanged and never looked up in a page table. The functions do not touch port 0x123B.

`SP_L2_MMU_SLOT` is 2 (0x4000-0x5FFF) unless the program defines it with `-DSP_L2_MMU_SLOT=n`. In a dot command the build stops with an error for any value outside 2-5: slots 0 and 1 are under DivMMC in a dot command, and slots 6 and 7 hold banked code. In a NEX with `SP_L2_IRQ_ON` it stops for any value outside 2-7: DivMMC memory takes priority over slots 0 and 1. `sp_l2_zx7_load`, `sp_l2_256_zx7_load`, `sp_l2_320_zx7_load` and `sp_l2_640_zx7_load` also use the slot after `SP_L2_MMU_SLOT`, so they stop the build when `SP_L2_MMU_SLOT` is 5 in a dot command, or 7 in a NEX.

This method is slower than the port method. It needs an MMU write for every 8K page of Layer 2 instead of a port write for every 16K, and the clear functions send two DMA programs for every one the port method sends.

## Interrupts on: `SP_L2_IRQ_ON`

By default every function in this folder disables interrupts while Layer 2 is mapped. A program that must take interrupts during a long fill, blit or load, for example a timer interrupt that plays samples, compiles the library and the program with `-DSP_L2_IRQ_ON`. The library and the program must use the same setting.

With `SP_L2_IRQ_ON`:

- Every build type uses the MMU method. A NEX with the define uses the MMU method, not the port method: the port method maps Layer 2 over 0x0000-0x3FFF, where interrupt code can be.
- The functions do not disable interrupts and do not save or restore the interrupt state. Interrupts stay as the caller left them.
- `SP_L2_MMU_SLOT` is 2-7 in a NEX, and 2-5 in a dot command as without the define. In a NEX, slots 2-5 hold main memory, with the interrupt handler and the stack, and a CODE page runs in slot 6 with slot 7 left free for data ([mem.md](mem.md#code-banks-and-code-pages)). Pick a slot that holds nothing the rules below need while the function runs. A function linked in a CODE page can use slot 7; a function linked in a CODE bank can use neither 6 nor 7.

An interrupt can come while Layer 2 is mapped, so the interrupt handler must keep these rules, in addition to the rules of the MMU method:

- The handler, its vector table, the code and data it uses, and the stack must not be in the 8K of `SP_L2_MMU_SLOT` (for `sp_l2_zx7_load` and its per-mode versions, the 16K of that slot and the one after it). The handler must not read or write that memory.
- The handler must not change `SP_L2_MMU_SLOT`. A function that maps the slot and puts it back before it returns, such as `sp_data8` or `sp_peek` in MMU7, is allowed.
- The handler must keep the NextReg selected at port 0x243B, as `sp_irq_isr` does. These functions select NextRegs at port 0x243B and then read them at port 0x253B ([mem.md](mem.md#page-numbers-and-dotn)).
- The handler must not use the zxnDMA while `sp_l2_clear`, a per-mode clear function, `sp_l2_256_shadow_rows_clear` or a `_dma` function runs. These functions send the DMA program in parts, and the handler's own program would mix with it.

Exceptions:

- `sp_l2_clear`, `sp_l2_256_clear`, `sp_l2_320_clear`, `sp_l2_640_clear` and `sp_l2_256_shadow_rows_clear` call `sp_dma_fill`, which disables interrupts while it sends the program and while the transfer runs ([dma.md](dma.md)). With the MMU method each fill is one 8K page, so interrupts wait for the end of each page.
- In continuous mode the zxnDMA holds the CPU until the transfer ends, so in the `_dma` functions an interrupt waits for the end of the current row or column. The rule for the DMA interrupt enables in hardware IM2 mode (NextRegs 0xCC-0xCE must be 0) applies with the define too.

## Memory order

| Mode | Order | Byte of Layer 2 | 16K parts | 8K pages |
|---|---|---|---|---|
| 256x192, 8 bits per pixel | rows | `y*256 + x` | 3, part `y/64` | 6, page `y/32` |
| 320x256, 8 bits per pixel | columns | `x*256 + y` | 5, part `x/64` | 10, page `x/32` |
| 640x256, 4 bits per pixel | columns of bytes, two pixels per byte | `(x/2)*256 + y`; even `x` is bits 7:4 (the left pixel), odd `x` is bits 3:0 | 5, part `x/128` | 10, page `x/64` |

In 640x256 mode a pixel value is 0-15. The palette offset in NextReg 0x70 is added to the top four bits of the palette index.

## Rules for the caller

With the port method:

- Do not call these functions while DivMMC or Multiface memory is paged in.
- While Layer 2 is mapped, CPU and DMA writes to 0x0000-0x3FFF go to Layer 2. In the functions that map reads, reads from 0x0000-0x3FFF also come from Layer 2, and this includes instruction fetches. This is true whether MMU slots 0 and 1 hold ROM or RAM. So the stack, every buffer passed to these functions, the static data of the `dma` folder (the clear functions use it) and the static data of `sp_l2_320_rect_fill_dma` (the DMA reads the colour from it) must not be in 0x0000-0x3FFF.
- These functions map reads, so they must not be linked in 0x0000-0x3FFF:
  - `sp_l2_256_pixel_get`, `sp_l2_320_pixel_get` and `sp_l2_640_pixel_get`;
  - `sp_l2_256_fill_runs`;
  - `sp_l2_640_pixel_put`, `sp_l2_640_pixel_put_clip`, `sp_l2_640_rect_fill` (with z88dk's `memset`, which it calls while Layer 2 is mapped) and `sp_l2_640_blit16_masked`;
  - `sp_l2_zx7_load`, `sp_l2_zx7_load_page` and their per-mode versions (`sp_l2_256_zx7_load`, `sp_l2_320_zx7_load`, `sp_l2_640_zx7_load`, `sp_l2_256_zx7_load_page`, `sp_l2_320_zx7_load_page` and `sp_l2_640_zx7_load_page`), together with z88dk's `dzx7_standard`.
- No interrupt handler may change port 0x123B.

With the MMU method:

- None of these must be in the 8K of slot `SP_L2_MMU_SLOT`, and for `sp_l2_zx7_load` and its per-mode versions the 16K of that slot and the one after it:
  - the stack;
  - any buffer passed to these functions;
  - the static data of the `dma` folder, and of `sp_l2_320_rect_fill_dma`;
  - the column passed to `sp_l2_320_col_fill_dma`;
  - the code of these functions, and of `sp_dma_fill`, `dzx7_standard` and `memset`.
- No interrupt handler may change that MMU slot.
- NextReg 0x12 must hold a bank whose whole Layer 2 lies in RAM.

With either method:

- `sp_l2_clear`, `sp_l2_256_clear`, `sp_l2_320_clear` and `sp_l2_640_clear` call `sp_dma_fill`, so `sp_dma_fill` must be in the same bank as the clear function or in main memory.
- `sp_l2_clear`, `sp_l2_clip_set`, `sp_l2_zx7_load` and `sp_l2_zx7_load_page` read NextReg 0x70 through port 0x243B, so they change the NextReg selected there. With the MMU method, every function that maps Layer 2 also reads NextRegs through the port and changes the selection. The **Changes** lines below do not repeat this. [mem.md](mem.md) gives the rule for interrupt handlers.

Return values: `SP_L2_OK` (0) and `SP_L2_EINVAL` (1, an argument is out of range). They are returned by `sp_l2_mode_set`, `sp_l2_bank_set`, `sp_l2_clip_set`, `sp_l2_zx7_load` and `sp_l2_zx7_load_page`.

Mode values: `SP_L2_MODE_256` (0x00), `SP_L2_MODE_320` (0x10), `SP_L2_MODE_640` (0x20).

Flip values for `sp_l2_320_blit16_masked_flip`: `SP_L2_FLIP_X` (0x01) and `SP_L2_FLIP_Y` (0x02).

Port bits that z88dk has no name for: `SP_L2_PORT_READ_ENABLE` (0x04), `SP_L2_PORT_OFFSET_SELECT` (0x10).

Run directions for `sp_l2_256_fill_runs`: `SP_L2_RUN_LEFT` (0), `SP_L2_RUN_RIGHT` (1), `SP_L2_RUN_UP` (2) and `SP_L2_RUN_DOWN` (3).

`SP_L2_MMU_SLOT`: the MMU slot used by the MMU method, default 2: 2-5 in a dot command, 2-7 in a NEX with `SP_L2_IRQ_ON`. It is defined only when `dotn` or `SP_L2_IRQ_ON` is defined.

The header's `SP_L2_INTERNAL` section holds the mapping macros that this folder's `.c` files use. Programs do not define `SP_L2_INTERNAL` and do not use those macros.

## Coordinates and sizes

The pixel_get, rect_fill and blit16 functions take a `uint8_t` for every value whose range fits in 8 bits: `y` in every mode, `x` and the width in 256x192 mode, and the height. `x` and the width in 320x256 and 640x256 modes are `uint16_t`. A width or height that can be 256 is a `uint8_t` where 0 means 256.

The pixel_put functions take `int16_t` coordinates. Because of this, `sp_l2_256_pixel_put`, `sp_l2_320_pixel_put` and `sp_l2_640_pixel_put`, and their `_clip` forms, match the `sp_draw_plot_t` type of the `draw` folder and can be passed to the draw functions directly.

Where the checks are:

- The functions for one mode (`sp_l2_256_*`, `sp_l2_320_*` and `sp_l2_640_*`) check no argument and do not clip. A program knows its mode and its coordinates, so the caller keeps every argument in the range that each function gives. A value outside that range writes to the wrong place, and can write to memory outside Layer 2.
- Where a caller needs clipping, there are both forms: the unchecked function and its `_clip` form, which takes the same arguments and skips what is off the screen. The caller chooses. `sp_l2_256_pixel_put_clip`, `sp_l2_320_pixel_put_clip` and `sp_l2_640_pixel_put_clip` accept any position. Pass a pixel_put to the draw functions for a shape that is wholly on the screen, and a pixel_put_clip for a shape that can leave it.
- `sp_l2_mode_set`, `sp_l2_bank_set`, `sp_l2_clip_set`, `sp_l2_zx7_load` and `sp_l2_zx7_load_page` check their arguments. They return `SP_L2_EINVAL` and write nothing when one is out of range. The zx7_load functions cannot check how many bytes a stream decompresses to.
- No function checks a `src` pointer or the size of the buffer it points to.

## sp_l2_mode_set

```c
uint8_t sp_l2_mode_set(uint8_t mode, uint8_t palette_offset);
```

Sets the Layer 2 resolution and palette offset by writing NextReg 0x70.

The clip window (NextReg 0x18) is not changed. Its value after reset is Y 0-191, so in 320x256 and 640x256 modes lines 192-255 are not shown until the program sets the clip window with `y2` = 255, for example `sp_l2_320_clip_set(0, 319, 0, 255)` in 320x256 mode or `sp_l2_640_clip_set(0, 639, 0, 255)` in 640x256 mode.

**Arguments**
- `mode`: `SP_L2_MODE_256`, `SP_L2_MODE_320` or `SP_L2_MODE_640`.
- `palette_offset`: 0-15.

**Returns** `SP_L2_OK`, or `SP_L2_EINVAL` if an argument is out of range. In that case nothing is written.

**Changes** NextReg 0x70.

**Calls** none.

**Since** `0.1.0`

## sp_l2_show

```c
void sp_l2_show(void);
```

Turns the Layer 2 display on by setting bit 1 of port 0x123B. The port's other settings are kept.

**Arguments** none.

**Returns** nothing.

**Changes** port 0x123B bit 1.

**Calls** none.

**Since** `0.1.0`

## sp_l2_hide

```c
void sp_l2_hide(void);
```

Turns the Layer 2 display off by clearing bit 1 of port 0x123B. The port's other settings are kept.

**Arguments** none.

**Returns** nothing.

**Changes** port 0x123B bit 1.

**Calls** none.

**Since** `0.1.0`

## sp_l2_bank_set

```c
uint8_t sp_l2_bank_set(uint8_t bank);
```

Sets the 16K RAM bank where the active Layer 2 starts, by writing NextReg 0x12.

**Arguments**
- `bank`: 16K bank number, 0-127.

**Returns** `SP_L2_OK`, or `SP_L2_EINVAL` if `bank` is greater than 127. In that case nothing is written.

**Changes** NextReg 0x12.

**Calls** none.

**Since** `0.1.0`

## sp_l2_clip_set

```c
uint8_t sp_l2_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2);
```

Sets the Layer 2 clip window in pixels of the current mode. The window includes its edges. The function reads the mode from NextReg 0x70, so call it after `sp_l2_mode_set`. A program that knows its mode can call `sp_l2_256_clip_set`, `sp_l2_320_clip_set` or `sp_l2_640_clip_set` instead, which do not read NextReg 0x70. It resets the Layer 2 clip index (NextReg 0x1C bit 0), then writes the four values to NextReg 0x18.

The window after reset is X 0-255 in hardware units and Y 0-191. In 256x192 mode that is the whole screen. In 320x256 and 640x256 modes it hides lines 192-255, so a program that uses those modes sets the window, for example `sp_l2_clip_set(0, 319, 0, 255)`.

The hardware holds X in units of 1 pixel in 256x192 mode, 2 pixels in 320x256 mode and 4 pixels in 640x256 mode. The function divides `x1` and `x2` by that unit. In the wide modes, the left edge is therefore rounded down to the start of its unit, and the right edge is rounded up to the end of its unit. Y is always in pixels.

**Arguments**
- `x1`, `x2`: left and right edge in pixels: 0-255 in 256x192 mode, 0-319 in 320x256 mode, 0-639 in 640x256 mode.
- `y1`, `y2`: top and bottom edge in pixels, 0-255. In 256x192 mode, 0-191 is the visible range.

**Returns** `SP_L2_OK`, or `SP_L2_EINVAL` if `x1` or `x2` is out of range for the mode. In that case nothing is written.

**Changes** NextReg 0x18 (the Layer 2 clip window) and the Layer 2 clip index.

**Calls** none.

**Since** `0.1.0`

## sp_l2_clear

```c
void sp_l2_clear(uint8_t colour);
```

Fills all of the active Layer 2 with one byte, using the DMA. It reads the resolution from NextReg 0x70. It fills three 16K parts for 256x192, and five for 320x256 and 640x256. The port method sends one DMA fill of 16K per part. The MMU method sends one DMA fill of 8K per page. In 640x256 a byte holds two pixels, so the caller passes the byte to repeat. A program that knows its mode can call `sp_l2_256_clear`, `sp_l2_320_clear` or `sp_l2_640_clear` instead, which do not read NextReg 0x70.

**Arguments**
- `colour`: the byte written to every byte of Layer 2, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** `sp_dma_fill`.

**Since** `0.1.0`

## sp_l2_256_clip_set

```c
void sp_l2_256_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2);
```

Sets the Layer 2 clip window in pixels of 256x192 mode. It does the same as `sp_l2_clip_set` in that mode, but does not read NextReg 0x70, so the caller must have set 256x192 mode. The window includes its edges. It resets the Layer 2 clip index (NextReg 0x1C bit 0), then writes the four values to NextReg 0x18. The window after reset is X 0-255 and Y 0-191, which is the whole screen in this mode.

The hardware holds X in units of 1 pixel in this mode, so `x1` and `x2` are written as they are.

**Arguments**
- `x1`, `x2`: left and right edge in pixels, 0-255.
- `y1`, `y2`: top and bottom edge in pixels, 0-255. In 256x192 mode, 0-191 is the visible range.

The function checks no argument. Every value of its `uint8_t` arguments is valid.

**Returns** nothing.

**Changes** NextReg 0x18 (the Layer 2 clip window) and the Layer 2 clip index.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_clear

```c
void sp_l2_256_clear(uint8_t colour);
```

Fills the three 16K parts of the active Layer 2 that 256x192 mode uses with one byte, using the DMA. It does the same as `sp_l2_clear` in that mode, but does not read NextReg 0x70. The port method sends one DMA fill of 16K per part. The MMU method sends one DMA fill of 8K per page.

**Arguments**
- `colour`: the byte written to every byte of those parts, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** `sp_dma_fill`.

**Since** `0.1.0`

## sp_l2_320_clip_set

```c
void sp_l2_320_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2);
```

Sets the Layer 2 clip window in pixels of 320x256 mode. It does the same as `sp_l2_clip_set` in that mode, but does not read NextReg 0x70, so the caller must have set 320x256 mode. The window includes its edges. It resets the Layer 2 clip index (NextReg 0x1C bit 0), then writes the four values to NextReg 0x18. The window after reset hides lines 192-255 in this mode, so a program sets the window, for example `sp_l2_320_clip_set(0, 319, 0, 255)`.

The hardware holds X in units of 2 pixels in this mode. The function divides `x1` and `x2` by 2, so the left edge is rounded down to the start of its unit, and the right edge is rounded up to the end of its unit. Y is always in pixels.

**Arguments**
- `x1`, `x2`: left and right edge in pixels, 0-319.
- `y1`, `y2`: top and bottom edge in pixels, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments. Values outside these ranges give a wrong clip window.

**Returns** nothing.

**Changes** NextReg 0x18 (the Layer 2 clip window) and the Layer 2 clip index.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_clear

```c
void sp_l2_320_clear(uint8_t colour);
```

Fills the five 16K parts of the active Layer 2 that 320x256 mode uses with one byte, using the DMA. It does the same as `sp_l2_clear` in that mode, but does not read NextReg 0x70. The port method sends one DMA fill of 16K per part. The MMU method sends one DMA fill of 8K per page.

**Arguments**
- `colour`: the byte written to every byte of those parts, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** `sp_dma_fill`.

**Since** `0.1.0`

## sp_l2_640_clip_set

```c
void sp_l2_640_clip_set(uint16_t x1, uint16_t x2, uint8_t y1, uint8_t y2);
```

Sets the Layer 2 clip window in pixels of 640x256 mode. It does the same as `sp_l2_clip_set` in that mode, but does not read NextReg 0x70, so the caller must have set 640x256 mode. The window includes its edges. It resets the Layer 2 clip index (NextReg 0x1C bit 0), then writes the four values to NextReg 0x18. The window after reset hides lines 192-255 in this mode, so a program sets the window, for example `sp_l2_640_clip_set(0, 639, 0, 255)`.

The hardware holds X in units of 4 pixels in this mode. The function divides `x1` and `x2` by 4, so the left edge is rounded down to the start of its unit, and the right edge is rounded up to the end of its unit. Y is always in pixels.

**Arguments**
- `x1`, `x2`: left and right edge in pixels, 0-639.
- `y1`, `y2`: top and bottom edge in pixels, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments. Values outside these ranges give a wrong clip window.

**Returns** nothing.

**Changes** NextReg 0x18 (the Layer 2 clip window) and the Layer 2 clip index.

**Calls** none.

**Since** `0.1.0`

## sp_l2_640_clear

```c
void sp_l2_640_clear(uint8_t colour);
```

Fills the five 16K parts of the active Layer 2 that 640x256 mode uses with one byte, using the DMA. It does the same as `sp_l2_clear` in that mode, but does not read NextReg 0x70. The port method sends one DMA fill of 16K per part. The MMU method sends one DMA fill of 8K per page. A byte holds two pixels, so the caller passes the byte to repeat.

**Arguments**
- `colour`: the byte written to every byte of those parts, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** `sp_dma_fill`.

**Since** `0.1.0`

## sp_l2_256_pixel_put

```c
void sp_l2_256_pixel_put(int16_t x, int16_t y, uint8_t colour);
```

Writes one pixel in 256x192 mode. The pixel is not checked: the caller keeps it on the screen.

**Arguments**
- `x`: 0-255.
- `y`: 0-191.
- `colour`: palette index, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2. The draw functions in `src/draw` (`sp_draw_line`, `sp_draw_ellipse`, `sp_draw_rect`, `sp_draw_brush`) pass every position of a shape to the plot function, including positions off the screen, so this function can be their plot function only for a shape that is wholly on the screen. For a shape that can leave the screen, pass [`sp_l2_256_pixel_put_clip`](#sp_l2_256_pixel_put_clip).

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_pixel_put_clip

```c
void sp_l2_256_pixel_put_clip(int16_t x, int16_t y, uint8_t colour);
```

As [`sp_l2_256_pixel_put`](#sp_l2_256_pixel_put), for any position. The function checks `x` and `y`, and writes nothing for a pixel off the screen. It has the `sp_draw_plot_t` type, so it is the plot function to pass to the draw functions for a shape that can leave the screen.

**Arguments**
- `x`: any value. 0-255 is on the screen.
- `y`: any value. 0-191 is on the screen.
- `colour`: palette index, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_pixel_get

```c
int16_t sp_l2_256_pixel_get(uint8_t x, uint8_t y);
```

Reads one pixel in 256x192 mode. It maps Layer 2 for reads, so the rules for the caller above apply.

**Arguments**
- `x`: 0-255.
- `y`: 0-191. 192-255 is off the screen.

The function checks no argument. With `y` 192-255 it reads the 16K bank after Layer 2.

**Returns** the palette index, 0-255.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_rect_fill

```c
void sp_l2_256_rect_fill(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t colour);
```

Fills a rectangle in 256x192 mode. The function checks no argument and does not clip: the caller keeps the whole rectangle on the screen. Each row is written with a loop that only writes. The port method selects the 16K part once, and again each time the rows cross a 64-row boundary. The MMU method maps the 8K page once, and again each time the rows cross a 32-row boundary.

**Arguments**
- `x`: left edge, 0-255.
- `y`: top edge, 0-191.
- `w`: width in pixels, 1-255, or 0 for 256. `x + w` must be at most 256, so a width of 0 needs `x` 0.
- `h`: height in pixels, 1-192. `y + h` must be at most 192. 0 is not allowed.
- `colour`: palette index, 0-255.

When the caller breaks these ranges:

- With `x + w` over 256, a row goes on at the left edge of the next row. At the end of an 8K page (rows 31, 63, 95 and so on) the extra bytes can go to memory outside Layer 2.
- Rows 192-255 are written to the 16K bank after Layer 2. With `y + h` over 256 the rows go on from row 0.
- `h` 0 fills 256 rows, so it always writes rows 192-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_fill_runs

```c
void sp_l2_256_fill_runs(uint8_t x, uint8_t y, uint8_t dir, uint8_t colour, uint8_t background) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Fills an area in 256x192 mode with straight runs of pixels. It is not a flood fill: it fills only what the runs reach, and an area with a hidden corner needs more than one call.

A run starts at (`x`, `y`) and goes in the direction `dir`. It ends at the first pixel that is not `background`, or after the pixel at the edge of the screen. Then the next run starts:

| `dir` | Runs go | The next run starts at |
|---|---|---|
| `SP_L2_RUN_LEFT` (0) | left | the same `x`, one row up |
| `SP_L2_RUN_RIGHT` (1) | right | the same `x`, one row up |
| `SP_L2_RUN_UP` (2) | up | the same `y`, one column to the right |
| `SP_L2_RUN_DOWN` (3) | down | the same `y`, one column to the right |

The fill ends when the start pixel of the next run is off the screen or is not `background`. When the first start pixel (`x`, `y`) is not `background`, the first run is empty, and the fill goes on to the next run in the same way.

**Arguments**
- `x`: 0-255.
- `y`: 0-191.
- `dir`: one of the four `SP_L2_RUN_` values.
- `colour`: palette index of the filled pixels, 0-255. Not the same as `background`.
- `background`: palette index of the pixels to fill, 0-255.

The caller keeps every argument in the range given here. The function does not check its arguments.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Keeps** IX and IY. A, BC, DE, HL, the flags and AF' can change.

It maps Layer 2 for reads, so with the port method it must not be linked in 0x0000-0x3FFF. The function is assembly. `sp_l2_256_fill_runs.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.4.0`

## sp_l2_256_blit8_1bit

```c
void sp_l2_256_blit8_1bit(uint8_t x, uint8_t y, const uint8_t *src, uint8_t colour) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Draws an 8x8 block of 1-bit pixels in one colour in 256x192 mode, for example a character of a font. Bits that are 1 are drawn in `colour`. Bits that are 0 are not drawn. A larger 1-bit picture is a call for each 8x8 block. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-248.
- `y`: top edge, 0-184.
- `src`: 8 bytes, one for each row from the top. Bit 7 is the leftmost pixel. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method.
- `colour`: palette index, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Keeps** IX and IY. A, BC, DE, HL, the flags and AF' can change.

The function is assembly. `sp_l2_256_blit8_1bit.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.4.0`

## sp_l2_256_blit16_masked

```c
void sp_l2_256_blit16_masked(uint8_t x, uint8_t y, const uint8_t *src, uint8_t transparent);
```

Draws a 16x16 block in 256x192 mode. Source pixels equal to `transparent` are not drawn. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-240.
- `y`: top edge, 0-176.
- `src`: 256 bytes, one byte per pixel, row by row. Byte `r*16 + c` is the pixel in row `r`, column `c`, which is the order of an 8-bit sprite pattern.
- `transparent`: the source value that is not drawn, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_blit16

```c
void sp_l2_256_blit16(uint8_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Draws a 16x16 block in 256x192 mode. Every source pixel is drawn: there is no transparent value. Each screen row of the block is one run of 16 source bytes, copied with 16 `LDI`. The function calculates the 16K part (port method) or 8K page (MMU method) once, and changes it once if the block crosses into the next one. For a block with no transparent pixels it is faster than `sp_l2_256_blit16_masked`. [`sp_l2_256_blit16_dma`](#sp_l2_256_blit16_dma) and [`sp_l2_256_blit16_dma_lg`](#sp_l2_256_blit16_dma_lg) draw the same pixels with the zxnDMA. They are faster, and they have more code. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-240.
- `y`: top edge, 0-176.
- `src`: 256 bytes, one byte per pixel, row by row, in the same layout as for `sp_l2_256_blit16_masked`. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

**Size and time** 134 bytes of code in a NEX, 144 bytes in a dot command. A block takes 6341 T-states at 28 MHz in a NEX, and 6388 in a dot command. The time is the average over a screen of 192 blocks on the 16-pixel grid.

The function is assembly. `sp_l2_256_blit16.c` also holds it in C, commented out, for reference.

**Calls** none from this library. It uses z88dk's `z80_get_int_state` and `z80_set_int_state`, as the other functions of this folder do, except with `SP_L2_IRQ_ON`.

**Since** `0.1.0`

## sp_l2_256_blit16_dma

```c
void sp_l2_256_blit16_dma(uint8_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;
```

This function programs the zxnDMA (port 0x6B). It disables any DMA transfer that is in progress and replaces the DMA's settings with its own. When it returns, the DMA is disabled and holds this function's program: memory to memory from port A to port B, both counting up with a cycle length of 2, prescaler 0, continuous mode, stop at the end of the block, a length of 16, and the addresses of the last row. A program that also uses the DMA for something else must set the DMA up again after this call.

Apart from the DMA, it is `sp_l2_256_blit16`: the same arguments, the same rules and the same pixels. Each screen row of the block is one DMA transfer of 16 bytes. The zxnDMA has no step between rows, so a transfer cannot copy more than one row. The function sends the parts of the program that do not change once, then seven bytes for each row: the source address, the high byte of the screen address, load and enable. In continuous mode the DMA holds the CPU until the row is copied. The function changes the 16K part (port method) or 8K page (MMU method) once if the block crosses into the next one, and reads the DMA status before it restores the mapping, so the last row is written when the function returns. It is faster than `sp_l2_256_blit16`. [`sp_l2_256_blit16_dma_lg`](#sp_l2_256_blit16_dma_lg) is the large, faster form of this function, with the same arguments and pixels. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-240.
- `y`: top edge, 0-176.
- `src`: 256 bytes, one byte per pixel, row by row, in the same layout as for `sp_l2_256_blit16_masked`. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method. The DMA reads it through the same mapping as the CPU.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

In hardware IM2 mode (NextReg 0xC0 bit 0), the DMA interrupt enables in NextRegs 0xCC, 0xCD and 0xCE must be 0 while this function runs. With one of them set, the DMA gives the bus back to the CPU when that interrupt is pending, even with interrupts disabled, and the function then sends the next row while the DMA is still copying the current one.

**Returns** nothing.

**Changes** the zxnDMA registers, as given above. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

**Size and time** 176 bytes of code in a NEX, 183 bytes in a dot command. A block takes 5514 T-states at 28 MHz in a NEX, and 5561 in a dot command, with the time that the DMA holds the CPU. The time is the average over a screen of 192 blocks on the 16-pixel grid.

The function is assembly. `sp_l2_256_blit16_dma.c` also holds it in C, commented out, for reference.

**Calls** none from this library. It uses z88dk's `z80_get_int_state` and `z80_set_int_state`, as the other functions of this folder do, except with `SP_L2_IRQ_ON`.

**Since** `0.1.0`

## sp_l2_256_blit16_dma_lg

```c
void sp_l2_256_blit16_dma_lg(uint8_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;
```

This is the large, faster form of [`sp_l2_256_blit16_dma`](#sp_l2_256_blit16_dma). It has the same arguments, the same rules, the same pixels and the same DMA program, and it leaves the DMA in the same state. Read that entry first: all of it applies here, the rule for the DMA interrupt enables in hardware IM2 mode too.

The difference is in the code. `sp_l2_256_blit16_dma` sends the rows from a loop. This function has the code for all 16 rows written out one after the other, so there is no loop counter and no jump between rows. A block that crosses into the next 16K part (port method) or 8K page (MMU method) runs the written-out rows in two parts, and the function changes the part or page between them. That works for a crossing at any row of the block. The cost is code: about 340 bytes more than `sp_l2_256_blit16_dma`. Use this function where the time matters more than the memory.

**Arguments**
- `x`: left edge, 0-240.
- `y`: top edge, 0-176.
- `src`: 256 bytes, one byte per pixel, row by row, in the same layout as for `sp_l2_256_blit16_masked`. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method. The DMA reads it through the same mapping as the CPU.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** the zxnDMA registers, as for `sp_l2_256_blit16_dma`. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

**Size and time** 518 bytes of code in a NEX, 525 bytes in a dot command. A block takes 5030 T-states at 28 MHz in a NEX, and 5077 in a dot command, with the time that the DMA holds the CPU. The time is the average over a screen of 192 blocks on the 16-pixel grid. A block that crosses into the next part or page takes about 330 T-states more.

The function is assembly. `sp_l2_256_blit16_dma_lg.c` also holds it in C, commented out, for reference.

**Calls** none from this library. It uses z88dk's `z80_get_int_state` and `z80_set_int_state`, as the other functions of this folder do, except with `SP_L2_IRQ_ON`.

**Since** `0.1.0`

## sp_l2_320_pixel_put

```c
void sp_l2_320_pixel_put(int16_t x, int16_t y, uint8_t colour);
```

Writes one pixel in 320x256 mode. The pixel is not checked: the caller keeps it on the screen.

**Arguments**
- `x`: 0-319.
- `y`: 0-255.
- `colour`: palette index, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2. The draw functions in `src/draw` (`sp_draw_line`, `sp_draw_ellipse`, `sp_draw_rect`, `sp_draw_brush`) pass every position of a shape to the plot function, including positions off the screen, so this function can be their plot function only for a shape that is wholly on the screen. For a shape that can leave the screen, pass [`sp_l2_320_pixel_put_clip`](#sp_l2_320_pixel_put_clip).

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_pixel_put_clip

```c
void sp_l2_320_pixel_put_clip(int16_t x, int16_t y, uint8_t colour);
```

As [`sp_l2_320_pixel_put`](#sp_l2_320_pixel_put), for any position. The function checks `x` and `y`, and writes nothing for a pixel off the screen. It has the `sp_draw_plot_t` type, so it is the plot function to pass to the draw functions for a shape that can leave the screen.

**Arguments**
- `x`: any value. 0-319 is on the screen.
- `y`: any value. 0-255 is on the screen.
- `colour`: palette index, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_pixel_get

```c
int16_t sp_l2_320_pixel_get(uint16_t x, uint8_t y);
```

Reads one pixel in 320x256 mode. It maps Layer 2 for reads, so the rules for the caller above apply.

**Arguments**
- `x`: 0-319.
- `y`: 0-255.

The function checks no argument. With `x` over 319 it reads memory outside Layer 2.

**Returns** the palette index, 0-255.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_rect_fill

```c
void sp_l2_320_rect_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour);
```

Fills a rectangle in 320x256 mode, one column at a time. The function checks no argument and does not clip: the caller keeps the whole rectangle on the screen.

**Arguments**
- `x`: left edge, 0-319.
- `y`: top edge, 0-255.
- `w`: width in pixels, 1 to 320 - `x`.
- `h`: height in pixels, 1-255, or 0 for 256. `y + h` must be at most 256.
- `colour`: palette index, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2. A width of 0 is also not handled.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_rect_fill_dma

```c
void sp_l2_320_rect_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour);
```

Fills a rectangle in 320x256 mode with the zxnDMA (port 0x6B). It has the same arguments, the same rules and the same pixels as [`sp_l2_320_rect_fill`](#sp_l2_320_rect_fill). Where that function writes each byte of a column with the CPU, this one sends four bytes to the DMA for each column and the DMA writes the column. A column of the rectangle is `h` bytes in a row in Layer 2 memory, so each column is one DMA fill. The function sends the parts of the DMA program that do not change once: port A is a static byte that holds the colour, fixed; port B counts up from `y`; length `h`; cycle length 2 on both ports, prescaler 0; continuous mode; stop at the end of the block. Then it sends four bytes for each column: the high byte of the column address, load and enable. In continuous mode the DMA holds the CPU until the column is filled. The function reads the DMA status before it restores the mapping, so the last column is written when it returns. The function checks no argument and does not clip: the caller keeps the whole rectangle on the screen.

It disables any DMA transfer that is in progress and replaces the DMA's settings with its own. When it returns, the DMA is disabled and holds this function's program. A program that also uses the DMA for something else must set the DMA up again after this call.

In hardware IM2 mode (NextReg 0xC0 bit 0), the DMA interrupt enables in NextRegs 0xCC, 0xCD and 0xCE must be 0 while this function runs, as for `sp_l2_256_blit16_dma`.

**Arguments**
- `x`: left edge, 0-319.
- `y`: top edge, 0-255.
- `w`: width in pixels, 1 to 320 - `x`.
- `h`: height in pixels, 1-255, or 0 for 256. `y + h` must be at most 256.
- `colour`: palette index, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2. A width of 0 is also not handled.

**Returns** nothing.

**Changes** the zxnDMA registers, as given above. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_col_fill_dma

```c
void sp_l2_320_col_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, const uint8_t *col);
```

Writes the same column of `h` bytes into each of the `w` columns of a rectangle in 320x256 mode, with the zxnDMA (port 0x6B): byte `i` of `col` goes to row `y + i` of every column. A rectangle whose rows have one colour each (a window frame: an outline, a title bar with stripes, a bevel, a body) is one call, where `sp_l2_320_rect_fill_dma` needs a call for each band, and each call costs a DMA program for every column. The function works as `sp_l2_320_rect_fill_dma` does, with port A counting up from `col` instead of fixed on a colour byte: the program is sent once, then each column sends the high byte of its address, load (which sets port A back to `col`) and enable. In continuous mode the DMA holds the CPU until the column is written. The function reads the DMA status before it restores the mapping. The function checks no argument and does not clip.

It disables any DMA transfer that is in progress and replaces the DMA's settings with its own. When it returns, the DMA is disabled and holds this function's program.

In hardware IM2 mode (NextReg 0xC0 bit 0), the DMA interrupt enables in NextRegs 0xCC, 0xCD and 0xCE must be 0 while this function runs.

**Arguments**
- `x`: left edge, 0-319.
- `y`: top edge, 0-255.
- `w`: width in pixels, 1 to 320 - `x`.
- `h`: height in pixels, 1-255, or 0 for 256. `y + h` must be at most 256.
- `col`: `h` bytes, palette indexes from the top row down. It must not be in 0x0000-0x3FFF, where Layer 2 is mapped while the DMA reads it (and, with the MMU method, not in slot `SP_L2_MMU_SLOT`).

The caller keeps every argument in the range given here; values outside them are not handled.

**Returns** nothing.

**Changes** the zxnDMA registers, as given above. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_blit16_masked

```c
void sp_l2_320_blit16_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent);
```

Draws a 16x16 block in 320x256 mode. Source pixels equal to `transparent` are not drawn. The block is not checked or clipped: the caller keeps all of it on the screen. The source layout is the same as for `sp_l2_256_blit16_masked`.

**Arguments**
- `x`: left edge, 0-304.
- `y`: top edge, 0-240.
- `src`: 256 bytes, one byte per pixel, row by row. Byte `r*16 + c` is the pixel in row `r`, column `c`, which is the order of an 8-bit sprite pattern.
- `transparent`: the source value that is not drawn, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_blit16_masked_flip

```c
void sp_l2_320_blit16_masked_flip(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent, uint8_t flip);
```

Draws a 16x16 block in 320x256 mode, mirrored. It is `sp_l2_320_blit16_masked` with the source read in another order: with `SP_L2_FLIP_X`, screen column `c` of the block shows source column `15 - c`; with `SP_L2_FLIP_Y`, screen row `r` shows source row `15 - r`. Both together turn the block by 180 degrees. Source pixels equal to `transparent` are not drawn. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-304.
- `y`: top edge, 0-240.
- `src`: 256 bytes in the layout of `sp_l2_320_blit16_masked`.
- `transparent`: the source value that is not drawn, 0-255.
- `flip`: 0, `SP_L2_FLIP_X` (0x01), `SP_L2_FLIP_Y` (0x02), or both. 0 draws the same as `sp_l2_320_blit16_masked`.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_block16_to_cols

```c
void sp_l2_320_block16_to_cols(uint8_t *dst, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Converts one 16x16 block of 8-bit pixels from row order to column order, the memory order of 320x256 mode. Byte `c*16 + r` of `dst` is byte `r*16 + c` of `src`. Each column of the block then is 16 bytes in a row, in the order of one screen column, which is the source layout of `sp_l2_320_blit16_cols_masked` and `sp_l2_320_blit16_cols_masked_180`. The function does not touch Layer 2.

**Arguments**
- `dst`: 256 bytes for the block in column order.
- `src`: 256 bytes, one byte per pixel, row by row: byte `r*16 + c` is the pixel in row `r`, column `c`, which is the order of an 8-bit sprite pattern.

`dst` and `src` must not overlap.

**Returns** nothing.

**Changes** no MMU slot. IX is used and put back. It works the same in a NEX and a dot command (`-Ddotn`).

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_l2_320_block16_to_cols.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_blocks16_to_cols

```c
void sp_l2_320_blocks16_to_cols(uint8_t *dst, const uint8_t *src, uint8_t count) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Converts `count` 16x16 blocks of 8-bit pixels from row order to column order, as `sp_l2_320_block16_to_cols` does for one. The blocks are 256 bytes each and follow each other in `src` and in `dst`, so a program can convert a bank of 8-bit sprite patterns in one call, for example 64 blocks for 16K. The function does not touch Layer 2.

**Arguments**
- `dst`: `count` * 256 bytes for the blocks in column order.
- `src`: `count` blocks of 256 bytes, each row by row.
- `count`: 1-255.

`dst` and `src` must not overlap. `count` is not checked, and 0 is not handled.

**Returns** nothing.

**Changes** no MMU slot. IX is used and put back. It works the same in a NEX and a dot command (`-Ddotn`).

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_l2_320_blocks16_to_cols.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_l2_320_blit16_cols_masked

```c
void sp_l2_320_blit16_cols_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Draws a 16x16 block in column order in 320x256 mode. Source bytes equal to `transparent` are not drawn. Each screen column of the block is one run of 16 source bytes, copied with the Z80N instruction `LDIX`, which writes a byte only when it is not equal to A. There is no address calculation for each pixel: the function calculates the 16K part (port method) or 8K page (MMU method) once, and changes it once if the block crosses into the next one. Make the source with `sp_l2_320_block16_to_cols` or `sp_l2_320_blocks16_to_cols`. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-304.
- `y`: top edge, 0-240.
- `src`: 256 bytes in column order: byte `c*16 + r` is the pixel in row `r`, column `c`. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method.
- `transparent`: the source value that is not drawn, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored. IX and IY are put back.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_l2_320_blit16_cols_masked.c` also holds it in C, commented out, for reference.

**Calls** none from this library. It uses z88dk's `z80_get_int_state` and `z80_set_int_state`, as the other functions of this folder do, except with `SP_L2_IRQ_ON`.

**Since** `0.1.0`

## sp_l2_320_blit16_cols_masked_180

```c
void sp_l2_320_blit16_cols_masked_180(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Draws a 16x16 block in column order in 320x256 mode, turned by 180 degrees. It is `sp_l2_320_blit16_cols_masked` with the 256 source bytes read from the last to the first, with the Z80N instruction `LDDX`, which reads backwards and writes forwards. Screen column `c`, row `r` of the block shows source byte `255 - (c*16 + r)`, which is source column `15 - c`, row `15 - r`. Source bytes equal to `transparent` are not drawn. The block is not checked or clipped: the caller keeps all of it on the screen.

**Arguments**
- `x`: left edge, 0-304.
- `y`: top edge, 0-240.
- `src`: 256 bytes in column order, as for `sp_l2_320_blit16_cols_masked`. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method.
- `transparent`: the source value that is not drawn, 0-255.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored. IX and IY are put back.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_l2_320_blit16_cols_masked_180.c` also holds it in C, commented out, for reference.

**Calls** none from this library. It uses z88dk's `z80_get_int_state` and `z80_set_int_state`, as the other functions of this folder do, except with `SP_L2_IRQ_ON`.

**Since** `0.1.0`

## sp_l2_320_blit16_dma

```c
void sp_l2_320_blit16_dma(uint16_t x, uint8_t y, const uint8_t *src) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Draws a 16x16 block in column order in 320x256 mode with the zxnDMA (port 0x6B). Every source pixel is drawn: there is no transparent value. It is the 320x256 form of [`sp_l2_256_blit16_dma`](#sp_l2_256_blit16_dma), with the same DMA program and the same rules, and it leaves the DMA in the same state.

In 320x256 mode a screen column is 256 bytes in a row in Layer 2 memory, so the 16 pixels of one column of the block are 16 bytes in a row. The source is in column order, the layout of `sp_l2_320_blit16_cols_masked`, so each screen column of the block is one DMA transfer of 16 bytes from 16 bytes in a row of the source. The zxnDMA has no step between columns, so a transfer cannot copy more than one column. The function sends the parts of the program that do not change once, with the low byte of the screen address (`y`), then seven bytes for each column: the source address, the high byte of the screen address, load and enable. In continuous mode the DMA holds the CPU until the column is copied. The function changes the 16K part (port method) or 8K page (MMU method) once if the block crosses into the next one, and reads the DMA status before it restores the mapping, so the last column is written when the function returns. Make the source with `sp_l2_320_block16_to_cols` or `sp_l2_320_blocks16_to_cols`, or write the blocks in column order when the program is built. The block is not checked or clipped: the caller keeps all of it on the screen.

It disables any DMA transfer that is in progress and replaces the DMA's settings with its own. When it returns, the DMA is disabled and holds this function's program: memory to memory from port A to port B, both counting up with a cycle length of 2, prescaler 0, continuous mode, stop at the end of the block, a length of 16, and the addresses of the last column. A program that also uses the DMA for something else must set the DMA up again after this call.

**Arguments**
- `x`: left edge, 0-304.
- `y`: top edge, 0-240.
- `src`: 256 bytes in column order: byte `c*16 + r` is the pixel in row `r`, column `c`. It must not be in 0x0000-0x3FFF with the port method, or in slot `SP_L2_MMU_SLOT` with the MMU method. The DMA reads it through the same mapping as the CPU.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

In hardware IM2 mode (NextReg 0xC0 bit 0), the DMA interrupt enables in NextRegs 0xCC, 0xCD and 0xCE must be 0 while this function runs, as for `sp_l2_256_blit16_dma`.

**Returns** nothing.

**Changes** the zxnDMA registers, as given above. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

**Size** 191 bytes of code in a NEX, 199 bytes in a dot command.

The function is assembly. `sp_l2_320_blit16_dma.c` also holds it in C, commented out, for reference.

**Calls** none from this library. It uses z88dk's `z80_get_int_state` and `z80_set_int_state`, as the other functions of this folder do, except with `SP_L2_IRQ_ON`.

**Since** `0.1.0`

## sp_l2_640_pixel_put

```c
void sp_l2_640_pixel_put(int16_t x, int16_t y, uint8_t colour);
```

Writes one pixel in 640x256 mode, keeping the other pixel in the same byte. The pixel is not checked: the caller keeps it on the screen. The function reads the byte back, so it maps Layer 2 for reads and writes, and the rules for the caller above apply.

**Arguments**
- `x`: 0-639.
- `y`: 0-255.
- `colour`: pixel value, 0-15. Higher bits are ignored.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2. The draw functions in `src/draw` (`sp_draw_line`, `sp_draw_ellipse`, `sp_draw_rect`, `sp_draw_brush`) pass every position of a shape to the plot function, including positions off the screen, so this function can be their plot function only for a shape that is wholly on the screen. For a shape that can leave the screen, pass [`sp_l2_640_pixel_put_clip`](#sp_l2_640_pixel_put_clip).

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_640_pixel_put_clip

```c
void sp_l2_640_pixel_put_clip(int16_t x, int16_t y, uint8_t colour);
```

As [`sp_l2_640_pixel_put`](#sp_l2_640_pixel_put), for any position. The function checks `x` and `y`, and writes nothing for a pixel off the screen. The function reads the byte back, so it maps Layer 2 for reads and writes, and the rules for the caller above apply. It has the `sp_draw_plot_t` type, so it is the plot function to pass to the draw functions for a shape that can leave the screen.

**Arguments**
- `x`: any value. 0-639 is on the screen.
- `y`: any value. 0-255 is on the screen.
- `colour`: pixel value, 0-15. Higher bits are ignored.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_640_pixel_get

```c
int16_t sp_l2_640_pixel_get(uint16_t x, uint8_t y);
```

Reads one pixel in 640x256 mode. It maps Layer 2 for reads, so the rules for the caller above apply.

**Arguments**
- `x`: 0-639.
- `y`: 0-255.

The function checks no argument. With `x` over 639 it reads memory outside Layer 2.

**Returns** the pixel value, 0-15.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none.

**Since** `0.1.0`

## sp_l2_640_rect_fill

```c
void sp_l2_640_rect_fill(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour);
```

Fills a rectangle in 640x256 mode, one column of bytes at a time. The function checks no argument and does not clip: the caller keeps the whole rectangle on the screen. Where an edge of the rectangle falls inside a byte, the other pixel of that byte is kept. The function reads those edge bytes back, so it maps Layer 2 for reads and writes, and the rules for the caller above apply.

**Arguments**
- `x`: left edge, 0-639.
- `y`: top edge, 0-255.
- `w`: width in pixels, 1 to 640 - `x`.
- `h`: height in pixels, 1-255, or 0 for 256. `y + h` must be at most 256.
- `colour`: pixel value, 0-15. Higher bits are ignored.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2. A width of 0 is also not handled.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `memset` while Layer 2 is mapped, so `memset` must not be linked in the mapped memory.

**Since** `0.1.0`

## sp_l2_640_blit16_masked

```c
void sp_l2_640_blit16_masked(uint16_t x, uint8_t y, const uint8_t *src, uint8_t transparent);
```

Draws a 16x16 block in 640x256 mode. Source pixels equal to `transparent` are not drawn. The block is not checked or clipped: the caller keeps all of it on the screen. Each screen byte holds two pixels and is read back, so the function maps Layer 2 for reads and writes, and the rules for the caller above apply.

**Arguments**
- `x`: left edge, 0-624.
- `y`: top edge, 0-240.
- `src`: 128 bytes, two pixels per byte, row by row. Byte `r*8 + c/2` holds the pixel in row `r`, column `c`: bits 7:4 for even `c` and bits 3:0 for odd `c`, the same nibble order as the screen.
- `transparent`: the source value that is not drawn, 0-15. Higher bits are ignored.

The caller keeps every argument in the range given here. The function does not check or clip its arguments, and values outside these ranges are not handled: they can write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

Its loop over one screen column is an assembly helper. `sp_l2_640_blit16_masked.c` also holds that helper in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_l2_zx7_load

```c
uint8_t sp_l2_zx7_load(uint8_t part, const void *src);
```

Decompresses one zx7 stream into one 16K part of the active Layer 2, starting at the part's first byte. It uses z88dk's `dzx7_standard`. zx7 copies repeated data from its own output, so the whole 16K is mapped for reads and writes. With the port method the 16K is at 0x0000-0x3FFF. With the MMU method it is in slot `SP_L2_MMU_SLOT` and the slot after it, and the build stops with an error if `SP_L2_MMU_SLOT` is 5 in a dot command, or 7 in a NEX. The rules for the caller above apply to this 16K. A program that knows its mode can call `sp_l2_256_zx7_load`, `sp_l2_320_zx7_load` or `sp_l2_640_zx7_load` instead, which do not read NextReg 0x70.

**Arguments**
- `part`: 0-2 in 256x192 mode, 0-4 in 320x256 and 640x256 modes. The mode is read from NextReg 0x70.
- `src`: the compressed stream. It must not be in the mapped 16K. It must decompress to at most 16384 bytes. The function cannot check this, and any extra bytes are written to the memory after the mapped 16K.

**Returns** `SP_L2_OK`, or `SP_L2_EINVAL` if `part` is out of range. In that case nothing is written.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT`, the slot after it, and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped 16K.

**Since** `0.1.0`

## sp_l2_zx7_load_page

```c
uint8_t sp_l2_zx7_load_page(uint8_t page, const void *src);
```

Decompresses one zx7 stream into one 8K page of the active Layer 2, starting at the page's first byte. It uses z88dk's `dzx7_standard`. zx7 copies repeated data from its own output, so the page is mapped for reads and writes. With the port method the page's 16K part is at 0x0000-0x3FFF, and an odd page is at 0x2000-0x3FFF. With the MMU method the page is in slot `SP_L2_MMU_SLOT`. The rules for the caller above apply to the mapped memory. A program that knows its mode can call `sp_l2_256_zx7_load_page`, `sp_l2_320_zx7_load_page` or `sp_l2_640_zx7_load_page` instead, which do not read NextReg 0x70.

**Arguments**
- `page`: the 8K page inside Layer 2: 0-5 in 256x192 mode, 0-9 in 320x256 and 640x256 modes. The mode is read from NextReg 0x70. Page `p` is the first half of 16K part `p / 2` when `p` is even, and the second half when `p` is odd.
- `src`: the compressed stream. It must not be in the mapped memory. It must decompress to at most 8192 bytes. The function cannot check this, and any extra bytes are written to the memory after the page.

**Returns** `SP_L2_OK`, or `SP_L2_EINVAL` if `page` is out of range. In that case nothing is written.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped memory.

**Since** `0.1.0`

## sp_l2_256_zx7_load

```c
void sp_l2_256_zx7_load(uint8_t part, const void *src);
```

Decompresses one zx7 stream into one 16K part of the active Layer 2 in 256x192 mode, starting at the part's first byte. It does the same as `sp_l2_zx7_load` in that mode, but does not read NextReg 0x70. It uses z88dk's `dzx7_standard`, and maps the whole 16K for reads and writes: with the port method at 0x0000-0x3FFF, with the MMU method in slot `SP_L2_MMU_SLOT` and the slot after it. With the MMU method the build stops with an error if `SP_L2_MMU_SLOT` is 5 in a dot command, or 7 in a NEX. The rules for the caller above apply to this 16K.

**Arguments**
- `part`: 0-2.
- `src`: the compressed stream. It must not be in the mapped 16K. It must decompress to at most 16384 bytes. The function cannot check this, and any extra bytes are written to the memory after the mapped 16K.

`part` is not checked: values outside 0-2 are not handled, and write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT`, the slot after it, and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped 16K.

**Since** `0.1.0`

## sp_l2_256_zx7_load_page

```c
void sp_l2_256_zx7_load_page(uint8_t page, const void *src);
```

Decompresses one zx7 stream into one 8K page of the active Layer 2 in 256x192 mode, starting at the page's first byte. It does the same as `sp_l2_zx7_load_page` in that mode, but does not read NextReg 0x70. It uses z88dk's `dzx7_standard`, and maps the page for reads and writes. With the port method the page's 16K part is at 0x0000-0x3FFF, and an odd page is at 0x2000-0x3FFF. With the MMU method the page is in slot `SP_L2_MMU_SLOT`. The rules for the caller above apply to the mapped memory.

**Arguments**
- `page`: the 8K page inside Layer 2, 0-5. Page `p` is the first half of 16K part `p / 2` when `p` is even, and the second half when `p` is odd.
- `src`: the compressed stream. It must not be in the mapped memory. It must decompress to at most 8192 bytes. The function cannot check this, and any extra bytes are written to the memory after the page.

`page` is not checked: values outside 0-5 are not handled, and write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped memory.

**Since** `0.1.0`

## sp_l2_320_zx7_load

```c
void sp_l2_320_zx7_load(uint8_t part, const void *src);
```

Decompresses one zx7 stream into one 16K part of the active Layer 2 in 320x256 mode, starting at the part's first byte. It does the same as `sp_l2_zx7_load` in that mode, but does not read NextReg 0x70. It uses z88dk's `dzx7_standard`, and maps the whole 16K for reads and writes: with the port method at 0x0000-0x3FFF, with the MMU method in slot `SP_L2_MMU_SLOT` and the slot after it. With the MMU method the build stops with an error if `SP_L2_MMU_SLOT` is 5 in a dot command, or 7 in a NEX. The rules for the caller above apply to this 16K.

**Arguments**
- `part`: 0-4.
- `src`: the compressed stream. It must not be in the mapped 16K. It must decompress to at most 16384 bytes. The function cannot check this, and any extra bytes are written to the memory after the mapped 16K.

`part` is not checked: values outside 0-4 are not handled, and write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT`, the slot after it, and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped 16K.

**Since** `0.1.0`

## sp_l2_320_zx7_load_page

```c
void sp_l2_320_zx7_load_page(uint8_t page, const void *src);
```

Decompresses one zx7 stream into one 8K page of the active Layer 2 in 320x256 mode, starting at the page's first byte. It does the same as `sp_l2_zx7_load_page` in that mode, but does not read NextReg 0x70. It uses z88dk's `dzx7_standard`, and maps the page for reads and writes. With the port method the page's 16K part is at 0x0000-0x3FFF, and an odd page is at 0x2000-0x3FFF. With the MMU method the page is in slot `SP_L2_MMU_SLOT`. The rules for the caller above apply to the mapped memory.

**Arguments**
- `page`: the 8K page inside Layer 2, 0-9. Page `p` is the first half of 16K part `p / 2` when `p` is even, and the second half when `p` is odd.
- `src`: the compressed stream. It must not be in the mapped memory. It must decompress to at most 8192 bytes. The function cannot check this, and any extra bytes are written to the memory after the page.

`page` is not checked: values outside 0-9 are not handled, and write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped memory.

**Since** `0.1.0`

## sp_l2_640_zx7_load

```c
void sp_l2_640_zx7_load(uint8_t part, const void *src);
```

Decompresses one zx7 stream into one 16K part of the active Layer 2 in 640x256 mode, starting at the part's first byte. It does the same as `sp_l2_zx7_load` in that mode, but does not read NextReg 0x70. It uses z88dk's `dzx7_standard`, and maps the whole 16K for reads and writes: with the port method at 0x0000-0x3FFF, with the MMU method in slot `SP_L2_MMU_SLOT` and the slot after it. With the MMU method the build stops with an error if `SP_L2_MMU_SLOT` is 5 in a dot command, or 7 in a NEX. The rules for the caller above apply to this 16K.

**Arguments**
- `part`: 0-4.
- `src`: the compressed stream. It must not be in the mapped 16K. It must decompress to at most 16384 bytes. The function cannot check this, and any extra bytes are written to the memory after the mapped 16K.

`part` is not checked: values outside 0-4 are not handled, and write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT`, the slot after it, and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped 16K.

**Since** `0.1.0`

## sp_l2_640_zx7_load_page

```c
void sp_l2_640_zx7_load_page(uint8_t page, const void *src);
```

Decompresses one zx7 stream into one 8K page of the active Layer 2 in 640x256 mode, starting at the page's first byte. It does the same as `sp_l2_zx7_load_page` in that mode, but does not read NextReg 0x70. It uses z88dk's `dzx7_standard`, and maps the page for reads and writes. With the port method the page's 16K part is at 0x0000-0x3FFF, and an odd page is at 0x2000-0x3FFF. With the MMU method the page is in slot `SP_L2_MMU_SLOT`. The rules for the caller above apply to the mapped memory.

**Arguments**
- `page`: the 8K page inside Layer 2, 0-9. Page `p` is the first half of 16K part `p / 2` when `p` is even, and the second half when `p` is odd.
- `src`: the compressed stream. It must not be in the mapped memory. It must decompress to at most 8192 bytes. The function cannot check this, and any extra bytes are written to the memory after the page.

`page` is not checked: values outside 0-9 are not handled, and write to memory outside Layer 2.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** none from this library. It uses z88dk's `dzx7_standard`, which must not be linked in the mapped memory.

**Since** `0.1.0`

## Double buffering

The display shows the Layer 2 that starts at the bank in NextReg 0x12. NextReg 0x13 holds a second bank, the shadow Layer 2. A program draws the next picture in the shadow Layer 2 while the display shows the other, then swaps the two at the frame interrupt.

The functions in this section are the only ones that use the shadow Layer 2. Every other function in this folder draws on the shown Layer 2. Port 0x123B bit 3 maps the shadow Layer 2 for a program's own drawing code: `sp_l2_draw_shadow` sets it and `sp_l2_draw_active` clears it. With the port method, the other functions in this folder clear the bit while they run and put the port back as it was. The MMU method does not use the port.

Each Layer 2 needs its own banks. In 256x192 mode a full Layer 2 is three 16K banks. A program that shows only rows 0-127 needs two banks for each, and sets the clip window to those rows with `sp_l2_256_clip_set`.

Banks 8 to 11 in the example below are also memory that NextZXOS uses ([Memory that NextZXOS uses](mem.md#memory-that-nextzxos-uses)).

```c
sp_l2_bank_set(8);              /* shown: banks 8-9 */
sp_l2_shadow_bank_set(10);      /* shadow: banks 10-11 */
for (;;) {
    sp_l2_256_shadow_rows_clear(0, 128, 0xE3);
    sp_l2_draw_shadow();
    draw_scene();               /* the program's own drawing through port 0x123B */
    sp_l2_draw_active();
    sp_frame_wait(1);
    sp_l2_flip();
}
```

## sp_l2_shadow_bank_set

```c
uint8_t sp_l2_shadow_bank_set(uint8_t bank);
```

Sets the 16K RAM bank where the shadow Layer 2 starts, by writing NextReg 0x13.

**Arguments**
- `bank`: 16K bank number, 0-127.

**Returns** `SP_L2_OK`, or `SP_L2_EINVAL` if `bank` is greater than 127. In that case nothing is written.

**Changes** NextReg 0x13.

**Calls** none.

**Since** `0.1.0`

## sp_l2_flip

```c
void sp_l2_flip(void);
```

Swaps NextRegs 0x12 and 0x13. The shadow Layer 2 is shown, and the Layer 2 that was shown becomes the shadow. The picture changes at the write to NextReg 0x12. Call it straight after `sp_frame_wait` for a swap with no tearing. It reads the two NextRegs through port 0x243B, so it changes the NextReg selected there.

**Returns** nothing.

**Changes** NextRegs 0x12 and 0x13.

**Calls** none.

**Since** `0.1.0`

## sp_l2_draw_shadow

```c
void sp_l2_draw_shadow(void);
```

Sets port 0x123B bit 3, so the port's write mapping maps the shadow Layer 2 for the program's own drawing code. The port's other settings are kept.

**Returns** nothing.

**Changes** port 0x123B bit 3.

**Calls** none.

**Since** `0.1.0`

## sp_l2_draw_active

```c
void sp_l2_draw_active(void);
```

Clears port 0x123B bit 3, so the port's write mapping maps the shown Layer 2 again. The port's other settings are kept.

**Returns** nothing.

**Changes** port 0x123B bit 3.

**Calls** none.

**Since** `0.1.0`

## sp_l2_256_shadow_rows_clear

```c
void sp_l2_256_shadow_rows_clear(uint8_t y, uint8_t h, uint8_t colour);
```

Fills rows `y` to `y + h - 1` of the shadow Layer 2 in 256x192 mode with one byte, using the DMA. The port method sends one DMA fill for each 16K part the rows touch. The MMU method sends one for each 8K page.

**Arguments**
- `y`: first row, 0-191.
- `h`: number of rows. `y + h` must not be more than 192. 0 writes nothing.
- `colour`: the byte written, 0-255.

**Returns** nothing.

**Changes** nothing. With the port method, port 0x123B and the interrupt state are restored, and the 16K bank offset is left at 0. With the MMU method, MMU slot `SP_L2_MMU_SLOT` and the interrupt state are restored.

**Calls** `sp_dma_fill`.

**Since** `0.1.0`

## Scroll and the ring

The ring shows a window on a world that is larger than Layer 2, in 256x192 and in 320x256 mode. The world is made of cells of 8x8 pixels. World pixel X, Y is always at X modulo the width and Y modulo the height of Layer 2, so a cell keeps its place while the window moves, and a move draws only the cells that come in.

```c
typedef void (*sp_l2_ring_cell_t)(uint16_t column, uint16_t row, uint16_t x, uint8_t y);

typedef struct {
    uint16_t width;
    uint8_t height;
    sp_l2_ring_cell_t cell;
    uint16_t x, y;
    uint16_t scroll_x;
    uint8_t scroll_y;
} sp_l2_ring_t;
```

- `width`, `height`: the size of the window in pixels, at most 248x184 in 256x192 mode and 312x248 in 320x256 mode.
- `cell`: the program's function that draws cell `column`, `row` of the world with its top left pixel at Layer 2 `x`, `y`. `x` and `y` are multiples of 8, and the whole cell is inside Layer 2. Layer 2 is not mapped when the ring calls it.
- `x`, `y`: the world pixel at the top left of the window.
- `scroll_x`, `scroll_y`: the place of that pixel in Layer 2, for `sp_l2_256_scroll_set` or `sp_l2_320_scroll_set`.

```c
static sp_l2_ring_t ring;

static void cell(uint16_t column, uint16_t row, uint16_t x, uint8_t y)
{
    draw_tile(map_tile(column, row), x, y);     /* the program's own */
}

ring.width = 240;
ring.height = 176;
ring.cell = cell;
sp_l2_256_ring_start(&ring, x, y);

/* every frame */
sp_l2_256_ring_move(&ring, x, y);

/* in the frame interrupt */
sp_l2_256_scroll_set((uint8_t)ring.scroll_x, ring.scroll_y);
```

The ring functions do not write the scroll registers. They change `scroll_x` and `scroll_y` together, after all the cells are drawn and with interrupts off, so an interrupt shows either the old place or the new one. That is so with `SP_L2_IRQ_ON` too.

The scroll values put the window at the top left of the screen. For a window with its top left at screen `left`, `top`, subtract them, and add the width or the height of Layer 2 when the result is below 0. Set the clip window to the window of the ring, or the cells that wait outside it show.

A cell that comes in goes over one that went out, and the screen can still show the old place at that time. In a move of `n` pixels in X, the cells of the old window stay whole when `width` is at most 249 - `n` in 256x192 mode, and 313 - `n` in 320x256 mode. In Y, `height` is at most 185 - `n` and 249 - `n`. With a larger window or a longer move, draw while the display is outside the window, or the edge shows wrong cells for a part of a frame.

## sp_l2_256_scroll_set

```c
void sp_l2_256_scroll_set(uint8_t x, uint8_t y);
```

Sets the scroll of Layer 2 in 256x192 mode: the pixel of Layer 2 at `x`, `y` is shown at the top left of the screen. The picture wraps at its right and bottom edges. The clip window does not move with it. The function does not write NextReg 0x71, which has no effect in this mode.

**Arguments**
- `x`: 0-255.
- `y`: 0-191. It is not checked.

**Returns** nothing.

**Changes** NextRegs 0x16 and 0x17 (the Layer 2 scroll).

**Calls** none.

**Since** `0.5.0`

## sp_l2_320_scroll_set

```c
void sp_l2_320_scroll_set(uint16_t x, uint8_t y);
```

Sets the scroll of Layer 2 in 320x256 mode: the pixel of Layer 2 at `x`, `y` is shown at the top left of the screen. The picture wraps at its right and bottom edges. The clip window does not move with it. X is in two registers, which are written one after the other, so call the function while the display is outside the picture.

**Arguments**
- `x`: 0-319. It is not checked.
- `y`: 0-255.

**Returns** nothing.

**Changes** NextRegs 0x16, 0x71 and 0x17 (the Layer 2 scroll).

**Calls** none.

**Since** `0.5.0`

## sp_l2_256_ring_start

```c
void sp_l2_256_ring_start(sp_l2_ring_t *r, uint16_t x, uint16_t y);
```

Puts the window at world pixel `x`, `y` and draws every cell that it touches, in 256x192 mode. Call it once before `sp_l2_256_ring_move`, and again when the world's cells, `width`, `height` or `cell` change.

**Arguments**
- `r`: the ring. The program sets `width` (1-248), `height` (1-184) and `cell` first.
- `x`, `y`: the world pixel at the top left of the window. `x + width` and `y + height` must not be more than 65536.

The function does not check its arguments.

**Returns** nothing.

**Changes** `r->x`, `r->y`, `r->scroll_x` and `r->scroll_y`, and what `r->cell` changes. No scroll register. The interrupt state is restored.

**Calls** `sp_l2_256_ring_move`. It also calls `r->cell`.

**Since** `0.5.0`

## sp_l2_256_ring_move

```c
void sp_l2_256_ring_move(sp_l2_ring_t *r, uint16_t x, uint16_t y);
```

Moves the window to world pixel `x`, `y` in 256x192 mode, and calls `r->cell` once for each cell that the window touches now and did not touch before. The distance can be any, also more than the window. A move inside the same cells draws nothing.

**Arguments**
- `r`: the ring, as `sp_l2_256_ring_start` or the last move left it.
- `x`, `y`: the world pixel at the top left of the window. `x + width` and `y + height` must not be more than 65536.

The function does not check its arguments.

**Returns** nothing.

**Changes** `r->x`, `r->y`, `r->scroll_x` and `r->scroll_y`, and what `r->cell` changes. No scroll register. The interrupt state is restored.

**Calls** none of the library. It calls `r->cell`.

**Since** `0.5.0`

## sp_l2_320_ring_start

```c
void sp_l2_320_ring_start(sp_l2_ring_t *r, uint16_t x, uint16_t y);
```

Puts the window at world pixel `x`, `y` and draws every cell that it touches, in 320x256 mode. Call it once before `sp_l2_320_ring_move`, and again when the world's cells, `width`, `height` or `cell` change.

**Arguments**
- `r`: the ring. The program sets `width` (1-312), `height` (1-248) and `cell` first.
- `x`, `y`: the world pixel at the top left of the window. `x + width` and `y + height` must not be more than 65536.

The function does not check its arguments.

**Returns** nothing.

**Changes** `r->x`, `r->y`, `r->scroll_x` and `r->scroll_y`, and what `r->cell` changes. No scroll register. The interrupt state is restored.

**Calls** `sp_l2_320_ring_move`. It also calls `r->cell`.

**Since** `0.5.0`

## sp_l2_320_ring_move

```c
void sp_l2_320_ring_move(sp_l2_ring_t *r, uint16_t x, uint16_t y);
```

Moves the window to world pixel `x`, `y` in 320x256 mode, and calls `r->cell` once for each cell that the window touches now and did not touch before. The distance can be any, also more than the window. A move inside the same cells draws nothing.

**Arguments**
- `r`: the ring, as `sp_l2_320_ring_start` or the last move left it.
- `x`, `y`: the world pixel at the top left of the window. `x + width` and `y + height` must not be more than 65536.

The function does not check its arguments.

**Returns** nothing.

**Changes** `r->x`, `r->y`, `r->scroll_x` and `r->scroll_y`, and what `r->cell` changes. No scroll register. The interrupt state is restored.

**Calls** none of the library. It calls `r->cell`.

**Since** `0.5.0`
