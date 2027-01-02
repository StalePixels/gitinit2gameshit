# room

A room seen from the side, like a stage, with characters who walk in it. The room is a painted picture on Layer 2 with 256 colours. The characters are drawn into the same picture, behind some of the scenery and in front of the rest.

```c
#include "room/room.h"
```

Compile with `-I` set to this repo's `src/` folder.

The program has the story and the rules. The engine draws the characters, moves them along a path to the place that the program asks for, plays their animations, and says what is under a point of the screen. It knows nothing about conversations, objects to carry or scripts.

It is for a NEX only. In a dot command, `room.h` stops the build with `#error`. It works on core 3.01 and later. Run the CPU at 28 MHz.

## How it works

**The screen is Layer 2 in 320x256 mode.** It is wider than 256x192 mode, so more of a painted room fits. In this mode the pixels of a screen column are next to each other in memory. A standing person is tall and narrow, so a person is a small number of long columns, and the zxnDMA copies each one in a single transfer. In 256x192 mode the rows are next to each other, and the same person would need more and shorter transfers.

**The room takes some of the rows, and the program has the others.** The room's data says which rows are the room. The engine draws characters only there. The rest is for text, buttons and a list of objects. The tilemap is over Layer 2 and is a good place for text, also for words above a character's head, because it costs nothing to take them away again.

**There are three pictures of 80K.** One is clean: the room with nobody in it. The other two take turns on the display. The engine draws on the one that does not show, and the frame interrupt then shows it. So nobody sees a half drawn character. To move a character, the engine copies the old rectangle from the clean picture and draws the character at the new place.

**Characters are drawn by the CPU and the zxnDMA, not with sprites.** A character 40 pixels wide and 90 high needs 18 sprite patterns. The pattern RAM holds 64 patterns with 256 colours, so three characters fill it, and there is no room to prepare the next step of a walk while the last one shows. A sprite also cannot go behind a part of Layer 2 with an uneven edge: the program would have to take those pixels out of the pattern and send the pattern again. On Layer 2 a character shares all the colours of the room, can have any size, and costs about the same as sending the patterns would.

**A picture of a character has only the pixels that show.** Each column is a list of runs, so the empty space round a person takes no memory and no time. No colour has to be kept free as the transparent one. A character who looks left can use the pictures of looking right, turned round while drawing, at no extra cost.

**Scenery in front of a character is a shape, not a second picture.** A shape says which pixels of the room belong to a thing, such as a table, and on which row the thing stands. A character whose feet are above that row is behind the thing. The engine draws the character, and then copies the pixels of the shape from the clean picture over it. So scenery needs no pixels of its own, and it stays right when the picture changes. The same shapes give names to the places that the player can click.

**The pointer is a hardware sprite.** The frame interrupt reads the mouse and places the sprite, so the pointer moves in every frame, however long the engine takes to draw.

**Characters have one size.** The pictures are drawn at the size that they are stored in.

## How a program uses it

```c
/* once */
/* fill sp_room, then */
sp_room_start();
sp_clock_start(interrupt);          /* the handler calls sp_clock_frame and sp_room_show */

/* for each room: load its picture and its data, then */
sp_room_put(0, 160, 190, SP_ROOM_FRONT);
sp_room_scene();

for (;;) {
    for (n = sp_pass_step(&pass, sp_clock_wait()); n; --n) {
        rules();                    /* clicks, scripts */
        sp_room_pass();
    }
    sp_room_picture();
}
```

- **A place** is a pixel of the screen, x 0 to 319 and y 0 to 255. The place of a character is between its feet.
- **A pass** is one run of the rules. `sp_room_pass` moves everybody who walks, and their animations, one pass on. With 25 passes in a second, a speed of 2 pixels is 50 pixels in a second. See [clock.md](clock.md) for `sp_pass_step`.
- **A picture** shows the characters where they are after the last pass. There is nothing between two passes, so call `sp_room_picture` once after the passes and not in every frame.

## The bank and the RAM

The engine links in one 16K bank. One command brings all of it, with the library functions that it calls:

