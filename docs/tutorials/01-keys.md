# 01-keys: text on the tilemap, a frame loop and the keyboard

The program is [examples/01-keys](../../examples/01-keys/). It shows an `@` on the screen. Hold Q, A, O or P to move it, and each press of SPACE gives it the next of four colours.

You will learn:

- how a framework project is laid out and how it is built;
- how to set up the hardware tilemap in text mode, give it a font and colours, and write text on it;
- how to make a loop run once per video frame, so the program runs at the same speed on any CPU;
- how to read a key that is held down, and how to read a single key press.

This is the first tutorial. Everything in it is new.

## Build

From the root of the repository:

```
cd examples/01-keys
make
```

`make` builds `examples/01-keys/build/debug/keys.nex`, the only file you need to run the program. Everything else in `build/` is left over from the build and can be ignored.

## The files of the project

| File | What it is |
|---|---|
| `Makefile` | The build. It runs z88dk's `zcc` in the `z88dk/z88dk:latest` Docker image. |
| `banks.mk` | The build type, the path of the framework and the memory banks. `sp.py` writes it. Do not edit it. This project has no banks. |
| `zpragma.inc` | Settings for z88dk: the stack address and the C library heap sizes. |
| `src/main.c` | The program. |
| `src/main.lst` | The files that are compiled into main memory. |

The framework is C source, not a compiled library, so a program compiles the library files it uses together with its own code. `src/main.lst` lists them, one file on each line, with paths relative to the `.lst` file:

From [`src/main.lst`](../../examples/01-keys/src/main.lst):

```
main.c
../../../src/tilemap/sp_tmap_setup.c
../../../src/tilemap/sp_tmap_state.c
../../../src/tilemap/sp_tmap_text.c
```

Do not add library lines by hand. Use `sp.py lib add FUNCTION main`, which adds a function along with every library function it calls. To see a project's lists, run this from the example folder:

```
python3 ../../tools/sp.py bank list
```

[docs/tools.md](../tools.md) describes the layout and every `sp.py` command.

## The tilemap in text mode

The program draws nothing pixel by pixel. It uses the Next's hardware tilemap, a grid of cells where each cell holds a tile number and an attribute byte. The hardware draws the tile. To change the screen, the program writes cell values into memory. z88dk has no tilemap functions, so the framework's `sp_tmap_*` functions ([docs/tilemap.md](../tilemap.md)) do this work.

This program uses 40 columns by 32 rows in text mode. Each tile is 8x8 pixels. Each pixel takes one bit, so a tile takes 8 bytes.

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
    /* 40x32 text-mode tilemap. Map at 0x6000, tile definitions at 0x7400,
     * both in bank 5. Tile n shows character n of the ROM font. */
    sp_tmap_setup((void *)0x6000, 0x20, 0x34, A_BLANK,
                  RTC_ENABLE_TILEMAP | RTC_ACTIVATE_TEXT_MODE |
                  RTC_FORCE_TILEMAP_OVER_ULA);
    sp_font_rom_copy((void *)0x7400);
```

[`sp_tmap_setup`](../tilemap.md#sp_tmap_setup) writes the tilemap's NextRegs, the Next's hardware registers, and it also stores the map address for the other `sp_tmap_*` functions.

- **Where the map and the tiles go.** The hardware reads the map and the tile definitions only from 16K bank 5 or the first half of bank 7. When the program starts, bank 5 sits at CPU address 0x4000 to 0x7FFF. The second and third arguments are offsets into bank 5, in steps of 256 bytes. 0x20 gives 0x4000 + 0x2000 = 0x6000, and 0x34 gives 0x4000 + 0x3400 = 0x7400. The first argument, `(void *)0x6000`, is the CPU address where the functions write the map, so it must agree with 0x20.
- **Why these addresses.** 0x4000 to 0x5AFF is the ULA screen. A 40x32 map with 2-byte cells takes 2560 bytes, from 0x6000 to 0x69FF. The tile definitions for characters 32 to 127 end at 0x7400 + 128 * 8 - 1 = 0x77FF, the program's code starts at 0x8000, and its stack is below 0xC000. In a NEX, this space is free.
- **The control value** comes from z88dk's `RTC_*` names in `<arch/zxn.h>`. Together they turn on the tilemap, set text mode and show the tilemap over the ULA screen. Because `RTC_80x32_MODE` is not set, the map has 40 columns.

[`sp_font_rom_copy`](../tilemap.md#sp_font_rom_copy) copies the 96 characters of the ROM font into tiles 32 to 127. Tile n then shows character n, so a string can go into the map as it is. Tiles 0 to 31 are not written.

### Colours: palette pairs

In text mode, the attribute byte of a cell selects two tilemap palette entries. Entry `2n` colours the pixels that are 0 (the paper), and entry `2n + 1` colours the pixels that are 1 (the ink). The program gives these pairs names:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
#define PAIR(n) ((n) << 1)
#define A_BLANK PAIR(0)
#define A_TEXT  PAIR(1)
```

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
static const uint8_t pairs[] = {
    0x00, 0x00,     /* 0: black on black, empty cells */
    0x00, 0xB6,     /* 1: grey text */
    0x00, 0xFF,     /* 2: white */
    0x00, 0x1C,     /* 3: green */
    0x00, 0xE0,     /* 4: red */
    0x00, 0xFC      /* 5: yellow */
};
```

Each value is a colour in `RRRGGGBB` form, with 3 bits of red, 3 bits of green and 2 bits of blue. No colour is 0xE3. In text mode, the Next does not draw a pixel in the global transparent colour (NextReg 0x14, which is 0xE3 after reset) ([docs/tilemap.md](../tilemap.md)).

The program cannot rely on what the tilemap palette holds at start, so it loads its own palette with [`sp_pal_8bit_load`](../palette.md#sp_pal_8bit_load):

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
    sp_pal_8bit_load(RPC_SELECT_TILEMAP_PALETTE_0, 0, pairs, sizeof(pairs));
```

