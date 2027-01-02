#ifndef SP_ISO_INNER_H
#define SP_ISO_INNER_H

/* What the files of this folder share. A program does not include it. */

#include <arch/zxn.h>
#include "iso3d/iso3d.h"
#include "mem/mem.h"
#include "sprite/sprite.h"

/* --- in main memory: sp_iso_state.c ---------------------------------------*/

#define SP_ISO_LISTS 3          /* one shows, two can wait */

/* What the interrupt needs of a picture, next to its list of sprites. */
typedef struct {
    int16_t cam_x, cam_y;
    uint8_t bank;               /* of Layer 2 */
    uint8_t scroll_x, scroll_y;
    uint8_t clip;               /* 1: the window changes with this picture */
} sp_iso_frame_t;

extern sp_iso_frame_t sp_iso_frames[SP_ISO_LISTS];
extern uint8_t sp_iso_in;               /* the picture that is made next */
extern volatile uint8_t sp_iso_out;     /* the picture that shows next */
extern volatile uint8_t sp_iso_ready;   /* pictures that wait */
extern volatile uint8_t sp_iso_missed;  /* frames with no new picture since the last sp_iso_wait */
extern volatile uint8_t sp_iso_shown;   /* the Layer 2 bank that shows */
extern uint8_t sp_iso_on;               /* 1: the scene has had its first picture */
extern uint8_t sp_iso_mode;             /* SP_ISO_MODE_* */
extern uint8_t sp_iso_due;              /* 1: a pass that no picture has taken yet */
extern sp_iso_rect_t sp_iso_rects[SP_ISO_RECTS];
extern uint8_t sp_iso_rects_n;          /* SP_ISO_RECTS + 1: everything */

#define SP_ISO_MODE_NONE    0
#define SP_ISO_MODE_FIXED   1
#define SP_ISO_MODE_SCROLL  2

/* --- the work page, in MMU2 -----------------------------------------------*/

#define SP_ISO_CELL    0x4000   /* 48 rows of 32 pixels */
#define SP_ISO_SPRITES 0x4600   /* SP_ISO_LISTS lists, SP_ISO_LIST_SIZE apart */
#define SP_ISO_PLACES  0x4BB8   /* a byte for each tile of the pattern cache */
#define SP_ISO_ITEMS   0x4F80   /* SP_ISO_BLOCKS of sp_iso_item_t */
#define SP_ISO_ORDER   0x5780   /* their numbers, from back to front */
#define SP_ISO_FRONTS  0x5800   /* SP_ISO_COVERS of sp_iso_cover_t for each mover */
#define SP_ISO_MINE    0x5BC0   /* SP_ISO_MOVERS of sp_iso_mine_t */
#define SP_ISO_CACHE   0x5E68   /* sp_spr_cache_t */

/* Every mover has at most 6 sprites, so the end of an sp_spr_list_t has no
 * use, and the next list begins there. */
#define SP_ISO_LIST_SIZE  488

/* A block that the program gave. */
typedef struct {
    sp_iso_block_t b;
    int16_t x, y;               /* its top left pixel on the picture of the world */
    int16_t depth;
    uint8_t w, h;
} sp_iso_item_t;

#define SP_ISO_FLOOR_DEPTH (-32767 - 1)

/* A block that can be in front of a mover. */
typedef struct {
    int16_t x, y;
    uint8_t pic;
    uint8_t flags;              /* SP_ISO_MIRROR, and the two below */
} sp_iso_cover_t;

#define SP_ISO_FRONT_OLD  0x10  /* in front of the mover at its last place */
#define SP_ISO_FRONT_NEW  0x20  /* and at its new one */

#define SP_ISO_LIST(n)    ((sp_spr_list_t *)SP_PTR(SP_ISO_SPRITES + (uint16_t)(n) * SP_ISO_LIST_SIZE))
#define SP_ISO_ITEM(n)    ((sp_iso_item_t *)SP_PTR(SP_ISO_ITEMS) + (n))
#define SP_ISO_COVER(m)   ((sp_iso_cover_t *)SP_PTR(SP_ISO_FRONTS) + (uint16_t)(m) * SP_ISO_COVERS)

/* A mover as the engine keeps it. */
typedef struct {
    sp_iso_mover_t was, now;
    int16_t from_x, from_y, to_x, to_y;     /* its places on the picture of the world */
    int16_t depth[2];           /* last, new */
    uint8_t find;               /* 1: what is in front of it is not known */
    uint8_t covers;
    uint8_t cut;                /* SP_ISO_FRONT_*: the patterns of generation gen are right for that
                                 * and for the rest. 0: they are not */
    uint8_t gen;
    uint8_t touched;            /* the tiles with pixels taken out, as bits */
    int16_t cut_x, cut_y;
} sp_iso_mine_t;

