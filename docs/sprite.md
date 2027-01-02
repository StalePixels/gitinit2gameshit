# sprite

Hardware sprites: layer setup, the transparent colour, the clip window, pattern upload, the sprite attributes that place, hide and move sprites, a list that sends every sprite of a picture at once, and a cache for programs with more tiles than pattern RAM holds.

```c
#include "sprite/sprite.h"
```

To change tiles, sprite patterns or palettes between scenes without tearing, see [Changing a scene](getting-started.md#changing-a-scene).

Compile with `-I` pointing at this repo's `src/` folder.

Hardware: NextReg 0x15 (sprite and layers system), 0x19 (sprite clip window), 0x1C (clip window control), 0x4B (sprite transparency index), 0x34 and 0x38 (sprite number and attribute byte 3), port 0x303B (sprite and pattern select), port 0x57 (sprite attributes) and port 0x5B (pattern data).

Pattern RAM is 16K. It holds 64 patterns of 256 bytes with 8-bit pixels, or 128 patterns of 128 bytes with 4-bit pixels. Each pattern is 16x16 pixels.

MMU slots: no function here changes an MMU slot. The pattern data must be readable by the CPU (mapped) when an upload function runs.

## Checks and the caller

The functions that write sprite attributes or pattern RAM check their numbers on every call. `sp_spr_attr4_set`, `sp_spr_attr5_set`, `sp_spr_relative_set`, `sp_spr_tween` and the two upload functions return -1 and write nothing when a slot, position, pattern or pattern range is out of range. `sp_spr_hide` does nothing for a slot over 127. `sp_spr_list_add` returns -1 and leaves the list as it was. `sp_spr_cache_get` returns `SP_SPR_NONE` for a tile out of range.

`flags` and `ext` are not checked. Each function drops the bits it does not use and writes the rest to the hardware as they are. `sp_spr_layers_set`, `sp_spr_transparency_set` and `sp_spr_clip_set` write their arguments to the NextRegs without a check. `sp_spr_hide_all` does not check its range; see its section. No function checks the size of a `src` buffer.

## Sprite attributes

There are 128 sprite slots. Each slot holds 4 or 5 attribute bytes. Port 0x303B selects a slot (it also sets the pattern upload address), and port 0x57 then takes the bytes in order. After the last byte the port moves to the next slot.

| Byte | Anchor sprite | Relative sprite |
|---|---|---|
| 0 | X bits 7:0 | signed X offset from the anchor |
| 1 | Y bits 7:0 | signed Y offset from the anchor |
| 2 | bits 7:4 palette offset, bit 3 X mirror, bit 2 Y mirror, bit 1 rotate, bit 0 X bit 8 | the same, except bit 0 = 1 adds the palette offset to the anchor's |
| 3 | bit 7 visible, bit 6 byte 4 follows, bits 5:0 pattern | the same; bit 6 must be 1 |
| 4 | bit 7 4-bit pattern, bit 6 pattern bit N6 (4-bit only), bit 5 unified group, bits 4:3 X scale, bits 2:1 Y scale, bit 0 Y bit 8 | bits 7:6 = 01, bit 5 N6, bits 4:1 scale, bit 0 adds the pattern number to the anchor's |

- Without byte 4 (byte 3 bit 6 = 0), Y is 0 to 255, the pattern is 8-bit and there is no scaling.
- Scale values are 00 = 1x, 01 = 2x, 10 = 4x, 11 = 8x.
- A 4-bit pattern n is the first (n even) or second (n odd) half of 256-byte pattern n / 2: byte 3 holds n / 2 and N6 holds n odd. The first pixel of each byte is in bits 7:4.
- A relative sprite belongs to the nearest non-relative sprite (the anchor) at a lower slot number, and is shown only while that anchor is visible.
- With a composite anchor (bit 5 = 0), a relative sprite keeps its own mirror, rotate and scale. With a unified anchor (bit 5 = 1), the anchor's mirror, rotate and scale apply to the relative sprite and to its offset. The pixel depth (4-bit or 8-bit) always comes from the anchor.

The functions below take a `flags` byte in the byte 2 layout, except that bit 0 is `SP_SPR_VISIBLE`; they place the visible bit and X bit 8 themselves. The `ext` byte holds the options for byte 4.

Macros and types:

- flags: `SP_SPR_VISIBLE` (0x01), `SP_SPR_ROTATE` (0x02), `SP_SPR_YMIRROR` (0x04), `SP_SPR_XMIRROR` (0x08), `SP_SPR_PALETTE(n)` (palette offset n, 0 to 15, in bits 7:4).
- ext: `SP_SPR_4BPP` (0x80, 4-bit pattern, numbered 0 to 127), `SP_SPR_REL_PALETTE` (0x40, relative only), `SP_SPR_UNIFIED` (0x20, anchor only), `SP_SPR_XSCALE_2X` (0x08), `SP_SPR_XSCALE_4X` (0x10), `SP_SPR_XSCALE_8X` (0x18), `SP_SPR_YSCALE_2X` (0x02), `SP_SPR_YSCALE_4X` (0x04), `SP_SPR_YSCALE_8X` (0x06), `SP_SPR_REL_PATTERN` (0x01, relative only).
- `SP_SPR_SLOTS` (128): the number of sprite slots.
- `typedef void (*sp_spr_tween_fn_t)(int16_t x, int16_t y, void *user);` is the callback type for `sp_spr_tween`.
- `SP_SPR_LIST_MAX` (128): the sprites that a list holds.
- `sp_spr_list_t`: a list of sprites. `count` is the number of sprites in it, and `bytes` has five attribute bytes for each.
- `SP_SPR_NONE` (0xFF): no pattern.
- `sp_spr_cache_t`: a cache of patterns. A program reads only `fresh`; the other fields belong to the functions.

## Sprite coordinates and the visible area

Sprite X and Y count pixels of the whole display, border included. Sprite (0, 0) is the top left corner of the 320x256 display area. The 256x192 area of the ULA and of 256x192 Layer 2 starts at sprite (32, 32), so a 256x192 Layer 2 pixel (x, y) is sprite position (x + 32, y + 32).

A 320x256 Layer 2 covers the whole display area, so its pixel (x, y) is sprite position (x, y), with no offset. A 640x256 Layer 2 covers the same area with two pixels to each sprite pixel: its pixel (x, y) is sprite position (x / 2, y). Sprite Y 0 to 255 covers every line of the display area, so the 4-byte form (`sp_spr_attr4_set`, Y 0 to 255) reaches the bottom line.

Where sprites can show depends on NextReg 0x15 and the clip window:

- Over-border off (NextReg 0x15 bit 1 = 0, the value after reset): sprites show only inside the clip window, and the window's coordinates count from sprite (32, 32). The reset window is X 0 to 255, Y 0 to 191, so sprites show at sprite positions 32 to 287 and 32 to 223 only.
- Over-border on (`RSLS_SPRITES_OVER_BORDER`, bit 1) with clipping in over-border mode off (bit 5 = 0): sprites show over the whole display area. No clip window applies.
- Over-border on with clipping in over-border mode on (`RSLS_ENABLE_SPRITES_CLIPING_OVER_BORDER`, bit 5, as z88dk spells it): the clip window applies, its X values are doubled, and its origin is sprite (0, 0). `sp_spr_clip_set(0, 159, 0, 255)` is the whole display area.

To use sprites over the whole of a 320x256 Layer 2:

1. `sp_l2_mode_set(SP_L2_MODE_320, 0)` and `sp_l2_320_clip_set(0, 319, 0, 255)`. The Layer 2 clip window after reset is Y 0 to 191, which hides Layer 2 lines 192 to 255; see `docs/layer2.md`.
2. `sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SLU)`, or with bit 5 and `sp_spr_clip_set(0, 159, 0, 255)` when a clip window is wanted.
3. Place each sprite at the Layer 2 pixel position of its top left corner: X 0 to 319, Y 0 to 255.

## Sprite palette entries and the transparent index

All sprites, 4-bit and 8-bit, take their colours from the same sprite palette: the first or the second, chosen by NextReg 0x43 bit 3. A sprite's palette offset o is `SP_SPR_PALETTE(o)`, 0 to 15, in attribute byte 2 bits 7:4.

- A 4-bit pixel p (0 to 15) shows entry `o * 16 + p`. The offset selects one 16-entry slice of the palette: offset 0 uses entries 0 to 15, offset 1 entries 16 to 31, and so on up to offset 15, entries 240 to 255.
- An 8-bit pixel p (0 to 255) shows entry `((p / 16 + o) % 16) * 16 + p % 16`. The offset is added to the pixel's top four bits and wraps at 16. With offset 0 the pixel value is the entry.

So 4-bit and 8-bit sprites share entries. An 8-bit pixel lands in slice `(p / 16 + o) % 16`, the same slice a 4-bit sprite with that offset uses. For example, a 16-colour palette loaded at entries 0 to 15 for 4-bit sprites with offset 0 also changes the colour of 8-bit pixels 0x00 to 0x0F in 8-bit sprites with offset 0. A program that mixes both keeps them apart: it gives 4-bit sprites an offset whose slice no 8-bit pixel value uses, or uses no 8-bit pixel values in the 4-bit slices.

The transparency index is NextReg 0x4B (`sp_spr_transparency_set`), one value for all sprites. The hardware compares it with the pixel value from the pattern, before the palette offset is applied:

- an 8-bit pixel is transparent when its value equals the whole index;
- a 4-bit pixel is transparent when its value equals the index's bottom four bits.

The index after reset is 0xE3, so 8-bit pixel value 0xE3 and 4-bit pixel value 3 are transparent, in any palette slice, until `sp_spr_transparency_set` changes it. One index serves both kinds, so a program that wants 4-bit pixel value 0 transparent and keeps 8-bit sprites sets an index with bottom four bits 0, for example 0xE0 or 0x00, and then never uses that 8-bit pixel value as a colour.

When the sprite palette holds entry n = colour n in RRRGGGBB form (see `docs/palette.md`), entries 1 to 15 are dark blues and greens close to black, so a 4-bit sprite with palette offset 0 is nearly black. Load the slice the 4-bit sprites use, for example with `sp_pal_8bit_load(RPC_SELECT_SPRITES_PALETTE_0, o * 16, ...)`.

4-bit and 8-bit patterns share pattern RAM. 8-bit pattern n is 4-bit patterns 2n and 2n + 1, so a program that uses 8-bit patterns 0 and 1 starts its 4-bit patterns at 4.

## Sending a list from an interrupt

The main loop builds a list while the interrupt handler sends the last one. Two lists let the loop start on the next picture before the interrupt has sent the one that waits:

```c
static sp_spr_list_t lists[2];
static uint8_t back;                    /* the list that the loop builds */
static volatile uint8_t front, ready;   /* the list that waits, and 1 while it waits */

void frame(void)                        /* the interrupt handler, in main memory */
{
    if (ready) {
        sp_spr_list_send(&lists[front]);
        ready = 0;
    }
}

void picture(void)                      /* the main loop, for each picture */
{
    sp_spr_list_clear(&lists[back]);
    /* sp_spr_list_add for each sprite */
    while (ready) {
    }
    front = back;
    ready = 1;
    back ^= 1;
}
```

`frame` is the handler given to `sp_irq_im2_on` ([irq.md](irq.md)). The handler and the lists must be in main memory, and so must `sp_spr_list_send`: `sp.py lib add sp_spr_list_send main`.

Port 0x303B selects the sprite slot and the pattern upload address together. If the interrupt sends a list in the middle of a pattern upload, the rest of the upload goes to the wrong pattern. If it does so between the select and the bytes of `sp_spr_attr5_set`, `sp_spr_relative_set` or another function that writes attributes, those bytes go to the wrong slot. Keep them apart in one of these ways:

- Upload only while `ready` is 0. The handler above then sends nothing.
- Turn interrupts off for each upload. The interrupt then waits until the upload ends, so upload one pattern at a time.

## Using the pattern cache

A program with more 16x16 tiles than pattern RAM holds gets the pattern for each tile from a cache, and uploads a tile only when it is new there. The cache never replaces a pattern that this picture or the one before uses, so the program can upload while the picture before is on the display.

That holds only when the picture before is on the display. Wait until the interrupt has sent its list, then call `sp_spr_cache_next`. No upload then meets a send either, and one list is enough:

```c
static sp_spr_list_t list;
static sp_spr_cache_t cache;
static uint8_t place[TILES];
static volatile uint8_t ready;          /* the handler sends the list and clears it, as above */

/* once: sp_spr_cache_init(&cache, place, TILES, 0, 128); */

void picture(void)
{
    uint8_t n, pattern;

    while (ready) {
    }
    sp_spr_cache_next(&cache);
    sp_spr_list_clear(&list);
    for (n = 0; n != things; ++n) {
        pattern = sp_spr_cache_get(&cache, thing[n].tile);
        if (pattern == SP_SPR_NONE)
            continue;                   /* no pattern is free: this sprite does not show */
        if (cache.fresh)
            sp_spr_4bpp_pattern_upload(pattern, 1, tile_data(thing[n].tile));
        sp_spr_list_add(&list, thing[n].x, thing[n].y, pattern, SP_SPR_VISIBLE, SP_SPR_4BPP);
    }
    ready = 1;
}
```

To have a pattern for every tile, the cache needs as many patterns as two pictures in a row use together.

For 8-bit patterns, give `sp_spr_cache_init` a range within 0 to 63 and upload with `sp_spr_8bpp_pattern_upload`. Two caches, one for each pixel depth, can share pattern RAM when their ranges do not overlap: 8-bit pattern n is 4-bit patterns 2n and 2n + 1.

## sp_spr_layers_set

```c
void sp_spr_layers_set(uint8_t value);
```

Writes `value` to NextReg 0x15, the sprite and layers system register.

**Arguments**

- `value`: bit 0 sprites visible, bit 1 sprites over the border, bits 4:2 layer priority, bit 5 clipping in over-border mode, bit 6 sprite 0 on top, bit 7 LoRes mode. Build it from z88dk's `RSLS_*` names in `<arch/zxn.h>`, for example `RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU`.

**Returns** nothing.

**Changes** NextReg 0x15.

**Calls** none.

**Since** `0.1.0`

## sp_spr_transparency_set

```c
void sp_spr_transparency_set(uint8_t index);
```

Sets the sprite colour index that is transparent.

**Arguments**

- `index`: 0 to 255. An 8-bit pixel equal to `index` is transparent; a 4-bit pixel equal to its bottom 4 bits is transparent. Both compare the pattern's pixel value, before the palette offset. See "Sprite palette entries and the transparent index" above.

**Returns** nothing.

**Changes** NextReg 0x4B.

**Calls** none.

**Since** `0.1.0`

## sp_spr_clip_set

```c
void sp_spr_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2);
```

Sets the sprite clip window. The window includes both edges. It first resets the sprite clip index (NextReg 0x1C bit 1), then writes X1, X2, Y1 and Y2 to NextReg 0x19. Without over-border mode the window counts from sprite position (32, 32). When clipping is on in over-border mode (NextReg 0x15 bit 5), the hardware doubles the X values and the window counts from sprite position (0, 0). See "Sprite coordinates and the visible area" above.

**Arguments**

- `x1`, `x2`: 0 to 255, left and right edge.
- `y1`, `y2`: 0 to 255, top and bottom edge. The registers are 8 bits, so the window cannot reach below Y 255 in its own coordinates; without over-border mode that is sprite Y 287, below the display area.

**Returns** nothing.

**Changes** NextReg 0x19 (the sprite clip window) and the sprite clip index.

**Calls** none.

**Since** `0.1.0`

## sp_spr_8bpp_pattern_upload

```c
int8_t sp_spr_8bpp_pattern_upload(uint8_t first, uint8_t count, const uint8_t *src);
```

Copies `count` 256-byte patterns from `src` into pattern RAM, starting at pattern `first`. Port 0x5B moves to the next byte after each write, so the patterns go out as one stream from the selected start.

**Arguments**

- `first`: first pattern, 0 to 63.
- `count`: number of patterns, 1 to 64, with `first + count` at most 64.
- `src`: `count * 256` bytes, readable when the function runs.

**Returns** 0, or -1 when the range is outside patterns 0 to 63. Nothing is written on -1.

**Changes** pattern RAM, and the current sprite number (port 0x303B selects both).

**Calls** none.

**Since** `0.1.0`

## sp_spr_4bpp_pattern_upload

```c
int8_t sp_spr_4bpp_pattern_upload(uint8_t first, uint8_t count, const uint8_t *src);
```

Copies `count` 128-byte patterns from `src` into pattern RAM, starting at 4-bit pattern `first`. 4-bit pattern n is the first half (n even) or second half (n odd) of 256-byte pattern n / 2. Port 0x303B takes n / 2 in bits 5:0 and the half in bit 7.

**Arguments**

- `first`: first 4-bit pattern, 0 to 127.
- `count`: number of patterns, 1 to 128, with `first + count` at most 128.
- `src`: `count * 128` bytes, readable when the function runs.

**Returns** 0, or -1 when the range is outside patterns 0 to 127. Nothing is written on -1.

**Changes** pattern RAM, and the current sprite number (port 0x303B selects both).

**Calls** none.

**Since** `0.1.0`

## sp_spr_attr4_set

```c
int8_t sp_spr_attr4_set(uint8_t slot, uint16_t x, uint8_t y, uint8_t pattern, uint8_t flags);
```

Writes a sprite in the 4-byte form: an anchor with an 8-bit pattern, no scaling, and Y from 0 to 255.

**Arguments**

- `slot`: 0 to 127.
- `x`: 0 to 511.
- `y`: 0 to 255.
- `pattern`: 0 to 63.
- `flags`: `SP_SPR_VISIBLE`, `SP_SPR_XMIRROR`, `SP_SPR_YMIRROR`, `SP_SPR_ROTATE`, `SP_SPR_PALETTE(0-15)`.

**Returns** 0, or -1 when an argument is out of range. Nothing is written on -1.

**Changes** the slot's attributes, and the slot and pattern upload address selected at port 0x303B.

**Calls** none.

**Since** `0.1.0`

## sp_spr_attr5_set

```c
int8_t sp_spr_attr5_set(uint8_t slot, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext);
```

Writes an anchor sprite in the 5-byte form, with 8-bit or 4-bit pattern, scaling, and Y up to 511.

**Arguments**

- `slot`: 0 to 127.
- `x`: 0 to 511.
- `y`: 0 to 511.
- `pattern`: 0 to 63, or 0 to 127 with `SP_SPR_4BPP`.
- `flags`: as for `sp_spr_attr4_set`.
- `ext`: `SP_SPR_4BPP`, `SP_SPR_UNIFIED`, `SP_SPR_XSCALE_*`, `SP_SPR_YSCALE_*`. `SP_SPR_REL_PALETTE` and `SP_SPR_REL_PATTERN` are ignored.

**Returns** 0, or -1 when an argument is out of range. Nothing is written on -1.

**Changes** the slot's attributes, and the slot and pattern upload address selected at port 0x303B.

**Calls** none.

**Since** `0.1.0`

## sp_spr_relative_set

```c
int8_t sp_spr_relative_set(uint8_t slot, int8_t dx, int8_t dy, uint8_t pattern, uint8_t flags, uint8_t ext);
```

Writes a relative sprite. It belongs to the nearest anchor at a lower slot, moves with it, and is shown only while the anchor is visible.

**Arguments**

- `slot`: 1 to 127.
- `dx`, `dy`: offset from the anchor, -128 to 127 pixels. With a unified anchor the offset is mirrored, rotated and scaled with the anchor.
- `pattern`: 0 to 63, or 0 to 127 with `SP_SPR_4BPP`. Give `SP_SPR_4BPP` when the anchor is 4-bit; the anchor decides the pixel depth. With `SP_SPR_REL_PATTERN` the number is added to the anchor's pattern number.
- `flags`: as for `sp_spr_attr4_set`. With a unified anchor, mirror and rotate combine with the anchor's.
- `ext`: `SP_SPR_4BPP`, `SP_SPR_REL_PALETTE`, `SP_SPR_REL_PATTERN`, and `SP_SPR_XSCALE_*`, `SP_SPR_YSCALE_*` (used only with a composite anchor). `SP_SPR_UNIFIED` is ignored.

**Returns** 0, or -1 when an argument is out of range. Nothing is written on -1.

**Changes** the slot's attributes, and the slot and pattern upload address selected at port 0x303B.

**Calls** none.

**Since** `0.1.0`

## sp_spr_hide

```c
void sp_spr_hide(uint8_t slot);
```

Hides one sprite by writing 0 to its byte 3 through NextReg 0x34 and 0x38. Its position is kept. The slot becomes an invisible 4-byte anchor, so the relative sprites that follow it, up to the next anchor, are hidden too. To hide a single relative sprite, write it again with `sp_spr_relative_set` without `SP_SPR_VISIBLE`.

**Arguments**

- `slot`: 0 to 127. Higher values are ignored.

**Returns** nothing.

**Changes** the slot's byte 3 and NextReg 0x34. When NextReg 0x09 bit 4 ties NextReg 0x34 to port 0x303B, the port's slot and pattern upload address change too.

**Calls** none.

**Since** `0.1.0`

## sp_spr_hide_all

```c
void sp_spr_hide_all(uint8_t keep_first, uint8_t keep_count);
```

Writes four zero bytes to every sprite slot except a range the caller keeps. Each cleared slot becomes an invisible anchor at 0,0.

**Arguments**

- `keep_first`: first slot to keep, 0 to 127.
- `keep_count`: number of slots to keep from `keep_first`. 0 keeps none. `keep_first + keep_count` is at most 128.

The function checks neither argument. A range that runs past slot 127 keeps the slots from `keep_first` to 127. When `keep_first + keep_count` is over 255, the sum wraps around in 8 bits and no slot is kept.

**Returns** nothing.

**Changes** the attributes of the cleared slots, and the slot and pattern upload address selected at port 0x303B.

**Calls** none.

**Since** `0.1.0`

## sp_spr_tween

```c
int8_t sp_spr_tween(uint8_t slot, uint8_t pattern, uint8_t flags, uint8_t ext,
                    int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t step,
                    sp_spr_tween_fn_t each, void *user);
```

Moves an anchor sprite from (`x1`, `y1`) to (`x2`, `y2`), at most `step` pixels per step on the longer axis. It first writes the sprite at (`x1`, `y1`). Each step then writes it with `sp_spr_attr5_set` and calls `each(x, y, user)`. Steps are spaced evenly along both axes, and the last lands exactly on (`x2`, `y2`). If the points are equal there is one step. The wait between steps is the callback's job, for example `sp_frame_wait(1)`. Relative sprites of the anchor move with it.

**Arguments**

- `slot`, `pattern`, `flags`, `ext`: as for `sp_spr_attr5_set`.
- `x1`, `y1`, `x2`, `y2`: 0 to 511.
- `step`: 1 to 255 pixels.
- `each`: called after every step, including the last. Must not be 0: 0 returns -1.
- `user`: passed unchanged to `each`.

**Returns** 0, or -1 when an argument is out of range. Nothing is written on -1.

**Changes** the slot's attributes, and the slot and pattern upload address selected at port 0x303B.

**Calls** `sp_spr_attr5_set`.

**Since** `0.1.0`

## sp_spr_list_clear

```c
void sp_spr_list_clear(sp_spr_list_t *l);
```

Empties the list. A list with every byte 0, such as a static one at the start of a program, is empty too.

**Arguments**

- `l`: the list.

**Returns** nothing.

**Changes** `l->count`.

**Calls** none.

**Since** `0.5.0`

## sp_spr_list_add

```c
int8_t sp_spr_list_add(sp_spr_list_t *l, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Adds an anchor sprite in the 5-byte form to the end of the list. The first sprite of the list gets slot 0, the next slot 1, and so on. It writes nothing to the hardware.

**Arguments**

- `l`: the list.
- `x`, `y`, `pattern`, `flags`, `ext`: as for `sp_spr_attr5_set`. A sprite without `SP_SPR_VISIBLE` takes a slot and does not show.

**Returns** 0, or -1 when the list is full or an argument is out of range. The list stays as it was on -1.

**Changes** the list.

**Keeps** IX and IY. A, BC, DE, HL, the alternate BC, DE and HL, and the flags can change.

The function is assembly. `sp_spr_list_add.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_spr_list_send

```c
void sp_spr_list_send(const sp_spr_list_t *l) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

Writes the whole list to slots 0 and up. It then hides the slots that the last send used and this one does not, by writing four zero bytes to each. It keeps the number of slots that the last send used, whichever list that was, and starts from 0. Slots that other functions showed are not hidden: call `sp_spr_hide_all(0, 0)` before the first send.

An interrupt handler can call it when it links in main memory. It must not interrupt a pattern upload or another function that writes sprite attributes. See "Sending a list from an interrupt" above.

**Arguments**

- `l`: the list, readable when the function runs.

**Returns** nothing.

**Changes** the attributes of the slots, and the slot and pattern upload address selected at port 0x303B.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_spr_list_send.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_spr_cache_init

```c
void sp_spr_cache_init(sp_spr_cache_t *c, uint8_t *place, uint16_t tiles, uint8_t first, uint8_t count);
```

Empties the cache and gives it its patterns. Call it again to empty the cache, for example after something else has written to its patterns. See "Using the pattern cache" above.

**Arguments**

- `c`: the cache, in the program's own memory.
- `place`: one byte for each tile. The cache keeps the pattern of each tile there. It must be mapped whenever `sp_spr_cache_init` or `sp_spr_cache_get` runs.
- `tiles`: the number of tiles, 0 to 65535. Tiles are numbered from 0.
- `first`, `count`: the patterns that the cache may use, as 8-bit pattern numbers (0 to 63) or 4-bit pattern numbers (0 to 127). The function does not know the pixel depth, so it does not check an 8-bit range. A range that runs past pattern 127 stops there. With `count` 0 or `first` over 127, the cache has no patterns.

**Returns** nothing.

**Changes** the cache and the `tiles` bytes at `place`.

**Calls** none.

**Since** `0.5.0`

## sp_spr_cache_next

```c
void sp_spr_cache_next(sp_spr_cache_t *c);
```

Starts the next picture. Call it once for each picture, before the first `sp_spr_cache_get` of that picture, when the picture before is on the display.

**Arguments**

- `c`: the cache.

**Returns** nothing.

**Changes** the cache.

**Calls** none.

**Since** `0.5.0`

## sp_spr_cache_get

```c
uint8_t sp_spr_cache_get(sp_spr_cache_t *c, uint16_t tile) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Finds the pattern for a tile, and marks it as used by this picture. A tile that has no pattern gets one that neither this picture nor the one before uses. The tile that was there loses it.

`c->fresh` is then 1, and the program must upload the tile to the pattern before the picture shows. The next call for the same tile sets `c->fresh` to 0, whether the program uploaded it or not.

**Arguments**

- `c`: the cache.
- `tile`: 0 to `tiles` - 1.

**Returns** the pattern, or `SP_SPR_NONE` when this picture and the one before use every pattern of the cache, or when `tile` is out of range.

**Changes** the cache, `c->fresh` and the bytes at `place`.

**Keeps** IX and IY. A, BC, DE, HL, the alternate AF and the flags can change.

The function is assembly. `sp_spr_cache_get.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.5.0`

## sp_spr_4bpp_pack

```c
void sp_spr_4bpp_pack(uint8_t *dst, const uint8_t *src, uint16_t stride);
```

Makes one 4-bit pattern from 16x16 pixels of one byte each. It takes the low 4 bits of every pixel and puts the first pixel of each pair in bits 7:4. It is for setup: a program packs its tiles once and uploads them with `sp_spr_4bpp_pattern_upload`.

**Arguments**

- `dst`: 128 bytes for the pattern.
- `src`: the top left pixel.
- `stride`: bytes from one row of `src` to the next, for example the width of the image.

**Returns** nothing.

**Changes** the 128 bytes at `dst`.

**Calls** none.

**Since** `0.5.0`
