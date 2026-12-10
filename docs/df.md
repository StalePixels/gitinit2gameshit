# df

A data file appended to the program's NEX or dot command: text tables read one record at a time, plain or packed, blobs read whole, and record tables of fixed-size records, read one record at a time or whole.

```c
#include "df/df.h"
```

Compile with `-I` set to this repo's `src/` folder.

`tools/sp_df.py` builds the data file and its C header from a data folder ([tools.md](tools.md)). `sp.py nex append` puts the data file on the end of a NEX ([tools.md](tools.md#sppy-nex-append), [file.md](file.md#data-appended-to-a-nex)), and `sp.py dotn append` on the end of a dot command ([tools.md](tools.md#sppy-dotn-append), [file.md](file.md#data-appended-to-a-dot-command)). A NEX reads it through the NEX file that `.nexload` leaves open, with the `sp_nex_data` functions. A dot command reads it through its own file, which NextZXOS leaves open while it runs, with the `sp_dot_data` functions. The reader picks them by the build: a dot command build is compiled with `-Ddotn`.

## How the reader works

The reader is `sp_df_dispatch`, in an 8K CODE page that the program chooses ([mem.md](mem.md), "CODE banks and CODE pages"). The other functions are small and run in main memory. Each one fills `sp_df_req` and calls the reader through `sp_df_call`.

The reader keeps what it reads often in 8K RAM pages of its own, so most calls read no file except the bytes asked for:

| Page | Holds |
|---|---|
| CODE | `sp_df_dispatch` and the `sp_nex_data_*` functions it calls (`sp_dot_data_*` in a dot command) |
| stage | the directory on its way to the DIR pages, a packed entry while it is unpacked, each piece of a raw entry on its way to a bank, and in its last 1K, a block on its way to the CACHE page |
| DIR | the directory, 8 bytes an entry, 1,024 entries a page |
| POOL | 4,096 words: the record offsets of the plain text tables read last, and the two lists of the packed text tables read last |
| CHUNK | two unpacked chunks of packed text tables, of up to 4,096 bytes each, at 0xE000 and 0xF000. Only a program whose data has a packed text table needs it. |
| CACHE | eight 1K blocks of the file, the ones read last. Optional. |

A DIR entry holds the kind in bits 0-1 and the flags in bits 2-4 of its first byte, the entry offset in 3 bytes, a 16-bit field (a text table's or a record table's record count, or a blob's unpacked size) and the stored size in 2 bytes.

A record of a raw record table is one seek and one read, or a copy from the CACHE page (below): the reader finds the record size as the stored size divided by the record count.

A text table's record offsets go in the POOL page the first time one of its records is read, so the next record of that table is one seek and one read, or a copy from the CACHE page. When a table does not fit in what is left of the page, or 64 tables are there, the pool starts again empty. A table with more than 4,095 records reads the two offsets of a record from the file each time.

A packed text table's two lists go in the POOL page the same way. To read a record, the reader finds its chunk by a binary search of the first-record list. When that chunk is not in the CHUNK page, the reader reads the packed chunk into the stage and unpacks it into the CHUNK page, in place of the chunk used less recently. Then it copies the record out. So a record from one of the last two chunks read costs no file read.

A split text table is several entries, one after the other. The reader takes the id of the first one and an index over the whole table. While the index is not below the record count of the entry and the entry has flag bit 1, it subtracts that count and moves to the next entry.

A NextZXOS seek costs more the further into the file it goes, and the data file is at the end of the program's file, after its code. So with a CACHE page, every read of up to 1,024 bytes goes through it: a record, a record's offsets, a small packed entry. The page holds eight blocks, each the 1K of the data file from an offset that is a multiple of 1,024. A read copies its bytes from the blocks. A block that is not there is read in place of the one used least recently: one seek and one read of 1K. Records read one after another from a few tables then cost no file call. Larger reads (the directory, the pool words of a large table, a packed chunk, a load into a bank) go to the file. `sp_nex_data_seek` and `sp_dot_data_seek` make no call when the file is already at the position asked for ([file.md](file.md#sp_nex_data_seek)).

z88dk's `dzx7_standard` unpacks the packed blobs, record tables and text table chunks. z88dk links it in main memory unless the program moves its library.

## MMU slots during a call

| Slot | During a call |
|---|---|
| MMU0, MMU1 | The ROM, for the NextZXOS file calls. `sp_df_call` reads what they hold first and puts it back after the call, so a program can call with other pages there. A load into a bank maps the bank there for each copy, and the ROM again before the next file call. |
| MMU2 | The stage page, at 0x4000 to 0x5FFF. The old page is back before the call returns. |
| MMU6 | The reader's CODE page, mapped by `sp_far8`. |
| MMU7 | A DIR page, the POOL page, the CHUNK page or the CACHE page, at 0xE000 to 0xFFFF. The old page is back before the call returns. |

## Rules for the caller

- Link `sp_df_req.c` and `sp_df_call.c` in main memory, with `sp_far8`. `sp_df_call` changes MMU6 itself, and the reader reads `sp_df_req` while MMU6 and MMU7 hold the reader's pages. The other functions (`sp_df_open.c`, `sp_df_open_at.c`, `sp_df_count.c`, `sp_df_text.c`, `sp_df_rec.c`, `sp_df_load.c`, `sp_df_load_far.c`, `sp_df_load_bank.c`, `sp_df_buf_bad.c`) may be in main memory or in a bank: `sp_far8` puts MMU6 back before it returns, and the reader puts MMU7 back, so a caller in a bank gets its own pages again.
- Link `sp_df_dispatch.c` in its own 8K CODE page, with `sp_nex_data_open.c`, `sp_nex_data_seek.c` and `sp_nex_data_read.c` in the same page or in main memory. Link `sp_nex_fd.asm` in main memory ([file.md](file.md#sp_nex_fd)). In a dot command, link `sp_dot_data_open.c`, `sp_dot_data_seek.c` and `sp_dot_data_read.c` in their place, and `sp_dot_data_state.c` in main memory ([file.md](file.md#sp_dot_data_state)).
- Give the reader its own stage, DIR and POOL pages, a CHUNK page when the data has a packed text table, and a CACHE page if you can spare one. Nothing else may use them while the program reads the data file, and nothing may write the CACHE page while the data file is open. With `chunk_page` 0, a read from a packed text table fails. With `cache_page` 0, every read goes to the file. In a NEX every RAM page that the NEX does not load is free for this.
- Every buffer passed to `sp_df_text`, `sp_df_rec` and `sp_df_load` must lie in 0x6000 to 0xBFFF. Below 0x4000 is the ROM during the call, 0x4000 to 0x5FFF is the stage, and 0xC000 up is the reader and its pages. Any other buffer gets `SP_DF_ERR`.
- The stack must be in main memory, below 0xC000.
- An interrupt handler that runs during a call must not read or write 0x0000 to 0x5FFF or 0xE000 to 0xFFFF: those slots hold the ROM, a target bank, the stage or a reader page. The ROM's IM1 handler breaks this rule, so with it, interrupts must be off during a call.
- Call `sp_df_open` or `sp_df_open_at` once, before any other function here. Until one of them succeeds, every other call fails. The library shows no error screen; the program does.

Macros and types:

```c
typedef struct {
    uint8_t code_page;   /* CODE page with sp_df_dispatch */
    uint8_t stage_page;  /* 8K page put in MMU2 during a call */
    uint8_t dir_page;    /* the first DIR page */
    uint8_t dir_pages;   /* entries / 1024, rounded up (DF_DIR_PAGES) */
    uint8_t pool_page;   /* the record offsets of the text tables read last */
    uint8_t chunk_page;  /* two unpacked chunks; 0 when the data has no packed text table */
    uint8_t cache_page;  /* the 1K blocks of the file read last; 0 for no cache */
} sp_df_cfg_t;
```

Every page is an 8K page number as the MMU takes it. In a NEX a bank page is the physical page, so the first half of 16K bank n is page `2n`.

- `SP_DF_ERR` (0xFFFF): the failure value of `sp_df_text`, `sp_df_rec` and `sp_df_load`.
- `SP_DF_E_BAD` (0xF2): `sp_df_open` or `sp_df_open_at` found no SPDF version 1 header, or more entries than the DIR pages hold.
- `SP_DF_KIND_TEXT` (1), `SP_DF_KIND_BLOB` (2), `SP_DF_KIND_REC` (3): entry kinds.
- `SP_DF_FLAG_ZX7` (0x01), `SP_DF_FLAG_MORE` (0x02), `SP_DF_FLAG_CP437` (0x04): directory flags.
- `SP_DF_SLOT` (0x01), `SP_DF_SLOT_BASE` (0x20), `SP_DF_NEWLINE` (0x0A): bytes of a cp437 text record.
- `SP_DF_OP_OPEN` (0), `SP_DF_OP_COUNT` (1), `SP_DF_OP_TEXT` (2), `SP_DF_OP_LOAD` (3), `SP_DF_OP_FAR` (4), `SP_DF_OP_REC` (5), `SP_DF_OP_OPEN_AT` (6): the operations that `sp_df_call` passes to the reader.

## The file format

All numbers are little-endian. Offsets are from the first byte of the data file, which `sp_nex_data_seek` and `sp_dot_data_seek` take as position 0.

### Header

16 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `SPDF` |
| 4 | 1 | version, 1 |
| 5 | 1 | 0 |
| 6 | 2 | entry count |
| 8 | 4 | directory offset, 16 |
| 12 | 4 | total size of the data file |

### Directory

Entry `n` is 16 bytes at `16 + 16 * n`. The entry number is the id that the functions take; the C header names each one.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | kind: 1 text table, 2 blob, 3 record table |
| 1 | 1 | flags: bit 0, packed with zx7; bit 1, the text table goes on in the next entry; bit 2, CP437 text with positional slots (clear: 7-bit text, charset `ascii7`) |
| 2 | 2 | text table: records in this entry. Blob: type code. Record table: records. |
| 4 | 4 | offset of the entry data |
| 8 | 4 | stored size |
| 12 | 4 | unpacked size; the stored size when the entry is not packed. A record table: record count times record size. A packed text table: its head, its two lists and its unpacked chunks. |

An entry is at most 65,535 bytes, stored and unpacked. A packed blob or record table, and a packed chunk of a text table, is at most 8,192 bytes stored, the size of the stage page. Entry offsets are below 2^24. `sp_df_open` refuses a directory that breaks one of these.

Blob type codes: 0 other, 1 layer2, 2 tilemap, 3 tiles, 4 palette, 5 sprites. The reader does not use them.

### Text table

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | `numbytes`: the size of the numbers at the start of each record, 0 for a plain table |
| 1 | 1 | `strs`: strings in each record, 1 for a plain table |
| 2 | 2 | `maxlen`: the length of the longest record |
| 4 | 2 × (count + 1) | record offsets from the start of the table; the last one is the end of the table |
| | | the records |

Record `i` is the bytes from offset `i` to offset `i + 1`, with no end byte. A fielded record is `numbytes` bytes of numbers, then `strs` strings with one 0 byte between each two.

### Packed text table

Flag bit 0 set. The records are in chunks: runs of whole records, each packed with zx7 on its own. An unpacked chunk is at most 4,096 bytes. It is a plain table block without its 4-byte head: `k + 1` record offsets from the start of the chunk, then its `k` records.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | `numbytes`, as in a plain table |
| 1 | 1 | `strs` |
| 2 | 2 | `maxlen` |
| 4 | 2 | chunk count `C` |
| 6 | 2 × (C + 1) | the first record of each chunk; the last value is the record count |
| | 2 × (C + 1) | the offset of each packed chunk from the start of the table; the last value is the end of the table |
| | | the packed chunks |

The two lists together are at most 4,096 words, the size of the POOL page.

### Split text table

A table block is at most 65,535 bytes, because its offsets are 16-bit. A larger table is split into parts: entries one after the other, each a complete block, plain or packed, that holds a run of the records. Every part but the last has flag bit 1. A part's own record count is in its directory entry. A packed table is split so that each part is at most 65,535 bytes both unpacked and packed.

### Record table

A record table holds records of one fixed size, one after the other. The builder's C header gives the record size as `DF_SIZE_<TABLE>`, each field's byte offset as `DF_F_<TABLE>_<FIELD>`, and a `typedef struct` with the fields in order ([tools.md](tools.md#record-tables)). The directory entry's 16-bit field is the record count, never 0, and the record size is the unpacked size divided by the count.

- Raw (flag bit 0 clear): the data is the records. The stored size is the unpacked size. Record `i` is at `i` times the record size.
- Packed (flag bit 0 set): the data is the unpacked size in 2 bytes, then the zx7 stream of the records. The stored size counts both and is at most 8,192 bytes.

A record table can have a companion text table, a fielded text table with `numbytes` 0 and one record for each record of the table, which holds its strings.

### Text bytes

With flag bit 2 set (charset `cp437`):

| Byte | Meaning |
|---|---|
| 0x20 to 0xFF | a character, the CP437 code or a font code from the builder's `charmap.txt` |
| 0x0A | new line |
| 0x01, then 0x20 + n | slot n, 0 to 7 |
| 0x00 | separates the strings of a fielded record |

With flag bit 2 clear (charset `ascii7`): 0x20 to 0x7E are ASCII except 0x60, the pound sign; 0x0A is a new line; 0x80 + n is named slot n: the name at position n, from 0, in the builder's `text/slots.txt`.

## sp_df_open

```c
uint8_t sp_df_open(const sp_df_cfg_t *cfg);
```

Copies `cfg`, finds the data at the end of the program's file, checks its header, and reads the directory into the DIR pages. It empties the pool. Call it once at start.

**Arguments**
- `cfg`: the pages of the reader. Copied; it can be on the stack.

**Returns** 0; `SP_NEX_NO_HANDLE` or `SP_NEX_NO_DATA` in a NEX, `SP_DOT_NO_HANDLE` or `SP_DOT_NO_DATA` in a dot command ([file.md](file.md)); an esxDOS error code; or `SP_DF_E_BAD` for a wrong magic or version, more entries than `dir_pages` DIR pages hold, or an entry larger than the reader takes.

**Changes** The file position, the DIR pages and the stage page. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`.

**Since** `0.1.0`

## sp_df_open_at

```c
uint8_t sp_df_open_at(const sp_df_cfg_t *cfg, uint32_t base);
```

`sp_df_open` for a program that already knows where the data file starts in its file. It sets `sp_nex_base` (in a dot command, `sp_dot_base`) to `base` and does not call `sp_nex_data_open` (`sp_dot_data_open`), which reads the file size and seeks to the trailer at the end of the file. That seek is one NextZXOS call, but it takes longer the further into the file it goes: seconds in a NEX with hundreds of megabytes appended. The rest is as `sp_df_open`: it copies `cfg`, checks the header, reads the directory into the DIR pages and empties the pool.

A program learns `base` without a seek from the size of what it appends (the data file starts that many bytes before the end of the file, and `sp_nex_map_size` gives the file size), or from the trailer, read with `sp_nex_map_read` ([file.md](file.md#fast-reads-of-the-appended-data)). A dot command uses `sp_dot_map_size` and `sp_dot_map_read` ([file.md](file.md#data-appended-to-a-dot-command)).

**Arguments**
- `cfg`: the pages of the reader. Copied; it can be on the stack.
- `base`: the file offset of the data file's first byte. Not checked: a wrong one gives `SP_DF_E_BAD`, or an esxDOS error code.

**Returns** 0; `SP_NEX_NO_HANDLE` in a NEX ([file.md](file.md)); an esxDOS error code; or `SP_DF_E_BAD` for a wrong magic or version, more entries than `dir_pages` DIR pages hold, or an entry larger than the reader takes.

**Changes** `sp_nex_base` (in a dot command, `sp_dot_base`), the file position, the DIR pages and the stage page. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`, `sp_nex_fd`.

**Calls in a dot command** `sp_df_req`, `sp_df_call`, `sp_dot_data_state`.

**Since** `0.1.0`

## sp_df_count

```c
uint16_t sp_df_count(uint16_t id);
```

The number of records of a text table or a record table. It reads the DIR page, not the file.

**Arguments**
- `id`: an entry id.

**Returns** the record count when `id` is a text table or a record table, over all the parts of a split table; 0 for any other id, and before `sp_df_open` or `sp_df_open_at` has succeeded.

**Changes** The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`.

**Since** `0.1.0`

## sp_df_text

```c
uint16_t sp_df_text(uint16_t id, uint16_t index, char *buf, uint16_t size);
```

Reads record `index` of text table `id` into `buf` and puts a 0 byte after it. The table may be plain or packed, and split. The record is as stored: slot bytes are not expanded. The first record read from a table also reads its record offsets, or its two lists, into the POOL page. A record of a packed table not in the CHUNK page unpacks its chunk there.

**Arguments**
- `id`: a text table's entry id; for a split table, the first part's.
- `index`: 0 to the record count - 1, over all the parts.
- `buf`: room for `size` bytes, in 0x6000 to 0xBFFF.
- `size`: room in `buf`, the 0 byte included.

**Returns** the record length without the 0 byte, or `SP_DF_ERR` when `id` is not a text table, `index` is past its end, `buf` is outside 0x6000 to 0xBFFF, the record and its 0 byte do not fit, the table is packed and `chunk_page` is 0, or a read fails.

**Changes** The file position, the POOL page, the CHUNK page and the stage page. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`, `sp_df_buf_bad`.

**Since** `0.1.0`

## sp_df_rec

```c
uint16_t sp_df_rec(uint16_t id, uint16_t index, void *buf);
```

Reads record `index` of raw record table `id` into `buf`: one seek and one read, or a copy from the CACHE page. A packed record table is read whole, with `sp_df_load`.

**Arguments**
- `id`: a raw record table's entry id.
- `index`: 0 to the record count - 1.
- `buf`: room for one record, `DF_SIZE_<TABLE>` bytes, in 0x6000 to 0xBFFF.

**Returns** the record size, or `SP_DF_ERR` when `id` is not a raw record table, `index` is past its end, the record does not lie in 0x6000 to 0xBFFF, or a read fails.

**Changes** The file position. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`, `sp_df_buf_bad`.

**Since** `0.1.0`

## sp_df_load

```c
uint16_t sp_df_load(uint16_t id, void *buf, uint16_t size);
```

Reads blob or record table `id` into `buf`, unpacked when it is packed.

**Arguments**
- `id`: a blob's or a record table's entry id.
- `buf`: room for `size` bytes, in 0x6000 to 0xBFFF.
- `size`: room in `buf`.

**Returns** the unpacked size, or `SP_DF_ERR` when `id` is not a blob or a record table, `buf` is outside 0x6000 to 0xBFFF, the entry is larger than `size`, or a read fails.

**Changes** The file position and the stage page. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`, `sp_df_buf_bad`.

**Since** `0.1.0`

## sp_df_load_far

```c
uint8_t sp_df_load_far(uint16_t id, uint8_t page, void *addr, uint16_t size);
```

Reads blob or record table `id`, unpacked, into a 16K bank. Code in a bank calls it with its own page and one of its own variables, to fill that variable. The bank is written through MMU0 and MMU1.

**Arguments**
- `id`: a blob's or a record table's entry id.
- `page`: the first 8K page of the bank, `SP_BANK16(n)` for bank n.
- `addr`: where the entry goes, as the address it has when the bank is at 0xC000 to 0xFFFF.
- `size`: room at `addr`.

**Returns** 0, or 1 when `id` is not a blob or a record table, `addr` is below 0xC000, the entry is larger than `size`, `size` passes 0xFFFF, or a read fails.

**Changes** The file position, the stage page and the bank. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`.

**Since** `0.1.0`

## sp_df_load_bank

```c
uint8_t sp_df_load_bank(uint16_t id, uint8_t bank);
```

Reads blob or record table `id`, unpacked, into the start of 16K bank `bank`. The bank is written through MMU0 and MMU1.

**Arguments**
- `id`: a blob's or a record table's entry id.
- `bank`: a 16K bank number.

**Returns** 0, or 1 when `id` is not a blob or a record table, it is larger than 16K, or a read fails.

**Changes** The file position, the stage page and the bank. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_df_call`.

**Since** `0.1.0`

## sp_df_req

```c
extern sp_df_req_t sp_df_req;
```

The request that the main memory functions pass to the reader, with a copy of the configuration and the flag that `sp_df_open` and `sp_df_open_at` set. It is in `sp_df_req.c`. Link it in main memory. Programs do not read or write it.

**Links in** main memory.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_df_call

```c
uint16_t sp_df_call(uint8_t op);
```

Puts the ROM in MMU0 and MMU1, runs operation `op` in the reader with `sp_far8`, puts the old MMU0 and MMU1 back, and returns the reader's result. Only the functions of this folder call it.

**Arguments**
- `op`: one of `SP_DF_OP_OPEN`, `SP_DF_OP_COUNT`, `SP_DF_OP_TEXT`, `SP_DF_OP_LOAD`, `SP_DF_OP_FAR`, `SP_DF_OP_REC`, `SP_DF_OP_OPEN_AT`.

**Returns** the reader's result, from `sp_df_req.result`.

**Links in** main memory.

**Changes** The NextReg selected at port 0x243B. MMU0, MMU1, MMU2, MMU6 and MMU7 are put back.

**Calls** `sp_far8`, `sp_df_req`. It runs `sp_df_dispatch` through `sp_far8`, in the CODE page.

**Since** `0.1.0`

## sp_df_buf_bad

```c
uint8_t sp_df_buf_bad(const void *buf, uint16_t size);
```

Tells whether `size` bytes at `buf` lie outside 0x6000 to 0xBFFF.

**Arguments**
- `buf`: the first byte.
- `size`: the number of bytes.

**Returns** 1 when they do not all lie in 0x6000 to 0xBFFF, else 0.

**Changes** nothing.

**Calls** none.

**Since** `0.1.0`

## sp_df_dispatch

```c
void *sp_df_dispatch(void);
```

The reader. `sp_df_call` runs it through `sp_far8`. It reads the request in `sp_df_req`, maps the stage page in MMU2 and its own pages in MMU7, does the work, puts MMU2 and MMU7 back and stores the result in `sp_df_req.result`.

Link it in an 8K CODE page of its own (`sp.py bank add NAME PAGE --page`, then `sp.py lib add sp_df_dispatch NAME`). `sp.py lib add` puts `sp_df_req` and `sp_nex_fd` in main memory: the doc of `sp_df_req` says it links there, and `sp_nex_fd.asm` is in `SECTION data_user`. In a dot command it adds the `sp_dot_data` functions in place of the `sp_nex_data` ones, and puts `sp_df_req` and `sp_dot_data_state` in main memory.

The link prints `integer range` warnings for `sp_df_dispatch.c`, one for each place where zsdcc takes the high byte of the address of one of the reader's arrays as `address / 256`. z88dk links a CODE page's sections at an address above 0xFFFF that carries the bank number, so the quotient does not fit a byte. The linker keeps its low 8 bits, which are the high byte of the address at 0xC000 to 0xDFFF, so the code is right.

**Returns** 0.

**Changes** The file position, the stage, DIR, POOL and CHUNK pages. The NextReg selected at port 0x243B. MMU slots as in "MMU slots during a call".

**Calls** `sp_df_req`, `sp_nex_data_open`, `sp_nex_data_seek`, `sp_nex_data_read`.

**Calls in a dot command** `sp_df_req`, `sp_dot_data_open`, `sp_dot_data_seek`, `sp_dot_data_read`.

**Since** `0.1.0`
