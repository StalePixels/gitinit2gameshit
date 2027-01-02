#ifndef SP_SPRITE_H
#define SP_SPRITE_H

#include <stdint.h>

/*
 * Hardware sprites: layer setup, transparency, clip window, pattern upload,
 * and sprite attributes (place, hide, move). Pattern RAM is 16K: 64 patterns of 256 bytes (8-bit pixels) or
 * 128 patterns of 128 bytes (4-bit pixels), selected through port 0x303B
 * and written through port 0x5B.
 *
 * Each pattern is 16x16 pixels. The pattern data must be readable by the
 * CPU (mapped) when an upload function runs.
 *
 * Checks: the attribute, upload and tween functions check slot, position,
 * pattern and pattern range on every call, and return -1 with nothing
 * written for a value out of range. sp_spr_hide ignores a slot over 127.
 * flags and ext are not checked: unused bits are dropped, the rest go to
 * the hardware as they are. sp_spr_layers_set, sp_spr_transparency_set
 * and sp_spr_clip_set write their arguments unchecked. sp_spr_hide_all
 * does not check its range. No function checks the size of a src buffer.
 */

/*
 * sp_spr_layers_set - write NextReg 0x15 (sprite and layers system).
 *   value: bit 0 sprites visible, bit 1 sprites over the border, bit 5
 *          clipping in over-border mode, bit 6 sprite 0 on top, bits 4:2
 *          layer priority, bit 7 LoRes. Build it from z88dk's RSLS_*
 *          names, for example RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU.
 *   MMU: none. Calls: none.
 */
void sp_spr_layers_set(uint8_t value);

/*
 * sp_spr_transparency_set - set the sprite colour index that is transparent
 * (NextReg 0x4B). For 4-bit sprites only the bottom 4 bits are used.
 *   MMU: none. Calls: none.
 */
void sp_spr_transparency_set(uint8_t index);

/*
 * sp_spr_clip_set - set the sprite clip window (NextReg 0x19), inclusive.
 *   x1, x2: 0 to 255. y1, y2: 0 to 255.
 *   When clipping is on in over-border mode (NextReg 0x15 bit 5), the
 *   hardware doubles the X values and moves the origin to the sprite origin
 *   inside the border.
 *   Resets the sprite clip index (NextReg 0x1C bit 1) first.
 *   MMU: none. Calls: none.
 */
void sp_spr_clip_set(uint8_t x1, uint8_t x2, uint8_t y1, uint8_t y2);

/*
 * sp_spr_8bpp_pattern_upload - copy count 256-byte patterns from src into
 * pattern RAM, starting at pattern first.
 *   first: 0 to 63. count: 1 to 64, first + count at most 64.
 *   src:   count * 256 bytes, readable when called.
 *   Returns 0, or -1 when the range is outside 0-63 (nothing is written).
 *   Also sets the current sprite (port 0x303B is shared).
 *   MMU: none. Calls: none.
 */
int8_t sp_spr_8bpp_pattern_upload(uint8_t first, uint8_t count, const uint8_t *src);

/*
 * sp_spr_4bpp_pattern_upload - copy count 128-byte patterns from src into
 * pattern RAM, starting at 4-bit pattern first.
 *   4-bit pattern n is the first (n even) or second (n odd) half of 256-byte
 *   pattern n / 2: port 0x303B takes n / 2 in bits 5:0 and n odd in bit 7.
 *   first: 0 to 127. count: 1 to 128, first + count at most 128.
 *   src:   count * 128 bytes, readable when called.
 *   Returns 0, or -1 when the range is outside 0-127 (nothing is written).
 *   Also sets the current sprite (port 0x303B is shared).
 *   MMU: none. Calls: none.
 */
int8_t sp_spr_4bpp_pattern_upload(uint8_t first, uint8_t count, const uint8_t *src);

