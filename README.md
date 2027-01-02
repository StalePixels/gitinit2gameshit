# Git Init to Games Hit

An agent first C framework for building awesome Next software.

This is a library of C source functions for the ZX Spectrum Next, for z88dk with zsdcc (`-clib=sdcc_iy`). It is not a compiled library. A program adds the files it needs to its own build, usually to the file list of one of its memory banks, and compiles them with that bank's flags. The program decides which bank each function is in.

## Starting a project

`tools/sp.py` makes a new project with a working Makefile, a first program and the framework as a submodule. It also adds banks and library functions to the project's file lists, with the library functions that each one calls. Start with [docs/getting-started.md](docs/getting-started.md). Every command is in [docs/tools.md](docs/tools.md). `sp.py gfx` converts PNG and BMP images to palettes, Layer 2 screens, sprite patterns, tiles, tilemaps, ULA screens and 1-bit fonts, in the formats the library loads; see [docs/gfx.md](docs/gfx.md).

## Using it by hand

1. Add this repo to your program, for example as a submodule.
2. Compile with `-I` set to this repo's `src/` folder, and include a folder's header, for example `#include "layer2/layer2.h"`.
3. Add the `.c` and `.asm` files you call to your bank file lists (`.lst`). Each function is in a file with the same name, for example `src/layer2/sp_l2_320_pixel_put.c`. A function with a list of its own, for example `src/file/sp_nex_map_read.lst`, needs only one line, `@` and that list's path: the list brings everything the function calls. Such lists need the file list code of the `Makefile` that `sp.py new` writes ([docs/tools.md](docs/tools.md#file-lists)), which also puts each `_main` list in main memory and compiles each file once.

**When in doubt, bank it up.** A 2 MB Next has 1792K of RAM, main memory has under 16K of it, and changing a bank takes a few instructions. Code that does not have to be there all the time, tables, letters, pictures and maps go in a bank ([docs/mem.md](docs/mem.md)).

Every name in the library starts with `sp_` (macros and constants `SP_`).

Agents: start with [AGENTS.md](AGENTS.md).

Read the doc of each folder before you use it. It gives, for every function, the MMU slots and registers that it changes and the other library functions that it calls. A function that calls another library function needs that function in the same bank or in main memory. Code in a 16K CODE bank runs at 0xC000 to 0xFFFF (MMU slots 6 and 7), and code in an 8K CODE page at 0xC000 to 0xDFFF (MMU slot 6). `sp_far16`, `sp_far16_ptr`, `sp_far16_u8`, `sp_far8` and `sp_far8_ptr` map them there for the call ([docs/mem.md](docs/mem.md)).

## NEX and dot command builds

A program built as a dot command (`-subtype=dotn`) must also pass `-Ddotn` to zcc. The define changes how the library pages memory:

- `sp_far16`, `sp_far16_ptr`, `sp_far16_u8`, `sp_far8`, `sp_far8_ptr`, the `sp_data` functions, `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` look the program's bank page numbers up in `_z_page_table`.
- The Layer 2 functions map Layer 2 pages into the MMU slot `SP_L2_MMU_SLOT` (default 2), because DivMMC overrides the Layer 2 port mapping while a dot command runs. This is slower than the NEX method.
- A function that cannot work in a dot command stops the build with `#error`, or compiles and returns an error at run time. Its folder doc says which.
- `sp_dot_run` runs a dot command from a NEX. NextZXOS does not let a dot command run another one, so in a dot command build it stops the build with `#error` ([docs/file.md](docs/file.md#sp_dot_run)).
- The `sp_dot_data` and `sp_dot_map` functions read data appended to the dot command's own file. In a NEX build they stop the build with `#error`; a NEX uses the `sp_nex_data` and `sp_nex_map` functions ([docs/file.md](docs/file.md#data-appended-to-a-dot-command)).
- `sp_page_alloc`, `sp_page_free` and `sp_page_run_reserve` get RAM pages from NextZXOS, and work only in a dot command. A NEX owns all the RAM and plans its own pages, so in a NEX build these functions stop the build with `#error` ([docs/mem.md](docs/mem.md#ram-in-a-nex)).

[docs/mem.md](docs/mem.md) and [docs/layer2.md](docs/layer2.md) give the details.

## Desktop builds (experimental)

**Experimental.** Desktop builds are not ready for general use, and can change in any version.

`sp.py desktop build` builds a project for macOS or Linux with SDL3, from the same C source. The program runs on a model of the Next's screen layers, sprites, sound chips and memory. It cannot run Z80 assembly, and it says nothing about speed on a Next. [docs/desktop.md](docs/desktop.md) has the rules.

## Core versions

A project can state the core version it requires with `sp.py core set`. A folder that needs a newer core, such as `cache` (core 3.03.03), stops the build with `#error` without it. In a NEX the setting also goes into the NEX header. See [docs/tools.md](docs/tools.md#sppy-core-set).

## Folders

| Folder | Doc |
|---|---|
| `src/layer2` | [docs/layer2.md](docs/layer2.md) |
| `src/iso3d` | [docs/iso3d.md](docs/iso3d.md) |
| `src/room` | [docs/room.md](docs/room.md) |
| `src/sprite` | [docs/sprite.md](docs/sprite.md) |
| `src/palette` | [docs/palette.md](docs/palette.md) |
| `src/dma` | [docs/dma.md](docs/dma.md) |
| `src/draw` | [docs/draw.md](docs/draw.md) |
| `src/tilemap` | [docs/tilemap.md](docs/tilemap.md) |
| `src/mem` | [docs/mem.md](docs/mem.md) |
| `src/irq` | [docs/irq.md](docs/irq.md) |
| `src/copper` | [docs/copper.md](docs/copper.md) |
| `src/input` | [docs/input.md](docs/input.md) |
| `src/uart` | [docs/uart.md](docs/uart.md) |
| `src/esp` | [docs/esp.md](docs/esp.md) |
| `src/file` | [docs/file.md](docs/file.md) |
| `src/df` | [docs/df.md](docs/df.md) |
| `src/text` | [docs/text.md](docs/text.md) |
| `src/rand` | [docs/rand.md](docs/rand.md) |
| `src/vidplayer` | [docs/vidplayer.md](docs/vidplayer.md) |
| `src/cache` | [docs/cache.md](docs/cache.md) |
| `src/clock` | [docs/clock.md](docs/clock.md) |
| `src/sound` | [docs/sound.md](docs/sound.md) |
| `src/speech` | [docs/speech.md](docs/speech.md) |
| `src/tracker` | [docs/tracker.md](docs/tracker.md) |
| `src/ay` | [docs/ay.md](docs/ay.md) |
| `src/zxn` | [docs/zxn.md](docs/zxn.md) |
| `desktop` (experimental) | [docs/desktop.md](docs/desktop.md) |
| `tools` | [docs/tools.md](docs/tools.md) |
| `tools` (graphics) | [docs/gfx.md](docs/gfx.md) |
| `tools` (data files) | [docs/tools.md](docs/tools.md#sp_dfpy) |
| `tools` (samples) | [docs/tools.md](docs/tools.md#sppy-snd) |
| `tools` (songs) | [docs/tools.md](docs/tools.md#sppy-trk) |
| `tools` (the voice) | [docs/tools.md](docs/tools.md#sp_saypy) |
| `tools` (English to speech symbols) | [docs/tools.md](docs/tools.md#sppy-say) |
| `examples/songs` | [examples/songs/README.md](examples/songs/README.md) |

[docs/tutorials/README.md](docs/tutorials/README.md) lists the tutorials, which walk through the programs in `examples/` from simple to complex.

## Checking the code

`make check` compiles every file on its own with zsdcc in the `z88dk/z88dk:latest` Docker image, once for a NEX and once with `-Ddotn`. `make check DIRS=src/layer2` compiles one folder. The check proves that the files compile. It does not link or run them.

## Versions

The version is in `VERSION` and follows `MAJOR.MINOR.PATCH`:

- A breaking change increases MAJOR. A breaking change is a changed signature, a changed behaviour or a removed function.
- A new folder increases MINOR.
- New functions in an existing folder increase PATCH.

Each function's doc gives the version that added it (`Since`). `CHANGELOG.md` lists the changes in each version.

## Licence

MIT: see `LICENSE`. A program built with the framework contains framework code, so it carries the MIT notice, for example in its README or credits. `src/vidplayer` is aralbrec's PLAYVID, MIT through the Next License; `src/vidplayer/CREDITS.md` gives its terms. `tools/sp_say_words.txt` and `tools/sp_say_rules.txt` are made from the CMU Pronouncing Dictionary, and the notice at the top of each gives its terms.
