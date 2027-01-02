# iso3d

An isometric view for games: blocks on Layer 2, and things that move on hardware sprites. A scene is fixed, such as a room, or it scrolls over a map.

```c
#include "iso3d/iso3d.h"
```

Compile with `-I` set to this repo's `src/` folder. To get a project that runs, use [`sp.py new NAME --iso3d`](tools.md#sppy-new), or [`sp.py add --iso3d`](tools.md#sppy-add) in a project that you have.

The program has the world and the rules. The engine draws: it puts the blocks in order from back to front, shows each mover between its last place and its new one, and takes the pixels that a nearer block hides out of the mover's patterns. It knows no map format. It has no collisions, no movement rules, and no way from a place on the screen to a place in the world.

It is for a NEX only. In a dot command, `iso3d.h` stops the build with `#error`. It works on core 3.01 and later, with Layer 2 in 256x192 mode. Run the CPU at 28 MHz.

## How a program uses it

```c
/* once */
sp_clock_start(iso_interrupt);      /* the handler calls sp_clock_frame and sp_iso_show */
/* fill sp_iso, then */
sp_iso_start();
sp_iso_scene();                     /* or sp_iso_scroll() */
sp_iso_pass();
sp_iso_picture(0);
sp_pass_start(&pass, 12);           /* 25 runs of the rules in a second */

for (;;) {
    for (n = sp_pass_step(&pass, sp_iso_wait()); n; --n) {
        rules();                    /* moves the movers */
        sp_iso_pass();
    }
    sp_iso_picture(sp_pass_part(&pass));
}
```

- **A pass** is one run of the rules. They change `x`, `y`, `z`, `pic`, `flags` and `palette` of the movers, and `sp_iso_pass` takes them.
- **A picture** is one frame of the display. `sp_iso_picture` makes it for a part of the way from the last places to the new ones, so the movers go smoothly at any rate of passes. See [clock.md](clock.md) for `sp_pass_step` and `sp_pass_part`.
- **Two pictures can wait** for their frame. So one picture can take longer than a frame, and the display still gets a new one in each, as long as the mean is less than a frame.
- **`sp_iso_wait` takes the place of `sp_clock_wait`.** It waits for room, not for a frame, and returns how many frames the next picture moves the time on.

## The bank and the RAM

The engine links in one 16K bank. One command brings all of it, with the library functions that it calls:

```
sp.py bank add iso 19
sp.py lib add sp_iso_start iso
```

`sp_iso_show`, `sp_iso_wait` and the shared state go in main memory by themselves. Call every other function with the bank mapped: from code in the bank, or through `sp_far16` ([mem.md](mem.md)).

These must be in the same bank, or in main memory, because the engine reads or calls them: the `blocks` function, the `before` function, and the table of pictures `sp_iso.pics`. The movers must be in main memory. The rules can be in any bank.

| RAM | Set with | What is there |
|---|---|---|
| One 16K bank | `sp.py bank add` | The code |
| Three 16K banks in a row | `sp_iso.bank[0]` | A Layer 2 picture. Bank 9 is where a NEX starts with Layer 2 |
| Three 16K banks in a row | `sp_iso.bank[1]` | The other one |
| One 8K page | `sp_iso.work` | The engine's tables |
| 8K pages | `sp_iso_pic_t.page` | The pixels of your pictures |

A fixed scene draws on the picture that does not show, and then shows it. A scrolling scene stays on one of them, and uses the other when the window jumps.

| MMU slot | |
|---|---|
| 0, 1 | The engine maps pictures and Layer 2 there, and puts the slots back before it returns |
| 2 | The work page. The interrupt maps it too, and puts the slot back |
| 3 | Never changed. The `blocks` function can map a map there |
| 4, 5 | Main memory |
| 6, 7 | The engine's bank |

## The projection

`sp_iso.view` has the numbers:

```
across = (x * xx + y * xy) >> shift
down   = (x * yx + y * yy - z * yz) >> shift
depth  =  x * dx + y * dy + z * dz
```

`across` and `down` are a place on the picture of the world: one large picture of everything, in pixels, with world place 0, 0, 0 at pixel 0, 0. `z` goes up. Places on it can be below 0. Each sum must fit in an `int16_t`.

For cells of 32x16 pixels and 16 units, with a height of one pixel for each unit:

```c
static const sp_iso_view_t view = { 2, -2, 1, 1, 2, 1, 1, 1, 1 };
/* across = x - y, down = (x + y) / 2 - z, depth = x + y + z */
```

