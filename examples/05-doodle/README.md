# doodle

A dot command for the ZX Spectrum Next. It switches to Layer 2 and lets you draw with a Kempston mouse. When you press SPACE it puts the screen and palette back as it found them and returns to NextZXOS.

The tutorial [docs/tutorials/05-doodle.md](../../docs/tutorials/05-doodle.md) walks through the code.

![The program with lines and ellipses drawn](screenshot-display.png)

The picture is a snapshot of the program running. The Next draws its pixels twice as tall as wide, so the file is shown here at twice its height. `screenshot.png` is the same snapshot at its original size.

## Controls

| Input | Action |
|---|---|
| Move the mouse | Moves the arrow, a hardware sprite |
| Left button, held | Draws a line from the last point to the pointer. The colour changes along the line |
| Right button | Draws an ellipse around the pointer |
| P | Moves the colours of the palette along by five entries |
| C | Clears the screen |
| SPACE | Restores the screen and palette, then returns to NextZXOS |

## How it works

- The screen is Layer 2 at 256x192, with a palette of black and a rainbow of 60 entries. No rainbow entry uses the global transparent colour, 0xE3, because Layer 2 does not show that colour.
- `src/main.c` reads the mouse, moves the sprite and handles the keys. It saves NextReg 0x15, 0x4B and 0x70, the Layer 2 display state and the Layer 2 palette at the start, and writes them back at the end.
- The drawing code is in `src/art/art.c`, in 16K bank 40. Main memory fills `art_cmd` and calls `art_line`, `art_ellipse` or `art_clear` with `sp_far16`. As this is a dot command (built with `-Ddotn`), `sp_far16` looks up the page that NextZXOS gave to bank 40.
- The Layer 2 contents are not saved. After the program ends, Layer 2 memory still holds the picture, but it is not shown.

## Build

You need Docker with the image `z88dk/z88dk:latest`, GNU make and a POSIX shell. From this folder:

```
make
```

This writes `build/debug/doodle`. The framework is two folders up (`SP_LIB` in `banks.mk`), so the folder works as it is in a clone of the framework. [../../docs/getting-started.md](../../docs/getting-started.md) describes the build and the layout.

## Put it on an SD card

1. Copy `build/debug/doodle` to the `dot` folder of the SD card. Name it `DOODLE`.
2. Start the Next and type `.doodle` at the NextZXOS command line.

Do not copy files into an SD card image while an emulator has it open.
