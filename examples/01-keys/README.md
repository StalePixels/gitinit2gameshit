# Keys

The first example: read the keyboard and move a character on the screen, at a speed set by the video frame. It is a NEX program for the ZX Spectrum Next, written in C with this framework.

The tutorial [docs/tutorials/01-keys.md](../../docs/tutorials/01-keys.md) walks through the code.

![Keys on the 40x32 tilemap](screenshot-display.png)

The picture is `screenshot-display.png`. `screenshot.png` is the same screen as the machine draws it, 720x288, where each pixel is twice as tall as it is wide.

## What it does

The program uses the 40x32 tilemap in text mode. `sp_font_rom_copy` copies the ROM font into the tiles and `sp_pal_8bit_load` gives the tilemap its colours. An `@` stands in the middle of the screen.

- While Q, A, O or P is held down, the `@` moves one cell in that direction every 4 frames. It stops at the edge of its area.
- Each press of SPACE gives the `@` the next of four colours. Holding SPACE down changes the colour once only.

The keys are read in two ways:

- A held key is read with z88dk's `in_inkey` once per frame. It returns the key that is down at that moment, and the `@` moves every `MOVE_FRAMES` frames for as long as the key is held.
- A single press is read with `sp_key_edge`. It reports a key only in the frame where the key goes down.

The main loop calls `sp_frame_wait(1)` at its start, which waits until the video beam reaches the line below the picture. The loop therefore runs once per frame, and the speed of the `@` does not depend on the CPU speed. `MOVE_FRAMES` in `src/main.c` is the number of frames between two moves: 4 frames is 12.5 moves a second at 50 Hz.

## Keys

| Key | Action |
|---|---|
| Q | move up, while held |
| A | move down, while held |
| O | move left, while held |
| P | move right, while held |
| SPACE | next colour, once per press |

## How it is built

- `src/main.c` is the whole program, in main memory. It uses no banks.
- `src/main.lst` lists `main.c` and the framework functions that it uses.

## Build and run

You need Docker with the image `z88dk/z88dk:latest`, GNU make and Python 3.9 or later.

```
cd examples/01-keys
make
```

`make` writes `build/debug/keys.nex`. To see the project's files:

```
python3 ../../tools/sp.py bank list
```

Copy `build/debug/keys.nex` onto the SD card of a Next, or into an SD card image, and open it in the NextZXOS Browser. Another way is to type `.nexload keys.nex` in its folder.

To make a project like this one from nothing, use the commands in [docs/getting-started.md](../../docs/getting-started.md): `sp.py new keys --empty`, then `sp.py lib add FUNCTION main` for each function in `src/main.lst`.
