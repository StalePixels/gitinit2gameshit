#include <stdint.h>
#include <string.h>
#include <intrinsic.h>
#include "iso3d/sp_iso_inner.h"

/* The cell has room for a mover's picture, 32 pixels to a row. Its tiles are
 * 16x16 pixels, numbered along the rows: 0 and 1, 2 and 3, 4 and 5. A mirrored
 * mover has the same cell and patterns as the other way round: the sprites
 * turn it, and what is cut out of it is turned here. */

static const uint8_t *cell_from;    /* in MMU0 */
static uint8_t *cell_to;            /* in the cell, in MMU2 */
static uint8_t cell_n, cell_rows;
static int16_t cell_step;           /* from the start of a row of cell_from to the next */

/* cell_rows rows of 16 pixels: cell_n from cell_from, the rest clear. */
static void tile_get(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld hl,(_cell_from)
    ld de,(_cell_to)
    ld a,(_cell_rows)
    ld b,a
tile_get_row:
    push bc
    push hl
    push de
    ld a,(_cell_n)
    ld c,a
    ld b,#0
    ldir
    sub a,#16
    jr z,tile_get_full
    neg
    ld b,a
    ld a,#SP_ISO_CLEAR
tile_get_clear:
    ld (de),a
    inc e
    djnz tile_get_clear
tile_get_full:
    pop de
    add de,#32
    pop hl
    ld bc,(_cell_step)
    add hl,bc
    pop bc
    djnz tile_get_row
    ld (_cell_to),de
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void tile_get(void)
{
    uint8_t n;

    for (; cell_rows; --cell_rows) {
        for (n = 0; n != 16; ++n)
            cell_to[n] = n < cell_n ? cell_from[n] : SP_ISO_CLEAR;
        cell_from += cell_step;
        cell_to += 32;
    }
}
 */

/* cell_rows rows of cell_n pixels, 32 at most: where cell_from has a pixel,
 * cell_to gets a clear one. A row is 32 times the same code, and starts part
 * of the way in when it is shorter. A row does not go over a page of 256. */
static void cell_cut(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,#32
    ld hl,#_cell_n
    sub a,(hl)
    ld e,a
    ld d,#7                     ; bytes of code for a pixel
    mul d,e
    ld hl,#cell_cut_pixels
    add hl,de
    ld (cell_cut_go+1),hl
    ld de,(_cell_from)
    ld hl,(_cell_to)
    ld a,(_cell_rows)
    ld b,a
    ld c,#SP_ISO_CLEAR
cell_cut_row:
    push hl
    push de
cell_cut_go:
    jp 0
cell_cut_pixels:
REPT 32
    ld a,(de)
    inc de
    cp a,c
    defb 0x28, 1                ; jr z over the next instruction
    ld (hl),c
    inc l
ENDR
    pop hl
    ld de,(_cell_step)
    add hl,de
    ex de,hl
    pop hl
    add hl,#32
    dec b
    jp nz,cell_cut_row
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void cell_cut(void)
{
    uint8_t n;

    for (; cell_rows; --cell_rows) {
        for (n = 0; n != cell_n; ++n)
            if (cell_from[n] != SP_ISO_CLEAR)
                cell_to[n] = SP_ISO_CLEAR;
        cell_from += cell_step;
        cell_to += 32;
    }
}
 */

/* The same with the pixels of cell_from from right to left. */
static void cell_cut_mirror(void) __naked __preserves_regs(iyl,iyh)
{
__asm
    ld a,#32
    ld hl,#_cell_n
    sub a,(hl)
    ld e,a
    ld d,#7
    mul d,e
    ld hl,#cell_mirror_pixels
    add hl,de
    ld (cell_mirror_go+1),hl
    ld de,(_cell_from)
    ld hl,(_cell_to)
    ld a,(_cell_rows)
    ld b,a
    ld c,#SP_ISO_CLEAR
cell_mirror_row:
    push hl
    push de
cell_mirror_go:
    jp 0
cell_mirror_pixels:
REPT 32
    ld a,(de)
    dec de
    cp a,c
    defb 0x28, 1                ; jr z over the next instruction
    ld (hl),c
    inc l
ENDR
    pop hl
    ld de,(_cell_step)
    add hl,de
    ex de,hl
    pop hl
    add hl,#32
    dec b
    jp nz,cell_mirror_row
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void cell_cut_mirror(void)
{
    uint8_t n;

    for (; cell_rows; --cell_rows) {
        for (n = 0; n != cell_n; ++n)
            if (*(cell_from - n) != SP_ISO_CLEAR)
                cell_to[n] = SP_ISO_CLEAR;
        cell_from += cell_step;
        cell_to += 32;
    }
}
 */

/* 16x16 pixels of the cell to the pattern port, two in a byte. */
static void tile_send(const uint8_t *from) __naked __preserves_regs(iyl,iyh) __z88dk_fastcall
{
    (void)from;
__asm
    ld b,#16
tile_send_row:
REPT 8
    ld a,(hl)
    inc l
    swapnib
    xor a,(hl)
    and a,#0xF0
    xor a,(hl)
    inc hl                      ; the right half of a page ends here
    out (__IO_SPRITE_PATTERN),a
ENDR
    add hl,#16
    djnz tile_send_row
    ret
__endasm;
}

/* The same routine in C, for reading. It is not compiled for the Next.

static void tile_send(const uint8_t *from)
{
    uint8_t row, n;

    for (row = 16; row; --row, from += 16)
        for (n = 8; n; --n, from += 2)
            IO_SPRITE_PATTERN = from[0] << 4 | (from[1] & 15);
}
 */

static uint8_t *tile_at(uint8_t tile)
{
    return SP_PTR(SP_ISO_CELL + ((uint16_t)(tile >> 1) << 9) + ((tile & 1) << 4));
}

/* The pixels of a tile of picture p to the cell. Below the picture it is
 * clear. */
static void tile_fetch(const sp_iso_pic_t *p, uint8_t tile)
{
    static uint8_t x, y, n;

    x = tile & 1 ? 16 : 0;
    y = (tile & 6) << 3;
    n = p->h - y;
    if (n > 16)
        n = 16;
    cell_to = tile_at(tile);
    cell_n = p->w - x;
    if (cell_n > 16)
        cell_n = 16;
    cell_step = p->w;
    ZXN_WRITE_MMU0(p->page);
    cell_from = SP_PTR(p->ofs + (uint16_t)y * p->w + x);
    cell_rows = n;
    tile_get();
    for (; n != 16; ++n, cell_to += 32)
        memset(cell_to, SP_ISO_CLEAR, 16);
}

/* A tile of the cell to a pattern. The interrupt selects a sprite on the port
 * that also has the place in the pattern, so it must not come between. */
static void tile_put(uint8_t pattern, uint8_t tile)
{
    intrinsic_di();
    IO_SPRITE_SLOT = (pattern >> 1) | (pattern & 1 ? 0x80 : 0);
    tile_send(tile_at(tile));
    intrinsic_ei();
}

/* The pattern for a tile of the cache. `fresh` comes back as the cache says. */
static uint8_t pattern_of(uint16_t key)
{
    uint8_t n = sp_spr_cache_get(sp_iso_cache, key);

    if (n == SP_SPR_NONE)
        sp_iso.lost |= SP_ISO_LOST_PATTERNS;
    return n;
}

/* The mover that is made, and its place on the picture of the world. */
static sp_iso_mine_t *me;
static const sp_iso_pic_t *pic;
static uint8_t mirror, front;
static int16_t x, y;
static int16_t w, h;
static uint16_t key_shared, key_cut;    /* its first tiles in the cache */

/* What of a cover lies over the mover, in pixels of the cell. */
static uint8_t over_x0, over_x1, over_y0, over_y1;

/* Returns 0 when nothing of c lies over the mover. */
static uint8_t over(const sp_iso_cover_t *c)
{
    static const sp_iso_pic_t *q;
    static int16_t d;
    uint8_t n;

    if (!(c->flags & front))
        return 0;
    q = &sp_iso.pics[c->pic];
    d = c->x - x;
    if (d >= w)
        return 0;
    over_x0 = d > 0 ? (uint8_t)d : 0;
    d += q->w;
    if (d <= 0)
        return 0;
    over_x1 = d < w ? (uint8_t)d : (uint8_t)w;
    d = c->y - y;
    if (d >= h)
        return 0;
    over_y0 = d > 0 ? (uint8_t)d : 0;
    d += q->h;
    if (d <= 0)
        return 0;
    over_y1 = d < h ? (uint8_t)d : (uint8_t)h;
    if (mirror) {
        n = (uint8_t)w - over_x1;
        over_x1 = (uint8_t)w - over_x0;
        over_x0 = n;
    }
    return 1;
}

/* The tiles that over_* touches, as bits. */
static uint8_t over_tiles(void)
{
    uint8_t columns = 0, tiles = 0;

    if (over_x0 < 16)
        columns = 1;
    if (over_x1 > 16)
        columns |= 2;
    if (over_y0 < 16)
        tiles = columns;
    if (over_y0 < 32 && over_y1 > 16)
        tiles |= columns << 2;
    if (over_y1 > 32)
        tiles |= columns << 4;
    return tiles;
}

/* Takes the pixels of c out of the cell. over(c) has been called. */
static void cover_cut(const sp_iso_cover_t *c)
{
    static const sp_iso_pic_t *q;
    static uint8_t px;

    q = &sp_iso.pics[c->pic];
    /* The pixel of the block's picture for the first column of the cell. */
    px = mirror ? (uint8_t)w - 1 - over_x0 : over_x0;
    px += (uint8_t)x - (uint8_t)c->x;
    if (c->flags & SP_ISO_MIRROR)
        px = q->w - 1 - px;
    ZXN_WRITE_MMU0(q->page);
    cell_from = SP_PTR(q->ofs + (uint16_t)(uint8_t)(over_y0 + (uint8_t)y - (uint8_t)c->y) * q->w + px);
    cell_to = SP_PTR(SP_ISO_CELL + ((uint16_t)over_y0 << 5) + over_x0);
    cell_step = q->w;
    cell_n = over_x1 - over_x0;
    cell_rows = over_y1 - over_y0;
    if ((c->flags & SP_ISO_MIRROR) == mirror)
        cell_cut();
    else
        cell_cut_mirror();
}

/* Finds the tiles of the mover that something hides, and makes their patterns
 * when they are not there from the picture before. */
static void hide(const sp_iso_cover_t *covers)
{
    const sp_iso_cover_t *c;
    uint8_t n, tile, bit, pattern;
    static uint8_t touched;

    if (me->cut == front && me->cut_x == x && me->cut_y == y)
        return;
    me->cut = front;
    me->cut_x = x;
    me->cut_y = y;
    touched = 0;
    for (n = me->covers, c = covers; n; --n, ++c)
        if (over(c))
            touched |= over_tiles();
    me->touched = touched;
    if (!touched)
        return;
    for (tile = 0, bit = touched; bit; ++tile, bit >>= 1)
        if (bit & 1)
            tile_fetch(pic, tile);
    for (n = me->covers, c = covers; n; --n, ++c)
        if (over(c))
            cover_cut(c);
    if (++me->gen >= SP_ISO_GENS)
        me->gen = 0;
    for (tile = 0, bit = touched; bit; ++tile, bit >>= 1)
        if (bit & 1) {
            pattern = pattern_of(SP_ISO_CUT_TILES + key_cut + me->gen * SP_ISO_TILES + tile);
            if (pattern == SP_SPR_NONE)
                me->cut = 0;            /* the next picture tries again */
            else
                tile_put(pattern, tile);
        }
}

void sp_iso_sprites(uint8_t m, uint8_t part, int16_t cam_x, int16_t cam_y, sp_spr_list_t *list)
{
    static int16_t sx, sy, tx, ty;
    static uint8_t flags, tiles;
    uint8_t tile, bit, pattern;

    me = &sp_iso_mine[m];
    pic = &sp_iso.pics[me->now.pic];
    w = pic->w;
    h = pic->h;
    x = sp_iso_between(me->from_x, me->to_x, part) + pic->left;
    y = sp_iso_between(me->from_y, me->to_y, part) + pic->up;
    sx = x - cam_x;
    sy = y - cam_y;
    if (sx >= (int16_t)sp_iso.win_w || sy >= (int16_t)sp_iso.win_h || sx + w <= 0 || sy + h <= 0)
        return;
    mirror = me->now.flags & SP_ISO_MIRROR;
    key_shared = (uint16_t)me->now.pic * SP_ISO_TILES;
    key_cut = (uint16_t)m * (SP_ISO_GENS * SP_ISO_TILES);
    if (me->covers) {
        front = part < 128 && (me->from_x != me->to_x || me->from_y != me->to_y) ? SP_ISO_FRONT_OLD : SP_ISO_FRONT_NEW;
        hide(SP_ISO_COVER(m));
    } else
        me->touched = 0;
    key_cut += SP_ISO_CUT_TILES + me->gen * SP_ISO_TILES;

    flags = me->now.palette << 4 | SP_SPR_VISIBLE | (mirror ? SP_SPR_XMIRROR : 0);
    sx += sp_iso.win_x + 32;            /* the sprites count from 32 pixels out of the screen */
    sy += sp_iso.win_y + 32;
    tiles = pic->h > 32 ? 6 : pic->h > 16 ? 4 : 2;
    for (tile = 0, bit = me->touched; tile != tiles; ++tile, bit >>= 1) {
        if (tile & 1 && pic->w <= 16)
            continue;
        if (bit & 1) {
            pattern = pattern_of(key_cut + tile);
        } else {
            pattern = pattern_of(key_shared + tile);
            if (sp_iso_cache->fresh) {
                tile_fetch(pic, tile);
                tile_put(pattern, tile);
            }
        }
        if (pattern == SP_SPR_NONE)
            continue;
        tx = tile & 1 ? 16 : 0;
        if (mirror)
            tx = w - 16 - tx;
        tx += sx;
        ty = sy + ((tile & 6) << 3);
        if (tx < 0 || ty < 0)
            continue;                   /* wholly out of the screen */
        sp_spr_list_add(list, (uint16_t)tx, (uint16_t)ty, pattern, flags, SP_SPR_4BPP);
    }
}
