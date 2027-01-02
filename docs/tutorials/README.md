# Tutorials

These tutorials teach the framework one program at a time. Each one walks through the code of a complete program in `examples/`, in the order a reader needs, and explains why the code is written the way it is. The reasons come from hardware, timing and memory.

The series starts simple and gets harder. Each tutorial assumes the ones before it. When a tutorial needs something an earlier one taught, it links back instead of repeating it.

## Before you start

- Read [docs/getting-started.md](../getting-started.md). Its list of requirements covers Docker with the `z88dk/z88dk:latest` image, GNU make, and Python 3.9 or later.
- You must know C. The tutorials explain the Next hardware and the framework, but not the C language.
- Each example uses the framework from the same repository, through its `banks.mk`, which sets `SP_LIB := ../..`. So the example builds as it is in a clone of this repository. Keep the example's files open beside the tutorial as you read.

## The series

1. [01-keys](01-keys.md). It covers the text-mode tilemap, a loop that runs once per video frame, and two ways to read the keyboard. One reads a key that is held, and the other reads a single press.
2. [02-hello](02-hello.md). It covers a line input with DELETE and ENTER, which uses the single-press reader from 01-keys, and a greeting made with the C string functions.
3. [03-snek](03-snek.md). It is a game that covers the 80x32 tilemap, game code in a 16K memory bank called with `sp_far16`, random numbers with `rand` and `sp_shuffle_u8`, and reading the tilemap back.
4. [04-bounce](04-bounce.md). It uses Layer 2 at 320x256 and hardware sprites converted from PNG files, with 8-bit and 4-bit sprite patterns and a sprite palette. It also shares game state between main memory and a bank.
5. [05-doodle](05-doodle.md). It is a dot command that covers the Kempston mouse, drawing on Layer 2, a sprite pointer, and a palette made in code. It also covers how to put the screen and palette back before the program returns to NextZXOS.
6. [06-haggis](06-haggis.md). It is an isometric game that covers the `iso3d` engine, a world made as a map in Tiled, rules and pictures at different rates, small effects, held keys with a joystick, a panel on the tilemap, and a tune with sound effects.

Each library function is documented in the doc for its folder in `docs/`. The [README](../../README.md) lists those docs.
