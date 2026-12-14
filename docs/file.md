# file

Files, directories, the dot command's own file, running a dot command from a NEX, data appended to a NEX or to a dot command, fast reads of any file streamed from the SD card, and drive mappings.

```c
#include "file/file.h"
```

Compile with `-I` set to this repo's `src/` folder.

File and directory calls go through z88dk's `esx_f_*` functions. On an error those set `errno` to the esxDOS error code (`ESX_E*` in `arch/zxn/esxdos.h`). z88dk links its library in main memory unless the program moves it.

`sp_drive_map` is assembler in `SECTION code_user` and must be linked below 0xC000 (see its section). `sp_file_map_load`, `sp_nex_map_load` and `sp_dot_map_load` map MMU6, and `sp_file_map_read`, `sp_file_map_read_page`, `sp_nex_map_read`, `sp_nex_map_read_page`, `sp_dot_map_read` and `sp_dot_map_read_page` map MMU7; each puts the slot back ([Fast reads of the appended data](#fast-reads-of-the-appended-data)). A dot command that `sp_dot_run` starts can map any slot while it runs; NextZXOS puts them back. The other functions change no MMU slot.

Results:

| Name | Value | Meaning |
|---|---|---|
| `SP_FILE_EOF` | -1 | `sp_file_line_read`: the file was at its end |
| `SP_FILE_READ_ERROR` | -2 | `sp_file_line_read`: a read failed |
| `SP_FILE_MAP_FULL` | 0xF2 | `sp_file_map_load`: the file map does not fit in the pages given from the first entry on; run `.DEFRAG` on the file, or give more pages |
| `SP_FILE_MAP_END` | 0xF3 | `sp_file_map_load`: the file map is shorter than the file. `sp_file_map_read`, `sp_file_map_read_page`: the bytes go past the end of the file, or no map is loaded |
| `SP_FILE_MAP_TOKEN` | 0xF4 | `sp_file_map_read`, `sp_file_map_read_page`: the card sent a data token other than 0xFE |
| `SP_NEX_NO_HANDLE` | 0xF0 | `sp_nex_data_open`: the loader gave the program no file handle |
| `SP_NEX_NO_DATA` | 0xF1 | `sp_nex_data_open`: the NEX has no appended data |
| `SP_NEX_MAP_FULL` | 0xF2 | `sp_nex_map_load`: the file map does not fit in the pages given; run `.DEFRAG` on the NEX |
| `SP_NEX_MAP_END` | 0xF3 | `sp_nex_map_load`: the file map is shorter than the file. `sp_nex_map_read`, `sp_nex_map_read_page`: the bytes go past the end of the file, or no map is loaded |
| `SP_NEX_MAP_TOKEN` | 0xF4 | `sp_nex_map_read`, `sp_nex_map_read_page`: the card sent a data token other than 0xFE |
| `SP_DOT_NO_HANDLE` | 0xF0 | `sp_dot_data_open`, `sp_dot_map_load`: NextZXOS gave no handle for the dot command's file |
| `SP_DOT_NO_DATA` | 0xF1 | `sp_dot_data_open`: the dot command has no appended data |
| `SP_DOT_MAP_FULL` | 0xF2 | `sp_dot_map_load`: the file map does not fit in the pages given; run `.DEFRAG` on the dot command |
| `SP_DOT_MAP_END` | 0xF3 | `sp_dot_map_load`: the file map is shorter than the file. `sp_dot_map_read`, `sp_dot_map_read_page`: the bytes go past the end of the file, or no map is loaded |
| `SP_DOT_MAP_TOKEN` | 0xF4 | `sp_dot_map_read`, `sp_dot_map_read_page`: the card sent a data token other than 0xFE |
| `SP_DRIVE_NOT_MAPPED` | 0x0100 | `sp_drive_map`: no unit is mapped to the drive |
| `SP_DRIVE_ERROR` | 0xFF00 | `sp_drive_map`: high byte of an error result; the low byte is the error code |

## File lists

These functions have a list of their own beside their source, with the function's name, for example `src/file/sp_nex_map_read.lst` ([tools.md](tools.md#file-lists)). One `@` line for the list brings everything the function calls, and puts what must link in main memory there. `sp.py lib add` writes that line.

- Data appended to a NEX: `sp_nex_fd`, `sp_nex_data_open`, `sp_nex_data_seek`, `sp_nex_data_seek_fwd`, `sp_nex_data_seek_bwd`, `sp_nex_data_read`.
- Fast reads of it: `sp_nex_map_state`, `sp_nex_map_load`, `sp_nex_map_read`, `sp_nex_map_read_page`.
- Data appended to a dot command: `sp_dot_data_state`, `sp_dot_data_open`, `sp_dot_data_seek`, `sp_dot_data_seek_fwd`, `sp_dot_data_seek_bwd`, `sp_dot_data_read`.
- Fast reads of it: `sp_dot_map_state`, `sp_dot_map_load`, `sp_dot_map_read`, `sp_dot_map_read_page`.
- Fast reads of any file: `sp_file_map_load`, `sp_file_map_read`, `sp_file_map_read_page`.

## A NEX's own folder

A NEX starts with the current working directory set to the folder it was started from.

## Buffers at 0xC000-0xFFFF

Keep file buffers below 0xC000, out of MMU6 and MMU7, where you can. A file read or write with its buffer at 0xE000-0xFFFF (MMU7) takes about twice as long per byte: the file calls run their own code in that range and page the buffer out and back in around it. The range they use can change with any version.

When a buffer must be at 0xC000 or above, for example to load or save a 16K bank, map one 8K page at a time into MMU6 and use 0xC000 for every call. The code that does this must run in main memory, not at 0xC000-0xFFFF:

```c
uint8_t old6 = ZXN_READ_REG(REG_MMU6);

ZXN_WRITE_MMU6(SP_BANK16(bank));
esx_f_read(handle, (void *)0xC000, 8192);
ZXN_WRITE_MMU6(SP_BANK16(bank) + 1);
esx_f_read(handle, (void *)0xC000, 8192);

ZXN_WRITE_MMU6(old6);
```

The example maps bank pages as they are, which is right for a NEX. A dot command maps `_z_page_table[SP_BANK16(bank)]` and `_z_page_table[SP_BANK16(bank) + 1]` instead ([mem.md](mem.md#page-numbers-and-dotn)).

A function called through `sp_far16` that reads a whole 16K bank at 0xC000 in one call puts half of it in the slow range.

## sp_file_line_read

```c
int sp_file_line_read(uint8_t handle, char *buf, uint16_t size);
```

Reads one line of a text file into `buf`. It reads byte by byte from the file's current position up to and including the next LF. Every CR is dropped and the LF is not stored. `buf` always ends with a 0 byte. A line longer than `size` - 1 bytes is cut to `size` - 1 bytes, and the rest of it, up to its LF, is read and dropped, so the next call starts on the next line. A last line with no LF is returned as a line.

**Arguments**
- `handle`: an open file, from `esx_f_open`.
- `buf`: room for `size` bytes.
- `size`: 1 to 32767. It is not checked. With 0 the function still writes the 0 byte at `buf[0]`. Above 32767 a long line gives a length that does not fit in the `int` result and reads as a negative value.

**Returns** the number of bytes stored, not counting the 0 byte; `SP_FILE_EOF` when the file was at its end before any byte was read; or `SP_FILE_READ_ERROR` when a read failed. On a read error `errno` has the esxDOS code, and `buf` holds what was read before the failure.

**Changes** The file position. No MMU slot.

**Calls** none.

**Since** `0.1.0`

## sp_dir_make_all

```c
uint8_t sp_dir_make_all(char *path);
```

Creates a directory and every missing directory above it. A drive prefix such as `C:` and a leading `/` are kept as they are, and each level after them is created in turn with `esx_f_mkdir`. A level that already exists (`ESX_EEXIST`) is not an error. `esx_f_mkdir` refuses a path with an empty level, so the function first cuts every run of `/` after the drive prefix and leading `/` to one `/`, in the string itself. A trailing `/` is skipped.

**Arguments**
- `path`: the directory, for example `"C:/apps/game/data"`. It must be writable: runs of `/` are cut to one `/`, and a 0 byte is put at each `/` while that level is created, then the `/` is put back. On return the string is as it was, except that each run of `/` is one `/`, and a `/` straight after the drive prefix and leading `/` is removed.

**Returns** 0 when every level exists, or the esxDOS error code of the first level that could not be created.

**Changes** The disk. No MMU slot.

**Calls** none.

**Since** `0.1.0`

## sp_dot_own_file_close

```c
uint8_t sp_dot_own_file_close(void);
```

Closes the file of the running dot command. NextZXOS leaves a dot command's own file open while it runs, which stops that file from being deleted or replaced. After this call the dot command cannot read more of its own file, so call it only once everything it needs from the file is loaded. Only valid inside a dot command.

**Arguments** none.

**Returns** 0 on success; 255 on an error, with `errno` set.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_dot_run

```c
uint16_t sp_dot_run(char *cmdline);
```

Runs a dot command from a NEX, with the esxDOS hook `M_EXECCMD` ($8F) through z88dk's `esx_m_execcmd`, and returns when the dot command ends. NEX only: NextZXOS does not let a dot command run another one, so in a dot command build (`-Ddotn`) the file stops the build with `#error`.

A dot command can map its own pages at 0x8000 to 0xFFFF while it runs (`.LS` does), which hides the NEX's main memory: the IM2 vector table, the interrupt routine and the stack. It can also return in IM 1 with interrupts enabled. So the function disables interrupts for the call. When hardware IM2 is on (NextReg 0xC0 bit 0, as `sp_irq_im2_on` sets it), it also clears that bit and runs the call in IM 1. Afterwards it puts back IM 2, NextReg 0xC0 and the interrupt state. The program's interrupt handler does not run during the call.

Rules for the caller:
- The function maps the ROM (0xFF) into MMU0 and MMU1 and page 10 (the lower half of RAM bank 5, with the system variables) into MMU2 for the call, and puts the old pages back afterwards. So `sp_dot_run`, the functions it calls, its stack and `cmdline` must be at 0x6000 or above. MMU3, MMU6 and MMU7 can hold any page; NextZXOS puts them back.
- The dot command and NextZXOS run on the caller's stack. Leave room below it: `.MKDIR` takes about 170 bytes and `.LS` about 210.
- A dot command can get RAM pages from NextZXOS (`IDE_BANK`), and NextZXOS does not know which pages the NEX uses, so it can write over the NEX's own pages ([RAM in a NEX](mem.md#ram-in-a-nex)). `.LS` writes pages near the top of RAM.
- A dot command prints on the ULA screen, through the BASIC system variables.

**Arguments**
- `cmdline`: the command line without the leading `.`, ended with a 0 byte, CR or `:`, for example `"mkdir /data"`. A bare name runs from `C:/DOT/`; a path such as `"./tool.dot"` runs that file. It must be at 0x6000 or above: in main memory or at 0xC000 to 0xFFFF.

**Returns** 0 when the dot command succeeded. Otherwise a value for z88dk's `esx_m_geterr`, which writes the error message into a 33-byte buffer: an esxDOS error code (high byte 0; `ESX_ENOCMD` when there is no such dot command), or the address of the dot command's own message (high byte not 0). `esx_m_geterr` also writes up to 32 bytes of BASIC workspace in bank 5, at the address in the system variable `WORKSP` (0x5D4E after `.nexload`).

**Changes** whatever the dot command changes: any RAM, the ULA screen and the hardware. The NextReg selected at port 0x243B. During the call: interrupts off; the ROM in MMU0 and MMU1 and page 10 in MMU2; and with hardware IM2 on, IM 1 and NextReg 0xC0 bit 0 clear. Afterwards the MMU slots are as they were.

**Calls** `sp_irq_save`, `sp_irq_restore`.

**Since** `0.1.0`

## Data appended to a NEX

A program can carry a data file in its own NEX file and read it at run time. The build appends the data to the NEX, and the program uses the NEX file that `.nexload` leaves open.

How it works:

- The NEX header (version 1.2) has a 16-bit field at offset 140, the file handle address. When it is not 0, `.nexload` does not close the NEX. Before it starts the program, it stores the file's handle in the byte at that address. The address must be between 0x4000 and 0xFFFF, in bank 5, 2 or 0. When the field is less than 0x4000, `.nexload` puts the handle in register C instead; these functions do not use that form.
- z88dk's `appmake` sets the field. When the link map has the symbol `__z_fd_nex`, `appmake` writes a version 1.2 header with that symbol's address in the field. `sp_nex_fd.asm` defines `__z_fd_nex`, so linking that file in main memory is all the program does.
- `.nexload` reads only the parts that the header names, so bytes after the last bank are never loaded. `sp.py nex append` ([tools.md](tools.md)) writes the data after the NEX and then an 8-byte trailer: the offset where the data starts, as a 32-bit little-endian number, and the bytes `NXAD`. The offset is the size of the NEX that the linker wrote.
- `sp_nex_data_open` finds the trailer, and `sp_nex_data_seek` and `sp_nex_data_read` then work on offsets inside the appended data.
- `sp_nex_map_load`, `sp_nex_map_read` and `sp_nex_map_read_page` read the same offsets faster, straight from the SD card ([Fast reads of the appended data](#fast-reads-of-the-appended-data)).

Only for a NEX. A NEX that another loader starts (without storing a handle) has `sp_nex_fd` equal to 0, and `sp_nex_data_open` returns `SP_NEX_NO_HANDLE`. A dot command carries data in the same way with the `sp_dot_` functions ([Data appended to a dot command](#data-appended-to-a-dot-command)).

The build step, in a project Makefile (the linker writes `$(TMP_DIR)/$(NAME).nex`, for example `build/debug/tmp/NAME.nex`; `data.bin` is the data file):

```make
$(OUT_DIR)/$(NAME).nex: $(TMP_DIR)/$(NAME).nex data.bin
	python3 $(SP_LIB)/tools/sp.py nex append $(TMP_DIR)/$(NAME).nex data.bin $@
```

## sp_nex_fd

```c
extern uint8_t sp_nex_fd;
extern uint32_t sp_nex_base;
extern uint32_t sp_nex_pos;
```

The state of the appended-data functions, in `sp_nex_fd.asm`. `sp_nex_fd` is the NEX file's handle. `.nexload` stores it before the program starts; it is 0 before that. `sp_nex_base` is the file offset of the first byte of the appended data, set by `sp_nex_data_open`. `sp_nex_pos` is the file position as `sp_nex_data_seek` and `sp_nex_data_read` leave it, or `SP_NEX_POS_UNKNOWN` (0xFFFFFFFF) when it is not known: at the start, after `sp_nex_data_open`, and after a failed call. A program that moves the position of `sp_nex_fd` with its own esxDOS calls sets `sp_nex_pos` to `SP_NEX_POS_UNKNOWN` after them.

Link `sp_nex_fd.asm` in main memory, because the loader writes the handle into it before any bank is mapped. It is in `SECTION data_user`, so it links there whatever list names it. It holds no code. `sp_nex_data_open`, `sp_nex_data_seek`, `sp_nex_data_seek_fwd`, `sp_nex_data_seek_bwd` and `sp_nex_data_read` can be in a bank: they read the state in main memory.

`sp_nex_fd.asm` defines the symbol `__z_fd_nex` at `sp_nex_fd`. Do not rename it: `appmake` looks for that name in the link map.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_nex_data_open

```c
uint8_t sp_nex_data_open(void);
```

Reads the trailer of the NEX file through `sp_nex_fd` and sets `sp_nex_base`. NEX only.

**Returns** 0 on success; `SP_NEX_NO_HANDLE` when `sp_nex_fd` is 0; `SP_NEX_NO_DATA` when the file is shorter than 8 bytes, has no `NXAD` trailer, or the trailer gives an offset past its own start; or the esxDOS error code of a call that failed.

**Changes** The file position and `sp_nex_pos`. No MMU slot.

**Calls** `sp_nex_fd`.

**Since** `0.1.0`

## sp_nex_data_seek

```c
uint8_t sp_nex_data_seek(uint32_t pos);
```

Sets the file position of the NEX file to `sp_nex_base + pos`. Call `sp_nex_data_open` first.

A seek costs more the further into the file it goes, forward from the position as much as from the start. When the position is already `sp_nex_base + pos` (`sp_nex_pos`), `sp_nex_data_seek` makes no call.

**Arguments**
- `pos`: bytes after the start of the appended data. Not checked against the data size.

**Returns** 0, or the esxDOS error code.

**Changes** The file position and `sp_nex_pos`. No MMU slot.

**Calls** `sp_nex_fd`.

**Since** `0.1.0`

## sp_nex_data_seek_fwd

```c
uint8_t sp_nex_data_seek_fwd(uint32_t n);
```

Moves the file position of the NEX file `n` bytes forward from where it is. Call `sp_nex_data_open` first.

**Arguments**
- `n`: bytes to move. Not checked against the data size.

**Returns** 0, or the esxDOS error code.

**Changes** The file position. No MMU slot.

**Calls** `sp_nex_fd`.

**Since** `0.1.0`

## sp_nex_data_seek_bwd

```c
uint8_t sp_nex_data_seek_bwd(uint32_t n);
```

Moves the file position of the NEX file `n` bytes back from where it is. Call `sp_nex_data_open` first. See `sp_nex_data_seek_fwd`.

**Arguments**
- `n`: bytes to move. Not checked against the start of the appended data: a move to before `sp_nex_base` reaches the NEX itself.

**Returns** 0, or the esxDOS error code.

**Changes** The file position. No MMU slot.

**Calls** `sp_nex_fd`.

**Since** `0.1.0`

## sp_nex_data_read

```c
uint16_t sp_nex_data_read(void *buf, uint16_t size);
```

Reads up to `size` bytes from the NEX file's position into `buf`, and moves the position on. NEX only.

**Arguments**
- `buf`: room for `size` bytes. Keep it below 0xC000 where you can (see [Buffers at 0xC000-0xFFFF](#buffers-at-0xc000-0xffff)).
- `size`: bytes to read.

**Returns** the number of bytes read. It is less than `size` at the end of the file, and on an error (`errno` has the esxDOS code; 0 at the end of the file).

**Changes** The file position and `sp_nex_pos`. No MMU slot.

**Calls** `sp_nex_fd`.

**Since** `0.1.0`

## Fast reads of the appended data

`sp_nex_map_load`, `sp_nex_map_read` and `sp_nex_map_read_page` read the data appended to a NEX straight from the SD card. NEX only. They are the functions of [Fast reads of any file](#fast-reads-of-any-file) on the NEX's own file, with the map in the `sp_nex_map` state ([sp_nex_map_state](#sp_nex_map_state)) and every `pos` counted from `sp_nex_base`.

Why they are faster than `sp_nex_data_seek` and `sp_nex_data_read`: after any seek, even one of 0 bytes, the next read finds the position again from the start of the file, so the first read after a seek takes longer the further into the file the position is. These functions do not seek. At start, `sp_nex_map_load` reads the file's map of card addresses into RAM. Each read then looks up the card address of its first byte in that map and streams the bytes from the card, so a read takes the same time anywhere in the file.

How it works:

- `sp_nex_map_load` seeks to the start of the NEX file and reads one byte, which the file map needs first, then reads the file map until it is complete. Each entry describes a part of the file that is in one piece on the card: a 4-byte card address and a count of 512-byte sectors. One entry covers 2K to just under 32 MB, so a file over 32 MB has more than one entry even when it is in one piece. The function stores each entry in 8 bytes, the card address and the file sectors up to the end of the entry, `SP_NEX_MAP_PER_PAGE` (1024) entries to an 8K page.
- On a file of hundreds of megabytes the load takes seconds, because NextZXOS follows the file's cluster chain to its end. The time is spread over the DISK_FILEMAP calls, so a program can show a progress meter: it sets `sp_nex_map_progress` before the load, and the load then asks for `SP_NEX_MAP_STEP` (1) entries a call and calls `sp_nex_map_progress` after each one ([sp_nex_map_load](#sp_nex_map_load)).
- `sp_nex_map_read` finds the entry that holds the file sector of its first byte, by binary search, and calculates that sector's card address. It starts a stream at that address, reads the bytes from the card's data port, and ends the stream. After every 512 bytes the card sends a 2-byte CRC, which is dropped, and then the token 0xFE before the next block; the function waits for the token. A read that reaches the end of an entry stops there and starts again at the card address of the next entry.

Fragmented files:

- A fragmented NEX works. Each piece of the file on the card is one entry or more, and a read crosses from one piece to the next as it crosses from one entry to the next.
- The one limit is the RAM for the file map: the pages that the program gives `sp_nex_map_load` must hold every entry. When they cannot, `sp_nex_map_load` returns `SP_NEX_MAP_FULL`. The program then tells the user to run `.DEFRAG` on the NEX file, for example `.DEFRAG mygame.nex`. `.DEFRAG` puts the file in one piece, which needs one entry for each 32 MB or less.

Card address modes: the file map comes with card flags, which `sp_nex_map_load` keeps in `sp_nex_map_flags`. Bit 0 is the card, 0 or 1. Bit 1 is the address mode. When it is 0, a card address counts bytes, and the address of a sector `s` sectors into an entry is the entry's address + `s` * 512. When it is 1, a card address counts 512-byte blocks, and the address is the entry's address + `s`. `sp_nex_map_read` handles both, and passes the flags to each stream start and end as they are.

Speed:

- Each call to `sp_nex_map_read` starts and stops one stream for each entry its bytes are in. One large read is faster than many small ones.
- A read that starts on a 512-byte boundary of the file is faster. A read that starts inside a sector streams that sector from its start and drops the bytes before `pos`. The file offset is `sp_nex_base + pos`, and `sp_nex_base` is the size of the NEX that the linker wrote. Data with records at multiples of 512 bytes, appended to a NEX whose size is a multiple of 512, gives aligned reads.
- The bytes go from the port to the buffer with `INI`, 16 T-states per byte.

Interrupts and file calls:

- Interrupts can stay on during a read.
- While a read streams, no other file call may be made. An interrupt handler must not make one, and must not use the SD card ports.
- The Multiface can access files, which during a stream can lock the machine up until a soft reset. These functions do not turn the Multiface off (bit 3 of NextReg 0x06). A program that needs it does it itself.
- An interrupt during a read can see MMU6 (`sp_nex_map_load`) or MMU7 (`sp_nex_map_read`, `sp_nex_map_read_page`) holding a page of the file map or the buffer. An interrupt handler must put back any slot it changes, as [mem.md](mem.md) requires.

Buffers: the bytes go straight from the card to the buffer, so the slow range in [Buffers at 0xC000-0xFFFF](#buffers-at-0xc000-0xffff) does not apply. `buf` can be at any mapped address. `sp_nex_map_read_page` maps an 8K page at 0xE000 for its read, so a 16K bank is read in two calls, one for each page.

Rules for the caller:

- Call `sp_nex_data_open` first. It sets `sp_nex_base`, which the reads add to `pos`.
- Link `sp_nex_map_state.c` in main memory.
- Link `sp_nex_map_load.c` and `sp_file_map_load.c` in main memory: the load maps the file map's pages at 0xC000 (MMU6).
- Link `sp_nex_map_read.c`, `sp_nex_map_read_page.c`, `sp_file_map_read.c` and `sp_file_map_read_page.c` below 0xE000, in main memory or in a CODE page. They map MMU7, so they must not be in a CODE bank. `sp.py lib add` puts each `sp_file_map` file with the `sp_nex_map` function that calls it.
- The `pages` array given to `sp_nex_map_load` must stay in place and unchanged, in main memory, while the reads are used.
- The stack must be below 0xE000. For `sp_nex_map_load` it must also be at 0x4000 or above, because the file map read writes a 6-byte buffer on it. A NEX has its stack in main memory, which meets both.
- `sp_nex_map_load` moves the NEX file's position. Call `sp_nex_data_seek` before a later `sp_nex_data_read`. The reads do not move it.
- These functions are for a NEX. In a dot command, `sp_nex_fd` is 0, so `sp_nex_map_load` returns `SP_NEX_NO_HANDLE` and the reads return `SP_NEX_MAP_END`. A dot command uses the `sp_dot_map` functions ([Data appended to a dot command](#data-appended-to-a-dot-command)).

## sp_nex_map_state

```c
extern const uint8_t *sp_nex_map_pages;
extern uint16_t sp_nex_map_n;
extern uint8_t sp_nex_map_flags;
extern uint32_t sp_nex_map_size;
```

The state of the `sp_nex_map` functions, in `sp_nex_map_state.c`, set by `sp_nex_map_load`. `sp_nex_map_pages` is the `pages` array the program gave. `sp_nex_map_n` is the number of entries in the file map, 0 before a load and after a failed one. `sp_nex_map_flags` is the card flags. `sp_nex_map_size` is the size of the NEX file in bytes.

`sp_nex_map_state.c` lays the fields out in this order, with no padding, as the first fields of an `sp_file_map_t` ([The sp_file_map_t structure](#the-sp_file_map_t-structure)); the `sp_nex_map` functions pass that to the `sp_file_map` functions.

Link it in main memory. It holds no code.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_nex_map_load

```c
uint8_t sp_nex_map_load(const uint8_t *pages, uint8_t n);
```

Reads the NEX file's map of card addresses into the physical 8K pages `pages`, for `sp_nex_map_read` and `sp_nex_map_read_page`, with `sp_file_map_load` on the `sp_nex_map` state from entry 0. Call `sp_nex_data_open` first. Link in main memory.

**Arguments**
- `pages`: `n` physical 8K pages from the NEX's own page plan, outside the 16K banks that the NEX loads ([mem.md](mem.md#ram-in-a-nex)). Each holds `SP_NEX_MAP_PER_PAGE` (1024) entries. A NEX in one piece needs one entry for each 32 MB or less; a fragmented one needs more. The array must stay in place and unchanged, in main memory, while the reads are used.
- `n`: 1 to 63. Not checked.

Progress: when `sp_nex_map_progress` is not 0, each DISK_FILEMAP call asks for at most `SP_NEX_MAP_STEP` entries, and after each call the function calls `sp_nex_map_progress(done, total)`: `done` is the file sectors that the map covers so far, `total` the file's size in sectors. It runs with the caller's MMU6, so it can be in the CODE page that called `sp_nex_map_load`, and it must not change MMU6. `sp_nex_map_progress` is in `sp_nex_map_state.c`; it is 0 until the program sets it.

**Returns** 0 on success; `SP_NEX_NO_HANDLE` when `sp_nex_fd` is 0; `SP_NEX_MAP_FULL` when the file map has more entries than the pages hold; `SP_NEX_MAP_END` when the file map is shorter than the file; or the esxDOS error code of a call that failed. After an error no map is loaded, and the reads return `SP_NEX_MAP_END`.

**Links in** main memory.

**Changes** The file position, and the pages. MMU6 during the call, put back; the caller's MMU6 while `sp_nex_map_progress` runs.

**Calls** `sp_nex_fd`, `sp_nex_map_state`, `sp_file_map_load`. It calls `sp_nex_map_progress` when it is set.

**Since** `0.1.0`

## sp_nex_map_read

```c
uint8_t sp_nex_map_read(uint32_t pos, void *buf, uint16_t size);
```

Reads `size` bytes from `pos` bytes after the start of the appended data into `buf`, streamed from the SD card: `sp_file_map_read` on the `sp_nex_map` state at `sp_nex_base + pos`. Call `sp_nex_map_load` first. Link below 0xE000, in main memory or in a CODE page.

**Arguments**
- `pos`: bytes after the start of the appended data. A `pos` with `sp_nex_base + pos` a multiple of 512 is the fastest.
- `buf`: room for `size` bytes, at any mapped address.
- `size`: bytes to read. With 0, nothing is read.

**Returns** 0 on success; `SP_NEX_MAP_END` when the bytes go past the end of the file or no map is loaded, and then nothing is read; `SP_NEX_MAP_TOKEN` when the card sent a data token other than 0xFE; or the esxDOS error code of a stream start or end that failed. After `SP_NEX_MAP_TOKEN` or an esxDOS error, `buf` holds some of the bytes.

**Changes** `buf`. MMU7 during the call, put back. Not the file position.

**Calls** `sp_nex_fd`, `sp_nex_map_state`, `sp_file_map_read`.

**Since** `0.1.0`

## sp_nex_map_read_page

```c
uint8_t sp_nex_map_read_page(uint32_t pos, uint8_t page, uint16_t off, uint16_t size);
```

Maps the physical 8K page `page` at 0xE000 (MMU7), reads `size` bytes from `pos` into it at offset `off`, and puts the old MMU7 back: `sp_file_map_read_page` on the `sp_nex_map` state at `sp_nex_base + pos`. Link below 0xE000, in main memory or in a CODE page.

**Arguments**
- `pos`: as for `sp_nex_map_read`.
- `page`: a physical 8K page from the NEX's own page plan ([mem.md](mem.md#ram-in-a-nex)). Not translated under `dotn`.
- `off`, `size`: `off` + `size` must be 8192 or less. Not checked.

**Returns** what `sp_nex_map_read` returns.

**Changes** The page. MMU7 during the call, put back. Not the file position.

**Calls** `sp_nex_fd`, `sp_nex_map_state`, `sp_file_map_read_page`.

**Since** `0.1.0`

## Fast reads of any file

`sp_file_map_load`, `sp_file_map_read` and `sp_file_map_read_page` read any open file straight from the SD card, the same way as the fast reads of the appended data ([Fast reads of the appended data](#fast-reads-of-the-appended-data)). They work in a NEX and in a dot command. The `sp_nex_map` and `sp_dot_map` functions call them on the program's own file.

Each file has its own map, an `sp_file_map_t` that the program owns, so many files can be mapped at the same time. The functions read bytes at a file offset, and nothing more: `pos` 0 is the first byte of the file.

How the maps use RAM:

- A map is a run of 8-byte entries in a set of physical 8K pages, `SP_FILE_MAP_PER_PAGE` (1024) entries to a page. A file in one piece needs one entry for each 32 MB or less; a fragmented file needs one entry or more for each piece.
- Several maps can share one page set. Each map starts at its own entry, `first`, and the next map can start at `first + n` of the one before. Many small files in one piece fit in one page: 1024 of them.
- In a NEX the pages come from the NEX's own page plan, outside the 16K banks it loads ([mem.md](mem.md#ram-in-a-nex)). In a dot command they come from `sp_page_alloc` ([mem.md](mem.md#sp_page_alloc)).

What a program does with each result of `sp_file_map_load`:

- 0: the reads work.
- `SP_FILE_MAP_FULL`: the file is in too many pieces for the entries from `first` to the end of the pages. Tell the user to run `.DEFRAG` on that file, for example `.DEFRAG maps.dat`, or give the map more pages.
- `SP_FILE_MAP_END`, or an esxDOS error code: NextZXOS cannot map the file, for example because it is not on an SD card. Stop, or read the file with `esx_f_read`. The functions never fall back to `esx_f_read` themselves.

Rules for the caller:

- Link `sp_file_map_load.c` in main memory: it maps the map's pages at 0xC000 (MMU6).
- Link `sp_file_map_read.c` and `sp_file_map_read_page.c` below 0xE000, in main memory or in a CODE page. They map MMU7, so they must not be in a CODE bank.
- The `sp_file_map_t` and the `pages` array must be below 0xC000, in main memory, and stay in place and unchanged while the reads are used.
- The stack must be below 0xE000. For `sp_file_map_load` it must also be at 0x4000 or above, because the file map read writes a 6-byte buffer on it.
- `sp_file_map_load` moves the file position. Seek before a later `esx_f_read` of the same file. The reads do not move it.
- A program that writes to the file, or changes its size, loads the map again before it reads.
- While a read streams, no other file call may be made. The rules on interrupts, the Multiface and buffers are those of [Fast reads of the appended data](#fast-reads-of-the-appended-data).

## The sp_file_map_t structure

```c
typedef struct sp_file_map {
    const uint8_t *pages;
    uint16_t n;
    uint8_t flags;
    uint32_t size;
    void (*progress)(uint32_t done, uint32_t total);
    uint16_t first;
} sp_file_map_t;
```

One file's map. The program owns it, below 0xC000. `sp_file_map_load` sets every field except `progress`.

- `pages`: the page set that holds the map, as given to `sp_file_map_load`.
- `n`: the number of entries in the map. 0 before a load and after a failed one, and the reads then return `SP_FILE_MAP_END`.
- `flags`: the card flags from DISK_FILEMAP. Bit 0 is the card, 0 or 1. Bit 1 is 0 when card addresses count bytes, 1 when they count 512-byte blocks.
- `size`: the size of the file in bytes.
- `progress`: 0, or a function that `sp_file_map_load` calls after each DISK_FILEMAP call. The program sets it before the load. A map in a local variable needs it set too: it is not cleared for you.
- `first`: the map's first entry in the page set.

The fields up to `progress` have the order and types of the state of the `sp_nex_map` and `sp_dot_map` functions ([sp_nex_map_state](#sp_nex_map_state), [sp_dot_map_state](#sp_dot_map_state)).

**Since** `0.2.0`

## sp_file_map_load

```c
uint8_t sp_file_map_load(sp_file_map_t *map, uint8_t handle, const uint8_t *pages, uint8_t n, uint16_t first);
```

Reads the map of card addresses of the open file `handle` with the NextZXOS call DISK_FILEMAP into entries `first` on of the physical 8K pages `pages`, for `sp_file_map_read` and `sp_file_map_read_page`. Link in main memory.

**Arguments**
- `map`: the map to load. Set `map->progress` first.
- `handle`: an open file, from `esx_f_open`. Not checked: a handle that is not open gives an esxDOS error code.
- `pages`: `n` physical 8K pages, from the NEX's own page plan or from `sp_page_alloc` in a dot command. The array must stay in place and unchanged, in main memory, while the reads are used.
- `n`: 1 to 63. Not checked.
- `first`: the map's first entry in the page set, 0 for a map of its own. To share the pages with a map loaded before, use that map's `first + n`.

Progress: when `map->progress` is not 0, each DISK_FILEMAP call asks for at most `SP_FILE_MAP_STEP` entries, and after each call the function calls `map->progress(done, total)`: `done` is the file sectors that the map covers so far, `total` the file's size in sectors. It runs with the caller's MMU6, so it can be in the CODE page that called `sp_file_map_load`, and it must not change MMU6.

**Returns** 0 on success; `SP_FILE_MAP_FULL` when the map has more entries than the pages hold from `first` on; `SP_FILE_MAP_END` when the map is shorter than the file; or the esxDOS error code of a call that failed. After an error no map is loaded, and the reads return `SP_FILE_MAP_END`. [Fast reads of any file](#fast-reads-of-any-file) says what to do with each result.

**Links in** main memory.

**Changes** The file position, the pages from entry `first` on, and `map`. MMU6 during the call, put back; the caller's MMU6 while `map->progress` runs.

**Calls** none. It calls `map->progress` when it is set.

**Since** `0.2.0`

## sp_file_map_read

```c
uint8_t sp_file_map_read(const sp_file_map_t *map, uint32_t pos, void *buf, uint16_t size);
```

Reads `size` bytes from the file offset `pos` into `buf`, streamed from the SD card through `map`. Call `sp_file_map_load` first. Link below 0xE000, in main memory or in a CODE page.

**Arguments**
- `map`: a map that `sp_file_map_load` loaded.
- `pos`: the file offset of the first byte. A `pos` that is a multiple of 512 is the fastest.
- `buf`: room for `size` bytes, at any mapped address.
- `size`: bytes to read. With 0, nothing is read.

**Returns** 0 on success; `SP_FILE_MAP_END` when the bytes go past the end of the file or no map is loaded, and then nothing is read; `SP_FILE_MAP_TOKEN` when the card sent a data token other than 0xFE; or the esxDOS error code of a stream start or end that failed. After `SP_FILE_MAP_TOKEN` or an esxDOS error, `buf` holds some of the bytes.

**Changes** `buf`. MMU7 during the call, put back. Not the file position.

**Calls** none.

**Since** `0.2.0`

## sp_file_map_read_page

```c
uint8_t sp_file_map_read_page(const sp_file_map_t *map, uint32_t pos, uint8_t page, uint16_t off, uint16_t size);
```

Maps the physical 8K page `page` at 0xE000 (MMU7), reads `size` bytes from the file offset `pos` into it at offset `off` with `sp_file_map_read`, and puts the old MMU7 back. Link below 0xE000, in main memory or in a CODE page.

**Arguments**
- `map`, `pos`: as for `sp_file_map_read`.
- `page`: a physical 8K page. Not translated through `_z_page_table` in a dot command.
- `off`, `size`: `off` + `size` must be 8192 or less. Not checked.

**Returns** what `sp_file_map_read` returns.

**Changes** The page. MMU7 during the call, put back. Not the file position.

**Calls** `sp_file_map_read`.

**Since** `0.2.0`

## Data appended to a dot command

A dot command can carry a data file in its own file and read it at run time, as a NEX does ([Data appended to a NEX](#data-appended-to-a-nex)). The `sp_dot_` functions do it. Each one works as the `sp_nex_` function with the same ending and shares its code; the differences are below. They are for dot commands only: in a NEX build each file stops the build with `#error`.

How it works:

- NextZXOS leaves a dot command's own file open while it runs. Each `sp_dot_` function that reads the file gets its handle with z88dk's `esx_m_gethandle` when it is called. There is no handle variable to set.
- `sp.py dotn append` ([tools.md](tools.md#sppy-dotn-append)) writes the data after the dot command, then the same 8-byte trailer as `sp.py nex append`. The offset is the size of the dot command that the linker wrote. The dot command still starts and loads its banks with the data appended.
- After `sp_dot_own_file_close`, the file is closed and the appended data cannot be read.
- The `df` reader reads its data file through the `sp_dot_` functions in a dot command build ([df.md](df.md)).

The build step, in a dot command project's Makefile (the linker writes `$(TMP_DIR)/$(NAME)`; `data.bin` is the data file):

```make
$(OUT_DIR)/$(NAME): $(TMP_DIR)/$(NAME) data.bin
	python3 $(SP_LIB)/tools/sp.py dotn append $(TMP_DIR)/$(NAME) data.bin $@
```

The fast reads ([Fast reads of the appended data](#fast-reads-of-the-appended-data)) work the same in a dot command, with the same rules for the caller under the `sp_dot_` names. The `pages` for `sp_dot_map_load` come from `sp_page_alloc` ([mem.md](mem.md#sp_page_alloc)): they are physical pages, as the function needs.

## sp_dot_data_state

```c
extern uint32_t sp_dot_base;
extern uint32_t sp_dot_pos;
```

The state of the `sp_dot_data` functions and `sp_dot_map_read`, in `sp_dot_data_state.c`. `sp_dot_base` is the file offset of the first byte of the appended data, set by `sp_dot_data_open`. `sp_dot_pos` is the file position as `sp_dot_data_seek` and `sp_dot_data_read` leave it, or `SP_DOT_POS_UNKNOWN` (0xFFFFFFFF) when it is not known: at the start, after `sp_dot_data_open`, and after a failed call. A program that moves the position of its own file with its own esxDOS calls sets `sp_dot_pos` to `SP_DOT_POS_UNKNOWN` after them.

Link it in main memory. It holds no code. The functions that use it can be in a bank.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.2.0`

## sp_dot_data_open

```c
uint8_t sp_dot_data_open(void);
```

Reads the trailer of the dot command's own file and sets `sp_dot_base`. See `sp_nex_data_open`.

**Returns** 0 on success; `SP_DOT_NO_HANDLE` when `esx_m_gethandle` returns 0; `SP_DOT_NO_DATA` when the file is shorter than 8 bytes, has no `NXAD` trailer, or the trailer gives an offset past its own start; or the esxDOS error code of a call that failed.

**Changes** The file position and `sp_dot_pos`. No MMU slot.

**Calls** `sp_dot_data_state`.

**Since** `0.2.0`

## sp_dot_data_seek

```c
uint8_t sp_dot_data_seek(uint32_t pos);
```

Sets the file position of the dot command's own file to `sp_dot_base + pos`, with no call when `sp_dot_pos` is there already. Call `sp_dot_data_open` first. See `sp_nex_data_seek`.

**Arguments**
- `pos`: bytes after the start of the appended data. Not checked against the data size.

**Returns** 0, or the esxDOS error code.

**Changes** The file position and `sp_dot_pos`. No MMU slot.

**Calls** `sp_dot_data_state`.

**Since** `0.2.0`

## sp_dot_data_seek_fwd

```c
uint8_t sp_dot_data_seek_fwd(uint32_t n);
```

Moves the file position of the dot command's own file `n` bytes forward from where it is. Call `sp_dot_data_open` first.

**Arguments**
- `n`: bytes to move. Not checked against the data size.

**Returns** 0, or the esxDOS error code.

**Changes** The file position. No MMU slot.

**Calls** none.

**Since** `0.2.0`

## sp_dot_data_seek_bwd

```c
uint8_t sp_dot_data_seek_bwd(uint32_t n);
```

Moves the file position of the dot command's own file `n` bytes back from where it is. Call `sp_dot_data_open` first.

**Arguments**
- `n`: bytes to move. Not checked against the start of the appended data: a move to before `sp_dot_base` reaches the dot command itself.

**Returns** 0, or the esxDOS error code.

**Changes** The file position. No MMU slot.

**Calls** none.

**Since** `0.2.0`

## sp_dot_data_read

```c
uint16_t sp_dot_data_read(void *buf, uint16_t size);
```

Reads up to `size` bytes from the position of the dot command's own file into `buf`, and moves the position on. See `sp_nex_data_read`.

**Arguments**
- `buf`: room for `size` bytes. Keep it below 0xC000 where you can (see [Buffers at 0xC000-0xFFFF](#buffers-at-0xc000-0xffff)).
- `size`: bytes to read.

**Returns** the number of bytes read. It is less than `size` at the end of the file, and on an error (`errno` has the esxDOS code; 0 at the end of the file).

**Changes** The file position and `sp_dot_pos`. No MMU slot.

**Calls** `sp_dot_data_state`.

**Since** `0.2.0`

## sp_dot_map_state

```c
extern const uint8_t *sp_dot_map_pages;
extern uint16_t sp_dot_map_n;
extern uint8_t sp_dot_map_flags;
extern uint32_t sp_dot_map_size;
extern void (*sp_dot_map_progress)(uint32_t done, uint32_t total);
```

The state of the `sp_dot_map` functions, in `sp_dot_map_state.c`, set by `sp_dot_map_load`, as `sp_nex_map_state` is for the `sp_nex_map` functions. `sp_dot_map_size` is the size of the dot command's file in bytes. `sp_dot_map_progress` is 0 until the program sets it.

`sp_dot_map_state.c` lays the fields out in this order, with no padding, as the first fields of an `sp_file_map_t` ([The sp_file_map_t structure](#the-sp_file_map_t-structure)); the `sp_dot_map` functions pass that to the `sp_file_map` functions.

Link it in main memory. It holds no code.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.2.0`

## sp_dot_map_load

```c
uint8_t sp_dot_map_load(const uint8_t *pages, uint8_t n);
```

Reads the map of card addresses of the dot command's own file into the physical 8K pages `pages`, for `sp_dot_map_read` and `sp_dot_map_read_page`, with `sp_file_map_load` on the `sp_dot_map` state from entry 0. Call `sp_dot_data_open` first. Link in main memory. See `sp_nex_map_load`; progress works the same, through `sp_dot_map_progress` and `SP_DOT_MAP_STEP`.

**Arguments**
- `pages`: `n` physical 8K pages, for example from `sp_page_alloc`. Each holds `SP_DOT_MAP_PER_PAGE` (1024) entries. The array must stay in place and unchanged, in main memory, while the reads are used.
- `n`: 1 to 63. Not checked.

**Returns** 0 on success; `SP_DOT_NO_HANDLE` when `esx_m_gethandle` returns 0; `SP_DOT_MAP_FULL` when the file map has more entries than the pages hold; `SP_DOT_MAP_END` when the file map is shorter than the file; or the esxDOS error code of a call that failed. After an error no map is loaded, and the reads return `SP_DOT_MAP_END`.

**Links in** main memory.

**Changes** The file position, and the pages. MMU6 during the call, put back; the caller's MMU6 while `sp_dot_map_progress` runs.

**Calls** `sp_dot_map_state`, `sp_file_map_load`. It calls `sp_dot_map_progress` when it is set.

**Since** `0.2.0`

## sp_dot_map_read

```c
uint8_t sp_dot_map_read(uint32_t pos, void *buf, uint16_t size);
```

Reads `size` bytes from `pos` bytes after the start of the appended data into `buf`, streamed from the SD card: `sp_file_map_read` on the `sp_dot_map` state at `sp_dot_base + pos`. Call `sp_dot_map_load` first. Link below 0xE000, in main memory or in a CODE page. See `sp_nex_map_read`.

**Arguments**
- `pos`: bytes after the start of the appended data. A `pos` with `sp_dot_base + pos` a multiple of 512 is the fastest.
- `buf`: room for `size` bytes, at any mapped address.
- `size`: bytes to read. With 0, nothing is read.

**Returns** 0 on success; `SP_DOT_MAP_END` when the bytes go past the end of the file or no map is loaded, and then nothing is read; `SP_DOT_MAP_TOKEN` when the card sent a data token other than 0xFE; or the esxDOS error code of a stream start or end that failed. After `SP_DOT_MAP_TOKEN` or an esxDOS error, `buf` holds some of the bytes.

**Changes** `buf`. MMU7 during the call, put back. Not the file position.

**Calls** `sp_dot_data_state`, `sp_dot_map_state`, `sp_file_map_read`.

**Since** `0.2.0`

## sp_dot_map_read_page

```c
uint8_t sp_dot_map_read_page(uint32_t pos, uint8_t page, uint16_t off, uint16_t size);
```

Maps the physical 8K page `page` at 0xE000 (MMU7), reads `size` bytes from `pos` into it at offset `off`, and puts the old MMU7 back: `sp_file_map_read_page` on the `sp_dot_map` state at `sp_dot_base + pos`. Link below 0xE000, in main memory or in a CODE page.

**Arguments**
- `pos`: as for `sp_dot_map_read`.
- `page`: a physical 8K page, for example from `sp_page_alloc`. Not translated through `_z_page_table`.
- `off`, `size`: `off` + `size` must be 8192 or less. Not checked.

**Returns** what `sp_dot_map_read` returns.

**Changes** The page. MMU7 during the call, put back. Not the file position.

**Calls** `sp_dot_data_state`, `sp_dot_map_state`, `sp_file_map_read_page`.

**Since** `0.2.0`

## sp_drive_map

```c
uint16_t sp_drive_map(uint8_t drive, void *buf) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Finds what a drive letter is mapped to, with the NextZXOS call `IDE_DOS_MAPPING` ($00F7) through the `M_P3DOS` hook.

Rules for the caller:
- MMU2 must hold its default page (the lower half of RAM bank 5, with the system variables), and no 0xDFFD paging may be in force.
- NextZXOS pages RAM bank 7 in at 0xC000 for the call, so this code (`SECTION code_user`) must be linked below 0xC000.

**Arguments**
- `drive`: `'A'` to `'P'`, uppercase.
- `buf`: 18 bytes. On success it holds the drive's description, padded with spaces. `M_P3DOS` takes data only at 0x4000 to 0xBFE0, so `buf` must be in that range.

**Returns** the unit, 0 to 15 (4 is the RAMdisk), or 0x00FF for a disk image file; `SP_DRIVE_NOT_MAPPED` when no unit is mapped to the drive; or `SP_DRIVE_ERROR` + the NextZXOS error code.

**Changes** MMU6 and MMU7 hold RAM bank 7 during the call. The NextZXOS API lets any bank be at 0xC000 when the call is made.

**Keeps** IX and IY. A, BC, DE, HL, the flags and the alternate registers can change.

**Calls** none.

This is a NextZXOS call: the NextZXOS memory must be in place when it runs ([Memory that NextZXOS uses](mem.md#memory-that-nextzxos-uses)).

**Since** `0.1.0`