/*
 * Sprite attributes. There are 128 sprite slots. Each slot holds 4 or 5
 * attribute bytes, written through port 0x57 after port 0x303B selects the
 * slot (which also sets the pattern upload address):
 *   byte 0: X bits 7:0 (for a relative sprite: signed X offset)
 *   byte 1: Y bits 7:0 (for a relative sprite: signed Y offset)
 *   byte 2: bits 7:4 palette offset, bit 3 X mirror, bit 2 Y mirror,
 *           bit 1 rotate, bit 0 X bit 8 (relative: palette offset is added
 *           to the anchor's)
 *   byte 3: bit 7 visible, bit 6 byte 4 follows, bits 5:0 pattern
 *   byte 4, anchor: bit 7 4-bit pattern, bit 6 pattern bit N6 (4-bit only),
 *           bit 5 unified group, bits 4:3 X scale, bits 2:1 Y scale,
 *           bit 0 Y bit 8
 *   byte 4, relative: bits 7:6 = 01, bit 5 N6, bits 4:1 scale, bit 0
 *           pattern is added to the anchor's
 * Without byte 4, Y is 0-255, the pattern is 8-bit and there is no scaling.
 * A relative sprite belongs to the nearest non-relative sprite (the anchor)
 * at a lower slot number. It is shown only while its anchor is visible.
 * With a composite anchor a relative sprite keeps its own mirror, rotate
 * and scale; with a unified anchor it takes the anchor's.
 *
 * In the functions below, `flags` uses the byte 2 layout, except that bit 0
 * is SP_SPR_VISIBLE; the functions place the visible bit and X bit 8
 * themselves. `ext` holds the SP_SPR_* options for byte 4 and is ignored
 * where a function says so.
 */

/* flags */
#define SP_SPR_VISIBLE    0x01
#define SP_SPR_ROTATE     0x02
#define SP_SPR_YMIRROR    0x04
#define SP_SPR_XMIRROR    0x08
#define SP_SPR_PALETTE(n) ((uint8_t)((n) << 4))

/* ext */
#define SP_SPR_4BPP         0x80  /* 4-bit pattern; pattern number is 0-127 */
#define SP_SPR_REL_PALETTE  0x40  /* relative: add palette offset to the anchor's */
#define SP_SPR_UNIFIED      0x20  /* anchor: relatives take its mirror, rotate, scale */
#define SP_SPR_XSCALE_2X    0x08
#define SP_SPR_XSCALE_4X    0x10
#define SP_SPR_XSCALE_8X    0x18
#define SP_SPR_YSCALE_2X    0x02
#define SP_SPR_YSCALE_4X    0x04
#define SP_SPR_YSCALE_8X    0x06
#define SP_SPR_REL_PATTERN  0x01  /* relative: add pattern number to the anchor's */

#define SP_SPR_SLOTS 128

/* Called once per step by sp_spr_tween, after the sprite moves. */
typedef void (*sp_spr_tween_fn_t)(int16_t x, int16_t y, void *user);

/*
 * sp_spr_attr4_set - write the 4-byte form of a sprite: 8-bit pattern, no
 * scaling, Y 0-255. It is an anchor.
 *   slot: 0 to 127. x: 0 to 511. y: 0 to 255. pattern: 0 to 63.
 *   flags: SP_SPR_VISIBLE, SP_SPR_XMIRROR, SP_SPR_YMIRROR, SP_SPR_ROTATE,
 *          SP_SPR_PALETTE(0-15).
 *   Returns 0, or -1 when an argument is out of range (nothing written).
 *   Changes ports 0x303B (slot and pattern upload address) and 0x57.
 *   MMU: none. Calls: none.
 */
int8_t sp_spr_attr4_set(uint8_t slot, uint16_t x, uint8_t y, uint8_t pattern, uint8_t flags);

/*
 * sp_spr_attr5_set - write the 5-byte form of an anchor sprite.
 *   slot: 0 to 127. x: 0 to 511. y: 0 to 511.
 *   pattern: 0 to 63, or 0 to 127 with SP_SPR_4BPP. 4-bit pattern n is the
 *            first (n even) or second (n odd) half of 256-byte pattern n/2.
 *   flags: as for sp_spr_attr4_set.
 *   ext: SP_SPR_4BPP, SP_SPR_UNIFIED, SP_SPR_XSCALE_*, SP_SPR_YSCALE_*.
 *        SP_SPR_REL_PALETTE and SP_SPR_REL_PATTERN are ignored.
 *   Returns 0, or -1 when an argument is out of range (nothing written).
 *   Changes ports 0x303B (slot and pattern upload address) and 0x57.
 *   MMU: none. Calls: none.
 */
