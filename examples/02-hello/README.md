# Hello

A NEX program for the ZX Spectrum Next that asks for your name and greets you. It is written in C with this framework.

The tutorial [docs/tutorials/02-hello.md](../../docs/tutorials/02-hello.md) walks through the code.

![Hello on the 40x32 tilemap](screenshot-display.png)

The picture is `screenshot-display.png`. `screenshot.png` is the same screen as the machine draws it, 720x288, where each pixel is twice as tall as it is wide.

## What it does

The program uses the 40x32 tilemap in text mode. `sp_font_rom_copy` copies the ROM font into the tiles and `sp_pal_8bit_load` gives the tilemap its colours.

It asks for your name and reads it one key at a time. Each frame, `sp_frame_wait` waits for the raster and `sp_key_edge` reports a key that has just gone down. Letters and spaces go into a buffer of 16 characters and onto the screen. When the buffer is full, more letters are ignored. DELETE removes the last character. ENTER ends the name, if it has at least one character.

The greeting is made with the C library: `toupper` from `<ctype.h>` changes the first letter to a capital, `strcpy` and `strcat` from `<string.h>` join `Hello, `, the name and `!`, and `strlen` gives the length, so that the greeting is centred on its row.

## Keys

| Key | What it does |
|---|---|
| A to Z, SPACE | add the character to the name; CAPS SHIFT gives a capital |
| DELETE (CAPS SHIFT + 0) | remove the last character |
| ENTER | end the name and show the greeting |

## How it is built

- `src/main.c` is the whole program, in main memory. The project has no banks.
- `read_name` reads the name. `main` sets up the tilemap, calls `read_name` and prints the greeting.
- `src/main.lst` lists `main.c` and the framework functions that it uses.

## Build and run

You need Docker with the image `z88dk/z88dk:latest`, GNU make and Python 3.9 or later.

```
cd examples/02-hello
make
```

`make` writes `build/debug/hello.nex`. To see the project's files:

```
python3 ../../tools/sp.py bank list
```

Copy `build/debug/hello.nex` onto the SD card of a Next, or into an SD card image, and open it in the NextZXOS Browser. Another way is to type `.nexload hello.nex` in its folder.

To make a project like this one from nothing, use the commands in [docs/getting-started.md](../../docs/getting-started.md): `sp.py new hello --empty`, and `sp.py lib add` for each function in `src/main.lst`.