```
sp.py bank add stage 24
sp.py lib add sp_room_start stage
```

`sp_room_show`, the settings and the characters go in main memory by themselves. Call every other function with the bank mapped: from code in the bank, or through `sp_far16` ([mem.md](mem.md)). `sp_far16` passes one argument at most. Code in another bank calls a small function in the engine's bank, which takes a pointer to the values and calls the engine.

Link the bank at the address where it runs, with a line in `zpragma.inc`. Without it, z80asm warns `integer range` for the engine's arrays:

```
#pragma output CRT_ORG_BANK_24 = 0xC000
```

| RAM | Set with | What is there |
|---|---|---|
| One 16K bank | `sp.py bank add` | The code and its variables. There is room for some of the program's own |
| Five 16K banks in a row | `sp_room.bank[0]` | A picture that shows |
| Five 16K banks in a row | `sp_room.bank[1]` | The other one |
| Ten 8K pages in a row | `sp_room.clean` | The clean picture of the room |
| One or more 8K pages in a row | `sp_room.data` | The data of the room |
| Two 8K pages in a row | `sp_room.work` | The engine's tables |
| 8K pages in a row | `figure` of each character | The pictures of a character. Two characters can share them |

| MMU slot | |
|---|---|
| 0 | The picture that the engine draws on |
| 1 | The clean picture |
| 2, 3 | A figure, the room's data, or the engine's tables |
| 4, 5 | Main memory |
| 6, 7 | The engine's bank |

Every function puts the slots back before it returns. The stack, the interrupt handler and all that it uses must be in main memory from 0x8000.

## Rules for the caller

- The frame interrupt handler must not use the zxnDMA, and must not change MMU slots without putting them back. The engine sends its DMA programs in parts with interrupts on, so that an interrupt never waits long.
- A sample of the `sound` folder keeps the zxnDMA busy for as long as it plays. Stop or pause it ([sound.md](sound.md)) before you call a function that uses the zxnDMA. The functions below say which ones do.
- NextRegs 0xCC to 0xCE must be 0, as they are after reset, so that no interrupt stops a DMA transfer half way.
- `sp_room_show` uses port 0x303B, which also chooses where a sprite pattern goes. After `sp_clock_start`, turn interrupts off while you send a pattern.
- The pointer is sprite 0. The other sprites are the program's.

The program sets the layers and the colours. The engine writes no palette:

```c
sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SUL);
sp_l2_show();
```

With `SUL`, the pointer is over the text on the tilemap, and the text is over the room. The ULA screen is in the same layer as the tilemap. Switch it off with bit 7 of NextReg 0x68, or it covers the room.

Layer 2 does not show a colour that is the global transparent colour, NextReg 0x14, so no colour in the palette may be that one. All 256 numbers are free for use in the room and in the characters. Characters who are in many rooms need the same colours in each palette, so keep a part of it for them.

## Characters

`sp_room_cast` has `SP_ROOM_CAST` characters. To bring one in, set its `figure`, `speed_x` and `speed_y`, and place it with `sp_room_put`. To take one out, set `figure` to 0.

Who has the larger `y` is in front. When two are the same, the one with the higher number is in front.

`facing` is `SP_ROOM_RIGHT`, `SP_ROOM_LEFT`, `SP_ROOM_FRONT` or `SP_ROOM_BACK`. On a path, the engine sets it from the direction of each straight line.

`action` is what the character does. `SP_ROOM_STAND` and `SP_ROOM_WALK` are the engine's, and the others, from 2, are the program's: talking, reaching for something, sitting. Start one with `sp_room_act`. For an action that does not repeat, `playing` becomes 0 when its last step has ended, and that step stays until the program starts something else.

### Walking

`sp_room_walk` finds the path, and returns at once. `sp_room_pass` then moves the character, and `walking` becomes 0 when it is there. A new `sp_room_walk` takes the place of the old one from where the character is, and the animation goes on without a jump.

The path goes only over places where the room's data lets somebody stand. When nobody can stand at the place that the program asks for, or no path goes there, the character goes to the nearest place that it can reach. So the program can pass the place of a click as it is, also when it is on a wall. A character that is itself at a place where nobody can stand, for example outside the screen, first goes in a straight line to the nearest place where it can. Characters do not go round each other.

