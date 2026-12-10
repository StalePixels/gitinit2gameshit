# Changelog

## 0.2.0 - WIP

- `sp.py dotn append`: appends a data file to a dot command, with the same trailer as `sp.py nex append` ([docs/tools.md](docs/tools.md#sppy-dotn-append)).
- `sp_dot_data_open`, `sp_dot_data_seek`, `sp_dot_data_seek_fwd`, `sp_dot_data_seek_bwd`, `sp_dot_data_read`, `sp_dot_map_load`, `sp_dot_map_read` and `sp_dot_map_read_page`: read data appended to a dot command's own file. They share their code with the `sp_nex_` functions. In a dot command build the `df` reader reads its data file with them ([docs/file.md](docs/file.md#data-appended-to-a-dot-command)).
- `sp.py lib add` takes a function's `**Calls in a dot command**` line in a dot command project ([docs/tools.md](docs/tools.md#sppy-lib-add)).
- `sp_nex_map_read`: the `nop` that came before the first CRC read now comes after the second, so the token read gets its own byte from the port, which takes 16 T-states a byte ([docs/file.md](docs/file.md)).
- New folder `zxn`: `zxn/zxn.h`, the Next names that z88dk does not give. It has ports (`SP_IO_KEMPSTON_1`, `SP_IO_MOUSE_X` and others), a 16-bit `SP_SYSVAR_FRAMES`, print control codes for `printf` (`SP_PRINT_INK`, `SP_PRINT_AT` and others), the two blend layer orders of NextReg 0x15, and sprite X helpers. It includes z88dk's `<arch/zxn.h>` and `<arch/zxn/sysvar.h>` ([docs/zxn.md](docs/zxn.md)).
- The library and the examples name the ports, NextRegs, esxDOS calls and system variables they use, and the register bits that z88dk has names for, with z88dk's names or `zxn.h`'s in place of the numbers. Assembly files get z88dk's names from `config_zxn_private.inc`. The built code is the same.

## 0.1.1 - 20261209

- `sp.py new` adds the framework submodule from `https://github.com/StalePixels/gitinit2gameshit.git`, so it needs no SSH access to GitHub ([docs/tools.md](docs/tools.md#sppy-new)).
- The `Makefile` that `sp.py new` makes, and every example's, has one folder per build type: `make` builds in `build/debug/` and `make release` in `build/release/`, each with its own objects and link map in `tmp/`, and the program has the same name in both. Each type builds only what changed in its own folder, so a change of type needs no clean. `sp.py audit` reads the link map of every type ([docs/tools.md](docs/tools.md#sppy-new)).
- **Projects made before 0.1.1 must update their build.** `sp.py` writes a project's `Makefile` only at `sp.py new`, so an older project still builds into `build/` and `build/tmp/`, and its `release` target still runs `make clean` first. Run `tools/sp_upgrade.py` in the project's folder: it upgrades the `Makefile` and lists every script, test and doc that names an old build path, for you to move to the type's folder.
- `tools/sp_upgrade.py`: a tool that upgrades your project to the framework's version. For now it upgrades the `Makefile`, with a three-way merge that keeps your own changes, and lists old build paths. It shows each change as a diff and asks before it writes. `sp.py new` writes the framework version into the `Makefile`, and the tool writes the version it upgraded to ([docs/tools.md](docs/tools.md#sp_upgradepy)).

## 0.1.0 - 20261208

First draft.

- `sp.py core set`, `core clear` and `core show`: a project states the core version it requires. The build defines `SP_CORE_REQUIRED`, and a NEX carries the version in its header, so `.nexload` refuses it on an older core. A folder that needs a newer core than the project states stops the build with `#error` ([docs/tools.md](docs/tools.md#sppy-core-set)).
- New folder `cache`: the top 2 MB of a 4 MB Next as a cache, through the zxnDDMA with physical addresses. `sp_cache_check` finds out whether the top 2 MB is fitted; `sp_cache_put` and `sp_cache_get` copy between it and RAM pages, and `sp_cache_copy` between any physical addresses, in transfers of at most 255 bytes. Needs core 3.03.03 ([docs/cache.md](docs/cache.md)).
- `sp_cache_get_l2_320`: copies a rectangle from the cache, packed column by column, to a 320x256 Layer 2 buffer at an x and y, in transfers of at most 255 bytes. It reaches the screen in every bank. Needs core 3.03.03 ([docs/cache.md](docs/cache.md)).
- `sp_df_open_at`: `sp_df_open` for a program that knows the file offset where its data file starts, in place of the search from the end of the NEX ([docs/df.md](docs/df.md)).
- New folder `vidplayer`: PLAYVID, aralbrec's video player dot command from the System/Next distribution, built with the framework ([docs/vidplayer.md](docs/vidplayer.md)). Six formats of uncompressed video with sound, played from the SD card. MIT, through the Next License.
- New folder `df`: a data file appended to a NEX, read at run time ([docs/df.md](docs/df.md)). Text tables are read one record at a time and blobs whole, raw or packed with zx7, into a buffer or a bank. The reader runs in an 8K CODE page and keeps the directory, the record offsets of the tables read last and the last two unpacked chunks in RAM pages of its own.
- Packed text tables: with `pack`, a text table is stored in chunks of whole records, each packed with zx7 on its own. The reader unpacks a chunk into a CHUNK page that holds the last two chunks read (`chunk_page` in `sp_df_cfg_t`, `chunk` in `df.json`).
- Split text tables: a text table over 65,535 bytes is stored as several entries, and `sp_df_text` and `sp_df_count` read over all of them by the id of the first.
- `sp.py lib add` puts a function whose doc says `**Links in** main memory.` in `src/main.lst`, and with it every function that it calls.
- `tools/sp_df.py`: builds the data file and its C header from a data folder: text tables in CP437 or 7-bit text, with slots, fielded tables and families, and blobs stored raw, already packed, or packed by the builder ([docs/tools.md](docs/tools.md#sp_dfpy)).
- `sp.py audit` leaves out names that the file defines itself, calls of function-like macros from the file and the headers it includes, and the argument of a macro that passes it to `sp_far16` or `sp_far8` as the code to call. It reads `#if`, `#ifdef`, `#ifndef`, `#elif` and `#else` as the preprocessor does, with the defines given with `-D`, so a macro that the preprocessor removes does not hide a call. `--map` names the link map to read.
- Record tables in the data file: fixed-size records with unsigned, signed, flag, enum, reference and child fields, record ids and a companion text table for their strings. `sp_df.py` reads them from `tables/*.json` and writes their layout to the C header as macros and a `typedef struct`. `sp_df_rec` reads one record of a raw record table; `sp_df_count` and the three loads take a record table too.
- New library folder `copper`: copper instructions (`SP_COPPER_WAIT`, `SP_COPPER_MOVE`, `SP_COPPER_NOOP`, `SP_COPPER_HALT`), `sp_copper_load` and `sp_copper_mode`.
- Library folders: `layer2`, `sprite`, `palette`, `dma`, `draw`, `tilemap`, `mem`, `irq`, `input`, `uart`, `esp`, `file`, `text`, `rand`.
- `tools/sp.py`: makes NEX and dot command projects, manages their 16K CODE banks, 8K CODE pages and library file lists, puts data files into banks (`asset add`, with `--no-size` for data that fills its bank, and `asset remove`), reports code that uses a name in another bank (`audit`), runs `make check`.
- `sp.py gfx`: converts PNG and BMP images to palettes, Layer 2 screens, sprite patterns, tiles, tilemaps, ULA screens and 1-bit fonts, reduces images to Next colours, scales images and describes files.
- Examples: `01-keys`, `02-hello`, `03-snek`, `04-bounce`, `05-doodle`.
- Tutorials in `docs/tutorials/`, one for each example.
- `sp_nex_map_load`, `sp_nex_map_read` and `sp_nex_map_read_page`: read the data appended to a NEX straight from the SD card through the file's map of card addresses, in the same time anywhere in the file; fragmented files work while their map fits in the RAM given ([docs/file.md](docs/file.md#fast-reads-of-the-appended-data)).
- `sp_nex_map_progress`: a function that `sp_nex_map_load` calls after each DISK_FILEMAP call, with the file sectors mapped so far and the file's size, for a progress meter during the load ([docs/file.md](docs/file.md#sp_nex_map_load)).
- `vp_nex_sound`: plays in a NEX with or without sound, through the player's silent entries, with the same frame timing ([docs/vidplayer.md](docs/vidplayer.md#vp_nex_sound)).
- `VP_NEX_FRAGMENTS`, the card pieces a video played in a NEX can have, can be set by the project for the compiler and the assembler ([docs/vidplayer.md](docs/vidplayer.md#the-fragment-table)).
- `sp_nex_data_seek_fwd` and `sp_nex_data_seek_bwd`: move the file position of the appended data forward or back from where it is ([docs/file.md](docs/file.md)).
- `sp_joy1_read` and `sp_joy2_read`: read pad 1 (port 0x1F) and pad 2 (port 0x37) with all their bits, fire 2 and the MD pad's A and Start included; `SP_JOY_*` names the bits, and `SP_JOY_MODE_1` and `SP_JOY_MODE_2` take each joystick's mode from NextReg 0x05 ([docs/input.md](docs/input.md#sp_joy1_read)).
- `sp_dot_run`: runs a dot command from a NEX with `M_EXECCMD`. It runs the call with interrupts off and, when hardware IM2 is on, in IM 1, and puts the interrupt mode back afterwards. NEX only ([docs/file.md](docs/file.md#sp_dot_run)).
- `sp_page_alloc`, `sp_page_free` and `sp_page_run_reserve` are for dot commands only: a NEX owns all the RAM and plans its own pages, and in a NEX build they stop the build with `#error` ([docs/mem.md](docs/mem.md#ram-in-a-nex)).
