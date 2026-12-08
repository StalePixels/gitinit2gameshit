# bounce

A small example game for the framework. Six balls bounce around a Layer 2 background, and you move a paddle under them with the keys `O` and `P`. Each ball that lands on the paddle bounces back up and adds one to the score at the top left.

The tutorial [docs/tutorials/04-bounce.md](../../docs/tutorials/04-bounce.md) walks through the code.

![bounce running](screenshot-display.png)

## What it shows

- A 320x256 Layer 2 background, drawn with `sp_l2_320_rect_fill` and `sp_draw_line`.
- Hardware sprites over the whole 320x256 area: three balls with 8-bit patterns, three with 4-bit patterns (with their own sprite palette), and a paddle that is one 16x16 pattern scaled to four times its width. A sprite is placed at the Layer 2 pixel position of its top left corner. See [../../docs/sprite.md](../../docs/sprite.md).
- Sprite art as PNG files in `art/`. The Makefile turns them into pattern files with `sp.py gfx sprites`, and `src/art.asm` includes the files in the program.
- A score drawn as seven-segment digits on Layer 2, with rectangle fills.
- A code bank. The ball movement is `fx_step` in `src/fx/fx.c`, in bank 40, and `src/main.c` calls it every frame with `sp_far16`. The game state it works on (`balls`, `paddle_x`, `score`) is in main memory, declared in `src/game.h`.
- Keyboard input with z88dk's `in_inkey`.

## Keys

| Key | Action |
|---|---|
| `O` | paddle left |
| `P` | paddle right |

## Build

You need Docker with the image `z88dk/z88dk:latest`, GNU make and Python 3.9 or later.

```
cd examples/04-bounce
make
```

`make` writes `build/debug/bounce.nex`. Copy it to the SD card and start it from the NextZXOS Browser or with `.nexload bounce.nex`.

To make a project like this one from nothing, use the commands in [docs/getting-started.md](../../docs/getting-started.md): `sp.py new bounce --empty`, `sp.py bank add fx 40`, then `sp.py lib add FUNCTION main` for each library function in `src/main.lst`. The program's own files are the sources in `src/`, the PNG files in `art/` and the graphics rules in the `Makefile`. Add `art.asm` to `src/main.lst` and `fx.c` to `src/fx/fx.lst` by hand. [docs/tools.md](../../docs/tools.md) describes every `sp.py` command.
