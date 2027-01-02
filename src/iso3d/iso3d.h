#ifndef SP_ISO3D_H
#define SP_ISO3D_H

#ifdef dotn
#error "iso3d works in a NEX only: a dot command has no pages of its own for the two pictures"
#endif

#include <stdint.h>

/*
 * An isometric view: blocks on Layer 2 (256x192, 8 bits for each pixel) and
 * things that move on hardware sprites (4 bits for each pixel).
 *
 * The program has the world and the rules. It gives the engine the numbers of
 * its projection, its pictures, a function that finds blocks, and a list of
 * movers. The engine draws the blocks from back to front, shows each mover
 * between its last place and its new one, and takes the pixels that a nearer
 * block hides out of the mover's patterns.
 *
 * There is one engine, and its settings are in sp_iso. docs/iso3d.md has the
 * RAM that it takes, the limits and a complete program.
 *
 * sp_iso_state.c, sp_iso_show.c and sp_iso_wait.c link in main memory. All
 * the other files link in one 16K bank, with the program's blocks and before
 * functions and its table of pictures (these can also be in main memory).
 */

#define SP_ISO_CLEAR       0xE3    /* the transparent pixel of a picture */
#define SP_ISO_NONE        0xFF    /* the pic of a mover that does not show */

#define SP_ISO_MIRROR      0x01    /* flags: the picture from right to left, in the same place */
#define SP_ISO_FLOOR       0x02    /* flags of a block: behind every other block and every mover */
                                   /* bits 2 to 7 of flags are the program's */

#define SP_ISO_BLOCKS      128     /* most blocks in a fixed scene. In a scrolling one: in 128x64,
                                    * 16x192 or 256x16 pixels */
#define SP_ISO_MOVERS      16      /* most movers */
#define SP_ISO_MOVER_PICS  112     /* a mover's pic is below this */
#define SP_ISO_COVERS      10      /* most blocks in front of one mover */
#define SP_ISO_RECTS       8       /* most rectangles to draw again at once */
#define SP_ISO_JUMP        32      /* a mover that goes further than this in a pass is not shown between */

/* Bits of sp_iso.lost. */
#define SP_ISO_LOST_BLOCKS    0x01    /* more than SP_ISO_BLOCKS */
#define SP_ISO_LOST_COVERS    0x02    /* more than SP_ISO_COVERS */
#define SP_ISO_LOST_PATTERNS  0x04    /* all 128 patterns are in use */

/* The projection. The place of x, y, z on the picture of the world is
 *     across: (x * xx + y * xy) >> shift
 *     down:   (x * yx + y * yy - z * yz) >> shift        z goes up
 * The depth is x * dx + y * dy + z * dz. The larger is nearer. Every sum must
 * fit in an int16_t. */
typedef struct {
    int8_t xx, xy, yx, yy, yz;
    uint8_t shift;
    int8_t dx, dy, dz;
} sp_iso_view_t;

/* A picture: a byte for each pixel, in rows from the top, inside one 8K page.
 * A mover's picture has at most 32x48 pixels, and the sprites take the low 4
 * bits of each byte. */
typedef struct {
    uint8_t page;           /* 8K page */
    uint16_t ofs;           /* in the page, 0-8191 */
    uint8_t w, h;
    int8_t left, up;        /* from the place on the picture of the world to the top left pixel */
} sp_iso_pic_t;

/* A still thing of the world. */
typedef struct {
    int16_t x, y, z;
    uint8_t pic;
    uint8_t flags;          /* SP_ISO_MIRROR, SP_ISO_FLOOR, and the program's own */
} sp_iso_block_t;

/* A thing that moves. The first five fields are those of a block. */
typedef struct {
    int16_t x, y, z;
    uint8_t pic;            /* or SP_ISO_NONE */
    uint8_t flags;          /* SP_ISO_MIRROR, and the program's own */
    uint8_t palette;        /* 0-15: its 16 colours in the sprite palette */
} sp_iso_mover_t;

/* Pixels of the picture of the world. */
typedef struct {
    int16_t x, y;
    uint16_t w, h;
} sp_iso_rect_t;

/* Calls sp_iso_block for each block that touches the rectangle, in any order.
 * Blocks outside it do no harm. It can change MMU0, MMU1 and MMU3. */
typedef void (*sp_iso_blocks_t)(int16_t x, int16_t y, uint16_t w, uint16_t h);