int8_t sp_spr_attr5_set(uint8_t slot, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext);

/*
 * sp_spr_relative_set - write a relative sprite. It belongs to the nearest
 * anchor at a lower slot.
 *   slot: 1 to 127.
 *   dx, dy: offset from the anchor, -128 to 127 pixels. With a unified
 *           anchor the offset is mirrored, rotated and scaled with it.
 *   pattern: 0 to 63, or 0 to 127 with SP_SPR_4BPP. Give SP_SPR_4BPP when
 *            the anchor is 4-bit; the anchor decides the pixel depth.
 *            With SP_SPR_REL_PATTERN the number is added to the anchor's.
 *   flags: as for sp_spr_attr4_set. Mirror and rotate are relative to the
 *          anchor's when the anchor is unified.
 *   ext: SP_SPR_4BPP, SP_SPR_REL_PALETTE, SP_SPR_REL_PATTERN, and
 *        SP_SPR_XSCALE_*, SP_SPR_YSCALE_* (used only with a composite
 *        anchor). SP_SPR_UNIFIED is ignored.
 *   Returns 0, or -1 when an argument is out of range (nothing written).
 *   Changes ports 0x303B (slot and pattern upload address) and 0x57.
 *   MMU: none. Calls: none.
 */
int8_t sp_spr_relative_set(uint8_t slot, int8_t dx, int8_t dy, uint8_t pattern, uint8_t flags, uint8_t ext);

/*
 * sp_spr_hide - hide one sprite: writes 0 to its byte 3 through NextRegs
 * 0x34 and 0x38, keeping its position. The slot becomes an invisible
 * 4-byte anchor, so relative sprites that follow it up to the next anchor
 * are hidden too. To hide one relative sprite alone, write it again with
 * sp_spr_relative_set without SP_SPR_VISIBLE.
 *   slot: 0 to 127; higher values are ignored.
 *   Changes NextReg 0x34 (and port 0x303B when NextReg 0x09 bit 4 ties
 *   them).
 *   MMU: none. Calls: none.
 */
void sp_spr_hide(uint8_t slot);

/*
 * sp_spr_hide_all - write four zero bytes to every sprite slot except a
 * range the caller keeps. Each cleared slot is an invisible anchor at 0,0.
 *   keep_first: first slot to keep, 0 to 127.
 *   keep_count: number of slots to keep from keep_first; 0 keeps none.
 *               keep_first + keep_count is at most 128.
 *   Neither is checked. A range past slot 127 keeps up to slot 127; a
 *   sum over 255 wraps in 8 bits and keeps no slot.
 *   Changes ports 0x303B (slot and pattern upload address) and 0x57.
 *   MMU: none. Calls: none.
 */
void sp_spr_hide_all(uint8_t keep_first, uint8_t keep_count);

/*
 * sp_spr_tween - move an anchor sprite from (x1, y1) to (x2, y2), at most
 * step pixels per step on the longer axis. It first writes the sprite at
 * (x1, y1); each step then writes it with sp_spr_attr5_set and calls
 * each(x, y, user). The wait between steps is the callback's job, for
 * example sp_frame_wait(1). Relative sprites of the anchor move with it.
 *   slot, pattern, flags, ext: as for sp_spr_attr5_set.
 *   x1, y1, x2, y2: 0 to 511.
 *   step: 1 to 255 pixels.
 *   each: called after every step, including the last; 0 returns -1.
 *   user: passed unchanged to each.
 *   Steps are spaced evenly along both axes, and the last lands exactly on
 *   (x2, y2). If the points are equal there is one step.
 *   Returns 0, or -1 when an argument is out of range (nothing written).
 *   Changes ports 0x303B and 0x57.
 *   MMU: none. Calls: sp_spr_attr5_set.
 */
int8_t sp_spr_tween(uint8_t slot, uint8_t pattern, uint8_t flags, uint8_t ext,
                    int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t step,
                    sp_spr_tween_fn_t each, void *user);

/*
 * A list of sprites: the program adds every sprite of a picture to it, and
 * sp_spr_list_send writes the whole list to the hardware.
 *   count: the sprites in the list. bytes: five attribute bytes for each.
 */