### Clearing the map and writing text

The map is ordinary memory, so it holds whatever was there before the program started. The program writes every cell before it shows anything:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
    for (row = 0; row < SP_TMAP_ROWS; ++row)
        sp_tmap_blank(row, 0, 40, ' ', A_BLANK);

    sp_tmap_text(1, 1, "Hold Q up  A down  O left  P right", A_TEXT);
    sp_tmap_text(3, 1, "Press SPACE to change the colour", A_TEXT);
```

[`sp_tmap_blank`](../tilemap.md#sp_tmap_blank) fills cells of one row with one tile and one attribute, and [`sp_tmap_text`](../tilemap.md#sp_tmap_text) writes a string into one row. Both take the row first, then the column, and both stop at the end of the row.

## A loop that runs once per frame

The Next draws the picture 50 times a second (60 in 60 Hz mode), and each picture is a frame. The main loop starts by waiting for the next frame:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
    for (;;) {
        /* Wait for the raster to reach the line below the picture. The
         * loop runs once per frame, whatever the CPU speed. */
        sp_frame_wait(1);
```

[`sp_frame_wait`](../irq.md#sp_frame_wait) reads the video line that the hardware is drawing, and it returns when that line reaches line 192 (`SP_FRAME_LINE`). Line 192 is the first line below the 192 pixel rows of the ULA screen. The wait needs no interrupts and works at every CPU speed. The loop waits once on each pass, so it runs once per frame. A speed counted in frames is therefore a speed in seconds, and the CPU speed does not change it.

The first call can return at once if the beam is just before line 192. [docs/irq.md](../irq.md) says that `sp_frame_wait(n)` waits between `n - 1` and `n` frames.

## A single press: sp_key_edge

SPACE changes the colour once for each press, however long the key is held:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
        if (sp_key_edge(&last) == ' ')
            colour = (colour + 1) % COLOURS;
```

[`sp_key_edge`](../input.md#sp_key_edge) reads the key that is down with z88dk's `in_inkey` and compares it with the key it read at the last call. It keeps that key in `last`. It returns a key only when the key differs from the last one and is not 0, so a key that stays down returns its code in the first frame only. `last` is the caller's variable, and the program sets it to 0 at the start:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
    uint8_t last = 0;         /* sp_key_edge's state */
```

## A held key: in_inkey

The direction keys must work for as long as they are held. z88dk's `in_inkey` returns the key that is down at the moment of the call, so the program calls it every frame:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
        key = in_inkey();
        if (++ticks >= MOVE_FRAMES) {
            ticks = 0;
            sp_tmap_blank(y, x, 1, ' ', A_BLANK);   /* erase the old cell */
            if (key == 'q' && y > MIN_ROW) --y;
            if (key == 'a' && y < MAX_ROW) ++y;
            if (key == 'o' && x > MIN_COL) --x;
            if (key == 'p' && x < MAX_COL) ++x;
        }
```

`ticks` counts frames, and the `@` moves only when `ticks` reaches `MOVE_FRAMES`:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
#define MOVE_FRAMES 4
```

At 50 Hz, four frames make 12.5 moves a second. Without `MOVE_FRAMES`, the `@` would move 50 cells a second and cross the screen in less than a second.

`in_inkey` is declared in z88dk's `<input.h>`, and the framework's header is `"input/input.h"`. The two share a file name, but they do not clash while the framework header is included with its folder name ([docs/input.md](../input.md)).

The last line of the loop draws the `@` in its colour, every frame:

From [`src/main.c`](../../examples/01-keys/src/main.c):

```c
        sp_tmap_blank(y, x, 1, '@', PAIR(FIRST_COLOUR + colour));
```

## Limits

- `in_inkey` returns 0 when more than one key is down ([docs/input.md](../input.md)), so the `@` cannot move on a diagonal and stops while SPACE is held together with a direction key.
- CAPS SHIFT is not counted as a second key, but it does change the code. CAPS SHIFT and Q give `'Q'`, and the program compares with `'q'` only, so with CAPS SHIFT held the `@` does not move.
- `MOVE_FRAMES` counts frames, so at 60 Hz the `@` moves 15 times a second instead of 12.5. [`sp_video_is_60hz`](../irq.md#sp_video_is_60hz) tells the program which rate the machine uses.

## Try next

- Change `MOVE_FRAMES` to 1, then to 10, and see the speed change.
- Add a fifth colour. Add a paper and ink pair to the end of `pairs[]`. Change `COLOURS` to 5.
- Leave a trail. In the erase line, write `'.'` instead of `' '`.
- Show the position of the `@`. Add the function to the project with `python3 ../../tools/sp.py lib add sp_tmap_uint_right main`, then call [`sp_tmap_uint_right`](../tilemap.md#sp_tmap_uint_right) in the loop to write `x` and `y` on row 0 or row 2.

## Next

[02-hello](02-hello.md) builds a line input from `sp_key_edge` and the frame loop.