/* Returns 1 when a is drawn before b, so that b can hide a. b is a block, or
 * another mover through a pointer to its first five fields. */
typedef uint8_t (*sp_iso_before_t)(const sp_iso_mover_t *a, const sp_iso_block_t *b);

typedef struct {
    sp_iso_view_t view;
    const sp_iso_pic_t *pics;
    sp_iso_blocks_t blocks;
    sp_iso_before_t before;     /* or 0: the depth gives the order */
    sp_iso_mover_t *movers;     /* in main memory */
    uint8_t count;              /* of movers */

    uint8_t win_x, win_y;       /* the window on the screen */
    uint16_t win_w;
    uint8_t win_h;
    int16_t cam_x, cam_y;       /* the pixel of the picture of the world at its top left */
    uint8_t back;               /* the colour where no block is */

    uint8_t bank[2];            /* 16K banks of the two Layer 2 pictures, three in a row each */
    uint8_t work;               /* 8K page of the engine's tables */

    uint8_t lost;               /* SP_ISO_LOST_*: what was left out. The program sets it to 0 */
} sp_iso_t;

extern sp_iso_t sp_iso;         /* in sp_iso_state.c */

/*
 * sp_iso_start - start the engine: Layer 2 in 256x192 mode at sp_iso.bank[0],
 * the sprites hidden, their transparent colour 3, and the tables empty.
 *   Set pics, bank and work first. Call it again when the pixels of the
 *   movers' pictures change.
 *   It writes neither the palettes nor the layer order, and does not switch
 *   Layer 2 or the sprites on.
 *   MMU: 2, put back. Calls: sp_iso_state, sp_spr_cache_init,
 *   sp_spr_hide_all, sp_spr_transparency_set.
 */
void sp_iso_start(void);

/*
 * sp_iso_scene - draw a fixed scene on the picture that does not show. The
 * next sp_iso_picture shows it.
 *   Set view, blocks, before, movers, count, the window, cam_x, cam_y and
 *   back first. cam_x and cam_y must then stay as they are.
 *   It waits until the pictures that wait have been shown.
 *   MMU: 0, 1, 2, put back. Calls: sp_iso_paint and its group.
 */
void sp_iso_scene(void);

/*
 * sp_iso_scroll - as sp_iso_scene, for a scene that scrolls: each
 * sp_iso_pass takes cam_x and cam_y as the new place of the window.
 *   win_w: at most 240. win_h: at most 176.
 */
void sp_iso_scroll(void);

/*
 * sp_iso_redraw - draw a rectangle of the scene again with the next picture,
 * because blocks in it have changed.
 *   The rectangle is copied. Past SP_ISO_RECTS of them, everything is drawn.
 *   MMU: none. Calls: sp_iso_state.
 */
void sp_iso_redraw(const sp_iso_rect_t *r);

/*
 * sp_iso_pass - take the places of the movers, and of the window in a
 * scrolling scene. What they had is now the last place.
 *   MMU: 2, put back.
 */
void sp_iso_pass(void);

/*
 * sp_iso_picture - make the next picture: part 0 has every mover at its last
 * place, 255 almost at its new one. Two pictures can wait: with two, it first
 * waits until one is shown. Interrupts must be on.
 *   MMU: 0, 1, 2, put back.
 */
void sp_iso_picture(uint8_t part);

/*
 * sp_iso_wait - wait until fewer than two pictures wait.
 *   Returns the frames that the next picture moves the time on: 1, and 1 more
 *   for each frame since the last call that had no new picture. At most 255.
 *   MMU: none. Calls: sp_iso_state.
 */
uint8_t sp_iso_wait(void);

/*
 * sp_iso_show - show the next picture that waits. The frame interrupt calls
 * it once in each frame.
 *   MMU: 2, put back. Calls: sp_iso_state, sp_spr_list_send.
 */
void sp_iso_show(void);

/*
 * sp_iso_block - give the engine a block. Only the program's blocks function
 * calls it. The block is copied.
 *   MMU: none. Calls: sp_iso_place.
 */
void sp_iso_block(const sp_iso_block_t *b);

/*
 * sp_iso_place - the place of x, y, z on the picture of the world, by
 * sp_iso.view.
 *   MMU: none. Calls: none.
 */
void sp_iso_place(int16_t x, int16_t y, int16_t z, int16_t *across, int16_t *down);

#endif
