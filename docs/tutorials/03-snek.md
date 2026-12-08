# 03-snek: a game with its code in a memory bank

The program is [examples/03-snek](../../examples/03-snek/), a snake game on the 80x32 tilemap. The snake moves around a walled field and eats food. Each piece of food makes the snake longer and adds one to the score, and every fourth piece makes it faster. The snake dies when it hits a wall or itself.

You will learn:

- how to put code in a 16K memory bank, and call it from main memory with `sp_far16`;
- how to split a game into functions that main memory calls once per frame;
- the 80x32 tilemap, and how to read a cell back from the map;
- how to seed `rand()`, and how `sp_shuffle_u8` gives places in random order without repeats;
- how to check a banked program with `sp.py audit`.

Compared with [02-hello](02-hello.md), this program adds the memory bank, the 80x32 mode, random numbers and a game loop. In that loop, the snake moves every few frames. The tilemap setup, the palette pairs, `in_inkey` and the frame wait are explained in [01-keys](01-keys.md).

## Build

From the root of the repository:

```
cd examples/03-snek
make
```

`make` builds `examples/03-snek/build/debug/snek.nex`, with the `game` bank inside it. That is the only file you need to run the program. Everything else in `build/` is left over from the build and can be ignored.

```
python3 ../../tools/sp.py bank list
```

## Main memory and banks