In a scrolling scene, `across` must be from -16000 to 16000 and `down` from -15000 to 16000.

## Pictures

An `sp_iso_pic_t` says where the pixels are and how they lie round the place of the thing:

| Field | |
|---|---|
| `page`, `ofs` | The 8K page, and the first byte in it. The picture must not go over the end of the page |
| `w`, `h` | Its size in pixels |
| `left`, `up` | From the projected place to the top left pixel. Both are mostly below 0 |

There is a byte for each pixel, in rows from the top. `SP_ISO_CLEAR` (0xE3) is a clear pixel. [`sp.py gfx sprites IMAGE --cell WxH --palette none`](gfx.md#sppy-gfx-sprites) writes an image with pictures of one size in this form.

- A block's picture can have any size up to 255x255 that fits in a page. Its bytes are Layer 2 colours.
- A mover's picture has at most 32x48 pixels, and its number is below `SP_ISO_MOVER_PICS`. The sprites take the low 4 bits of each byte, with `palette` of the mover for the other 4. So colour 3 of the 16 is clear, and 0 to 2 and 4 to 15 are for use.
- With `SP_ISO_MIRROR`, a picture is turned from right to left inside its own rectangle. `left` stays the same.

With the view above, a block of 16x16x16 units is a picture of 32x32 pixels: a top of 32x16 and two sides of 16 rows. The place of the block is its corner with the smallest x, y and z. It projects to the topmost point of the floor of the cell, which is pixel 16, 16 of the picture, so `left` and `up` are -16. A floor tile of 32x16 has `left` -16 and `up` 0. A figure 24 pixels wide and 32 high with its feet in the middle of a cell has `left` -12, and `up` -20: the middle of the cell is 8 pixels below its topmost point, and the feet end 4 pixels below the middle.

## Blocks

Blocks are the still things. The program gives them through its `blocks` function, which the engine calls with a rectangle of the picture of the world:

```c
static void room_blocks(int16_t x, int16_t y, uint16_t w, uint16_t h)
{
    uint8_t n;

    (void)x; (void)y; (void)w; (void)h;
    for (n = 0; n != blocks_n; ++n)
        sp_iso_block(&blocks[n]);
}
```

It calls `sp_iso_block` for each block that can touch the rectangle, in any order. A block outside does no harm, and costs a little time. So a room gives its whole list. A map works out the cells. The function can map pages in MMU slots 0, 1 and 3. It puts slot 3 back if the rest of the program needs it.

In a fixed scene, the engine asks once for the scene and once for each picture with a redraw, for the whole window. In a scrolling one, it asks for each strip that comes in, and for the surroundings of each mover that has moved. So a map's `blocks` function must be quick.

- **`SP_ISO_FLOOR`** in `flags`: the block is drawn before all others, and never hides a mover. Use it for the ground. Without it, the floor of the next cell can take the feet of a mover.
- Blocks of the same depth are drawn in the order that they come. With `dx`, `dy` and `dz` all 0, the program's order is the order.
- Bits 2 to 7 of `flags` are the program's.

[`sp.py gfx iso3d`](gfx.md#sppy-gfx-iso3d) makes blocks in this form from a map that you edit in Tiled.

### A map

With the view above, column - row of a cell is its place across in steps of 16 pixels, and column + row its place down in steps of 8. So the cells that can touch a rectangle are in lines:

```c
#define HIGH 32                     /* pixels of the highest block over the floor */

static void map_blocks(int16_t x, int16_t y, uint16_t w, uint16_t h)
{
    int8_t first = (int8_t)((x - 15) >> 4), last = (int8_t)((int16_t)(x + w + 15) >> 4);
    int8_t down = (int8_t)((y - 15) >> 3), end = (int8_t)((int16_t)(y + h + HIGH - 1) >> 3);
    int8_t across, column, row;

    for (; down <= end; ++down)
        for (across = first + ((first ^ down) & 1); across <= last; across += 2) {
            column = (down + across) >> 1;
            row = (down - across) >> 1;
            if ((uint8_t)column < COLUMNS && (uint8_t)row < ROWS)
                cell_blocks(column, row);           /* calls sp_iso_block for each block there */
        }
}
```

## Movers

`sp_iso.movers` is an array of `sp_iso_mover_t` in main memory, and `sp_iso.count` its length, at most `SP_ISO_MOVERS`. Its first fields are those of a block.

- A mover with `pic` `SP_ISO_NONE` does not show.
- When a mover shows for the first time, or goes more than `SP_ISO_JUMP` pixels across or down in a pass, it is at its new place at once.
- A new `pic`, `flags` or `palette` shows from the start of the pass.
- A mover is an index in the array. Keep each thing at its index while it shows: the engine compares index n with index n of the last pass.

Movers have no shadow and no parts. A figure with a shadow is two movers.

## What is in front

Without a `before` function, the larger depth is nearer. When the depths are the same, the mover is in front of the block, and of two movers the one with the higher index is in front.

One number for each thing is right when all blocks have the same size and the movers are not larger. Give a block and a mover the same point of reference: with a block's place at its far corner, a mover's `x` and `y` are those of the far corner of the cell that it stands in, and `left` and `up` bring its feet to the middle.

A mover that stands on a block needs care. With `dz` 1, a mover at z 16 that is at the far edge of the block can have a smaller depth than the block. A larger `dz`, for example 2, puts what is higher in front, and then a tall pile hides what stands beside it in front. With `dz` 0, height does not count: a thing that rises from the ground, such as smoke or a note of music, stays behind what was in front of it. That is right when everybody stands on the ground. Things with the same `x` and `y` are then drawn in the order of the list. Give the same numbers to `--depth` of `sp.py gfx iso3d`.

When no numbers fit, or blocks have different sizes, write a `before` function:

```c
/* 1 when a is drawn before b, so that b hides a. Blocks are 16 units each way, movers 8 high. */
static uint8_t before(const sp_iso_mover_t *a, const sp_iso_block_t *b)
{
    if (b->z >= a->z + 8)
        return 1;                       /* b is above a */
    if (a->z >= b->z + 16)
        return 0;                       /* a is above b */
    return a->x + a->y < b->x + b->y;
}
```

The engine calls it for a mover and a block that overlap on the screen, and for pairs of movers. For movers, `b` points to the other mover through the fields that the two types share, so the sizes of the two can be told apart by `pic` only. The order of the blocks themselves always comes from the depth.

Between two passes, the first half of the way has what was in front at the last place, and the second half what is in front at the new one.

## A fixed scene

Set the window, `win_x`, `win_y`, `win_w` and `win_h`, in pixels of the screen, and `cam_x` and `cam_y`, the pixel of the picture of the world at its top left. Then call `sp_iso_scene`. The window can be the whole screen, 256x192. The whole window can have at most `SP_ISO_BLOCKS` blocks, floor included.

The sprites are cut off at the window. Layer 2 is not, so a panel can be beside it. Draw the panel on both pictures, in the banks of `sp_iso.bank`: the engine never draws outside the window.

When a block goes, comes or changes, change the program's list, and give the rectangle that the block's picture takes to `sp_iso_redraw`:

```c
sp_iso_rect_t r;
const sp_iso_pic_t *p = &sp_iso.pics[b->pic];

sp_iso_place(b->x, b->y, b->z, &r.x, &r.y);
r.x += p->left;
r.y += p->up;
r.w = p->w;
r.h = p->h;
sp_iso_redraw(&r);
```

For a block that moves, give its old rectangle and its new one. The change shows together with the next picture of the movers. A block that is on its way all the time is better as a mover.

For another room, change the lists and call `sp_iso_scene` again, then `sp_iso_pass` and `sp_iso_picture(0)`. The old room shows until the new one is complete.

## A scrolling scene

Set the window and `cam_x`, `cam_y`, and call `sp_iso_scroll`. The rules then move `cam_x` and `cam_y`, and `sp_iso_pass` takes them with the movers:

```c
sp_iso_place(hero->x, hero->y, hero->z, &x, &y);
sp_iso.cam_x = x - 112;                 /* the hero stays in the middle of 224x160 */
sp_iso.cam_y = y - 80;
```

- `win_w` is at most 240 and `win_h` at most 176. In one pass, the window can go `(248 - win_w) / 2` pixels across and `(184 - win_h) / 2` down. A window of 224x160 can go 12 each way.
- When it goes further, the whole window is drawn on the other Layer 2 picture, which takes several frames, and then shows at once. The same happens when the program is late and the window has gone too far since the picture that shows.
- Layer 2 outside the window is cut off, because strips of the map come in there. A panel goes on the tilemap or the ULA screen. Switch the ULA off, or make it black, when it has nothing to show.
- An area of 128x64 pixels, a column of 16x192 and a row of 256x16 can each touch at most `SP_ISO_BLOCKS` blocks.
- `sp_iso_redraw` draws on the picture that shows. So a change can show some frames before the movers of the same pass.

## The layers and the colours

The program sets these:

```c
sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU);      /* sprites over Layer 2 */
sp_l2_show();
```

Do not set bit 6 of that register, sprite 0 on top: the engine sends the nearest mover last.

Layer 2 colours are in the first Layer 2 palette, and the movers' in the first sprite palette, entry `palette * 16 + colour`. Layer 2 does not show an entry that has the global transparent colour, NextReg 0x14, so give `sp_iso.back` another one.

The engine has all 128 sprites and all of the pattern RAM. Nothing else can use them while it runs.

## Limits

| | |
|---|---|
| Movers | `SP_ISO_MOVERS`, 16 |
| Blocks in a fixed scene | `SP_ISO_BLOCKS`, 128 |
| Blocks that can hide one mover at a time | `SP_ISO_COVERS`, 10 |
| Rectangles for one picture | `SP_ISO_RECTS`, 8. With more, the whole window is drawn |
| Patterns | 128. A mover of 32x48 that is partly hidden and moves takes up to 18, and the pictures of the others 6 each |

When a limit is passed, something is left out and a bit of `sp_iso.lost` is set: `SP_ISO_LOST_BLOCKS`, `SP_ISO_LOST_COVERS` or `SP_ISO_LOST_PATTERNS`. Look at it while you make a game. It stays set until the program sets it to 0.

### Speed

What costs time:

- a mover that is partly hidden, for each picture in which it has moved by a pixel. Only the tiles of 16x16 that something touches are made again;
- a mover that has moved in a pass, for the search for what is in front. It is longer in a map;
- a strip of a map that comes in, every 8 pixels. When there is time, the engine draws strips before they show, one for each picture;
- the first redraw after `sp_iso_scene`, which copies the whole window to the other Layer 2 picture first.

So the size of a mover's picture matters in steps of 16 pixels. A picture of 24x16 is two tiles, and one of 24x17 is four. Fewer passes in a second cost less too, and the picture still moves in every frame.

A window that goes fast needs many strips. The pictures stay right, and fewer frames have a new one.

A mover that rests, and one with nothing in front of it, cost little.

To see whether a program keeps up, add up what `sp_iso_wait` returns above 1: those are frames that showed the picture before again.

## A complete program

`src/main.c`, in main memory:

```c
#include <arch/zxn.h>
#include "iso3d/iso3d.h"
#include "clock/clock.h"
#include "mem/mem.h"

#define VIEW_PAGE (19 * 2)              /* the first 8K page of bank 19 */

sp_iso_mover_t movers[1];
void *view_start(void);
void *view_frame(void);

static void interrupt(void)
{
    sp_clock_frame();
    sp_iso_show();
}

int main(void)
{
    ZXN_NEXTREG(REG_TURBO_MODE, 3);     /* 28 MHz */
    sp_clock_start(interrupt);
    sp_far16(view_start, VIEW_PAGE);
    for (;;)
        sp_far16(view_frame, VIEW_PAGE);
}
```

`src/iso/view.c`, in the bank, with a name in `src/iso/iso.lst`:

```c
#include <string.h>
#include <arch/zxn.h>
#include "iso3d/iso3d.h"
#include "clock/clock.h"
#include "layer2/layer2.h"
#include "mem/mem.h"
#include "sprite/sprite.h"

#define ART_PAGE 25

extern sp_iso_mover_t movers[1];
static sp_pass_t pass;
static int8_t step;

enum { TILE, POST, BALL };
static const sp_iso_pic_t pics[] = {
    { ART_PAGE, 0, 32, 16, -16, 0 },
    { ART_PAGE, 512, 16, 24, -8, -12 },
    { ART_PAGE, 896, 16, 16, -8, -4 },
};

/* Two posts on a floor of 4 x 4 cells. */
static void blocks(int16_t x, int16_t y, uint16_t w, uint16_t h)
{
    static sp_iso_block_t b;

    (void)x; (void)y; (void)w; (void)h;
    b.z = 0;
    b.pic = TILE;
    b.flags = SP_ISO_FLOOR;
    for (b.x = 0; b.x != 64; b.x += 16)
        for (b.y = 0; b.y != 64; b.y += 16)
            sp_iso_block(&b);
    b.pic = POST;
    b.flags = 0;
    b.x = 16;
    b.y = 32;
    sp_iso_block(&b);
    b.x = 48;
    sp_iso_block(&b);
}

static void art(void)
{
    uint8_t y, half, old0 = ZXN_READ_MMU0();
    uint8_t *p;

    ZXN_WRITE_MMU0(ART_PAGE);
    p = SP_PTR(0);                      /* after the page is there */
    memset(p, SP_ISO_CLEAR, 1152);
    for (y = 0; y != 16; ++y) {
        half = (y < 8 ? y + 1 : 16 - y) << 1;
        memset(p + 32 * y + 16 - half, 0x51, half << 1);        /* the tile */
        half = y < 8 ? y + 1 : 16 - y;
        memset(p + 896 + 16 * y + 8 - half, 0x0C, half << 1);   /* the ball: colour 12 */
    }
    for (y = 0; y != 24; ++y)
        memset(p + 512 + 16 * y + 4, 0xB0, 8);                  /* the post */
    ZXN_WRITE_MMU0(old0);
}

void *view_start(void)
{
    static const sp_iso_view_t view = { 2, -2, 1, 1, 2, 1, 1, 1, 1 };

    art();
    sp_iso.view = view;
    sp_iso.pics = pics;
    sp_iso.blocks = blocks;
    sp_iso.before = 0;
    sp_iso.movers = movers;
    sp_iso.count = 1;
    sp_iso.win_x = sp_iso.win_y = 0;
    sp_iso.win_w = 256;
    sp_iso.win_h = 192;
    sp_iso.cam_x = -128;                /* cell 0, 0 is at 128, 64 */
    sp_iso.cam_y = -64;
    sp_iso.back = 0;
    sp_iso.bank[0] = 9;
    sp_iso.bank[1] = 16;
    sp_iso.work = 24;
    movers[0].y = 16;                   /* behind the posts */
    movers[0].pic = BALL;
    step = 2;

    sp_iso_start();
    sp_iso_scene();
    sp_iso_pass();
    sp_iso_picture(0);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU);
    sp_l2_show();
    sp_pass_start(&pass, 12);
    return 0;
}

void *view_frame(void)
{
    uint8_t n;

    for (n = sp_pass_step(&pass, sp_iso_wait()); n; --n) {
        movers[0].x += step;
        if (movers[0].x == 0 || movers[0].x == 48)
            step = -step;
        sp_iso_pass();
    }
    sp_iso_picture(sp_pass_part(&pass));
    return 0;
}
```

The library functions:

```
sp.py bank add iso 19
sp.py lib add sp_iso_start iso
sp.py lib add sp_clock_start main
sp.py lib add sp_pass_start main
sp.py lib add sp_pass_step main
sp.py lib add sp_pass_part main
sp.py lib add sp_far16 main
sp.py lib add sp_spr_layers_set iso
sp.py lib add sp_l2_show iso
```

## In a desktop build

The folder follows the [rules for the source](desktop.md#rules-for-the-source), and each assembly routine has its C form.

## Checks and the caller

No argument is checked, and no field of `sp_iso`. A picture number outside the table, a picture that goes over the end of its page, or a mover's picture larger than 32x48 draws wrong pixels or writes over the work page.

`sp_iso_scene`, `sp_iso_scroll`, `sp_iso_picture` and `sp_iso_wait` need interrupts on, and the handler must call `sp_iso_show`: they wait for it. `sp_iso_picture` and `sp_iso_wait` turn interrupts on when they return.

The files with a name that is not below are parts of the engine. Do not call them.

## sp_iso_state

```c
extern sp_iso_t sp_iso;
```

The settings of the engine, which the program writes, and what the engine shares with the interrupt. It is not a function: `sp_iso_start` brings it.

| Field | Written before | |
|---|---|---|
| `bank`, `work` | `sp_iso_start` | The RAM |
| `pics` | `sp_iso_start` | The table of pictures |
| `view`, `blocks`, `before` | `sp_iso_scene`, `sp_iso_scroll` | The world. `before` can be 0 |
| `win_x`, `win_y`, `win_w`, `win_h`, `back` | the same | The window and its background colour |
| `cam_x`, `cam_y` | the same. In a scrolling scene also `sp_iso_pass` | The place of the window |
| `movers`, `count` | the same. `count` can change before any `sp_iso_pass` | The things that move |
| `lost` | | Bits of what was left out |

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.5.0`

## sp_iso_start

```c
void sp_iso_start(void);
```

Starts the engine: Layer 2 in 256x192 mode at `sp_iso.bank[0]` with no scroll, all sprites hidden, colour 3 of the sprites clear, and the tables empty. It does not draw, and does not write a palette, the layer order or the port that shows Layer 2.

Call it once, after the fields `pics`, `bank` and `work` are set. Call it again when the pixels of a mover's picture change, because the pattern RAM has the old ones.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slot 2, and puts it back. NextRegs 0x12, 0x16, 0x17, 0x4B and 0x70, and ports 0x303B and 0x57. The interrupt state is put back.

**Calls** none to add: its list, `sp_iso_start.lst`, brings the whole engine and the library functions that it calls.

**Since** `0.5.0`

## sp_iso_scene

```c
void sp_iso_scene(void);
```

Draws a fixed scene on the Layer 2 picture that does not show. The next `sp_iso_picture` shows it. Until then the display stays as it is. See "A fixed scene" above.

Every mover starts again: the next `sp_iso_pass` puts it at its new place at once.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slots 0, 1 and 2, and puts them back.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`

## sp_iso_scroll

```c
void sp_iso_scroll(void);
```

As `sp_iso_scene`, for a scene that scrolls. See "A scrolling scene" above.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slots 0, 1 and 2, and puts them back.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`

## sp_iso_redraw

```c
void sp_iso_redraw(const sp_iso_rect_t *r);
```

Draws a part of the scene again with the next picture, because blocks there have changed. It only keeps the rectangle; `sp_iso_picture` does the work.

**Arguments**
- `r`: `x`, `y`, `w` and `h` in pixels of the picture of the world. The function copies it. The parts outside the window are left out.

**Returns** nothing.

**Changes** nothing.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`

## sp_iso_pass

```c
void sp_iso_pass(void);
```

Takes what the rules have set: the movers, and in a scrolling scene `cam_x` and `cam_y`. What they had is now the last place. Call it once after each run of the rules. The next `sp_iso_picture` finds what is in front of each mover, once, also after several passes.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slot 2, and puts it back.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`

## sp_iso_picture

```c
void sp_iso_picture(uint8_t part);
```

Makes the next picture, for `sp_iso_show`. With two pictures waiting, it first waits until one is shown. Before the first `sp_iso_scene` or `sp_iso_scroll` it does nothing.

**Arguments**
- `part`: how far the movers and the window are, in parts of 256 from the last place to the new one. 0 is the last place. `sp_pass_part` returns it.

**Returns** nothing.

**Changes** MMU slots 0, 1 and 2, and puts them back. Port 0x303B and the pattern port 0x5B. Interrupts are off while each pattern is sent, and on at the end.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`

## sp_iso_wait

```c
uint8_t sp_iso_wait(void);
```

Waits until fewer than two pictures wait, so that `sp_iso_picture` can start at once.

**Arguments** none.

**Returns** the frames that the next picture moves the time on, for `sp_pass_step`: 1, and 1 more for each frame since the last call that had no new picture. At most 255.

**Changes** nothing. Interrupts are on at the end.

**Links in** main memory.

**Calls** `sp_iso_state`.

**Since** `0.5.0`

## sp_iso_show

```c
void sp_iso_show(void);
```

Shows the next picture that waits: Layer 2, its scroll, and the sprites. When none waits, it counts the frame for `sp_iso_wait`. Call it from the frame interrupt, once in each frame, and from nowhere else.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slot 2, and puts it back. NextRegs 0x12, 0x16 and 0x17, for a new scene 0x18, 0x19 and 0x1C, and ports 0x243B, 0x303B and 0x57. `sp_irq_isr`, which `sp_clock_start` and `sp_irq_im2_on` install, puts port 0x243B back.

**Links in** main memory.

**Calls** `sp_iso_state`, `sp_spr_list_send`.

**Since** `0.5.0`

## sp_iso_block

```c
void sp_iso_block(const sp_iso_block_t *b);
```

Gives the engine one block. Only the program's `blocks` function calls it.

**Arguments**
- `b`: the block. The function copies it, so the next one can be in the same place. It must not be in MMU slot 2.

**Returns** nothing.

**Changes** nothing.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`

## sp_iso_place

```c
void sp_iso_place(int16_t x, int16_t y, int16_t z, int16_t *across, int16_t *down);
```

The place of a point of the world on the picture of the world, by `sp_iso.view`.

**Arguments**
- `x`, `y`, `z`: the point, in world units.
- `across`, `down`: where the pixel goes.

**Returns** nothing. The result is in `*across` and `*down`.

**Changes** nothing.

**Calls** none to add: `sp_iso_start` brings this function and what it calls.

**Since** `0.5.0`
