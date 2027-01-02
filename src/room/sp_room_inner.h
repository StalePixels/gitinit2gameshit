#ifndef SP_ROOM_INNER_H
#define SP_ROOM_INNER_H

/* What the files of this folder share. A program does not include it. */

#include <arch/zxn.h>
#include "room/room.h"
#include "mem/mem.h"

/* While the engine draws:
 *   MMU0         a page of the picture that is drawn on
 *   MMU1         the same page of the clean picture
 *   MMU2, MMU3   a figure, the room's data or the work pages */
#define SP_ROOM_TO     0x0000
#define SP_ROOM_FROM   0x2000
#define SP_ROOM_DATA   0x4000

#define SP_ROOM_KEEP   uint8_t old2 = ZXN_READ_MMU2(), old3 = ZXN_READ_MMU3()
#define SP_ROOM_BACK_  ZXN_WRITE_MMU2(old2); ZXN_WRITE_MMU3(old3)
#define SP_ROOM_MAP(page)  ZXN_WRITE_MMU2(page); ZXN_WRITE_MMU3((uint8_t)((page) + 1))

/* --- in main memory: sp_room_state.c --------------------------------------*/

extern volatile uint8_t sp_room_ready;      /* 1: a picture waits for the interrupt */
extern volatile uint8_t sp_room_next;       /* and its bank */
extern volatile uint8_t sp_room_pressed;    /* buttons of the last press */
extern volatile int16_t sp_room_press_x;
extern volatile uint8_t sp_room_press_y;

/* --- the data, docs/room.md "The data" ------------------------------------*/

typedef struct {
    uint8_t page;           /* from the first page of the data */
    uint16_t ofs;           /* in that page */
    uint8_t w, h;
    uint8_t left, up;       /* from the top left pixel to the place of the picture */
    uint8_t spare;
} sp_room_pic_t;

typedef struct {
    uint8_t top, last;      /* rows of the room */
    uint8_t shapes, parts;
    uint16_t shapes_at, parts_at, walk_at;
} sp_room_data_t;

typedef struct {
    uint8_t name;
    uint8_t on;
    uint8_t base;           /* 0: behind everybody */
    uint8_t y, h;
    int16_t x;
    uint16_t w;
    uint16_t mask_at;       /* 0: the whole rectangle */
} sp_room_shape_t;

typedef struct {
    sp_room_pic_t pic;
    int16_t x;
    uint8_t y;
    uint8_t spare;
} sp_room_part_t;

typedef struct {
    uint16_t steps_at;
    uint8_t count;
    uint8_t flags;          /* SP_ROOM_MOVE_* */
} sp_room_move_t;

#define SP_ROOM_MOVE_MIRROR  0x01
#define SP_ROOM_MOVE_REPEAT  0x02

typedef struct {
    uint8_t pic;
    uint8_t passes;
} sp_room_step_t;

typedef struct {
    uint16_t pics_at;
    uint8_t moves, spare;
    sp_room_move_t move[4];     /* action * 4 + facing, as many as the figure has */
} sp_room_figure_t;

#define sp_room_data         ((const sp_room_data_t *)SP_PTR(SP_ROOM_DATA))
#define sp_room_figure       ((const sp_room_figure_t *)SP_PTR(SP_ROOM_DATA))
#define SP_ROOM_AT(type, at) ((type *)SP_PTR(SP_ROOM_DATA + (at)))

/* --- the work pages, in MMU2 and MMU3 -------------------------------------*/

/* Two maps with a byte for each cell of 8x4 pixels: 64 in a row, of which 40
 * are on the screen, and 64 rows, with a row that is blocked before and after.
 * In the first, a cell where somebody can stand is 0xFF and the others are 0.
 * In the second, a cell that the search has reached has its distance. */
#define SP_ROOM_MAP_BYTES  (64 * 66)
#define SP_ROOM_WALK_ALL   0x4000
#define SP_ROOM_WALK_MAP   0x4040
#define SP_ROOM_FAR_ALL    0x6000
#define SP_ROOM_FAR_MAP    0x6040
#define SP_ROOM_QUEUES     0x5080       /* three, SP_ROOM_QUEUE bytes each */
#define SP_ROOM_QUEUE      0x0500
#define SP_ROOM_TRACE      0x7080       /* the cells of a path, from its end */

#define SP_ROOM_CELL(map, x, y) \
    SP_PTR((map) + ((uint16_t)((y) & 0xFC) << 4) + (uint8_t)((uint16_t)(x) >> 3))

