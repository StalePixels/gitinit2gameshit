# Snek

A small snake game for the ZX Spectrum Next. It is a NEX program written in C with this framework.

The tutorial [docs/tutorials/03-snek.md](../../docs/tutorials/03-snek.md) walks through the code.

![Snek on the 80x32 tilemap](screenshot-display.png)

The picture is `screenshot-display.png`. `screenshot.png` is the same screen as the machine draws it, 720x288, where each pixel is twice as tall as it is wide.

## What it does

The game uses the 80x32 tilemap in text mode. `sp_font_rom_copy` copies the ROM font into the tiles and `sp_pal_8bit_load` gives the tilemap its colours. A snake moves around a walled field and eats food. Each piece of food makes it longer and adds one to the score, and every fourth piece makes it faster. The snake dies when it hits a wall or itself. The score is at the top right. After a death, SPACE starts a new game.

The food places come from two lists of columns and rows, put in random order with `sp_shuffle_u8`. The seed for `rand()` is the time you take to press the first key.

## Keys

| Key | Direction |
|---|---|
| Q | up |
| A | down |
| O | left |
| P | right |
| SPACE | play again, after game over |

## How it is built

- `src/main.c` is in main memory. It calls the game with `sp_far16` and waits one frame between steps with `sp_frame_wait`.
- `src/game/game.c` is the game, in bank 40 (`GAME_BANK` in `src/game/game.h`). `snek_new` shows the title and sets up the board, `snek_step` runs once per frame and moves the snake every few frames, and `snek_over` shows the game over message.
- `src/game/game.lst` lists the framework functions that the bank uses.

## Build and run

You need Docker with the image `z88dk/z88dk:latest`, GNU make and Python 3.9 or later.

```
cd examples/03-snek
make
```

`make` writes `build/debug/snek.nex`. To see the project's banks and files:

```
python3 ../../tools/sp.py bank list
```

Copy `build/debug/snek.nex` onto the SD card of a Next, or into an SD card image, and open it in the NextZXOS Browser. Another way is to type `.nexload snek.nex` in its folder.

To make a project like this one from nothing, use the commands in [docs/getting-started.md](../../docs/getting-started.md): `sp.py new snek --empty`, `sp.py bank add game 40`, then `sp.py lib add FUNCTION main` for each function in `src/main.lst` and `sp.py lib add FUNCTION game` for each function in `src/game/game.lst`. The program's own files are `src/main.c` and the files in `src/game/`. Add `game.c` to `src/game/game.lst` by hand.