In each pass, the character moves at most `speed_x` across and `speed_y` down, in a straight line. Both are at least 1. A smaller `speed_y` looks right when the floor is seen at a low angle.

A path that is longer than about 1000 pixels is not found. The character then goes as near as it can.

## The data

The program loads the data from files, or has it in its own banks. All numbers of two bytes have the low byte first. An offset counts from the first byte of the data that it is in.

### The picture of the room

81920 bytes, a byte for each pixel, in columns from the left and each column from the top. It is the whole screen, also the rows that are not the room. [`sp.py gfx layer2`](gfx.md#sppy-gfx-layer2) writes this form with `--mode 320x256`.

The engine changes the clean picture when `sp_room_part` is called. Load it again when the player comes back to the room, and then call `sp_room_part` for what has changed in the story.

### A picture of a thing or a character

Any size up to 255x255. First there are two bytes for each column, from the left: the offset of the column's runs from the start of this picture. Then the runs of each column:

| Byte | |
|---|---|
| 0 | How many pixels, 1 to 255. 0 ends the column |
| 1 | The row of the first one, from the top of the picture |
| 2 ... | The pixels |

The runs go from top to bottom. A list of pictures has eight bytes for each:

| Byte | |
|---|---|
| 0 | The 8K page where the picture begins, from the first page of the data |
| 1, 2 | The offset in that page, 0 to 8191 |
| 3, 4 | Width and height |
| 5, 6 | From the top left pixel to the place of the picture: how far right, and how far down. For a character, the place is between the feet |
| 7 | 0 |

The engine maps the page where a picture begins and the next one. So a picture can begin in one page and end in the next.

### A figure

All the pictures of one character, at the start of a page. The head, the steps and the list of pictures must be in the first 16K.

| Byte | |
|---|---|
| 0, 1 | The offset of the list of pictures |
| 2 | The number of moves |
| 3 | 0 |
| 4 ... | The moves, four bytes each |

Move number `action * 4 + facing` is what shows for an action in a direction. The figure has all four directions of each action.

| Byte of a move | |
|---|---|
| 0, 1 | The offset of its steps |
| 2 | The number of steps, from 1 |
| 3 | Bit 0: turn the pictures round, from right to left. Bit 1: begin again after the last step |

A step has two bytes: the number of a picture, and for how many passes it shows, from 1. Two moves can have the same steps. So the move to the left has the steps of the move to the right, and bit 0 set. A character who does not look the same from both sides has pictures of its own for the left.

### The data of a room

At the start of a page. The head, the lists and the shapes must be in the first 16K. Pictures can be after that.

| Byte | |
|---|---|
| 0, 1 | The first and the last row of the room on the screen |
| 2, 3 | How many shapes, and how many parts |
| 4, 5 | The offset of the shapes |
| 6, 7 | The offset of the parts |
| 8, 9 | The offset of the walk map |

**The walk map** has a bit for each cell of 8x4 pixels: 1 when somebody can stand there. There are 64 rows of five bytes, from the top of the screen. The left cell is in bit 7 of the first byte. To go between two cells that touch at a corner, both cells beside them must be open too.

**A shape** is a part of the room's picture, in eleven bytes:

| Byte | |
|---|---|
| 0 | Its name, 1 to 127, which `sp_room_at` returns. 0 for scenery without a name |
| 1 | 1 when it is on |
| 2 | Its base. A character with a smaller `y` is behind it. 0 for a thing that is behind everybody, such as a door. 255 for one that is in front of almost everybody |
| 3, 4 | The top row, and the height, 1 to 255 |
| 5, 6 | The left column |
| 7, 8 | The width |
| 9, 10 | The offset of its columns, or 0 when it is the whole rectangle |

Its columns have the form of a picture without the pixels: two bytes for each column with the offset of its runs, here from the start of the room's data, and then the runs with a length and a row, and 0 at the end. Two shapes can have the same name. They can lie over each other: the one with the larger base is in front, and of two with the same base, the later one.

For a thing that stands on the floor, the base is the row below the lowest pixel that touches the floor. Close the cells under it in the walk map, so that nobody walks through it.

**A part** is a piece of the picture that can change, in twelve bytes: eight as in a list of pictures, two for its left column, one for its top row, and 0. All of a part must be on the screen. `sp_room_part` draws it. To take it away again, the data has another part with the picture as it was.

## Text and the interface

The engine never draws below or above the rows of the room, except when a room begins: it then copies the whole clean picture, so a panel can be a part of that picture. Text is best on the tilemap ([tilemap.md](tilemap.md)). To draw on Layer 2 outside the room, draw on all three pictures.

## Limits

| | |
|---|---|
| Characters | `SP_ROOM_CAST`, 8 |
| Corners of a path that are kept at a time | `SP_ROOM_POINTS`, 12. At the last one, the engine finds the rest of the path |
| Changes of the picture between two pictures that stay apart | `SP_ROOM_CHANGES`, 8. With more, a larger rectangle is drawn again |
| Shapes | 255. A point in a room with many shapes takes longer to look up |

What costs time:

- a character who has moved or changed its picture since the same Layer 2 picture was last drawn. One that stands still costs almost nothing;
- a character that touches one who has changed, because it is drawn again too;
- scenery in front of a character who has changed. Only the part inside the character's rectangle is copied;
- a walk with something in the way. A walk in a straight line costs little. The program stands still while the path is found, and the pointer does not;
- the first two pictures of a room, which are copied whole.

Many short runs cost more than one long one, so avoid loose pixels in a character.

## A complete program

`src/main.c`, in main memory. The room's picture is in 16K banks 19 to 23, its data in bank 26 and a figure from bank 27, each placed with [`sp.py asset add`](tools.md#sppy-asset-add).

```c
#include <arch/zxn.h>
#include "clock/clock.h"
#include "mem/mem.h"
#include "room/room.h"

void *stage_start(void);
void *stage_frame(void);

static void interrupt(void)
{
    sp_clock_frame();
    sp_room_show();
}

int main(void)
{
    ZXN_NEXTREG(REG_TURBO_MODE, 3);     /* 28 MHz */
    sp_far16(stage_start, SP_BANK16(24));
    sp_clock_start(interrupt);
    for (;;)
        sp_far16(stage_frame, SP_BANK16(24));
}
```

`src/stage/stage.c`, in bank 24:

```c
#include <arch/zxn.h>
#include "clock/clock.h"
#include "layer2/layer2.h"
#include "mem/mem.h"
#include "palette/palette.h"
#include "room/room.h"
#include "sprite/sprite.h"

extern const uint8_t room_pal[];        /* 512 bytes, in this bank */
extern const uint8_t pointer_spr[];     /* a pattern of 256 bytes */

static sp_pass_t pass;

void *stage_start(void)
{
    sp_room.bank[0] = 9;
    sp_room.bank[1] = 14;
    sp_room.clean = SP_BANK16(19);
    sp_room.data = SP_BANK16(26);
    sp_room.work = SP_BANK16(25);
    sp_room.pointer = 0;
    sp_room_start();
    sp_spr_8bpp_pattern_upload(0, 1, pointer_spr);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, room_pal, 0);

    sp_room_cast[0].figure = SP_BANK16(27);
    sp_room_cast[0].speed_x = 2;
    sp_room_cast[0].speed_y = 1;
    sp_room_put(0, 206, 196, SP_ROOM_FRONT);
    sp_room_scene();

    ZXN_NEXTREG(REG_ULA_CONTROL, 0x80);     /* no ULA screen over the room */
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_SPRITES_OVER_BORDER | RSLS_LAYER_PRIORITY_SUL);
    sp_l2_show();
    sp_pass_start(&pass, 12);               /* 25 passes in a second */
    return 0;
}

void *stage_frame(void)
{
    sp_room_click_t click;
    uint8_t n = sp_pass_step(&pass, sp_clock_wait());

    if (!n)
        return 0;
    for (; n; --n) {
        if (sp_room_click(&click))
            sp_room_walk(0, click.x, click.y);
        sp_room_pass();
    }
    sp_room_picture();
    return 0;
}
```

The library functions:

```
sp.py bank add stage 24
sp.py lib add sp_room_start stage
sp.py lib add sp_clock_start main
sp.py lib add sp_clock_wait main
sp.py lib add sp_pass_start main
sp.py lib add sp_pass_step main
sp.py lib add sp_far16 main
sp.py lib add sp_pal_9bit_load stage
sp.py lib add sp_spr_8bpp_pattern_upload stage
sp.py lib add sp_spr_layers_set stage
sp.py lib add sp_l2_show stage
```

## Checks and the caller

No argument is checked, and no field of `sp_room` or `sp_room_cast`. An action that the figure does not have, a part or shape that the room does not have, or a speed of 0 reads or writes the wrong memory.

`sp_room_picture` needs interrupts on, and the handler must call `sp_room_show`: it waits for it. The other functions work with interrupts on or off.

The files with a name that is not below are parts of the engine. Do not call them.

## sp_room_state

```c
extern sp_room_t sp_room;
extern sp_room_char_t sp_room_cast[SP_ROOM_CAST];
extern sp_mouse_t sp_room_mouse;
```

The settings of the engine, the characters and the mouse. It is not a function: `sp_room_start` brings it.

| Field of `sp_room` | Written before | |
|---|---|---|
| `bank`, `work` | `sp_room_start` | The RAM |
| `clean`, `data` | `sp_room_scene` | The room |
| `pointer` | at any time | The 8-bit sprite pattern of the pointer, 0 to 63, or `SP_ROOM_NO_POINTER` |
| `hot_x`, `hot_y` | at any time | The pixel of the pattern that points |

| Field of a character | |
|---|---|
| `figure`, `speed_x`, `speed_y` | The program writes them |
| `x`, `y` | The program reads them. It can write them while `walking` is 0, and the character keeps its action |
| `facing`, `action` | The program reads them, and changes them with the functions below |
| `walking`, `playing` | The program reads them |
| `step`, `left` | The engine's |

The program reads `x` and `y` of `sp_room_mouse`, the place of the pointer, and `held`, the buttons that are down. It can write `x` and `y` with interrupts off.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** unreleased

## sp_room_start

```c
void sp_room_start(void);
```

Starts the engine: Layer 2 in 320x256 mode at `sp_room.bank[0]` with no scroll and the whole screen in its clip window, all sprites hidden, no characters, and the pointer in the middle. It does not draw, and does not write a palette, the layer order or the port that shows Layer 2.

Call it once, after the fields `bank` and `work` are set.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slots 2 and 3, and puts them back. NextRegs 0x12, 0x16, 0x17, 0x18, 0x1C, 0x70 and 0x71, port 0x303B and the zxnDMA. The interrupt state is put back.

**Calls** none to add: its list, `sp_room_start.lst`, brings the whole engine and the library functions that it calls.

**Since** unreleased

## sp_room_scene

```c
void sp_room_scene(void);
```

Begins a room, with the picture at `sp_room.clean` and the data at `sp_room.data`. The next `sp_room_picture` shows it, with the characters in it. Until then the display stays as it is, so the program can load the new room over the clean picture of the old one.

Everybody stands still. Place the characters with `sp_room_put` before or after the call.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slots 2 and 3, and puts them back.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_put

```c
void sp_room_put(uint8_t n, int16_t x, uint8_t y, uint8_t facing);
```

Places a character at once. It stands there, and a walk or an action that it was busy with ends.

**Arguments**
- `n`: 0 to `SP_ROOM_CAST` - 1.
- `x`, `y`: the place. `x` can be outside the screen.
- `facing`: an `SP_ROOM_` direction.

**Returns** nothing.

**Changes** nothing.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_walk

```c
uint8_t sp_room_walk(uint8_t n, int16_t x, uint8_t y);
```

Sends a character to a place. See "Walking" above.

**Arguments**
- `n`: 0 to `SP_ROOM_CAST` - 1. Its `speed_x` and `speed_y` are from 1.
- `x`, `y`: the place. It can be anywhere, also outside the screen.

**Returns** 1 when the character walks. 0 when it is there already, or as near as it can come, or when the room has no place to stand. It then stands still, and an action of the program goes on.

**Changes** MMU slots 2 and 3, and puts them back. The zxnDMA.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_stop

```c
void sp_room_stop(uint8_t n);
```

Ends the walk or the action of a character. It stands where it is, and looks in the same direction.

**Arguments**
- `n`: 0 to `SP_ROOM_CAST` - 1.

**Returns** nothing.

**Changes** nothing.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_act

```c
void sp_room_act(uint8_t n, uint8_t action, uint8_t facing);
```

Starts an action from its first step. A walk ends.

**Arguments**
- `n`: 0 to `SP_ROOM_CAST` - 1.
- `action`: one that the figure has. `SP_ROOM_WALK` walks on the spot.
- `facing`: an `SP_ROOM_` direction.

**Returns** nothing.

**Changes** nothing.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_pass

```c
void sp_room_pass(void);
```

Moves everybody who walks, and every animation, one pass on. Call it once after each run of the rules. When somebody comes to the last corner that is kept of a long path, it finds the rest.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slots 2 and 3, and puts them back. The zxnDMA, when it finds a path.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_picture

```c
void sp_room_picture(void);
```

Draws the characters where they are now, on the Layer 2 picture that does not show. The next frame shows it. When the last picture waits for its frame, the function first waits for that.

**Arguments** none.

**Returns** nothing.

**Changes** MMU slots 0 to 3, and puts them back. The zxnDMA.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_show

```c
void sp_room_show(void);
```

Shows the picture that waits, reads the mouse, keeps the press of a button for `sp_room_click`, and places the pointer. Call it from the frame interrupt, once in each frame, and from nowhere else.

**Links in** main memory.

**Arguments** none.

**Returns** nothing.

**Changes** NextReg 0x12, and ports 0x303B and 0x57.

**Calls** `sp_room_state`, `sp_mouse_320_update`.

**Since** unreleased

## sp_room_click

```c
uint8_t sp_room_click(sp_room_click_t *c) __z88dk_fastcall;
```

Gives the last press of a mouse button, once. The interrupt keeps it, so a short click is not lost while the engine draws.

**Arguments**
- `c`: gets `buttons`, the `SP_MOUSE_` bits that went down, and `x` and `y`, where the pointer was.

**Returns** `c->buttons`. 0 when there was no press since the last call, and `x` and `y` then have no meaning.

**Changes** nothing. The interrupt state is put back.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_at

```c
uint8_t sp_room_at(int16_t x, uint8_t y);
```

Says what the player sees at a place. A character counts where it has a pixel, and in the gaps between them in the same column, for example between the arm and the body. Where scenery hides a character, the scenery is the answer.

**Arguments**
- `x`, `y`: the place, on the screen.

**Returns** `SP_ROOM_SOMEBODY` + n for character n, the name of a shape, or `SP_ROOM_NOTHING`.

**Changes** MMU slots 2 and 3, and puts them back.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_part

```c
void sp_room_part(uint8_t n);
```

Draws a part of the room's data on the clean picture. The next `sp_room_picture` shows it, and draws the characters there again. Call it after `sp_room_scene`.

**Arguments**
- `n`: its number in the list of parts, from 0.

**Returns** nothing.

**Changes** MMU slots 0, 2 and 3, and puts them back. The zxnDMA.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased

## sp_room_shape_set

```c
void sp_room_shape_set(uint8_t n, uint8_t on);
```

Switches a shape on or off in the room's data. One that is off hides nobody, and `sp_room_at` does not find it. Call it after `sp_room_scene`.

**Arguments**
- `n`: its number in the list of shapes, from 0. It is not the name.
- `on`: 1 or 0.

**Returns** nothing.

**Changes** MMU slots 2 and 3, and puts them back.

**Calls** none to add: `sp_room_start` brings this function and what it calls.

**Since** unreleased
