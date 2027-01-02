# Getting started

This page goes from an empty directory to a NEX program and a dot command that run on a ZX Spectrum Next, made with `tools/sp.py`. [tools.md](tools.md) describes each command in full.

The framework is the git repository `gitinit2gameshit` (Git Init to Games Hit). `path/to/gitinit2gameshit` below means your checkout of it.

## What you need

- Docker, with the image `z88dk/z88dk:latest` (`docker pull z88dk/z88dk:latest`). The build runs z88dk's `zcc` with zsdcc in this image. Nothing of z88dk needs to be installed on your computer.
- GNU make and a POSIX shell.
- Python 3.9 or later, for `sp.py`.
- git and a network connection, unless you use a framework checkout that you already have (`--lib-path`) or a copy of the framework (`--no-git`).

## Make a NEX program

```
python3 path/to/gitinit2gameshit/tools/sp.py new mygame
cd mygame
make
```

`new` makes the directory `mygame`, starts a git repository in it, and adds the framework as a submodule at `lib/gitinit2gameshit`. To use a framework checkout that you already have instead, add `--lib-path path/to/gitinit2gameshit`. To run no git command at all, add `--no-git`: `new` then copies the framework into `lib/gitinit2gameshit` and starts no repository.

`make` writes `build/debug/mygame.nex`. It prints one line for each step; `make V=1` prints the full Docker and `zcc` commands. `make release` writes `build/release/mygame.nex`, with the slower, deeper register allocation that a release needs. Each build type has its own folder and builds only what changed in it ([tools.md](tools.md#sppy-new)). The program sets Layer 2 to 256x192, fills it with blue, draws coloured rectangle outlines and shows it. It then runs until the machine is reset.

From now on, run `sp.py` from inside the project. With the submodule or `--no-git`, it is `lib/gitinit2gameshit/tools/sp.py`. With `--lib-path`, it is `tools/sp.py` in that checkout. The examples below use the submodule path:

```
python3 lib/gitinit2gameshit/tools/sp.py bank list
```

## Make a dot command

```
python3 path/to/gitinit2gameshit/tools/sp.py new mytool --dotn
cd mytool
make
```

`make` writes `build/debug/mytool`, a dot command. It draws the same picture as the NEX, waits for SPACE, hides Layer 2 and returns to NextZXOS. A dot command name has at most 8 characters.

To start from an empty program instead, add `--empty` to `new`: `src/main.c` then has an empty `main()`, and `src/main.lst` has no library files. A NEX's empty `main()` loops forever, because a NEX has nothing to return to.

## Add a bank and call code in it

Main memory is small, so larger programs put code in 16K banks. Code in a bank runs at 0xC000 while the bank is mapped there. Main memory maps it and calls it with `sp_far16`.

1. Make the bank:

   ```
   python3 lib/gitinit2gameshit/tools/sp.py bank add gfx 40
   ```

   This makes `src/gfx/gfx.lst` and adds bank 40 to `banks.mk`.

2. Write the code for the bank. `src/gfx/gfx.h`:

   ```c
   #define GFX_BANK 40
   void *gfx_draw(void);
   ```

   `src/gfx/gfx.c`:

   ```c
   #include <stdint.h>
   #include "layer2/layer2.h"
   #include "draw/draw.h"
   #include "gfx.h"

   void *gfx_draw(void)
   {
       sp_draw_line(0, 0, 255, 191, 0xFF, sp_l2_256_pixel_put);
       sp_draw_line(255, 0, 0, 191, 0xFF, sp_l2_256_pixel_put);
       sp_draw_ellipse(128, 96, 60, 40, 0xE0, sp_l2_256_pixel_put);
       return 0;
   }
   ```

   Add `gfx.c` as a line of `src/gfx/gfx.lst`. A function that `sp_far16` calls takes no arguments and returns `void *`.

3. Add the library functions to the bank, and `sp_far16` to main memory:

   ```
   python3 lib/gitinit2gameshit/tools/sp.py lib add sp_draw_line gfx
   python3 lib/gitinit2gameshit/tools/sp.py lib add sp_draw_ellipse gfx
   python3 lib/gitinit2gameshit/tools/sp.py lib add sp_far16 main
   ```

   `sp_l2_256_pixel_put` is already in main memory, because `src/main.c` uses it, and code in a bank can call main memory. Read what `lib add` prints. Here it says that `sp_far16` must be in main memory, and points to the "Rules for the caller" of `docs/draw.md`, which say that the plot function must be in the same bank as the draw functions or in main memory.

   For a library function with a list of its own, `lib add` writes one line, `@` and the path of that list, and the list brings everything the function calls ([tools.md](tools.md#file-lists)). The other functions get their file and the files of what they call, one line each.

   `sp.py lib remove FUNCTION BANK` takes a function out of a list again, for example one that `new` added to `src/main.lst` and your program no longer calls.

4. Call the bank from `src/main.c`, before `sp_l2_show()`:

   ```c
   #include "mem/mem.h"
   #include "gfx/gfx.h"
   ...
       sp_far16(gfx_draw, SP_BANK16(GFX_BANK));
   ```

5. Run `make` again. In the link map, `build/debug/tmp/mygame.map`, `_gfx_draw` is at 0xC000 in section `BANK_40`, because `gfx.c` is the first file in `src/gfx/gfx.lst`.

6. Run `python3 lib/gitinit2gameshit/tools/sp.py audit`. It reports each place where code in one bank, or in main memory, uses a function or data in another bank without `sp_far16` or one of the other calls in [mem.md](mem.md). The linker does not report this, and the program then jumps into whatever bank is mapped. See [tools.md](tools.md).

7. Run `python3 lib/gitinit2gameshit/tools/sp.py size`. It lists the bytes that each bank uses and has free. With a bank's name, it lists every function and data item in it ([tools.md](tools.md#sppy-size)).

The same steps work for a dot command. There, `sp_far16` finds the RAM page that NextZXOS gave to bank 40 in `_z_page_table`.

## Using converted graphics

`sp.py gfx` converts PNG and BMP images into the files that the library loads: sprite patterns, palettes, Layer 2 images, tiles and fonts. [gfx.md](gfx.md) describes each command and which library function loads its output. `sp.py asset add` then puts such a file into a bank, or into main memory, with C names for its start and its size ([tools.md](tools.md)).

For example, two 16x16 sprites drawn side by side in `art/ball.png`, shown from bank `gfx`:

```
python3 lib/gitinit2gameshit/tools/sp.py gfx sprites art/ball.png --std --palette none --out art/ball.spr
python3 lib/gitinit2gameshit/tools/sp.py asset add art/ball.spr gfx
python3 lib/gitinit2gameshit/tools/sp.py lib add sp_spr_8bpp_pattern_upload gfx
python3 lib/gitinit2gameshit/tools/sp.py lib add sp_spr_attr4_set gfx
python3 lib/gitinit2gameshit/tools/sp.py lib add sp_spr_layers_set gfx
```

In `src/gfx/gfx.c`, which runs with bank `gfx` mapped, so the data is readable:

```c
#include <stdint.h>
#include <arch/zxn.h>
#include "sprite/sprite.h"

extern const uint8_t ball_spr[];
extern const uint16_t ball_spr_size;

void *gfx_sprites(void)
{
    sp_spr_8bpp_pattern_upload(0, (uint8_t)(ball_spr_size / 256), ball_spr);
    sp_spr_attr4_set(0, 32 + 40, 32 + 40, 0, SP_SPR_VISIBLE);
    sp_spr_attr4_set(1, 32 + 200, (uint8_t)(32 + 136), 1, SP_SPR_VISIBLE);
    sp_spr_layers_set(RSLS_SPRITES_VISIBLE | RSLS_LAYER_PRIORITY_SLU);
    return 0;
}
```

`--std` gives each pixel the index of its colour in the standard palette, so no palette needs to be loaded. Sprite position (32, 32) is the top left pixel of the 256x192 screen ([sprite.md](sprite.md)). The `RSLS_*` names come from z88dk's `<arch/zxn.h>`. To have `make` convert the image, add a rule to the `Makefile` that runs the `gfx` command for the data file.

## Require a core version

Some framework folders use hardware that only newer cores have. The `cache` folder, for example, needs core 3.03.03 for the zxnDDMA. Such a folder stops the build with `#error` unless the project states that it requires that core or a newer one:

```
python3 lib/gitinit2gameshit/tools/sp.py core set 3.03.03
```

The setting goes in `banks.mk`. For a NEX it is also written into the NEX header, so `.nexload` refuses to start the program on an older core. Without the setting, every folder that needs no particular core still builds. [tools.md](tools.md#sppy-core-set) gives the details.

## Changing a scene

A new scene, such as a menu after a game or a new room or level, often loads new tile definitions, sprite patterns or palettes. The hardware shows each layer while the program writes it, so a load that runs over more than one frame shows half the old picture and half the new one, or tears.

Turn every layer that the load changes off first, load everything, then turn the layers back on:

1. Turn the layers off:
   - Layer 2: `sp_l2_hide` ([layer2.md](layer2.md)).
   - The tilemap: clear NextReg 0x6B bit 7 (`RTC_ENABLE_TILEMAP`) with z88dk's `ZXN_WRITE_REG` ([tilemap.md](tilemap.md)).
   - Sprites: `sp_spr_layers_set` without `RSLS_SPRITES_VISIBLE` ([sprite.md](sprite.md)).
   - The ULA screen: set NextReg 0x68 bit 7.
2. Load the palettes, tile definitions, sprite patterns, the tilemap and the Layer 2 picture.
3. Turn the layers back on.

A layer that is off shows nothing, so the screen shows the colour of the layers below, or the fallback colour (NextReg 0x4A), until the layers come back on together.

## Leaving a dot command cleanly

A dot command returns to NextZXOS, which keeps using the screen, the palettes and the hardware settings that the program left. Before `main()` returns, put back what the program changed. Read each value at the start, and write it back at the end.

- **Layer 2:** `sp_l2_hide`, or the earlier display state, which NextReg 0x69 bit 7 shows. Also the mode and palette offset (NextReg 0x70, `sp_l2_mode_set`), the bank (NextReg 0x12, `sp_l2_bank_set`) and the clip window (`sp_l2_clip_set`). See [layer2.md](layer2.md).
- **Palettes:** save each palette that the program changes with `sp_pal_9bit_save` and load it back with `sp_pal_9bit_load`. See [palette.md](palette.md).
- **Sprites:** `sp_spr_hide_all`, and the settings of `sp_spr_layers_set` (NextReg 0x15), `sp_spr_transparency_set` (NextReg 0x4B) and `sp_spr_clip_set`. See [sprite.md](sprite.md).
- **Tilemap:** the NextRegs that `sp_tmap_setup` writes. See [tilemap.md](tilemap.md).
- **Interrupts:** `sp_irq_im2_on` changes the interrupt mode, the I register and NextRegs 0xC0 and 0xC4 to 0xC6. Its "Changes" line in [irq.md](irq.md) lists them all.
- **Copper:** the run mode (NextReg 0x62 bits 7:6, `sp_copper_mode`) and every NextReg that the copper lists write. See [copper.md](copper.md).
- **Memory:** MMU slots that `sp_mmu_pair_map` or `sp_mmu_slot_map` changed, and every page from `sp_page_alloc` or `sp_page_run_reserve`. See [mem.md](mem.md).

Read a NextReg with z88dk's `ZXN_READ_REG` from `<arch/zxn.h>`. The "Changes" line of each library function lists what it changes. A NEX does not return to NextZXOS, so it needs none of this.

## Run the program

An emulator of the ZX Spectrum Next that runs NextZXOS from an SD card image runs both programs in the same way as a Next.

- **NEX:** copy `build/debug/mygame.nex` (or `build/release/mygame.nex`) onto the SD card, or into the SD card image. Open it in the NextZXOS Browser, or type `.nexload mygame.nex` at the command line in its folder.
- **Dot command:** copy `build/debug/mytool` (or `build/release/mytool`) into the `/dot` folder of the SD card, with the name `MYTOOL` or `mytool`. Type `.mytool` at the command line.

Do not copy files into an SD card image while an emulator has it open. Close the emulator first, or the card's file system can be damaged.

Layer 2 is shown above the ULA screen, so the picture covers the NextZXOS screen while the program runs.

## Music

The `tracker` folder plays songs on the three AY chips from the frame interrupt, with the program's own sound effects over them. A song is a text file, `.spm`, and `sp.py trk compile` turns it into the data that the player reads. [tracker.md](tracker.md#adding-it-to-a-program) has the steps, and [examples/songs](../examples/songs/README.md) has songs to start from.

## An isometric game

`sp.py new NAME --iso3d` makes a project with a small isometric room and a figure that walks behind its blocks, and `sp.py add --iso3d` adds the same to a project that you have. The room is a map in `art/map/`, which you edit in Tiled or as text. [iso3d.md](iso3d.md) describes the engine.

## Time and controls

The `clock` folder runs the rules of a game at a fixed rate, such as 25 times a second, while the picture moves in every frame. The speed is the same at 50 and 60 Hz. [clock.md](clock.md#the-main-loop) has the main loop.

For controls, `sp_keys_scan` and `sp_keys_map` read keys that are held together, and join them with a joystick: [input.md](input.md#controls-from-keys-and-a-joystick).

## Speech

The `speech` folder speaks a text while the program runs. The text is written in symbols for sounds, and `sp.py say "Nice shot"` changes English into them. `sp_say_start` takes the symbols, and `sp_say_make` makes the samples, which the program sends to a DAC. [speech.md](speech.md) has the symbols, the bank for the code and the four pages for the tables.

## Checks in the library

Each function checks only what its doc says it checks. Most functions that take a slot, page, pattern, palette range or similar number check it and return an error code without a change when it is out of range. A function that accepts positions off the screen says so in its doc, and skips the part off the screen; the others do not check positions, and the caller keeps them in range. The Layer 2 functions for one mode (`sp_l2_256_*`, `sp_l2_320_*`, `sp_l2_640_*`) check no argument; where a caller needs clipping, there is also a `_clip` form, such as `sp_l2_256_pixel_put_clip`. No function checks a pointer or the size of the buffer it points to. Each module doc with such rules has a "Checks and the caller" part, or for `layer2` the "Coordinates and sizes" part.

## Next steps

- Work through the [tutorials](tutorials/README.md). Each one walks through a complete program in `examples/`, from simple to complex.
- Read the doc of each library folder in `docs/` before you use its functions. Each function's section gives its arguments, the MMU slots and registers it changes, the library functions it calls, and where it may be linked.
- `src/main.lst` and each bank's `.lst` are yours to edit, but use `sp.py lib add` for library functions, so that the functions they call come with them.
- Keep `banks.mk` as `sp.py` writes it. Change the build in `Makefile` and `zpragma.inc`.