#define sp_iso_mine       ((sp_iso_mine_t *)SP_PTR(SP_ISO_MINE))
#define sp_iso_cache      ((sp_spr_cache_t *)SP_PTR(SP_ISO_CACHE))

/* The tiles of the cache: 6 for each picture of a mover, then for each mover
 * 3 generations of 6 with pixels taken out. A picture that shows and one that
 * waits can use two of them while the third is written. */
#define SP_ISO_TILES      6
#define SP_ISO_GENS       3
#define SP_ISO_CUT_TILES  (SP_ISO_MOVER_PICS * SP_ISO_TILES)
#define SP_ISO_TILES_ALL  (SP_ISO_CUT_TILES + SP_ISO_MOVERS * SP_ISO_GENS * SP_ISO_TILES)

/* --- in the bank ----------------------------------------------------------*/

extern uint8_t sp_iso_items_n;

/* The MMU slots that every public function puts back. */
#define SP_ISO_MMU_KEEP  uint8_t old0 = ZXN_READ_MMU0(), old1 = ZXN_READ_MMU1(), old2 = ZXN_READ_MMU2()
#define SP_ISO_MMU_BACK  ZXN_WRITE_MMU0(old0); ZXN_WRITE_MMU1(old1); ZXN_WRITE_MMU2(old2)

/* The rectangle that the blocks function was asked for, and that is painted:
 * sp_iso_x0 <= x < sp_iso_x1 on the picture of the world. */
extern int16_t sp_iso_x0, sp_iso_y0, sp_iso_x1, sp_iso_y1;
/* The pixel of the picture of the world at 0, 0 of Layer 2. */
extern int16_t sp_iso_base_x, sp_iso_base_y;
extern uint8_t sp_iso_target;           /* the first 8K page of the Layer 2 picture to draw on */
extern uint8_t sp_iso_front;            /* the one of sp_iso.bank that the next pictures show */

/* sp_iso_gather - ask the program for the blocks in the rectangle, and put
 * them in order from back to front. MMU2 has the work page. */
void sp_iso_gather(void);

/* While sp_iso_cover asks, only what can be in front of the mover counts:
 * nearer than sp_iso_low, and no floor. */
extern uint8_t sp_iso_covering;
extern int16_t sp_iso_low;

/* sp_iso_paint - draw the gathered blocks inside the rectangle. Changes MMU0
 * and MMU1. */
void sp_iso_paint(void);

/* sp_iso_fill - the rectangle in sp_iso.back. Changes MMU1. */
void sp_iso_fill(void);

/* sp_iso_background - bring the background up to date for the next picture. */
void sp_iso_background(void);

/* sp_iso_forget - no mover has a place yet, and nothing waits. MMU2 has the
 * work page. */
void sp_iso_forget(void);

/* sp_iso_ring_to - what the window can show in this pass, on Layer 2. */
void sp_iso_ring_to(void);

/* sp_iso_ring_more - one of the strips that the window does not show yet. */
void sp_iso_ring_more(void);

/* sp_iso_ring_again - a rectangle of it once more. */
void sp_iso_ring_again(const sp_iso_rect_t *r);

/* sp_iso_ring_new - the whole ring at sp_iso_cam_from_x and _y, on the Layer 2
 * picture that does not show. */
void sp_iso_ring_new(void);

/* sp_iso_ring_far - 1 when the window went further in the pass than the ring
 * has room for. */
uint8_t sp_iso_ring_far(void);

/* sp_iso_sort - the movers from back to front at their last and new places. */
void sp_iso_sort(void);
extern uint8_t (*sp_iso_orders)[SP_ISO_MOVERS];

/* sp_iso_cover - what can be in front of mover m on its way. */
void sp_iso_cover(uint8_t m);

/* sp_iso_sprites - the sprites of mover m for a part, in the list. */
void sp_iso_sprites(uint8_t m, uint8_t part, int16_t cam_x, int16_t cam_y, sp_spr_list_t *list);

/* sp_iso_between - part / 256 of the way, rounded towards `from`. */
int16_t sp_iso_between(int16_t from, int16_t to, uint8_t part);

/* sp_iso_sum - the place of sp_iso_of (x, y, z) on the picture of the world,
 * to sp_iso_at_x and sp_iso_at_y. */
extern int16_t sp_iso_of[3], sp_iso_at_x, sp_iso_at_y;
void sp_iso_sum(void) __preserves_regs(iyl,iyh);

/* sp_iso_sum_depth - the depth of sp_iso_of. */
int16_t sp_iso_sum_depth(void) __preserves_regs(iyl,iyh);

/* The window in the scrolling scene, before and after the pass. */
extern int16_t sp_iso_cam_from_x, sp_iso_cam_from_y, sp_iso_cam_to_x, sp_iso_cam_to_y;

#endif