/* --- in the bank ----------------------------------------------------------*/

/* A rectangle, with its edges inside it. */
typedef struct {
    int16_t x0, x1;
    uint8_t y0, y1;
} sp_room_box_t;

/* A character as it is drawn. */
typedef struct {
    uint8_t on;             /* 0: not on the screen */
    uint8_t mirror;
    uint8_t page;           /* of the picture */
    uint16_t ofs;
    uint8_t w, h;
    int16_t x;              /* of the top left pixel */
    int16_t y;
    uint8_t feet;
    sp_room_box_t box;      /* the part inside the room */
} sp_room_drawn_t;

/* The path of a character. */
typedef struct {
    int16_t x[SP_ROOM_POINTS];      /* the corners */
    uint8_t y[SP_ROOM_POINTS];
    uint8_t count, at;
    uint8_t more;                   /* 1: the path goes on after the last corner, to goal */
    int16_t goal_x;
    uint8_t goal_y;
    uint16_t passes, left;          /* of the straight line that it is on */
    int16_t step_x, step_y;         /* in each pass */
    uint16_t part_x, part_y;        /* and this, in parts of `passes` */
    uint16_t sum_x, sum_y;
} sp_room_way_t;

extern sp_room_box_t sp_room_edge;          /* the rows and columns of the room */
extern sp_room_way_t sp_room_ways[SP_ROOM_CAST];

/* What a picture that shows is missing. */
typedef struct {
    sp_room_drawn_t drawn[SP_ROOM_CAST];
    sp_room_box_t changes[SP_ROOM_CHANGES];
    uint8_t changes_n;
    uint8_t stale;                          /* 1: everything */
} sp_room_side_t;

extern sp_room_side_t sp_room_sides[2];
extern uint8_t sp_room_side;                /* the one that is drawn next */
extern uint8_t sp_room_page;                /* the first 8K page of the picture to draw on */

/* sp_room_change - a rectangle of the clean picture is new. */
void sp_room_change(const sp_room_box_t *b) __z88dk_fastcall;

/* sp_room_cut - a to what it shares with b. Returns 0 when that is nothing. */
uint8_t sp_room_cut(sp_room_box_t *a, const sp_room_box_t *b);

/* sp_room_look - how character n is drawn now. MMU2 and MMU3: its figure,
 * not put back. */
void sp_room_look(uint8_t n, sp_room_drawn_t *d);

/* sp_room_copy - the rectangle from the clean picture. MMU0 and MMU1. */
void sp_room_copy(const sp_room_box_t *b) __z88dk_fastcall;

/* sp_room_paint - a picture, in MMU2 and MMU3, at d->x, d->y, inside d->box.
 * MMU0. */
void sp_room_paint(const sp_room_drawn_t *d) __z88dk_fastcall;

/* sp_room_cover - the pixels of a shape inside the rectangle, from the clean
 * picture. MMU2 and MMU3 have the room's data. MMU0 and MMU1. */
void sp_room_cover(const sp_room_shape_t *s, const sp_room_box_t *b);

/* sp_room_order - the characters from back to front, for the picture. */
extern uint8_t sp_room_order[SP_ROOM_CAST];

/* The steps of sp_room_picture. */
void sp_room_find(void);
void sp_room_erase(void);
void sp_room_draw(void);

/* sp_room_near - the place nearest to x, y with a cell of the map that is
 * neither 0 nor `skip`: sp_room_near_x, _y and _cell. Returns 0 when there is
 * none. The work pages are in MMU2 and MMU3, as for the next two. */
uint8_t sp_room_near(int16_t x, uint8_t y, uint16_t map, uint8_t skip);
extern int16_t sp_room_near_x;
extern uint8_t sp_room_near_y;
extern uint8_t *sp_room_near_cell;
extern uint8_t sp_room_rows[64];            /* not 0: the row has a cell where somebody can stand */

/* sp_room_sees - 1 when the straight line between two places has only cells
 * where somebody can stand. */
uint8_t sp_room_sees(int16_t x0, uint8_t y0, int16_t x1, uint8_t y1);

/* sp_room_search - the distance of each cell from `from`, in the second map,
 * until `to` has one or there are no more. from counts as 1. */
void sp_room_search(uint8_t *from, uint8_t *to);

/* sp_room_leg - begin the straight line to corner way->at. */
void sp_room_leg(uint8_t n);

#endif