#define SP_SPR_LIST_MAX 128
typedef struct {
    uint8_t count;
    uint8_t bytes[SP_SPR_LIST_MAX * 5];
} sp_spr_list_t;

/*
 * sp_spr_list_clear - empty the list.
 *   MMU: none. Calls: none.
 */
void sp_spr_list_clear(sp_spr_list_t *l);

/*
 * sp_spr_list_add - add an anchor sprite in the 5-byte form to the end of
 * the list. The first sprite of the list gets slot 0.
 *   x, y, pattern, flags, ext: as for sp_spr_attr5_set.
 *   Returns 0, or -1 when the list is full or an argument is out of range
 *   (the list stays as it was).
 *   MMU: none. Calls: none.
 */
int8_t sp_spr_list_add(sp_spr_list_t *l, uint16_t x, uint16_t y, uint8_t pattern, uint8_t flags, uint8_t ext) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_spr_list_send - write the list to slots 0 and up, and hide the slots
 * that the last send used and this one does not.
 *   An interrupt handler can call it when it links in main memory. It must
 *   not interrupt a pattern upload or another write of sprite attributes:
 *   both use port 0x303B.
 *   Changes ports 0x303B (slot and pattern upload address) and 0x57.
 *   MMU: none. Calls: none.
 */
void sp_spr_list_send(const sp_spr_list_t *l) __preserves_regs(iyl,iyh) __z88dk_fastcall;

/*
 * A cache of patterns, for a program with more tiles (16x16 pictures) than
 * pattern RAM holds. It decides which pattern holds which tile. A pattern
 * that this picture or the one before uses is never replaced. The program
 * uploads the tiles.
 *   fresh: after sp_spr_cache_get, 1 when the program must upload the tile.
 *   The other fields belong to the functions.
 */
#define SP_SPR_NONE 0xFF
typedef struct {
    uint8_t fresh;
    uint8_t now;            /* number of this picture, 2 to 255 */
    uint16_t tiles;
    uint8_t *place;         /* of each tile: its pattern, or SP_SPR_NONE */
    uint8_t used[128];      /* of each pattern: the last picture that used it */
    uint16_t tile_at[128];  /* of each pattern: its tile, or 0xFFFF */
    uint8_t hand;           /* where the next search starts */
    uint8_t first, count;   /* the patterns of the cache */
} sp_spr_cache_t;

/*
 * sp_spr_cache_init - empty the cache and give it its patterns.
 *   place: one byte for each tile, mapped whenever a cache function runs.
 *   tiles: number of tiles, 0 to 65535. Tiles are numbered from 0.
 *   first, count: the patterns that the cache may use, as 8-bit patterns
 *                 (0 to 63) or 4-bit patterns (0 to 127). A range past
 *                 pattern 127 stops at 127.
 *   MMU: none. Calls: none.
 */
void sp_spr_cache_init(sp_spr_cache_t *c, uint8_t *place, uint16_t tiles, uint8_t first, uint8_t count);

/*
 * sp_spr_cache_next - start the next picture. The picture before this one
 * must be on the display, or its patterns can be replaced while they show.
 *   MMU: none. Calls: none.
 */
void sp_spr_cache_next(sp_spr_cache_t *c);

/*
 * sp_spr_cache_get - the pattern for a tile, for use in this picture.
 *   Returns the pattern, or SP_SPR_NONE when this picture and the one before
 *   use every pattern, or when tile is not below the number of tiles.
 *   Sets c->fresh to 1 when the tile is new in that pattern: the program
 *   must upload it before the picture shows. Otherwise c->fresh is 0.
 *   MMU: none. Calls: none.
 */
uint8_t sp_spr_cache_get(sp_spr_cache_t *c, uint16_t tile) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_spr_4bpp_pack - make a 4-bit pattern from 16x16 pixels of one byte
 * each: the low 4 bits of every pixel, the first pixel in bits 7:4.
 *   dst: 128 bytes. stride: bytes from one row of src to the next.
 *   MMU: none. Calls: none.
 */
void sp_spr_4bpp_pack(uint8_t *dst, const uint8_t *src, uint16_t stride);

#endif
