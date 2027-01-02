# palette

Functions that read and write the Next palettes, and convert between 3-bit RGB levels and the 9-bit colour form.

Include the header with `-I` pointing at this repo's `src/` folder:

```c
#include "palette/palette.h"
```

To change tiles, sprite patterns or palettes between scenes without tearing, see [Changing a scene](getting-started.md#changing-a-scene).

## Hardware

- NextReg 0x40: palette index.
- NextReg 0x41: 8-bit colour value.
- NextReg 0x43: palette control.
- NextReg 0x44: 9-bit colour value, written as two bytes.

## The palette argument

Every function that touches a palette takes the palette as a NextReg 0x43 select value. Use one of z88dk's `RPC_SELECT_*` names from `<arch/zxn.h>`, for example `RPC_SELECT_LAYER_2_PALETTE_0` or `RPC_SELECT_SPRITES_PALETTE_1`. Only bits 6:4 of the value are used.

The function reads NextReg 0x43. It sets bits 6:4 to the chosen palette and bit 7 to 0 (index auto-increment on), and keeps bits 3:0 (which palettes are shown, and ULANext mode). Before it returns, it writes NextReg 0x43 back to the value it read.

## Entries and counts

`first` and `index` are palette indexes, 0-255. `count` is a `uint8_t`: 1-255, or 0 for 256, so a whole palette can be passed in one call. `first + count` must be at most 256, so a `count` of 0 needs `first` 0.

## The 9-bit form

A 9-bit colour is the two bytes that NextReg 0x44 takes, in the order it takes them:

- 1st byte: `RRRGGGBB`, the top eight bits of the colour.
- 2nd byte: bit 0 is the lowest blue bit. For a Layer 2 palette, bit 7 set to 1 makes the entry a Layer 2 priority colour. The other bits are 0.

In a byte buffer, entry `n` is bytes `2n` and `2n+1`. As a `uint16_t`, the 1st byte is the low byte and the 2nd byte is the high byte, so a `uint16_t` array in Z80 memory has the same layout as the byte buffer.

## Colours at program start and transparency

- A NEX started from NextZXOS finds the first Layer 2 palette and the first sprite palette holding entry n = colour n read as `RRRGGGBB`, so a pixel byte is its own colour until the program loads a palette. Nothing in this library depends on that, and no function here sets the tilemap palette; see `docs/tilemap.md`.
- Layer 2, ULA and LoRes pixels whose colour equals the global transparent colour, NextReg 0x14, are not drawn. The colour after reset is 0xE3, so with the palette above a Layer 2 pixel byte of 0xE3 is transparent. Only the top eight bits of the 9-bit colour are compared.
- Sprites use their own transparency index, NextReg 0x4B (`sp_spr_transparency_set`, see `docs/sprite.md`).

## Checks and the caller

Each function that takes `first` and `count` checks the range once, before it writes or reads any entry, and returns `SP_PAL_EINVAL` when `first + count` is greater than 256. `palette` is not checked: only bits 6:4 are used, and the other bits are dropped. The colour values are not checked: each byte goes to NextReg 0x41 or 0x44 as it is (`sp_pal_9bit_fade` changes only the levels), so the caller keeps the unused bits of the 2nd byte at 0. The `src` and `dst` buffers are not checked. `sp_rgb333_to_9bit` uses only the low 3 bits of each level.

## Rules for the caller

- The palette functions leave NextReg 0x40 (the palette index) changed. NextReg 0x43 is restored.
- No function changes an MMU slot or calls another library function.

Return values: `SP_PAL_OK` (0) and `SP_PAL_EINVAL` (1, an argument is out of range).

## sp_pal_8bit_load

```c
uint8_t sp_pal_8bit_load(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count);
```

Writes `count` 8-bit colours from `src` to the palette, starting at index `first`, through NextReg 0x41. The hardware sets the lowest blue bit to the OR of the two blue bits, and clears the priority bit.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `first`: first index, 0-255.
- `src`: `count` bytes, one `RRRGGGBB` colour each.
- `count`: number of entries, 1-255, or 0 for 256.

**Returns** `SP_PAL_OK`, or `SP_PAL_EINVAL` if `first + count` is greater than 256. In that case nothing is written.

**Changes** NextReg 0x40 and the palette entries written.

**Calls** none.

**Since** `0.1.0`

## sp_pal_9bit_load

```c
uint8_t sp_pal_9bit_load(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count);
```

Writes `count` 9-bit colours from `src` to the palette, starting at index `first`, through NextReg 0x44.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `first`: first index, 0-255.
- `src`: `2 * count` bytes in the 9-bit form.
- `count`: number of entries, 1-255, or 0 for 256.

**Returns** `SP_PAL_OK`, or `SP_PAL_EINVAL` if `first + count` is greater than 256. In that case nothing is written.

**Changes** NextReg 0x40 and the palette entries written.

**Calls** none.

**Since** `0.1.0`

## sp_pal_9bit_fade

```c
uint8_t sp_pal_9bit_fade(uint8_t palette, uint8_t first, const uint8_t *src, uint8_t count, uint8_t level);
```

Writes `count` 9-bit colours from `src` to the palette, starting at index `first`, with each of R, G and B multiplied by `level` / 8. The result is rounded to the nearest level, and a half goes up. Level 0 is black, and level 8 writes the colours as they are. Bits 7:1 of the 2nd byte stay, so a Layer 2 priority colour keeps its priority. `src` does not change: a fade calls the function with the same `src` and another `level` for each step.

An entry with a 1st byte equal to the global transparent colour, NextReg 0x14, is written as it is, so transparent pixels stay transparent. In a sprite palette it fades as the others do, because sprites have a transparent index and no transparent colour. The tilemap has a transparent index too, and uses the transparent colour only in text mode: in its other modes, give no visible pixel that colour, or it does not fade.

Another colour can become the transparent colour, and its pixels are then not drawn. This happens when the top eight bits of the faded colour equal NextReg 0x14:

- A component of 7 comes only from a 7 at level 8. So with R or G of the transparent colour at 7, such as the 0xE3 after reset, no colour turns transparent at levels 0 to 7.
- With a transparent colour of 0x00, every colour that fades to black turns transparent, and at level 0 that is all of them.
- With any other transparent colour, a brighter colour of about the same hue can pass through it. Use a transparent colour with R or G at 7.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `first`: first index, 0-255.
- `src`: `2 * count` bytes in the 9-bit form.
- `count`: number of entries, 1-255, or 0 for 256.
- `level`: 0-8. It is not checked: a higher level writes wrong colours.

**Returns** `SP_PAL_OK`, or `SP_PAL_EINVAL` if `first + count` is greater than 256. In that case nothing is written.

**Changes** NextReg 0x40 and the palette entries written.

Start it when the display has passed the picture, for example after `sp_frame_wait` ([irq.md](irq.md)), or a part of the picture shows the new colours before the rest.

The loop over the entries is assembly. `sp_pal_9bit_fade.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_pal_8bit_fill

```c
uint8_t sp_pal_8bit_fill(uint8_t palette, uint8_t first, uint8_t value, uint8_t count);
```

Writes one 8-bit colour to `count` entries, starting at index `first`.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `first`: first index, 0-255.
- `value`: the colour, `RRRGGGBB`.
- `count`: number of entries, 1-255, or 0 for 256.

**Returns** `SP_PAL_OK`, or `SP_PAL_EINVAL` if `first + count` is greater than 256. In that case nothing is written.

**Changes** NextReg 0x40 and the palette entries written.

**Calls** none.

**Since** `0.1.0`

## sp_pal_8bit_ramp

```c
uint8_t sp_pal_8bit_ramp(uint8_t palette, uint8_t first, uint8_t count);
```

Writes each entry's own index as its 8-bit colour, for `count` entries starting at index `first`: entry `n` gets the colour `n`. With `first` 0 and `count` 0 (256) this gives the standard palette, where each pixel value is its own colour.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `first`: first index, 0-255.
- `count`: number of entries, 1-255, or 0 for 256.

**Returns** `SP_PAL_OK`, or `SP_PAL_EINVAL` if `first + count` is greater than 256. In that case nothing is written.

**Changes** NextReg 0x40 and the palette entries written.

**Calls** none.

**Since** `0.1.0`

## sp_pal_9bit_save

```c
uint8_t sp_pal_9bit_save(uint8_t palette, uint8_t first, uint8_t *dst, uint8_t count);
```

Reads `count` entries, starting at index `first`, into `dst` in the 9-bit form. The 1st byte of each entry is read from NextReg 0x41 and the 2nd byte from NextReg 0x44. Reads do not move the index, so the function sets NextReg 0x40 for every entry.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `first`: first index, 0-255.
- `dst`: room for `2 * count` bytes, 512 for a `count` of 0.
- `count`: number of entries, 1-255, or 0 for 256.

**Returns** `SP_PAL_OK`, or `SP_PAL_EINVAL` if `first + count` is greater than 256. In that case nothing is read.

**Changes** NextReg 0x40.

**Calls** none.

**Since** `0.1.0`

## sp_pal_9bit_set

```c
void sp_pal_9bit_set(uint8_t palette, uint8_t index, uint16_t colour);
```

Writes one 9-bit colour to entry `index`.

**Arguments**
- `palette`: an `RPC_SELECT_*` value.
- `index`: palette index, 0-255.
- `colour`: the colour in the 9-bit form. The low byte is the 1st byte and the high byte is the 2nd byte. Both bytes are written as they are, without a check.

**Returns** nothing.

**Changes** NextReg 0x40 and the palette entry.

**Calls** none.

**Since** `0.1.0`

## sp_rgb333_to_9bit

```c
uint16_t sp_rgb333_to_9bit(uint8_t r, uint8_t g, uint8_t b);
```

Builds the 9-bit form from three 3-bit levels. The low byte is `(r << 5) | (g << 2) | (b >> 1)` and the high byte is `b & 1`.

**Arguments**
- `r`, `g`, `b`: levels 0-7. Higher bits are ignored.

**Returns** the colour in the 9-bit form, with the priority bit 0.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_rgb333_from_9bit

```c
void sp_rgb333_from_9bit(uint16_t colour, uint8_t *r, uint8_t *g, uint8_t *b);
```

Splits a colour in the 9-bit form into three 3-bit levels. The priority bit is ignored.

**Arguments**
- `colour`: the colour in the 9-bit form, as returned by `sp_rgb333_to_9bit` or as two bytes read by `sp_pal_9bit_save`.
- `r`, `g`, `b`: where the levels are stored, 0-7 each.

**Returns** nothing.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`