In a NEX, main memory is the code and data that is always mapped. It runs from 0x8000 up to the stack at 0xBFE0 ([docs/tools.md](../tools.md#main-memory-and-banks)). The program, the library files it uses and z88dk's library together take less than 16K, and larger programs put code in 16K banks. While a bank is mapped, its code runs at 0xC000 to 0xFFFF (MMU slots 6 and 7).

This project has one bank, `game`, which is 16K bank 40. `sp.py bank add game 40` makes such a bank. The build rule in `banks.mk` compiles the files listed in `src/game/game.lst` with `--codesegBANK_40` and the matching data options. So the code and its static data go into bank 40.

From [`src/game/game.h`](../../examples/03-snek/src/game/game.h):

```c
#define GAME_BANK 40
```

From [`src/game/game.lst`](../../examples/03-snek/src/game/game.lst):

```
game.c
../../../../src/tilemap/sp_tmap_setup.c
../../../../src/tilemap/sp_tmap_state.c
../../../../src/tilemap/sp_tmap_text.c
```

Main memory holds only the frame loop and the functions that it needs:

From [`src/main.lst`](../../examples/03-snek/src/main.lst):

```
main.c
../../../src/mem/sp_far16.c
../../../src/irq/sp_frame_wait.c
../../../src/irq/sp_scanline_wait.c
```

Each file has to go in the right place. The library docs set these rules:

- `sp_far16.c` must be in main memory ([docs/mem.md](../mem.md)). It replaces whatever is at 0xC000 to 0xFFFF, so a copy in a bank would unmap itself.
- Code in a bank can call functions in its own bank and in main memory, but not functions in another bank. Every tilemap function the game calls is in `game.lst`. `sp_tmap_state.c` defines `sp_tmap_state`, which `sp_tmap_setup` writes and the other tilemap functions read. So `sp_tmap_state.c` must sit in the same bank as all of them, or in main memory ([docs/tilemap.md](../tilemap.md)).
- z88dk's own library (`in_inkey`, `rand`, `srand`) is linked in main memory, so code in the bank can call it.

`sp.py lib add FUNCTION game` puts a library function, and the functions it calls, into the bank's list, and it prints the rules from each function's doc ([docs/tools.md](../tools.md#sppy-lib-add)).

## Calling the bank

From [`src/main.c`](../../examples/03-snek/src/main.c):

```c
    for (;;) {
        sp_far16(snek_new, SP_BANK16(GAME_BANK));
        while (sp_far16(snek_step, SP_BANK16(GAME_BANK)) == 0)
            sp_frame_wait(1);
        sp_far16(snek_over, SP_BANK16(GAME_BANK));
    }
```

[`sp_far16`](../mem.md#sp_far16) reads MMU slots 6 and 7, maps the bank into them, calls the function and then restores the old slots. `SP_BANK16(n)` converts a 16K bank number to the 8K page number that `sp_far16` takes.

A function called with `sp_far16` takes no argument and returns `void *`:

From [`src/game/game.h`](../../examples/03-snek/src/game/game.h):

```c
void *snek_new(void);
```

The bank answers main memory through the return value. `snek_step` returns 0 while the game runs, and a non-zero value once the snake has died. The `while` loop in `main` stops on that value.

The whole game state (the snake, its direction, the score) is `static` data in `game.c`, and the build puts it in bank 40. It keeps its values while the bank is unmapped, because nothing else changes the bank's memory ([docs/mem.md](../mem.md)).

## Checking the bank boundaries

The linker does not check a call from one bank into another, and it does not check a call from main memory into a bank without `sp_far16`. Such a call jumps into whatever is mapped at 0xC000 at that moment. After `make`, run:

```
python3 ../../tools/sp.py audit
```

It reads the link map and the `.lst` files, and reports each use of a name that is in another bank ([docs/tools.md](../tools.md#sppy-audit)). For this project it reports none.

## The 80x32 tilemap

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
    sp_tmap_setup((void *)0x6000, 0x20, 0x34, A_NONE,
                  RTC_ENABLE_TILEMAP | RTC_80x32_MODE |
                  RTC_ACTIVATE_TEXT_MODE | RTC_FORCE_TILEMAP_OVER_ULA);
```

The call is the same as in 01-keys, with `RTC_80x32_MODE` added. An 80x32 map with 2-byte cells takes 5120 bytes ([docs/tilemap.md](../tilemap.md)), so it fills 0x6000 to 0x73FF. The tile definitions start at 0x7400, directly after it.

`sp_font_rom_copy` runs in the bank here. [Its doc](../tilemap.md#sp_font_rom_copy) says it must never be linked at 0x0000 to 0x3FFF, because it puts the ROM there during the copy, and it says a bank at 0xC000 is the normal place for it.

### The palette pairs

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
/* In text mode a cell's attribute is a palette pair number shifted left by
 * one. A pixel's palette index is the attribute with the pixel (0 paper,
 * 1 ink) in bit 0, so pair n uses entries 2n (paper) and 2n + 1 (ink).
 * A pixel in the global transparent colour (NextReg 0x14, 0xE3 after reset)
 * is not drawn, so no entry below may be 0xE3. Pair 7 is not used. */
```

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
static const uint8_t pairs[] = {
    0x00, 0xB6,  0x49, 0x92,  0x00, 0x1C,  0x00, 0x14,
    0x00, 0xFC,  0x00, 0xB6,  0x00, 0x1F,  0x00, 0x00,
    0x00, 0xE0,  0x00, 0xAF,  0x00, 0xF0,  0x00, 0xFF,
    0x00, 0x5F,  0x00, 0x9D
};
```

Each row of the array is four pairs. Pairs 0 to 6 are the screen elements (`A_NONE` to `A_TITLE`), and pairs 8 to 13 are the colours of the food. A cell with ink 0xE3 would show no characters at all, because the hardware does not draw that colour.

## Reading the map back

The game keeps no separate grid of the field. To find out what is in a cell, it reads the tile number back from the map:

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
static uint8_t tile_at(uint8_t row, uint8_t col)
{
    return sp_tmap_state.map[((uint16_t)row * COLS + col) * 2];
}
```

`sp_tmap_state` is the state that `sp_tmap_setup` stores ([docs/tilemap.md](../tilemap.md)). A cell is two bytes, and the tile number comes first. Cells are stored row by row, so cell (row, col) is at `map + (row * 80 + col) * 2`. The map is in bank 5 at 0x6000, and that bank stays mapped while the game bank is at 0xC000, so the bank's code can read the map directly.

The tile number is the character. `'#'` is a wall, `'o'` and `'@'` are the snake, `'*'` is food and `' '` is empty.

## The game step

`main` calls `snek_step` once per frame. The step reads the keys every frame, but it moves the snake only every `delay` frames:

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
    if ((k == 'q' || k == 'Q') && my != 1)   { dx = 0; dy = 255; }
    if ((k == 'a' || k == 'A') && my != 255) { dx = 0; dy = 1; }
    if ((k == 'o' || k == 'O') && mx != 1)   { dx = 255; dy = 0; }
    if ((k == 'p' || k == 'P') && mx != 255) { dx = 1; dy = 0; }

    if (++ticks < delay)
        return 0;
    ticks = 0;
    mx = dx;
    my = dy;
```

`dx` and `dy` are `uint8_t`, and 255 stands for -1. Adding 255 to a `uint8_t` and keeping 8 bits is the same as taking 1 away. `dx` and `dy` hold the direction that the snake takes at its next move, and `mx` and `my` hold the direction of its last move. The step sets them from `dx` and `dy` each time the snake moves. Each test refuses the direction opposite to the last move, not the current `dx` and `dy`. So even when two direction keys are pressed between two moves, for example Q and then O while the snake moves right, the snake cannot turn back into itself. The keys are read every frame, so a key pressed between two moves is not lost.

`delay` starts at 8 frames. Every fourth piece of food makes it one frame shorter, down to 2:

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
        if (delay > 2 && (score & 3) == 0)
            --delay;
```

### The snake as a ring buffer

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
static uint8_t body_x[256], body_y[256];
static uint8_t *sx = body_x, *sy = body_y;   /* the snake, as a ring buffer */
static uint8_t head, tail;
```

`body_x` and `body_y` hold the cells, and the code reads and writes them through the pointers `sx` and `sy`.

The snake's cells are kept from `tail` to `head`. A move writes the new head at `head + 1`, and unless the snake has just eaten, it also erases the cell at `tail` and adds one to `tail`. `head` and `tail` are `uint8_t`, and the arrays have 256 entries, so the index wraps from 255 back to 0 with no extra code.

The step erases the tail before it tests the new head cell, so the snake can move into the cell its tail has just left.

## Random numbers

The game needs a different sequence of food places in every game. z88dk's `rand()` gives the same sequence after the same `srand()` seed, so the seed must change:

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
    in_wait_nokey();
    while (in_inkey() == 0)
        ++seed;
    srand(seed);
```

The title screen counts while it waits for a key, and the count depends on how long the player takes to press one. That time changes from one game to the next. z88dk's `in_wait_nokey` first waits until no key is down. After a game over, `snek_new` runs while the player can still be holding SPACE, and without that wait the loop would end at once, with the same seed each time.

Two lists give the food places, one of columns and one of rows. [`sp_shuffle_u8`](../rand.md#sp_shuffle_u8) puts each list in random order:

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
    for (i = 0; i < FIELD_W; ++i) xs[i] = i + 1;
    for (i = 0; i < FIELD_H; ++i) ys[i] = i + 2;
    sp_shuffle_u8(xs, FIELD_W);
    sp_shuffle_u8(ys, FIELD_H);
```

`place_food` takes the next column and the next row from the lists, and when a list runs out, it shuffles that list again. A shuffled list gives each column once before any column comes again, which `rand() % FIELD_W` does not promise. When the cell is not empty, it takes the next pair. The food colours work the same way, from a shuffled list of six pairs.

## Waiting for SPACE

From [`src/game/game.c`](../../examples/03-snek/src/game/game.c):

```c
    sp_key_wait_one_of(" ");
```

[`sp_key_wait_one_of`](../input.md#sp_key_wait_one_of) first waits until no key is down, then until one of the given keys is pressed. The first wait matters here, because the player is probably still holding a direction key when the snake dies.

## Limits

- `in_inkey` returns 0 while more than one key is down ([docs/input.md](../input.md)), so a direction key pressed before the last one is released has no effect until the last one is released.
- The ring buffer holds 256 cells. The code does not check the length of the snake, and a snake longer than 256 cells would write its head over its tail.

## Try next

- Change the start speed and the top speed. Edit the `delay = 8` line in `snek_new`, and the `delay > 2` test in `snek_step`.
- Change the colours of the food in `pairs[]`. Keep every entry away from 0xE3.
- Keep a best score. The bank's `static` data keeps its value between games, so a `static uint16_t best` in `game.c` lasts until the machine is reset. `snek_step` updates it, and `snek_new` shows it with [`sp_tmap_uint_right`](../tilemap.md#sp_tmap_uint_right).

## Next

[04-bounce](04-bounce.md) moves from the tilemap to Layer 2 and hardware sprites.
