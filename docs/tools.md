# tools

`tools/sp.py` is the framework's command line tool. It makes new projects, adds banks to them, and adds library functions to their file lists. It also runs the framework's `make check`, the graphics conversion commands of `tools/sp_gfx.py`, the sample conversion commands of `tools/sp_snd.py`, the song compiler of `tools/sp_trk.py`, and the text converter of `tools/sp_say_text.py`.

The framework is the git repository `gitinit2gameshit` (Git Init to Games Hit). In this page, `path/to/gitinit2gameshit` means your checkout of it, whatever its folder is called.

It needs Python 3.9 or later and nothing outside Python's standard library. Run it with `python3 tools/sp.py` or, after `chmod +x`, as `tools/sp.py`. Inside a project made with `sp.py new`, the framework is at `lib/gitinit2gameshit`, so the tool is `lib/gitinit2gameshit/tools/sp.py`.

`sp.py --help` lists the commands. `sp.py COMMAND --help` and `sp.py COMMAND SUBCOMMAND --help` describe one command.

## How a project is laid out

| File | Written by | What it is |
|---|---|---|
| `Makefile` | `sp.py new`, then you | The build. `sp.py` never changes it after `new`. It includes `banks.mk`. A line in its header gives the framework version of the project; [`sp_upgrade.py`](#sp_upgradepy) changes the file to a newer version. |
| `banks.mk` | `sp.py` only | The build type, the framework's path, the banks, and the build rule of each bank. Do not edit it by hand. |
| `zpragma.inc` | `sp.py new`, then you | z88dk pragmas: the stack address and the C library settings. |
| `src/main.c` | `sp.py new`, then you | A small program that draws on Layer 2 with library functions. |
| `src/main.lst` | `sp.py`, and you | The files compiled into main memory. |
| `src/NAME/NAME.lst` | `sp.py`, and you | The files compiled into bank `NAME`. |
| `AGENTS.md` | `sp.py new`, then you | Tells a coding agent where the framework docs are and which `sp.py` commands to use. |
| `.gitignore` | `sp.py new`, then you | Ignores `build/`, z88dk's `zcc_opt.def` and the `*.sp-tmp` files that `sp.py` writes before it renames them. Not made with `--no-git`. |
| `lib/gitinit2gameshit` | `sp.py new` | The framework, as a git submodule, or with `--no-git` as a plain copy. Not made with `--lib-path`. |

A `.lst` file has one file name on each line. A path in a `.lst` is relative to the folder of the `.lst`. `sp.py` writes library files as relative paths, for example `../lib/gitinit2gameshit/src/layer2/sp_l2_clear.c` in `src/main.lst`. Add your own `.c` and `.asm` files to a `.lst` by hand.

### File lists

A line that starts with `@` takes in another list: `@../lib/gitinit2gameshit/src/file/sp_nex_map_read.lst` compiles every file that list names. Its path is relative to the list that names it, and a list it takes in can take in others. A library function with a list of its own has it beside its source, with the function's name, for example `src/file/sp_nex_map_read.lst`. That list names the function's file and has an `@` line for the list of each library function it calls, so one `@` line brings everything the function needs. The library folder docs say which functions have a list.

Some code must link in main memory. Such a function's list, `NAME.lst`, takes in `NAME_main.lst`, which holds its file and the lists of what it calls. The build follows these rules:

- Main memory compiles `src/main.lst` and every list called `*_main.lst` that any list of the project reaches, at any depth.
- A bank or page compiles the files of its list that main memory does not have. It calls the copy in main memory.
- Each list compiles a file once, however many `@` lines bring it.
- Two banks or pages that both have a file stop the build, because code in one bank cannot call into another:

  ```
  FILE is in two lists, src/one/one.lst and src/two/two.lst, directly or through their @ lines. Code in one bank or page cannot call into another. Put the function that brings it in main memory, or put both functions in the same bank or page.
  ```

- A list that is missing stops the build with `the file list LIST is missing`.

The `Makefile` that `sp.py new` writes does this in make: `sp_lst_expand`, `sp_lst_lists` and `sp_lst_srcs` read the lists, and `SP_SRCS_main` and `SP_SRCS_NAME` hold the files that main memory and each bank or page compile. A change to a list or to a file it brings compiles that list's object again.

Each build type has its own folder in `build/`: `make` builds the debug type, `build/debug/NAME.nex` for a NEX and `build/debug/NAME` for a dot command, and `make release` builds the release type, `build/release/NAME.nex` or `build/release/NAME`. The program has the same name in every type; only the folder tells them apart. A type's object files and link map are in its `tmp/`, for example `build/debug/tmp/`. `BUILD_TYPE` in the `Makefile` names the type and the folder. Each type builds only what changed in its own folder, so a change of type never needs a clean. `make clean` deletes `build/` and `zcc_opt.def`.

`make` prints one short line for each compile and for the link. `make V=1` prints the full commands, which run `zcc` in Docker. z88dk's own `Notice` lines and compiler warnings are printed in both cases.

### Main memory and banks

Main memory is the code and data that is always mapped. In a NEX it is 0x8000 up to the stack at 0xBFE0. In a dot command, z88dk's startup code and its library are at 0x2000, and the program's own code and data are at 0x8000 up to 0xBBD8, below the stack at 0xBFD8.

A bank is a 16K RAM bank. Its code runs at 0xC000 to 0xFFFF (MMU slots 6 and 7) while it is mapped there. Code in main memory calls a function in a bank with `sp_far16`, `sp_far16_ptr` or `sp_far16_u8` (see [mem.md](mem.md)). Code in a bank can call functions in main memory and in the same bank, but not in another bank. It can also read and write data in main memory. A bank's own static data and constants are compiled into the bank (`--datasegBANK_NN`, `--bsssegBANK_NN`), and they keep their values while the bank is not mapped.

Bank numbers are 16K bank numbers, as in z88dk's `--codesegBANK_NN`. In a dot command they are the program's own numbers: NextZXOS gives the program free RAM when it starts, and `sp_far16` finds the real page in `_z_page_table` (see [mem.md](mem.md)).

### Pages

A page is an 8K CODE page: one half of a 16K bank, with its own `.lst`. Its code runs at 0xC000 to 0xDFFF (MMU slot 6) while it is mapped there, and main memory calls it with `sp_far8` or `sp_far8_ptr`. MMU7 is left as it is during the call, so code in a page can use 0xE000 to 0xFFFF as a data window. A page holds at most 8K of code and data together. [mem.md](mem.md) explains CODE pages and CODE banks.

Page numbers are 8K page numbers: page `2n` is the first half of 16K bank `n` and page `2n + 1` the second. Both halves of one bank can be pages, each with its own code. In a dot command, as for banks, `sp_far8` finds the real page in `_z_page_table`.

How z88dk places a page: the first half of bank `NN` is the section `BANK_NN_L` and the second half `BANK_NN_H`. By default z88dk links `BANK_NN_L` at 0xC000 and `BANK_NN_H` at 0xE000, with the page number in bits 16-23 of the address (`CRT_ORG_BANK_NN_L` and `CRT_ORG_BANK_NN_H` in the zxn target's `zxn_rules.inc`). Where zsdcc takes the high byte of an address in such a section as `address / 256`, z80asm warns `integer range`. For every page, `banks.mk` sets the section's origin, `CRT_ORG_BANK_NN_L` or `CRT_ORG_BANK_NN_H`, to 0xC000: the page's code runs where `sp_far8` maps it, and its addresses fit 16 bits. z88dk's `appmake` puts each section in its half of the bank by section name, whatever its link address, and stops the link with `Error: Section BANK_NN_H exceeds 8k boundary by N bytes` (or `BANK_NN_L`) when a page holds more than 8K.

### What banks.mk holds

```make
SP_TYPE := nex                  # nex or dotn
SP_LIB := lib/gitinit2gameshit      # the framework, relative to the project
SP_CORE := 3.03.03              # the core the project requires, from sp.py core set
SP_BANK_NAMES := gfx
SP_BANK_gfx := 40
SP_PAGE_NAMES := ui
SP_PAGE_ui := 83
SP_PRAGMAS := -pragma-define:CRT_ORG_BANK_41_H=0xC000   # extra zcc options from sp.py
SP_ASSETS_main :=               # data files of each list, from sp.py asset add
SP_ASSETS_gfx := art/ball.spr
SP_ASSETS_ui :=
SP_BANK_OBJS =                  # the bank and page object files to link
```

For each bank there is a rule that compiles the files in `SP_SRCS_NAME` ([File lists](#file-lists)) with `--codesegBANK_NN --constsegBANK_NN --datasegBANK_NN --bsssegBANK_NN`. For each page the rule uses its section, `BANK_NN_L` or `BANK_NN_H`, in the same four options. A bank or page is linked only when its list has a file that main memory does not have.

`banks.mk` starts with a check that the `Makefile` has the file list code. With a `Makefile` from before framework 0.2.0, `make` stops with `banks.mk needs the Makefile of framework 0.2.0 or later`. Run [`sp_upgrade.py`](#sp_upgradepy).

For each page, `SP_PRAGMAS` sets `CRT_ORG_BANK_NN_L` or `CRT_ORG_BANK_NN_H` to 0xC000 (see [Pages](#pages)). A project's `zpragma.inc` needs no line for these origins.

With `SP_CORE`, `SP_PRAGMAS` also defines `SP_CORE_REQUIRED` for the compiler and, in a NEX, sets z88dk's `CRT_CORE_VERSION` for the NEX header (see [sp.py core set](#sppy-core-set)). Without it, neither is set.

For a dot command, `SP_PRAGMAS` also sets z88dk's `DOTN_LAST_PAGE` to the highest 8K page of a bank (`2 * bank + 1`) or a page, and to at least 11. The dot command's page table has one entry for each page up to that one.

The bank rules use names that the `Makefile` defines: `CC`, `CFLAGS`, `TMP_DIR`, `DEPS`, the `dirs` target, the file list functions and `SP_SRCS_NAME`, and `Q` and `SAY` for the output (`banks.mk` gives these two defaults). A `Makefile` that you write yourself must define them too. It must define the file list functions and `DEPS` before `include banks.mk`, because make expands a rule's prerequisites when it reads the rule: names defined later are empty there, and a changed file does not rebuild its bank. `SP_SRCS_NAME` comes after `include banks.mk`, because it needs the bank names. `DEPS` also names the framework's headers through `SP_LIB`, which `banks.mk` sets, so it is defined with `=`, not `:=`, and a change to a framework header compiles every bank again.

When a bank `NAME` has a file `src/NAME/NAME.mk`, `banks.mk` includes it at its end. Put rules there for files that `make` writes for the bank. The `Makefile` sets `CFLAGS` after it includes `banks.mk`, so a plain `CFLAGS +=` there has no effect. Set it for the targets: `$(TMP_DIR)/bank_NAME.o: CFLAGS += -Ibuild/map`.

`sp.py` writes all of `banks.mk` each time it changes it: `new`, `add`, `bank add`, `bank remove`, `asset add`, `asset remove`, `core set` and `core clear`. `lib add` and `lib remove` do not write it. After an update of the framework, any of these commands writes `banks.mk` as that framework makes it, for example `sp.py core set` with the project's own core version, or `sp.py core clear` in a project without one. `sp_upgrade.py` runs each step once, so it does not write `banks.mk` again for a project already at the framework's version.

`sp.py` reads `banks.mk` back to learn the project. It finds the project from the current directory, or from the directory given with `-C`, by looking for `banks.mk` there and in the directories above it.

## Commands

### sp.py new

```
sp.py new NAME [--dotn | --empty | --iso3d [--scroll]] [--lib-path PATH | --no-git]
```

Makes the directory `NAME` with a project in it. `NAME` is also the program name. It must start with a letter and have only letters, digits and `_`. A dot command name has at most 8 characters.

- Without `--dotn` the project builds a NEX. With `--dotn` it builds a dot command (`-subtype=dotn`, compiled with `-Ddotn`).
- Without `--lib-path` or `--no-git`, `new` runs `git init` in the new directory and adds the framework as a git submodule at `lib/gitinit2gameshit`, from `https://github.com/StalePixels/gitinit2gameshit.git`. This needs git and a network connection.
- With `--empty`, `src/main.c` has an empty `main()` and `src/main.lst` names only `main.c`. The project builds as it is. A NEX's `main()` loops forever, because a NEX has nothing to return to.
- With `--iso3d`, the program is a small isometric room with a figure that walks behind blocks, drawn by the [iso3d](iso3d.md) folder. With `--iso3d --scroll`, it is a larger map that scrolls with the figure. The project is an empty one with [`sp.py add --iso3d`](#sppy-add) done, and a `src/main.c` that runs it. Neither goes with `--dotn` or `--empty`.
- With `--lib-path PATH`, the project uses the framework checkout at `PATH` and runs no git command. A relative `PATH` is relative to the current directory. `banks.mk` stores the path relative to the project, worked out from the real paths of both, so a path through a symbolic link gives the same result. The build mounts that directory into the z88dk container as well as the project. `sp.py` is then `PATH/tools/sp.py`, not `lib/gitinit2gameshit/tools/sp.py`.
- With `--no-git`, `new` runs no git command and writes no `.gitignore`. It copies the framework that the running `sp.py` belongs to into `lib/gitinit2gameshit`, without its `.git`, `.gitignore` and `build` files, so the project holds its own copy for any version control or none. `sp.py` is then `lib/gitinit2gameshit/tools/sp.py`, as with the submodule. A project directory inside that framework stops the command; use `--lib-path` there.
- A project inside the framework repository, such as an example in `examples/NAME`, uses `--lib-path ..` from `examples/`. `banks.mk` then has `SP_LIB := ../..`.

`new` writes the files in the table above and adds the library functions that `src/main.c` calls to `src/main.lst`, with every library function they call. The program sets Layer 2 to 256x192, clears it, draws rectangles and shows it. The NEX then runs until the machine is reset. The dot command waits for SPACE, hides Layer 2 and returns.

Without `--iso3d`, `new` makes no banks. Add them with `sp.py bank add`.

The NEX `Makefile` links with `-Cz"--clean --fullsize --main-fence 0xC000"`. To state that the NEX needs a 2 MB Next, add `--nex-2mb` inside that string. [RAM in a NEX](mem.md#ram-in-a-nex) explains the RAM required field.

The `Makefile` compiles with `-SO3 --opt-code-size`. `make release` builds with `--max-allocs-per-node200000` added, which sets how far zsdcc's register allocator searches. The deeper search makes compiling much slower, so `make` and any other build, such as a test or debug build, leave it out. With zsdcc's default search, a small change to a function can move its local variables between registers and the IX frame, so its speed can change for that reason alone. Compare timings only between builds made with the same flags, and measure speed on a release build.

Example:

```
python3 path/to/gitinit2gameshit/tools/sp.py new mygame
python3 path/to/gitinit2gameshit/tools/sp.py new mytool --dotn --lib-path path/to/gitinit2gameshit
```

### sp.py add

```
sp.py add --iso3d [--scroll] [--bank N] [--layer2 N] [--data PAGE]
```

Adds the isometric engine of the [iso3d](iso3d.md) folder to the project, with a small world that runs at once: a room, or with `--scroll` a map that scrolls.

| Files | What they are |
|---|---|
| `src/iso/` | The bank `iso`: the engine and the code of the view. `iso.h` has the three functions for your main program, and `iso_pages.h` the RAM. `iso_world.c` has the window and the blocks, `iso_rules.c` the walk of the figure, and `iso_art.c` the table of pictures |
| `src/iso/iso.mk` | The rules for the files that `make` writes from `art/`. `banks.mk` includes it |
| `src/isoart/`, `src/isomap/` | The pages of the pictures and of the map |
| `art/map/` | A [Tiled](https://www.mapeditor.org) project: `NAME.tiled-project`, the map `world.tmx`, and its tiles `blocks.tsx` and `blocks.png`. A `.gitignore` keeps Tiled's session file out of git |
| `art/walker.png` | The picture of the figure |

Edit the map in Tiled, or as text, and run `make`. [`sp.py gfx iso3d`](gfx.md#sppy-gfx-iso3d) turns it into blocks. The number of a tile in `blocks.png` is the number of its picture in `iso_art.c`.

The command changes `banks.mk` and no other file of the project. It prints the lines to add to your main program:

```c
#include "iso/iso.h"

sp_clock_start(iso_interrupt);
iso_start();
for (;;)
    iso_frame();
```

A program with an interrupt handler of its own calls `sp_clock_frame` and `sp_iso_show` from it, each once in a frame.

The RAM it takes, which `src/iso/iso_pages.h` names:

| Option | Default | |
|---|---|---|
| `--bank N` | 19 | The 16K bank of the code |
| | 9 to 11 | The first Layer 2 picture |
| `--layer2 N` | 16 to 18 | The second Layer 2 picture: 16K bank N and the two after it |
| `--data PAGE` | 24 to 26 | 8K pages: the engine's tables, the pictures, and the map |

`sp.py` knows the banks and pages in `banks.mk` only. When your program keeps data in other RAM, compare the table with your own plan. Banks 16 to 19 and pages 24 to 26 are free in a game that SPO/OGE has made, unless its `gfx/pictures.json` uses them.

The command checks everything before it writes. It stops, and changes nothing, when:

- the project is a dot command;
- the engine is in the project already;
- a bank or page in `banks.mk` has some of the RAM, or a name that the engine needs. The message names the option to use;
- one of the files is there already;
- a library function that the engine needs is in another bank. Move its line to `src/main.lst`.

The files come from the framework's `tools/iso3d/`. `tools/iso3d/make_start.py` makes the pictures and the maps in it.

For a [desktop build](desktop.md), give the folder of the map's header: `sp.py desktop build --include build/map`.

### sp.py bank add

```
sp.py bank add NAME NUMBER [--page]
```

Makes the folder `src/NAME`, an empty `src/NAME/NAME.lst`, and adds the bank to `banks.mk` with its build rule. With `--page`, it makes a page instead of a bank, and `NUMBER` is an 8K page number.

- `NAME` starts with a lower-case letter and has only lower-case letters, digits and `_`. It cannot be `main`.
- `NAME` cannot be the name of a framework folder, such as `layer2` or `draw`. `src/main.c` includes framework headers as `"draw/draw.h"`, and a C compiler looks for a quoted include next to the including file first, so a file `src/draw/draw.h` in the project would be used instead of the framework's.
- `NUMBER` is a 16K bank number from 1 to 111. Banks 0, 2 and 5 are refused, because they hold main memory, in a NEX and in a dot command. z88dk has no bank sections above 111.
- A number or a name that another bank of the project already uses is refused.
- With `--page`, `NUMBER` is an 8K page number from 0 to 223 (the halves of banks 0 to 111). The halves of banks 0, 2 and 5 are refused. A page in a bank that is already a bank of the project is refused, and so is a bank that already holds a page. The other half of a bank that holds a page can be another page.
- A name is used once, by a bank or by a page.

Running the same `bank add NAME NUMBER` again, with or without `--page` as before, changes nothing, except that it makes the `.lst` again if it is missing.

Examples:

```
sp.py bank add gfx 40
sp.py bank add ui 83 --page
```

The second command makes page `ui` in the second half of bank 41. Main memory calls a function in it with `sp_far8(fn, 83)`.

### sp.py bank remove

```
sp.py bank remove NAME [--force]
```

Removes the bank or page `NAME` from `banks.mk` and deletes its `.lst`.

- Without `--force`, a bank with any file in its `.lst` is refused. Take the files out first: `sp.py lib remove` for library functions, an editor for your own files.
- With `--force`, a bank with files in its `.lst` is removed too. The command deletes only the `.lst`. It deletes no source file: the files that the `.lst` named stay where they are and are no longer built.
- Files left in `src/NAME` are named in the output. The folder is deleted when it is empty.

For a dot command, `DOTN_LAST_PAGE` follows the highest bank or page that is left.

### sp.py bank list

```
sp.py bank list
```

Shows the build type, the framework path, and each list: main memory first, then the banks with their numbers, then the pages with their page numbers. Under each list it shows the files in it. A list file that `banks.mk` names but that does not exist is shown as `MISSING`.

### sp.py lib add

```
sp.py lib add FUNCTION BANK
```

Adds the library function `FUNCTION` to a list. `BANK` is a bank name, a bank number, a page name, or `main` for main memory. A page is given by its name only, because a page number can also be a bank number.

A function with a list of its own ([File lists](#file-lists)) gets one line, `@` and the path of its list:

- A function that must link in main memory (the rules below) goes into `src/main.lst` whatever list you choose, and the command prints a line that says so.
- The parts of the function that must link in main memory go there through their `_main` lists, with no line of their own. The command lists each library function that comes with the line, and where it goes.
- The line is in only one list. A line already in the chosen list is not added again; a line in another list stops the command.
- When the line would put a file in two banks or pages, the command stops with the same message as the build, and changes no file.

The rest of this section is about a function without a list of its own.

It then adds every library function that `FUNCTION` calls, and the functions that those call, to the same list. The tool finds them in the `**Calls**` line of each function in `docs/*.md`. In a dot command project, a function with a `**Calls in a dot command**` line takes that line instead. Each file goes into the list once.

A file can be in only one list of a project, because two copies would define the same name twice in the link. So:

- A function already in the chosen list is not added again.
- When the chosen list is a bank, a function already in main memory is not added: code in the bank can call it there.
- `FUNCTION` already in another bank stops the command.
- A function that `FUNCTION` calls, and that is already in another bank, stops the command. Code in one bank cannot call into another bank. Move that function's line to `src/main.lst`, then run the command again.
- An assembly file that puts itself in a main-memory section (`SECTION code_user`, `data_user`, `bss_user` or `rodata_user`) links in main memory whichever list names it. When the chosen list is a bank, such a file goes into `src/main.lst` instead, and the command prints a line that says so.
- A function whose doc section has the line `**Links in** main memory.` is treated the same way: when the chosen list is a bank, it goes into `src/main.lst`.
- The functions that such a file or function calls also go into `src/main.lst`, because code in main memory cannot call into a bank.

When the command stops with an error, it changes no file.

After adding, `lib add` prints warnings. Each warning quotes a sentence from a library folder doc that names a function it added and says where that function may be linked, for example "in main memory" or "must not be linked in 0x0000-0x3FFF". Sentences in the function's own section count too. Rules for a whole folder are not quoted: `lib add` names each folder doc that has a "Rules for the caller" part, and those rules apply as well. The tool does not move or refuse a function because of these rules. Read them and decide.

Example:

```
$ sp.py lib add sp_far16 main
Added sp_far16 to src/main.lst
warning: sp_far16: docs/mem.md: Link `sp_far16.c`, `sp_far16_ptr.c`, `sp_far16_u8.c`, `sp_far8.c` and `sp_far8_ptr.c` in main memory, never in a bank or page at 0xC000.
note: read "Rules for the caller" in docs/mem.md before you choose where these files go
```

### sp.py lib remove

```
sp.py lib remove FUNCTION BANK
```

Removes the file of the library function `FUNCTION` from one list. `BANK` is a bank name, a bank number, a page name, or `main`. Only that line goes. The functions that `FUNCTION` called stay in their lists.

After removing, it prints:

- a warning when another library function in the project still calls `FUNCTION`, because the link then fails until `FUNCTION` is added back;
- each function that `FUNCTION` called and that no library function in the project calls now. Your own code can still call it, so `lib remove` leaves it. Remove it with another `lib remove` when nothing uses it.

Example:

```
$ sp.py lib remove sp_l2_256_clear main
Removed sp_l2_256_clear from src/main.lst
now unused by the library: sp_dma_fill (in main). Your own code may still call it; if not, remove it with: sp.py lib remove sp_dma_fill main
```

When `FUNCTION` is not in that list, the command stops and says which list has it.

### sp.py asset add

```
sp.py asset add FILE BANK [--symbol NAME] [--no-size]
```

Puts the bytes of a data file, such as a `.spr` or `.nxp` file from `sp.py gfx`, into a bank or into main memory, and gives C names to them. `BANK` is a bank name, a bank number, a page name, or `main`. `FILE` must be inside the project directory, because the build only mounts the project.

It writes `asset_NAME.asm` next to the list's `.lst` (in `src/BANKNAME/` for a bank, in `src/` for main memory) and adds it to the `.lst`. The `.asm` file includes `FILE` with z80asm's `BINARY` in section `BANK_NN` for a bank or `BANK_NN_L` or `BANK_NN_H` for a page, the same section that zsdcc uses for the list's C code and data, or in `rodata_user` for main memory. It defines two public names:

- `NAME`: the first byte of the data. In C: `extern const uint8_t NAME[];`
- `NAME_size`: the length in bytes, a 16-bit word stored after the data. In C: `extern const uint16_t NAME_size;`

The command prints these two C lines. `NAME` comes from `--symbol`, or from the file name: `art/ball.spr` gives `ball_spr`. A name that another asset of the project uses is refused.

With `--no-size`, the `.asm` file stores no length after the data and defines only `NAME`. Use it when the data must fill its bank or page exactly: a 16384-byte file fills a bank, and the 2-byte length would not fit. The program then knows the length itself.

Data in a bank is at 0xC000 or above. Code reads it only while the bank is mapped there: code in the same bank, code that `sp_far16` calls, or a main memory function that `sp_data16` calls. `sp_peek` and `sp_poke` read and write single bytes of it from anywhere ([mem.md](mem.md)). Pass it to a library function from code in the bank, as in the example below, or from a function that `sp_data16` calls. A bank holds 16K for its code, its data and its assets together. Data in a page is at 0xC000 to 0xDFFF, read by code in the page, code that `sp_far8` calls, or a function that `sp_data8` calls, which finds it at `SP_DATA8_PTR(p)`. A page holds 8K for all of it.

`banks.mk` lists the data files of each list (`SP_ASSETS_main`, `SP_ASSETS_BANKNAME`), so a changed data file compiles its list again.

Example, in a project with bank `gfx`:

```
$ sp.py gfx sprites art/ball.png --std --palette none --out art/ball.spr
$ sp.py asset add art/ball.spr gfx
Added art/ball.spr (512 bytes) to gfx as ball_spr, in src/gfx/asset_ball_spr.asm
...
C declarations:
    extern const uint8_t ball_spr[];
    extern const uint16_t ball_spr_size;
```

and in a C file of bank `gfx`:

```c
sp_spr_8bpp_pattern_upload(0, (uint8_t)(ball_spr_size / 256), ball_spr);
```

Running the same command again changes nothing. Running it with `--no-size` for an asset that was added without it, or the other way round, is refused: remove the asset with `sp.py asset remove` and add it again.

### sp.py asset remove

```
sp.py asset remove SYMBOL_OR_FILE BANK
```

Removes an asset that `asset add` placed in that list: its line in the `.lst` and its `asset_NAME.asm`. The data file is not changed. Give the C name or the data file.

### sp.py core set

```
sp.py core set VERSION
sp.py core clear
sp.py core show
```

`core set` states the core version that the project requires, for example `sp.py core set 3.03.03`. `VERSION` is `MAJOR.MINOR.SUB`, the form NextZXOS shows. The major and minor numbers are 0 to 15 and the sub-minor 0 to 255, as NextReg 0x01 and 0x0E hold them. `core clear` removes the setting, and `core show` prints it.

The setting is `SP_CORE` in `banks.mk`. It does two things:

- Every compile gets `-DSP_CORE_REQUIRED=0xMMmmSS`, the version with one byte for each number: 3.03.03 is 0x030303. A framework folder that needs a newer core than this stops the build with `#error` and names the core it needs. The folder doc says which core it needs.
- In a NEX, the link writes the version into the NEX header's required core field (`CRT_CORE_VERSION`, bytes 135 to 137). `.nexload` then refuses to start the NEX on an older core, with "Please update your core". It skips this check on a machine that reports itself as an emulator in NextReg 0x00 (value 8). A dot command has no such field.

Without a setting, `SP_CORE_REQUIRED` is not defined, the NEX header asks for no core, and a folder that needs a core stops the build. Folders that need no particular core build without a setting.

A build by hand that uses such a folder passes `-DSP_CORE_REQUIRED=0x030303` (or the version it needs) to `zcc` itself.

### sp.py nex append

```
sp.py nex append NEX DATA OUTPUT
```

Writes `OUTPUT`: the NEX file `NEX`, then the bytes of `DATA`, then an 8-byte trailer. The trailer is the offset where `DATA` starts (the size of `NEX`) as a 32-bit little-endian number, and the bytes `NXAD`. The program reads it with `sp_nex_data_open` ([file.md](file.md#data-appended-to-a-nex)). `OUTPUT` must be a different file from the other two.

The command stops with an error when `NEX` is not a NEX file, when its header is older than version 1.2 or has no file handle address (the program did not link `sp_nex_fd.asm`, so `.nexload` would close the file before the program starts), when the address is below 0x4000 (`.nexload` then puts the handle in register C, not in the program), or when `NEX` already ends with a trailer.

### sp.py dotn append

```
sp.py dotn append DOT DATA OUTPUT
```

The same for a dot command. Writes `OUTPUT`: the dot command `DOT`, then the bytes of `DATA`, then the same 8-byte trailer, with the size of `DOT` as the offset. The program reads it with `sp_dot_data_open` and the other `sp_dot_` functions, through its own file, which NextZXOS leaves open while the dot command runs ([file.md](file.md#data-appended-to-a-dot-command)). `OUTPUT` must be a different file from the other two.

The command stops with an error when `DOT` is empty, when it is a NEX file (use `sp.py nex append`), or when it already ends with a trailer.

### sp.py audit

```
sp.py audit [-D NAME[=VALUE]]... [--map FILE]...
```

Reports code in one list that uses a function or data linked in another bank. The linker does not report this: such a call jumps to whatever bank is mapped at 0xC000 at that moment.

Run `make` first. The audit reads two build outputs:

- the link map of every build type (`build/debug/tmp/*.map`, `build/release/tmp/*.map`, and the same in any other type's folder; also `build/tmp/*.map` and `build/tmp-*/*.map`), for the place of every public name: a bank (section `BANK_NN`), a page (section `BANK_NN_L` or `BANK_NN_H`) or main memory (any other section). With `--map`, only the maps named;
- the `.lst` files, for the list each `.c` file is compiled in.

It then reads each `.c` file in the lists, library files included, and reports each use of a name that the map places in a bank or page other than the file's own. The two pages of one bank are two places: code in one cannot call the other. A use in main memory of a name in a bank is reported too. Not reported:

- a list whose bank or page has no name in any link map, because no build links it. The audit prints the names of those lists. A list is audited with the first map that links it, so a bank that only a variant links is checked against the variant's map;
- uses of names in main memory, which every bank can reach;
- names inside the arguments of `sp_far16`, `sp_far16_ptr`, `sp_far16_u8`, `sp_far8` and `sp_far8_ptr`, which map the bank or page for the call, and of `sp_trk_init`, which takes the function that the player calls in the music bank;
- in a function that the same file passes as `fn` to `sp_data16`, `sp_data16_ptr` or `sp_data16_u8`, every name that the function does not call. The data bank is at 0xC000 to 0xFFFF for the call, so its data is at its own address. A call from the function to a function in a bank is reported. A function that `sp_data8` calls gets no such exception, because the page is at 0xE000 to 0xFFFF and its data is at `SP_DATA8_PTR(p)`, not at its own address;
- the address of an array that the same file declares `extern` with `[]`: its name with no `[` after it and no `*` before it, as in `upload(tiles_bin)`, `{ 21, tiles_bin }`, `SP_DATA8_PTR(tiles_bin)` or `sp_peek(SP_DATA_OFS(tiles_bin) + i, page)`. The address only names the data. A read of the data, such as `tiles_bin[i]` or `*tiles_bin`, is reported;
- names at file level outside braces, such as `extern` declarations, prototypes and an initialiser without braces;
- names that the map does not list, such as `static` functions, which are always in their own file's bank;
- names that the file itself defines: its functions and its file level `static` data. A `static` function in one file can share its name with a public function in another bank; a use of the name in any other file is still checked;
- a call by name of a function-like macro that the file defines or that a header it includes with `#include "..."` defines (searched for beside the including file, then in the project's `src/` and the framework's `src/`), on a line where the macro is defined. The call is the macro's, whatever its expansion. The audit reads the file and its headers in order, as the preprocessor does, and works out `#if`, `#ifdef`, `#ifndef`, `#elif` and `#else` with the defines given with `-D` and those that the files make. A `#define`, `#undef` or `#include` that the preprocessor removes does not count. The name is still checked where it is not a macro call: before its `#define`, after its `#undef`, called as `(name)(...)`, or used without a call;
- an argument of a macro call where the macro passes that parameter as the code to `sp_far16` or `sp_far8`, as in `#define call40(fn_) sp_far16(fn_, SP_BANK16(40))`. The same name elsewhere in the file is still checked;
- a struct member, a name after `.` or `->`.

Each finding gives the file, the line, the caller's list and the bank or page of the name:

```
src/main.c:26: main memory uses gfx_draw, which is in bank 40
src/gfx/gfx.c:21: bank gfx (40) uses sp_spr_layers_set, which is in bank 41
src/hi/hi.c:18: page hi (41) uses lo_plain, which is in page 40
```

`-D NAME` and `-D NAME=VALUE` define a macro as the compiler's `-D` does; give the audit each `-D` that the build passes to `zcc`. The compiler's own predefined macros are not defined unless given. A build whose variants differ in their defines runs the audit once for each, with the variant's defines and `--map` of the variant's map; the Makefile line `sp.py audit --map $(TMP_DIR)/$(NAME).map $(filter -D%,$(CFLAGS))` does that. A `#if` that the audit cannot work out, such as one that calls a function-like macro, stops the audit with an error that names the file and line.

The exit status is 0 when there is no finding and 1 when there is one or more. When the map is older than one of the `.c` files, the audit prints a warning: run `make`, then audit again.

Limits: the audit reads `.c` files only, not `.asm` files. A use hidden in a macro's expansion is not seen: a macro whose body calls a bank function directly is not checked. Code inside a `#if` that is off is still read, so a use there is reported. A function pointer that is stored in one bank and called from code in another bank is seen only where the function's name is written. A pointer to bank data is seen only where the array's name is written: a read through the pointer in code that does not have the bank mapped is not reported. An array declared only in a header is not known to be an array, so each use of its name is reported.

### sp.py size

```
sp.py size [NAME ...] [--map FILE]...
```

Reports how many bytes the program uses in each bank and page, from the link map. Run `make` first. It reads the same maps as `sp.py audit`, or only the maps named with `--map`; with more than one map, each map's report starts with its path.

With no `NAME`, it prints one line for each bank and page that the map links, with the bytes used and the bytes free of its 16K or 8K:

```
bank match (26): 7112 bytes, 9272 free
page dfcode (40): 4692 bytes, 3500 free
```

With a bank or page name from `banks.mk`, or `main`, it prints that place's line, then every function and data item in it, largest first, with its source file:

```
bank match (26): 7112 bytes, 9272 free
   1250  penalty  src/match/match.c
   1224  can_move  src/match/match.c
```

An item is a C name (`static` names too) or a public assembly label. Its size is the bytes from its address to the next item's in the same section, or to the end of the section, so it includes any data or unnamed code that follows it. Names at one address are one item. Bytes before a section's first item show as `(no name)`. Main memory has no fixed size, so its line gives the bytes of the sections that have items, and no free bytes.

zsdcc can make a function hundreds of bytes bigger or smaller after a small change to it, as its register allocation changes. After a change, the list shows which function grew.

### sp.py check

```
sp.py check [FOLDER ...]
```

Runs `make check` in the framework, which compiles every library file with zsdcc in z88dk's Docker image, once for a NEX and once with `-Ddotn`. With folder names, for example `sp.py check layer2 dma`, it compiles only those folders of `src/`. Inside a project it checks the project's framework. Outside a project it checks the framework that `sp.py` is part of.

### sp.py desktop build

`sp.py desktop build [--out DIR] [--data FILE] [-D NAME[=VALUE]] [-I DIR] [--sanitize]`

**Experimental.** Desktop builds are not ready for general use, and can change in any version.

Builds the project for this computer, with SDL3, in `build/desktop/`. The program has the name in the `NAME` line of the `Makefile`. It needs a C compiler, SDL3 with `pkg-config`, and Docker, which it uses once to read z88dk's names. [desktop.md](desktop.md) says what a program must keep to.

- `--out DIR`: another build folder.
- `--data FILE`: the data that `sp.py nex append` puts after the NEX. `sp_nex_data_open` and `sp_df_open` find it.
- `-D NAME[=VALUE]`: a define that the project's own `CFLAGS` has.
- `-I DIR`: a folder of headers, relative to the project, such as the one that the `Makefile` writes to.
- `--sanitize`: the compiler's checks for undefined behaviour. The program prints each fault when it happens.

`CC` in the environment chooses the compiler.

### sp.py gfx

```
sp.py gfx COMMAND [ARGUMENTS ...]
```

Graphics conversion commands. [gfx.md](gfx.md) describes them. `sp.py gfx` passes everything after `gfx` unchanged to `tools/sp_gfx.py`, and exits with the exit status that it returns. `sp.py gfx --help` is the help of `sp_gfx.py`. When `tools/sp_gfx.py` is not there, `sp.py gfx` stops with the error `the gfx commands are not installed`.

### sp.py snd

```
sp.py snd convert WAV --rate HZ [--out FILE]
```

Sample conversion for the `sound` folder's player ([sound.md](sound.md)). `sp.py snd` passes everything after `snd` unchanged to `tools/sp_snd.py`, and exits with the exit status that it returns. `sp.py snd --help` is the help of `sp_snd.py`. `python3 tools/sp_snd.py convert ...` runs the same command on its own. When `tools/sp_snd.py` is not there, `sp.py snd` stops with the error `the snd commands are not installed`.

`convert` reads the WAV file `WAV` and writes its samples as the player plays them: one byte a sample, 8-bit unsigned (128 is silence), mono, at `HZ` samples a second, with no header.

- It reads PCM with 8, 16, 24 or 32 bits a sample, and float with 32 or 64 bits, also in the extensible WAV format, with any number of channels and at any rate. Other formats stop it with an error.
- Several channels are mixed into one, as the mean of the channels.
- To a lower rate, each output sample is the mean of the input samples from its own position to the next output sample's position. To a higher rate, it is the straight line between the two input samples around its position. At the same rate the samples are kept as they are.
- A sample from -1.0 to 1.0 becomes `v * 128 + 128`, rounded, and clamped to 0 to 255. An 8-bit input at the same rate gives back its own bytes.
- `--rate` is 3425 to 875000, the rates of prescaler 255 to 1.
- `--out` gives the output file. Without it, the output is `WAV` with the extension `.raw`. The command never writes over its input file.

It prints the input's format, the number of samples written, and the prescaler of the rate nearest to `HZ` (`SP_SND_PRESCALER(HZ)` in `sound.h`), with the rate that prescaler plays at. When the output has more than 65535 samples, it prints a note: one `sp_snd_play` call plays at most 65535.

```
$ sp.py snd convert shot.wav --rate 7042
read shot.wav: PCM, 16 bits, 2 channels at 22050 Hz, 22050 samples
wrote shot.raw: 7042 samples, 8-bit unsigned mono at 7042 Hz
prescaler 124 (SP_SND_PRESCALER(7042)) plays them at 7056 Hz
```

An error prints one line, `sp.py snd: error: ...`, and exits with status 1. A usage error, such as a `--rate` out of range, exits with status 2.

### sp.py trk

```
sp.py trk compile SONG --out FILE
```

The song compiler for the `tracker` folder's player ([tracker.md](tracker.md)). `sp.py trk` passes everything after `trk` unchanged to `tools/sp_trk.py`, and exits with the exit status that it returns. `sp.py trk --help` is the help of `sp_trk.py`. `python3 tools/sp_trk.py compile ...` runs the same command on its own. When `tools/sp_trk.py` is not there, `sp.py trk` stops with the error `the trk commands are not installed`.

`compile` reads one song, a `.spm` text file, and writes the data of all its tunes. The [web tracker](https://www.stalepixels.com/dev/gi2gh/tracker/) writes songs, and [examples/songs](../examples/songs/README.md) has some. [tracker.md](tracker.md#the-song) describes the song, and [tracker.md](tracker.md#the-data) the data.

- The tunes get their numbers from their order in the song, 1 for the first.
- A program compiles its songs with the `sp.py` of the framework version that it uses.
- The head lines `title`, `by` and `credit` do not change the data.
- The data is at most 16384 bytes. It shares its bank with the player and the program's effects, and the link stops when they do not fit together.

It prints the size of the data and the number, name and chips of each tune:

```
$ sp.py trk compile music/mygame.spm --out build/gen/tunes.bin
wrote build/gen/tunes.bin: 6683 bytes
tune 1: title, 3 chips
tune 2: level, 2 chips
```

An error prints `sp.py trk: error: ...`, with the song and the line where it has one, and exits with status 1. Nothing is written then. A usage error, such as no `--out`, exits with status 2.

### sp.py say

```
sp.py say TEXT ... [--words FILE] [--out FILE]
sp.py say --file FILE [--words FILE] [--out FILE]
```

Changes English text into the symbols that the `speech` folder speaks ([speech.md](speech.md#the-text)), with British sounds. `sp.py say` passes everything after `say` unchanged to `tools/sp_say_text.py`, and exits with the exit status that it returns. `python3 tools/sp_say_text.py ...` runs the same command on its own.

```
$ sp.py say "Nice shot! Welcome to moonbase 7."
n(ii)s (sh)ot.welk(er)m t(ou) m(ouu)nb(ay)s sev(er)n
sp.py say: guessed: moonbase m(ouu)nb(ay)s
```

- `TEXT` is one phrase. Several of them are joined with spaces.
- `--file` reads a phrase from each line of a UTF-8 text file. Empty lines and lines that start with `#` are left out.
- `--words` gives the sounds of your own words: on each line a word, a space and its symbols. Lines that start with `#` are comments. These words come before the tool's own, and regular endings work on them: `zorg z(or)g` also gives "zorgs" and "zorg's".
- `--out` writes a file in place of printing the symbols. When its name ends in `.h`, it is a C header with a `#define` for each phrase. With any other name, it is one line of symbols for each phrase.

Symbols can go directly in the text, in braces: `"Hello {z(OR)gon}"`. This is also the way to raise the pitch of a sound with a capital. The tool never writes a capital itself, and a capital in the text changes nothing.

#### Guessed words

The tool has a dictionary, and adds the regular endings of verbs and nouns to its words. A word that it does not find is a guess: it tries a known word with another ending, then two known words together, and then letter-to-sound rules. A word with no vowel is spelled, as in "NPC".

It prints each guessed word on the error output, with its symbols. When a guess is wrong, copy the line after `guessed:` into your `--words` file and correct it there.

A word with two pronunciations has only one in the dictionary, and the tool does not say so. "Read" is as in "I read every day", "lives" as in "three lives", and "wind" as in "strong wind". Put the other one in braces.

#### Numbers and marks

| In the text | What it says |
|---|---|
| `105`, `1,250`, `3.5`, `21st`, `-5` | the number in words, up to twelve digits. A number that starts with 0, or is longer, is said digit by digit |
| `%` `&` `+` `=` `@` | percent, and, plus, equals, at |
| space | the pause of 45 ms |
| `-` inside a word | the pause of 15 ms |
| `,` `;` `:` `(` `)`, and a dash with spaces | the pause of 200 ms |
| `.` `!` `?` | the pause of 400 ms |

A pause at the start or the end of a phrase is left out, and of several together only the longest stays. An accent on a letter is ignored. Other characters are left out with a warning.

#### The header

With a phrase file `phrases.txt`:

```
Nice shot!
OVER = Game over, player one
```

`sp.py say --file phrases.txt --out phrases.h` writes these lines, inside an include guard:

```c
#define SAY_NICE_SHOT "n(ii)s (sh)ot"
#define OVER "g(ay)m (oo)v(er),pl(ay)(er) wun"
```

A name is `SAY_` and the text in capitals, or the name that you put before `=`. That name has only capitals, digits and `_`.

These lines at the end of the `Makefile` keep the header up to date. Here, the code that includes it is in the bank `voice`. For code in main memory, write `main.o` in place of `bank_voice.o`:

```make
$(BUILD_DIR)/gen/phrases.h: phrases.txt words.txt
	$(Q)mkdir -p $(@D)
	$(Q)python3 $(SP_LIB)/tools/sp.py say --file phrases.txt --words words.txt --out $@

$(TMP_DIR)/bank_voice.o: $(BUILD_DIR)/gen/phrases.h
CFLAGS += -I$(CURDIR)/$(BUILD_DIR)/gen
```

#### Warnings and errors

A warning goes to the error output, and the exit status stays 0:

| Warning | Cause |
|---|---|
| `... segments, more than SP_SAY_SEGMENTS (80)` | The voice cuts the phrase. Split it, or define a larger `SP_SAY_SEGMENTS`. The tool always compares with 80. |
| `... letters, more than the 255 that sp_say_start takes` | Split the phrase. |
| `left out: ...` | Characters that the tool cannot say. |

An error prints one line, `sp.py say: error: ...`, with the file and the line where it has one, and exits with status 1. Nothing is written then. A usage error, such as no text, exits with status 2.

| Error | Cause |
|---|---|
| `... is not a symbol of the voice` | Symbols in braces or in the `--words` file that [speech.md](speech.md#the-text) does not have. |
| `... is not a word` | A word in the `--words` file has characters other than letters and `'`. |
| `... has no symbols` / `... is there twice` | A line of the `--words` file has only a word, or a word that is on another line too. |
| `no words in ...` | A phrase has nothing to say. |
| `the name ... is on line ... too` | Two phrases get the same name in the header. Put a name and `=` before one of them. |
| `the output ... is the input file` | `--out` names the phrase file. |
| `cannot read ...` / `cannot write ...` | The message has the reason. |

### Options for every command

- `-C DIR`: run as if `sp.py` was started in `DIR`. `sp.py -C mygame bank list` is the same as `cd mygame; sp.py bank list`. With `new`, the new directory is made inside `DIR`.

## Errors

`sp.py` prints an error as one line, `sp.py: error: ...`, and exits with status 1. A command that ends with an error has changed no file, except `new`, which can leave a part-made directory when git fails. Delete that directory and run `new` again.

| Message starts with | Cause |
|---|---|
| `no project here` | No `banks.mk` in the directory or above it. Run the command inside a project, or use `-C`. |
| `... is already a project` | `new` found a `banks.mk` in the directory. |
| `... exists and is not empty` | `new` needs a new or empty directory. |
| `project name ...` | The name has characters other than letters, digits and `_`, or a dot command name is longer than 8 characters. |
| `... is not a framework checkout` | `--lib-path` points to a directory with no `src/` and `docs/`, or with no `Makefile`. |
| `git ... failed` | `git init` or `git submodule add` failed. The message has git's own output. |
| `bank name ...` / `bank N ...` | The name or number of `bank add` is not allowed. The message says why. |
| `... still lists ... files` | `bank remove` without `--force` on a bank with files in its `.lst`. |
| `a bank named ... already exists` / `bank ... is already used` | The name or the number belongs to another bank. |
| `page ...` | The page number of `bank add --page` is not allowed, or a page or a bank of the project already uses it. The message says why. |
| `a page named ... already exists` | The name belongs to a page. |
| `the framework has no function ...` | `lib add` was given a name that is not a library file. The message suggests close names. |
| `no bank ... in this project` | `lib add`, `lib remove`, `asset add`, `asset remove` or `bank remove` was given a bank that the project does not have. The message lists the project's banks. |
| `... is not in ...` | `lib remove` was given a list that does not have the function. |
| `... is already in bank ...` | The function is in another bank's list. |
| `... needs ..., which is in bank ...` | A function that would be added calls a function that is in another bank. |
| `... is missing` | `banks.mk` names a `.lst` file that does not exist. `sp.py bank add NAME NUMBER` with the same name and number makes it again. |
| `.../banks.mk was not written by sp.py` | `banks.mk` has no `SP_TYPE` or `SP_LIB`. |
| `core version ...` | `core set` was given a version that is not `MAJOR.MINOR.SUB`, or one with a number out of range. |
| `the gfx commands are not installed` | `tools/sp_gfx.py` is missing. |
| `the snd commands are not installed` | `tools/sp_snd.py` is missing. |
| `the trk commands are not installed` | `tools/sp_trk.py` is missing. |
| `the say command is not installed` | `tools/sp_say_text.py` is missing. |
| `... is outside the project` | `asset add` was given a file outside the project directory. |
| `symbol ... is already used` | Another asset has that C name. Use `--symbol`. |
| `no asset ...` | `asset remove` found no such asset in that list. |
| `no link map in build/debug/tmp/` | `audit` needs a build. Run `make` first. |
| `... use of a name in another bank` / `... uses of ...` | `audit` found code that uses a name in another bank. The lines before it list them. |
| `make check failed` | One or more library files did not compile. The lines that start with `FAILED` name them. |

Usage errors, such as a missing argument, are reported by Python's argument parser and exit with status 2.

## Adding a command

Each command in `sp.py` is a function with the decorator `@command("word")` or `@command("word", "subword")`, with its help text and its arguments. The parser is made from these, so a new command needs only the new function. A command reads the project with `Project.find`, the framework facts with `Framework`, adds its lines to `out`, and raises `SpError` with a message for the user when it cannot go on.

## `sp_upgrade.py`

`tools/sp_upgrade.py` upgrades a project to the version of the framework it belongs to: the `Makefile`, `banks.mk` and the file lists, as each step needs. Like `sp.py`, it needs Python 3.9 or later and nothing outside the standard library. The `Makefile` merge also needs git.

```
sp_upgrade.py [-C DIR] [--dry-run | --yes [--write-conflicts]]
```

Run the `sp_upgrade.py` of the framework that the project uses: in a project made with `sp.py new`, that is `lib/gitinit2gameshit/tools/sp_upgrade.py`. Update the framework first, then run the tool.

### The project's version

The project's framework version is a line in the header of its `Makefile`:

```
# gitinit2gameshit 0.1.1: the framework version of this project (tools/sp_upgrade.py).
```

`sp.py new` writes the line with the framework's `VERSION`. After an upgrade, `sp_upgrade.py` writes it again with the version it upgraded to. A `Makefile` without the line is at 0.1.0. Keep the line: without it, the next upgrade starts from 0.1.0 again.

The tool runs each upgrade step after the project's version, up to the framework's `VERSION`, in order. When the project is already at that version, it prints one line and changes nothing.

### What it shows, and when it writes

The tool reads the project, works out every change, and shows it before it writes anything:

- the steps it runs, one line each;
- each file it would change, as a diff of the file now against the file after the upgrade;
- for each file, the lines added and removed, and the line numbers of each conflict;
- the reports of the steps, such as the old build paths, each as `file:line: text`.

Then it asks `Write ... and record framework VERSION? [y/N]`, or with conflicts `Write ... with the conflicts marked? The project stays at framework VERSION until they are fixed. [y/N]`. Only `y` or `yes` writes. Any other answer, an empty line included, writes nothing and exits with status 1. The tool writes each file through a temporary file, and a script keeps its mode.

On a terminal the diff is in colour: removed lines red, added lines green, context dim, conflict markers on yellow. With output to a file or a pipe, or with the `NO_COLOR` environment variable set, there is no colour.

- `--dry-run` (`-n`) shows everything and writes nothing. It exits with status 0 when an upgrade is pending and when the project is already current, and says which. It exits with status 1 only on an error.
- `--yes` (`-y`) writes without the question, for scripts and agents. When a file has conflicts, it writes nothing and exits with status 1, unless `--write-conflicts` is given too. With `--write-conflicts` it writes the files with their conflict markers, keeps the project at its old version, and lists the conflicts as `file:first-last` line numbers.

A conflict is a block between `<<<<<<< yours` and `>>>>>>> framework VERSION` lines: the project's lines first, then `=======`, then the framework's. Keep the lines you want and delete the three marker lines. When conflicts are not written, nothing is written, so the project stays at its old version. When they are written, the project also stays at its old version: the version line gets `Upgrading to VERSION: fix the conflicts, then run sp_upgrade.py again.` added, and `make` fails on the marker lines until you fix them. VERSION is the step with the conflicts. The tool runs no later step in that run, because a later step merges into the files that this step changed. Run the tool again after the fix. With conflicts still in the project's files, it lists them and writes nothing. With none left, it records the new version and runs any later steps.

### The project's settings

The tool finds the project as `sp.py` does: the first directory with a `banks.mk`, from the current directory or `-C DIR` up. It reads the build type, `nex` or `dotn`, from `banks.mk`. The program name comes from the `Makefile`'s first line (`# Makefile for NAME.`), its `NAME :=` line, or the project's directory name. When these differ, the tool takes the name that makes the old template closest to the `Makefile`. With no valid name, it stops with `cannot tell the program name`.

### The files it searches

A step searches the project's own text files. It leaves out every `build/` folder, `lib/` at the top of the project, `.git`, `node_modules`, `__pycache__`, `.venv` and `venv`, any folder that is a git checkout of its own (a submodule), any folder that is a project of its own (it has a `banks.mk`), binary files and files over 1 MB. Upgrade a project inside a project with its own run of the tool.

### The steps

0.1.1: one build folder per build type.

- The `Makefile` merge. `git merge-file` merges three texts: the template that `sp.py new` used at the project's version (the base), the project's `Makefile` (yours), and the template of 0.1.1 (the framework's). A `Makefile` that the project has not changed becomes the one `sp.py new` makes now. A change that the project made is kept. A change that overlaps a change of the template is a conflict. The version line takes no part in the merge: the tool puts it at the end of the comment block at the top afterwards.
- The old build paths report. Every line in the project's files, other than the `Makefile`, that names an old build path: `build/tmp/`, `build/tmp-*/`, `$(BUILD_DIR)/tmp`, `build/NAME.nex`, `build/NAME-release.nex`, `build/NAME.map`, the dot command `build/NAME`, and `$(BUILD_DIR)/$(NAME)`. The tool does not change these files. Move each path to `build/debug/` or `build/release/`, and their `tmp/`.

0.2.0: file lists take a library function as one `@` line ([File lists](#file-lists)).

- The `Makefile` merge, as for 0.1.1, with the template of 0.2.0. It adds the file list code and makes the main memory rule compile `$(SP_SRCS_main)`.
- `banks.mk`, written again: each bank rule compiles `$(SP_SRCS_NAME)`, and every page is linked at 0xC000 ([Pages](#pages)).
- Each line of `zpragma.inc` that sets `CRT_ORG_BANK_NN_L` or `CRT_ORG_BANK_NN_H` to 0xC000 for a page of the project is removed, because `banks.mk` sets it. A line for a section that is not a page, or with another address, stays.
- Each line of a project list that names the file of a library function with a list of its own becomes that function's `@` line. The other lines stay as they are. Two lines that bring the same file compile it once, so a line for a function that another line's list also brings can stay.

0.3.0: no change to the build.

- `AGENTS.md`: the lines about `sp.py size` and `sp.py trk`, after the line about `sp.py check`. The step leaves the file as it is when that line is not there, or when the file names one of the two commands.
- The report of addresses that the project casts to a pointer, such as `(uint8_t *)0x4000`. A program for the Next needs no change. [`SP_PTR`](mem.md#fixed-addresses) gives the same code, and an experimental [desktop build](desktop.md) needs it.

0.4.0: no change to the build.

- `AGENTS.md`: the lines about `sp.py say`, after the lines about `sp.py size` and `sp.py trk`. The step leaves the file as it is when those lines are not there, or were changed, or when the file names `sp.py say`.

0.5.0: no change to the build. It adds `sp.py add --iso3d` to the list of commands in `AGENTS.md`, when the lines of 0.4.0 are there as `sp.py` wrote them.

### Errors

`sp_upgrade.py` prints an error as one line, `sp_upgrade.py: error: ...`, and exits with status 1. A run that ends with an error has written no file.

| Message starts with | Cause |
|---|---|
| `no project here` | No `banks.mk` in the directory or above it. Run the tool inside a project, or use `-C`. |
| `... has no Makefile` | The project directory has no `Makefile`. |
| `the Makefile says framework ..., which is newer` | The project is at a newer version than this framework. Use the tool of the framework the project uses. |
| `cannot tell the program name` | The `Makefile` has no `# Makefile for NAME` header and no `NAME :=` line, and the directory name is not a program name. |
| `the upgrade has conflicts at ...` | `--yes` without `--write-conflicts`, and a file has conflicts. |
| `the upgrade to ... is not finished` | An upgrade was written with its conflicts, and some are still in the project's files. Fix them, then run the tool again. |
| `git is needed` / `git merge-file failed` | The `Makefile` merge could not run git. |

### Adding a step

A framework version that needs changes in projects gets one step: a function in `tools/sp_upgrade.py`, under "Upgrade steps", with the decorator `@step("VERSION", "what changed")`. The tool runs the steps in version order. A step gets an `Upgrade` and proposes its edits through it; nothing reaches the disk until the user says yes. Every edit goes through the same diff, question, `--dry-run` and `--yes`.

| `Upgrade` | What it is |
|---|---|
| `name`, `type` | The program name, and the build type: `nex` or `dotn`. |
| `version`, `step` | The project's version before this step, and this step's version. |
| `files(globs)` | The project's own text files, as paths relative to the project. `globs` selects by file name, for example `("*.c", "*.h")`. |
| `read(path)` | A file's text, with the edits of earlier steps. |
| `propose(path, text)` | A new text for a file. |
| `rewrite(pattern, replacement, globs, certain=True)` | Replaces a regular expression in the files, as `re.sub` does. With `certain=False`, each changed line goes between conflict markers, the project's line first and the new one second, for the user to choose. Use it when an edit can be wrong, such as a call that the pattern cannot tell apart from another. Returns the paths it changed. |
| `find(patterns, title, note, globs, skip)` | Lists every line that matches one of the patterns under `title`, and changes nothing. Use it for what the user must change by hand. |
| `merge_makefile()` | The three-way merge of the `Makefile` with the templates of `version` and `step`. |

For example, a step for a function that takes a new argument:

```python
@step("0.2.0", "sp_thing_set takes a flags argument")
def step_0_2_0(up):
    # A call with a plain argument: add the new one.
    up.rewrite(r"\bsp_thing_set\(([^,()]*)\)", r"sp_thing_set(\1, 0)", globs=("*.c", "*.h"))
    # A call with a call in its argument: the pattern can be wrong, so the user chooses.
    up.rewrite(r"\bsp_thing_set\(([^;]*\))\);", r"sp_thing_set(\1, 0);", globs=("*.c",), certain=False)
    up.find([r"\bsp_thing_set\b"], "Calls to check by hand:", globs=("*.asm",))
```

A step that changes the `Makefile` template needs the old template as its merge base. Before the template in `sp.py` changes, copy its `MAKEFILE_COMMON`, `MAKEFILE_NEX` and `MAKEFILE_DOTN` into `sp_upgrade.py` as `MAKEFILE_<version>_*`, for the version in `sp.MAKEFILE_TEMPLATE`. Add a function that formats them as `sp.makefile_text` does, and add it to `OLD_TEMPLATES`. Then change the template, set `MAKEFILE_TEMPLATE` in `sp.py` to the new version, and add a step that calls `merge_makefile()`. Add the step's tests to `tools/tests/test_sp_upgrade.py`.

## `sp_say.py`

```sh
tools/sp_say.py tables [--out DIR]
```

Makes the tables of the `speech` folder ([speech.md](speech.md)) from the voice. A program that only speaks does not need it: the tables are in `src/speech/`.

The voice is at the top of the file. `SOUNDS` has each sound as one to three segments, with the formants and their widths in Hz, the length in ms, and the levels of the voice, the breath and the noise. `PAUSES` has the pauses, `PACE` makes all sounds longer or shorter, and `NOISES` has the noises. After a change, run the command and build the program again.

It writes `sp_say_tables.h`, `sp_say_waves.bin` and `sp_say_noises.bin` to `DIR`, or to `src/speech/` without `--out`. The same voice always gives the same files. It needs only Python.

## `sp_say_words.py`

```sh
tools/sp_say_words.py CMUDICT LIST [LIST ...] [--out DIR]
```

Makes the two files that [`sp.py say`](#sppy-say) reads: `sp_say_words.txt`, the dictionary, and `sp_say_rules.txt`, the letter-to-sound rules. A program that only uses `sp.py say` does not need it. It writes them to `DIR`, or to `tools/` without `--out`.

- `CMUDICT` is `cmudict.dict` of the [CMU Pronouncing Dictionary](https://github.com/cmusphinx/cmudict).
- Each `LIST` is a word list of [12Dicts](http://wordlist.aspell.net/12dicts/). The files in `tools/` are made with `International/2of4brif.txt` and `American/6of12.txt`.

The dictionary has the words that are in CMUdict and in a list, without the ones that `sp.py say` makes itself from another word and a regular ending. The tool changes their American sounds into British ones. `BATH` has the words with the long vowel of "bath", and `BRITISH` has the words that no general change gets right. To correct a word for every program, add it to `BRITISH` and run the tool again.

The rules are counted from the same words. Each one says what a letter sounds like between some other letters.

CMUdict has [its own licence](https://github.com/cmusphinx/cmudict/blob/master/LICENSE), which asks for its notice in every copy. The notice is at the top of both files. Alan Beale released the 12Dicts lists [to the public domain](http://wordlist.aspell.net/12dicts-readme/).

## `sp_df.py`

`tools/sp_df.py` builds a data file: one container of text tables, binary blobs and record tables, which `sp.py nex append` puts on the end of a NEX, or `sp.py dotn append` on the end of a dot command. It also writes a C header with the entry numbers and the layout of each record table. [df.md](df.md) describes the file format and the reader. Like `sp.py`, it needs Python 3.9 or later and nothing outside the standard library.

```
sp_df.py build DIR
sp_df.py check DIR
sp_df.py dump DAT [ENTRY]
```

- `build` reads the data folder `DIR` and writes the container and the header at the paths in `DIR/df.json`. It writes the header only when its content changes, so `make` does not compile every file again after a text change.
- `check` runs every check of `build`, the packing and the packed sizes included, and writes nothing. Like `build`, it needs Docker when the data has something to pack.
- `dump` lists the entries of the container `DAT`: number, kind, flags, the aux field, offset, stored size and unpacked size. With `ENTRY`, an entry number, it prints the records of a text table, one to a line, unpacked when the table is packed; the records of a record table, unpacked, one to a line in hex; or the sizes and the first 64 bytes of a blob. The container holds no names, so `ENTRY` is a number; the header gives the number of each name.

`dump` writes a record as source text on one line. A new line shows as `\n`, a backslash as `\\`, and a byte below 32 that is not a slot as `\xNN`. With charset `cp437` a slot shows as `{n}` and a brace is doubled; with charset `ascii7` a slot shows as `{slot n}` and 0x60 as `£`. A fielded record shows its number bytes in hex, then its strings, with ` | ` between them. A part of a split table is one entry: `dump` numbers its records from 0 and says when the table goes on in the next entry. `dump` does not read `charmap.txt`: every code from 128 to 255 shows as its CP437 character, also a code that `charmap.txt` gives to another character.

### The data folder

| File | Holds |
|---|---|
| `df.json` | The settings. |
| `charmap.txt` | Font codes for characters that have no CP437 code. Charset `cp437` only. |
| `text/*.txt` | Text tables. |
| `text/slots.txt` | The slot names. Charset `ascii7` only. |
| `families.txt` | Families of text tables. |
| `blobs.txt` | Binary entries. |
| `tables/*.json` | Record tables, one to a file. |

An example `df.json`:

```json
{"charset": "cp437", "charmap": "charmap.txt", "max_record": 991, "chunk": 4096,
 "dat": "../build/game.dat", "header": "../src/datafile.h"}
```

- `charset`: `cp437` or `ascii7`, the encoding of every text table ("Charset cp437" and "Charset ascii7" below). Required.
- `dat`, `header`: where `build` writes the container and the header. Required.
- `charmap`: the charmap file. Optional, and only with `cp437`.
- `max_record`: a record longer than this many bytes fails, whatever the table's limit. Optional.
- `chunk`: the most bytes of an unpacked chunk of a packed text table, its record offsets included. A whole number from 1 to 4,096, the size of a chunk in the reader's cache. Optional; the default is 4,096.

Paths are relative to the data folder. Any other key fails.

The entries of the container are the text tables, then the blobs, then the record tables. The builder reads every `.txt` file in `text/` other than `slots.txt` and `families.txt`, in the order of their names by character code, and the tables of each file from top to bottom. That is the order of the text tables. The companion text tables of the record tables come after them, in the order of the record tables. A split text table takes one entry for each of its parts, one after the other. The blobs follow in the order of `blobs.txt`. The record tables follow in the order of the names of their files in `tables/`, by character code.

### Text tables

A text file holds one or more tables. A table starts with an `@table` line, and its records are the lines after it, up to the next `@table` line or the end of the file. Source files are UTF-8.

Every line of a text file is read by these rules first, also inside a block record:

- A line that starts with `#` and then a space, a tab or the end of the line is a comment. It is skipped.
- A line that starts with `#` and any other character is text, for example `#hashtag`.
- A line that starts with `\#` is text that starts with `#`: the backslash is dropped.
- A line that starts with `@table` starts a table.
- A line with text before the first `@table` line fails. Blank lines there are skipped.

The `@table` line is `@table NAME OPTION ...`, with spaces between the words:

- `NAME` is lower case letters, digits, `.`, `_` and `-`, and starts with a letter or a digit. Two tables with the same name fail.
- `block` makes a block table.
- `max=N`, with `N` a whole number above 0, is the most bytes a record of the table may have. Without it the limit is 255 bytes in a line table and 2,048 bytes in a block table.
- `num=FIELD,...` and `strs=NAME,...` make a fielded table.
- `pack` stores the table packed with zx7, in chunks ("Packed tables" below).
- Any other option fails.

**Line tables.** Without `block`, each line that is not blank is one record. Spaces and tabs at both ends of the line are dropped. Three escapes work in a line record: `\n` is a new line, `\s` is a space and `\\` is a backslash. A space written as `\s` at either end of the record is kept. A backslash before any other character stays as it is.

**Block tables.** With `block`, a record is a group of lines, and a line that holds only `%` ends it. The builder drops the spaces and tabs at the end of each line, joins the lines with new lines, and drops blank lines at the start and the end of the record. A record with no text is skipped. A block record has no escapes. A block table cannot have `num=` or `strs=`.

**Fielded tables.** With `num=` or `strs=`, each line is one record of fields with `|` between them: the number fields first, then the string fields, each in the order the options name them. Spaces and tabs at both ends of each field are dropped. A line with the wrong number of fields fails.

- `num=` names the number fields as `NAME:TYPE`, with commas between them and no spaces. `NAME` is lower case letters, digits and `_`. `TYPE` is `u8`, `u16` or `u32`: an unsigned number of 1, 2 or 4 bytes, little-endian. With `x100` after the type, as in `u16x100`, the field stores its value times 100: `12.5` is stored as 1250. A value is a decimal number, and the builder rounds it to a whole number, a half to the even number. A value that is not a number, is below 0, or does not fit its bytes fails.
- `strs=` names the string fields, with commas between them. A table with `num=` and no `strs=` has one string field, `text`.
- The stored record is the number fields, then the strings with a 0 byte between each two. The escapes of a line table work in each string.

**Limits.** The limits count the bytes of a record after it is encoded. A record over the table's limit fails, and so does a record over `max_record` in `df.json`. A table with no records fails, and so does a table of more than 65,535 records.

**Split tables.** A table block is at most 65,535 bytes, its head and record offsets included. The builder splits a larger table into parts: entries one after the other, each a complete table block that holds a run of the records. The header names only the first entry. `sp_df_text` and `sp_df_count` take that entry and count the records over all the parts ([df.md](df.md#split-text-table)). A single record too large for a block of its own fails.

**Packed tables.** With `pack`, the builder puts the records in chunks of whole records, each at most `chunk` bytes unpacked with its record offsets, and packs each chunk with zx7 as it packs a `pack` blob. A record of a packed table is at most `chunk` - 4 bytes. A packed table splits like a plain one, but by both its sizes: the head, the two lists and the unpacked chunks of each part are at most 65,535 bytes, and so is the part with its chunks packed. zx7 can make a chunk larger than it was, so a part is made after the chunks are packed. A program that reads a packed table gives the reader a CHUNK page ([df.md](df.md#packed-text-table)).

### Charset cp437

Each character becomes one byte:

- A printable ASCII character, 32 to 126, is its own code. A new line is 10.
- Any other character takes its code from `charmap.txt` first, then its CP437 code from 128 to 255. `⌂` is 127.
- Any other character fails, and so does a control character. A character whose CP437 code `charmap.txt` gives to another character fails too, because the font shows the charmap character at that code.
- `{0}` to `{7}` are slots: the bytes 1 and 32 + n. `{{` is `{` and `}}` is `}`. Any other `{` or `}` fails.
- The directory entry of every table has flag bit 2 set.

`charmap.txt` has one character to a line, written as its Unicode number, then its code from 128 to 255:

```
# em dash
U+2014 241
```

The Unicode number is `U+` and 4 to 6 hex digits. Blank lines and lines that start with `#` are skipped. A character or a code listed twice fails, and so does an ASCII character. `text/slots.txt` with charset `cp437` fails.

### Charset ascii7

Text is 7-bit, with named slots:

- A printable ASCII character, 32 to 126, is its own code, except the backtick, which fails. The pound sign `£` is 0x60. A new line is 10. Any other character fails.
- `{NAME}` is a slot: the byte 0x80 + n, where n is the position of `NAME` in `text/slots.txt`, from 0. A name that is not there fails. A `{` that does not start a `{NAME}` fails. A `}` on its own is a character.
- The directory entry of every table has flag bit 2 clear.

`text/slots.txt` has one slot to a line, `NAME | what the program puts there`. Only the name is read. `NAME` is a letter, then letters, digits and `_`. Blank lines and lines that start with `#` are skipped. A name listed twice fails, and so do more than 128 names. Without the file there are no slots.

### Families

A family is a group of text tables from `text/` that the program picks from by number. Companion text tables are never in a family. `families.txt` goes in the data folder; in `text/` it fails. It has one family to a line:

```
STEM | PATTERN PATTERN ...
```

- `STEM` follows the rule of a table name. A stem listed twice fails.
- A pattern is a table name or a shell pattern: `*` matches any run of characters, `?` one character and `[abc]` one of a set. Upper and lower case differ. Patterns are separated by spaces, and the tables they match join the family. A pattern that starts with `!` takes the tables it matches out again. A pattern that matches no table fails.
- The tables of a family must be next to each other in the order of the text tables, and that is their order in the family. Table k of the family has entry number `DF_FAM_<STEM> + k`.
- Only the last table of a family may be a split table, so that `DF_FAM_<STEM> + k` stays right. A split table counts once in `DF_FAMN_<STEM>`.
- Blank lines and comment lines, as in a text file, are skipped. A family whose patterns leave no table gets no name in the header.

### Blobs

Each line of `blobs.txt` is one blob:

```
name | path | type | packing | unpacked size
```

- `path` is relative to the data folder.
- `type` is `other`, `layer2`, `tilemap`, `tiles`, `palette` or `sprites`. Its code, 0 to 5 in that order, goes in the directory entry.
- `name` follows the rule of a table name. Two blobs with the same name fail.
- `packing` is `raw` (the default), `zx7` or `pack`. `raw` stores the file as it is, and the builder does not read the unpacked size. `zx7` stores a file that is already packed with zx7; the unpacked size is required, and the builder unpacks the file to check it. `pack` makes the builder pack the file with zx7; the unpacked size is not needed, and when it is given it must be the size of the file, which must not be empty.
- `packing` and `unpacked size` can be left out, with the `|` before them.

Blank lines and lines that start with `#` are skipped.

An entry is at most 65,535 bytes, stored and unpacked. A packed blob is at most 8,192 bytes stored, the size of the reader's stage page.

`build` and `check` pack every `pack` blob, every packed record table and every chunk of a packed text table, in one run of `z88dk-zx7` in the z88dk Docker image: `z88dk/z88dk:latest`, or the image in the environment variable `Z88DK_IMAGE`. It works in the folder `sp_df-pack/` beside the container, and deletes it after the run, with any folder above it that it made. It unpacks each result in Python and fails when that is not the original file.

### Record tables

A record table is a list of records of one fixed size. Each file in `tables/` that ends in `.json` holds one table: its schema and its records.

```json
{
  "table": "product",
  "resident": true,
  "pack": true,
  "fields": [
    {"name": "price",    "type": "u16"},
    {"name": "weight",   "type": "u16", "scale": 100},
    {"name": "rating",   "type": "i8"},
    {"name": "flags",    "type": "flags16", "bits": ["fragile", "needs_battery"]},
    {"name": "category", "type": "enum", "values": ["food", "tool", "toy"]},
    {"name": "supplier", "type": "ref", "table": "supplier", "null": true},
    {"name": "parts",    "type": "child", "table": "product_part"}
  ],
  "text": ["name", "label"],
  "records": [
    {"id": "PRODUCT_LAMP", "price": 1200, "weight": 3, "rating": -2,
     "flags": ["fragile"], "category": "tool", "supplier": "SUPPLIER_NORTH",
     "parts": [{"quantity": 1}], "name": "Desk lamp", "label": "Lamp"}
  ]
}
```

- `table`: the table name. It follows the rule of a text table name. Two record tables with the same name fail. Required.
- `fields`: the fields of a record, in the order they are stored. Required.
- `records`: the records. Required.
- `text`: the names of the record's strings. Optional.
- `resident`: `true` for a table that the program reads whole at start. Optional.
- `pack`: `true` stores the table packed with zx7. Only a table with `resident` set may set it. Other record tables are stored raw. Optional.
- `child`: `true` for a child table. Optional.

Any other key fails.

Each field is an object with `name`, `type` and the keys of its type. A field name is a C name: a letter or `_`, then letters, digits and `_`. It is not `id`. Any other key fails.

| `type` | Stored as | Value in a record |
|---|---|---|
| `u8` `u16` `u32` | an unsigned number of 1, 2 or 4 bytes, little-endian | a number |
| `i8` `i16` `i32` | a signed number of 1, 2 or 4 bytes, two's complement, little-endian | a number |
| `flags8` `flags16` `flags32` | one bit for each name in `bits`, the first name in bit 0 | a list of the names that are set |
| `enum` | a `u8`, the position of the name in `values`, from 0 | one of the names |
| `ref` | the index of a record of `table`: a `u8` when that table has at most 255 records, else a `u16`. All bits set means no record. | an id of a record of `table`, or `null` when the field has `"null": true` |
| `child` | two fields, `NAME_first` (`u16`) and `NAME_count` (`u8`): the index of the first child in `table`, and the number of children | a list of records of `table` |

- A number field may have `"scale": N`, a number above 0. The builder stores `round(value * N)`, a half to the even number. Without `scale` the value must be a whole number.
- A value that does not fit its field fails.
- `bits` and `values` are lists of names. Two names that give the same C name fail.
- A `child` field writes its children in place. The child table has its own file, with `"child": true` and an empty `records` list. The builder fills it from its parents, so the children of one record are next to each other: the parent tables in the order of the record tables, with a parent that is itself a child table after its own parents, and the records of each parent in order. A child table can have children of its own. A child table with no parent fails, and so do a `child` field whose table is not a child table, a loop of child tables, and more than 255 children in one record.
- A record may have an `id`, a name unique in its table. A `ref` field names a record by its id; an id that the table does not have fails.
- A record must have every field of the schema and every name of `text`, and nothing else but `id`. A table with no records fails, and so does a table of more than 65,535 records or 65,535 bytes. A packed table is at most 8,192 bytes stored, its size field included.

The strings that `text` names go in a companion text table, `TABLE.text`: one record for each record of the table, in the same order, as a fielded record with the strings in the order of `text` and no numbers. Each string is a JSON string, encoded by the charset as any other text. It has no escapes: a new line is a new line in the JSON string. A companion record follows `max_record` in `df.json`; without it, the limit is 255 bytes. A text table in `text/` with the name of a companion fails.

### The header

The header has an include guard made from its file name (`DATAFILE_H` for `datafile.h`), then:

- `DF_VERSION`, `DF_ENTRY_COUNT`, and `DF_DIR_PAGES`, the entry count divided by 1,024 and rounded up, at least 1.
- `DF_T_<TABLE>` for each text table, `DF_B_<BLOB>` for each blob and `DF_R_<TABLE>` for each record table: the entry number. For a split table it is the entry number of the first part. The companion of a record table is `DF_T_<TABLE>_TEXT`.
- `DF_FAM_<STEM>` and `DF_FAMN_<STEM>` for each family: the entry number of its first table, and its table count.
- `DF_F_<TABLE>_<FIELD>` for each number field: its byte offset in the record.
- `DF_S_<TABLE>_<STRING>` for each string field of a table with `num=` or more than one string field: the number of the string, from 0.
- `DF_SLOT_<NAME>` for each slot, with charset `ascii7` only: its byte.

For each record table:

- `DF_COUNT_<TABLE>` and `DF_SIZE_<TABLE>`: its record count and its record size.
- `DF_F_<TABLE>_<FIELD>`: the byte offset of a field. A `child` field has two, `DF_F_<TABLE>_<FIELD>_FIRST` and `DF_F_<TABLE>_<FIELD>_COUNT`.
- `DF_FLAG_<TABLE>_<FIELD>_<BIT>`: the mask of a flag bit, in hex.
- `DF_ENUM_<TABLE>_<FIELD>_<VALUE>`: the value of an enum name.
- `DF_S_<TABLE>_<STRING>`: the number of a string in the companion record, from 0.
- `DF_ID_<TABLE>_<ID>`: the index of a record with an id.
- `typedef struct { ... } df_<table>_t;`: the fields in order, as `uint8_t`, `int16_t` and the like, with the names of the fields; a `child` field is `NAME_first` and `NAME_count`. `<table>` is the lower case form of `<TABLE>`. zsdcc does not pad a struct, so it matches the record byte for byte. With a typedef the header includes `<stdint.h>`.

```c
#define DF_R_SUPPLIER 4
#define DF_COUNT_SUPPLIER 2
#define DF_SIZE_SUPPLIER 3
#define DF_F_SUPPLIER_CODE 0
#define DF_F_SUPPLIER_KIND 2
#define DF_ENUM_SUPPLIER_KIND_LOCAL 0
#define DF_ENUM_SUPPLIER_KIND_OVERSEAS 1
#define DF_ID_SUPPLIER_SUPPLIER_NORTH 0
typedef struct {
    uint16_t code;
    uint8_t kind;
} df_supplier_t;
```

A name is the upper case form of the table, blob, family, field, bit, value, string or id name, with every character other than a letter or digit turned into `_`. Two names that give the same C name fail, and so do two that make the same macro.

### Errors

`sp_df.py` reports every error it finds, each as one line, `sp_df.py: error: WHERE: message`, then exits with status 1. `WHERE` is a file in the data folder, with a line number where there is one. A run that ends with an error writes no file. Usage errors exit with status 2.
