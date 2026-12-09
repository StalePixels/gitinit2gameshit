# 05-doodle: a dot command with the mouse and Layer 2

The program is [examples/05-doodle](../../examples/05-doodle/), a dot command. It switches to Layer 2, and you draw lines and ellipses with a Kempston mouse. When you press SPACE, it puts the screen and the palette back and returns to NextZXOS.

You will learn:

- how a dot command is built, and how its memory differs from a NEX;
- how the Layer 2 functions and `sp_far16` work in a dot command;
- how to read a Kempston mouse and show a sprite pointer over a 256x192 Layer 2;
- how to build a palette in code with 3-bit colour levels, and how to change the colours of a picture by changing only the palette;
- how to save what the program changes, and how to restore it before the program returns.

Compared with [04-bounce](04-bounce.md), this tutorial adds these topics: the dot command build, the mouse, the 256x192 Layer 2 mode with its sprite offset, the 9-bit palette form, and restoring the machine at the end. [04-bounce](04-bounce.md) explains Layer 2, sprites and the draw functions with a plot function. [03-snek](03-snek.md#calling-the-bank) explains calling a bank.

## Build

From the root of the repository:

```
cd examples/05-doodle
make
```

`make` builds the dot command `examples/05-doodle/build/debug/doodle`, with the `art` bank inside it. That single file is all you need to run the program. NextZXOS looks for dot commands in its `/dot` folder and takes the command name from the file name, so `doodle` runs as `.doodle`. Names can be up to 8 characters long. You can ignore everything else in `build/`, since the build left it behind.

## Controls

| Input | Action |
|---|---|
| Move the mouse | moves the pointer |
| Left button, held | draws a line from the last point to the pointer |
| Right button | draws an ellipse around the pointer |
| P | moves the colours of the palette along by five entries |
| C | clears the screen |
| SPACE | puts the screen and palette back, and returns to NextZXOS |

## How a dot command is built

A dot command is a different build type from a NEX. `sp.py new NAME --dotn` makes one ([docs/getting-started.md](../getting-started.md#make-a-dot-command)). The differences show up in the build files:

From [`Makefile`](../../examples/05-doodle/Makefile):

```make
CFLAGS = +zxn -vn -startup=30 -clib=sdcc_iy -SO3 --opt-code-size $(OPT_FLAGS) \
	-I$(SP_LIB_ABS)/src -pragma-include:$(CURDIR)/zpragma.inc $(SP_PRAGMAS) -Ddotn
```

From [`Makefile`](../../examples/05-doodle/Makefile):

```make
		-o$(NAME) -create-app -subtype=dotn -Cz"--fullsize --main-fence 0xBBD8"
```

- `-subtype=dotn` makes z88dk write a dot command.
- `$(OPT_FLAGS)` is empty in a plain `make`. `make release` sets it to the slower, deeper register allocation search, and builds in its own folder, `build/release/`, in every example ([docs/tools.md](../tools.md#sppy-new)).
- `-Ddotn` tells the framework that the program is a dot command. Every library file is compiled with it. Some functions then work differently ([README](../../README.md#nex-and-dot-command-builds)).
- The program's own code and data sit at 0x8000 to 0xBBD8, and the stack sits above them at 0xBFD8 ([docs/tools.md](../tools.md#main-memory-and-banks)). `zpragma.inc` sets the stack at 0xBFD8. `--main-fence 0xBBD8` keeps the 1K between them for the stack.

From [`banks.mk`](../../examples/05-doodle/banks.mk):

```make
SP_PRAGMAS := -pragma-define:DOTN_LAST_PAGE=81
```

A dot command does not get the RAM banks it asks for. NextZXOS gives it free 8K pages when it starts. The z88dk startup code records the page it got for each of the program's pages in `_z_page_table`. `DOTN_LAST_PAGE` is the last page that the table covers. Bank 40 is pages 80 and 81. `sp.py` sets it when it adds a bank.

### sp_far16 in a dot command

The drawing code is in bank 40, as in [03-snek](03-snek.md#main-memory-and-banks). The calls look the same as in a NEX.

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
    sp_far16(art_clear, SP_BANK16(ART_BANK));
```

With `-Ddotn`, [`sp_far16`](../mem.md#sp_far16) looks up the real pages of bank 40 in `_z_page_table` before it maps them, so the calls in the program stay the same.

[docs/mem.md](../mem.md) explains one more detail. The startup code allocates and loads only the 8K pages that hold part of the program. The code of the `art` bank fits in its first 8K, so only page 80 is allocated and loaded. The link output shows this: it has a line `Page 80, allocate and load`, and no line for page 81.

`sp_far16` still maps page 81 into 0xE000 to 0xFFFF for the call, even though that page does not belong to the program. So while the bank is less than 8K, its code must not use 0xE000 to 0xFFFF.

### Layer 2 in a dot command

While a dot command runs, DivMMC memory is paged in at 0x0000 to 0x3FFF, and it takes priority over the Layer 2 mapping that a NEX uses. With `-Ddotn`, the Layer 2 functions instead map Layer 2 one 8K page at a time into MMU slot 2 (0x4000 to 0x5FFF) ([docs/layer2.md](../layer2.md#why-a-dot-command-needs-the-mmu-method)). This is slower, and it adds rules. The stack, the buffers passed to the functions and the code of the functions must stay out of that slot. In this program, they are all at 0x8000 or above.

## Saving what the program changes

A dot command returns to NextZXOS, which then keeps using whatever screen, palettes and hardware settings the program leaves behind. So the program reads each setting before it changes it ([docs/getting-started.md](../getting-started.md#leaving-a-dot-command-cleanly)):

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
    old_layers = ZXN_READ_REG(REG_SPRITE_LAYER_SYSTEM);
    old_transp = ZXN_READ_REG(REG_SPRITE_TRANSPARENCY_INDEX);
    old_l2ctl = ZXN_READ_REG(REG_LAYER_2_CONTROL);
    l2_was_on = ZXN_READ_REG(REG_DISPLAY_CONTROL) & RDC_ENABLE_LAYER_2;
    sp_pal_9bit_save(RPC_SELECT_LAYER_2_PALETTE_0, 0, saved_pal, 0);
```

- `ZXN_READ_REG` from z88dk's `<arch/zxn.h>` reads a NextReg, and the `REG_` and `RDC_` names come from the same header. The program reads the sprite and layers register (0x15), the sprite transparent index (0x4B), the Layer 2 mode and palette offset (0x70), and bit 7 of NextReg 0x69 (`RDC_ENABLE_LAYER_2`). Bit 7 tells whether Layer 2 is on.
- [`sp_pal_9bit_save`](../palette.md#sp_pal_9bit_save) reads the whole first Layer 2 palette into `saved_pal[512]`: a count of 0 means all 256 entries, 2 bytes each.

## A palette made in code

The screen uses Layer 2 in 256x192 mode. Entry 0 of the palette is black, and entries 1 to 60 hold a rainbow, which `make_rainbow` builds.

[`sp_rgb333_to_9bit`](../palette.md#sp_rgb333_to_9bit) takes red, green and blue levels from 0 to 7 and returns the two bytes that the palette hardware takes, which is the 9-bit form. A `uint16_t` array in Z80 memory has the same layout as those bytes ([docs/palette.md](../palette.md#the-9-bit-form)), so `rainbow` can be passed as a byte buffer.

Part of the colour wheel needs a change. Layer 2 does not draw a pixel with the global transparent colour, NextReg 0x14, which is 0xE3 after reset. Only the first of the two bytes is compared ([docs/palette.md](../palette.md#colours-at-program-start-and-transparency)). Red 7 with green 0 and blue 6 or 7, near magenta, gives that byte, so lines in those colours would not show. `make_rainbow` gives these colours green 1:

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
        if (r == 7 && g == 0 && b >= 6) g = 1;
        rainbow[FIRST + i] = sp_rgb333_to_9bit(r, g, b);
```

The program then loads the palette:

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
    sp_l2_mode_set(SP_L2_MODE_256, 0);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, (const uint8_t *)rainbow, COLOURS + 1);
    sp_far16(art_clear, SP_BANK16(ART_BANK));
    sp_l2_show();
```

The 9-bit form has three bits of blue, while the 8-bit `RRRGGGBB` form that 04-bounce used has two. This palette can therefore show colours that the 8-bit form cannot.

### Moving the colours

Each pixel of Layer 2 holds a palette index, not a colour. When P is pressed, `palette_rotate` moves the 60 rainbow entries five places along and loads them again, so every pixel on the screen shows a different colour without any pixel being written. Changing a palette writes 61 entries. Redrawing the picture would write up to 49152 pixels.

## The pointer: a sprite made in code

`make_arrow` builds the arrow pattern in a 256-byte array, one byte for each pixel, and does not read a PNG file. Pixels outside the arrow are 0xE3. The program sets the transparent index itself, since it cannot know the value that NextZXOS left:

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
    sp_spr_transparency_set(0xE3);
    sp_spr_8bpp_pattern_upload(0, 1, arrow);
    sp_spr_layers_set(old_layers | RSLS_SPRITES_VISIBLE);
```

`old_layers | RSLS_SPRITES_VISIBLE` keeps the layer order and the other settings that NextZXOS had, and only turns the sprites on.

## Reading the mouse

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
    mouse.x = W / 2;
    mouse.y = H / 2;
    mouse.raw_x = mouse.raw_y = mouse.primed = 0;
    mouse.held = mouse.pressed = mouse.released = 0;
```

The Kempston mouse has no position of its own. Its ports give 8-bit counters, which change when the mouse moves and wrap round. [`sp_mouse_read`](../input.md#sp_mouse_read) works out the movement from the difference since the last read, and keeps the position in the `sp_mouse_t` that the program owns ([docs/input.md](../input.md)). The structure must start with every field at 0, except `x` and `y`, which hold the start position. The first read only records the counters.

The main loop reads the mouse once per frame:

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
        sp_frame_wait(1);
        sp_mouse_read(&mouse, W, H);
        sp_mouse_buttons_update(&mouse);
        sp_spr_attr4_set(0, mouse.x + SPRITE_OFFSET, mouse.y + SPRITE_OFFSET, 0, SP_SPR_VISIBLE);
```

- `sp_mouse_read(&mouse, W, H)` keeps `x` from 0 to 255 and `y` from 0 to 191, the pixels of the screen.
- [`sp_mouse_buttons_update`](../input.md#sp_mouse_buttons_update) sets `held` to the buttons that are down, and `pressed` and `released` to the buttons that changed since the last update. `pressed` does for the buttons what `sp_key_edge` does for keys.
- The 256x192 Layer 2 starts at sprite position (32, 32), so Layer 2 pixel (x, y) sits at sprite position (x + 32, y + 32) ([docs/sprite.md](../sprite.md#sprite-coordinates-and-the-visible-area)). The 320x256 mode in 04-bounce needed no offset.

## Drawing from a bank

Main memory holds the arguments in `art_cmd`, a global. Then the program calls a function of the `art` bank:

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
                art_cmd.x0 = lx; art_cmd.y0 = ly;
                art_cmd.x1 = mouse.x; art_cmd.y1 = mouse.y;
                art_cmd.colour = colour;
                sp_far16(art_line, SP_BANK16(ART_BANK));
```

From [`src/art/art.c`](../../examples/05-doodle/src/art/art.c):

```c
void *art_line(void)
{
    sp_draw_line(art_cmd.x0, art_cmd.y0, art_cmd.x1, art_cmd.y1,
                 art_cmd.colour, sp_l2_256_pixel_put);
    return 0;
}
```

A function called with `sp_far16` takes no argument, so a global in main memory carries the arguments ([docs/mem.md](../mem.md)). `sp_draw_line` and `sp_draw_ellipse` are in the bank (`src/art/art.lst`). The plot functions and `sp_l2_256_clear` are in main memory, and the bank's code calls them there.

### Which plot function

The per-mode Layer 2 functions do not check their arguments, so the program keeps what it draws on the screen. Use the unchecked `sp_l2_256_pixel_put` for a shape that is known to be on the screen, and [`sp_l2_256_pixel_put_clip`](../layer2.md#sp_l2_256_pixel_put_clip) for a shape that may leave it. Both ends of a line are mouse positions, which `sp_mouse_read` keeps on the screen, so the line uses `sp_l2_256_pixel_put`. The ellipse is drawn round the pointer and goes off the screen near an edge, so it uses the `_clip` form:

From [`src/art/art.c`](../../examples/05-doodle/src/art/art.c):

```c
void *art_ellipse(void)
{
    sp_draw_ellipse(art_cmd.x0, art_cmd.y0, art_cmd.rx, art_cmd.ry,
                    art_cmd.colour, sp_l2_256_pixel_put_clip);
    return 0;
}
```

A line is drawn only when the pointer has moved, from the last point to the new one. So a held button draws a joined path, however fast the mouse moves. The colour moves one entry along the rainbow every third line.

## Leaving

SPACE ends the loop. The program then writes back what it saved:

From [`src/main.c`](../../examples/05-doodle/src/main.c):

```c
    sp_spr_hide_all(0, 0);
    sp_spr_layers_set(old_layers);
    sp_spr_transparency_set(old_transp);
    sp_pal_9bit_load(RPC_SELECT_LAYER_2_PALETTE_0, 0, saved_pal, 0);
    sp_l2_mode_set(old_l2ctl & 0x30, old_l2ctl & RL2C_PALETTE_OFFSET_MASK);
    if (!l2_was_on) sp_l2_hide();
    return 0;
```

- [`sp_spr_hide_all(0, 0)`](../sprite.md#sp_spr_hide_all) hides every sprite, the pointer included.
- The sprite settings and the Layer 2 palette go back to the saved values.
- [`sp_l2_mode_set`](../layer2.md#sp_l2_mode_set) restores the Layer 2 resolution and the palette offset. Both come from the value saved in `old_l2ctl`. The resolution is bits 5:4 of NextReg 0x70. `SP_L2_MODE_256` is 0x00, `SP_L2_MODE_320` is 0x10 and `SP_L2_MODE_640` is 0x20. So `old_l2ctl & 0x30` is the first argument. The palette offset is bits 3:0, `RL2C_PALETTE_OFFSET_MASK` (0x0F), so `old_l2ctl & RL2C_PALETTE_OFFSET_MASK` is the second argument.
- Layer 2 is turned off only if it was off when the program started.

The Layer 2 pixels are not saved. After the program ends, Layer 2 memory still holds the drawing, but it is not shown unless Layer 2 was on before.

## Limits

- `sp_mouse_read` accepts a movement of -78 to 79 counts in X and -79 to 79 in Y for each read. A larger movement in one frame is ignored on that axis ([docs/input.md](../input.md#sp_mouse_read)).
- A left click without moving the mouse draws nothing. A line is drawn only when the position changes.
- The bank's code must stay out of 0xE000 to 0xFFFF while the bank is less than 8K (see [sp_far16 in a dot command](#sp_far16-in-a-dot-command)).
- `sp_key_edge` reads the keyboard through `in_inkey`, which returns 0 while more than one key is down ([docs/input.md](../input.md)).

## Try next

- Change the size of the ellipse with `art_cmd.rx` and `art_cmd.ry`.
- Use the middle button. Test `mouse.pressed & SP_MOUSE_MIDDLE`. Call `art_clear` with `sp_far16`, as the C key does.
- Move the colours by themselves. Call `palette_rotate` every few frames from the main loop. Use a frame counter, as in [01-keys](01-keys.md#a-held-key-in_inkey).
- Change `ROTATE_STEP` to 1 for a smaller colour change on each press. Any value from 1 to 59 works.
- Draw a rectangle on a key. Add the function to main memory with `sp.py lib add sp_draw_rect main`. `sp_l2_256_pixel_put_clip` is already in `src/main.lst`. Then call `sp_draw_rect(mouse.x, mouse.y, 32, 20, colour, sp_l2_256_pixel_put_clip)` from `main.c` ([docs/draw.md](../draw.md#sp_draw_rect)). Near the right or bottom edge the rectangle goes off the screen, so it needs the `_clip` plot function. Also include `"draw/draw.h"`.
