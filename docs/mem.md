# mem

Memory paging. These functions call code in a CODE bank or a CODE page mapped at 0xC000, open a data bank or a data page for a function in main memory, read and write single bytes and words in a bank, map 8K pages into the MMU slots, read back what a slot holds, ask NextZXOS how many 8K RAM pages the Next has, and, in a dot command, allocate 8K RAM pages from NextZXOS.

```c
#include "mem/mem.h"
```

Compile with `-I` pointing at this repo's `src/` folder.

Hardware: the MMU registers, NextReg 0x50 to 0x57. Page 255 in MMU0 or MMU1 shows the ROM. Allocation, in a dot command only, goes through NextZXOS (IDE_BANK) with z88dk's `esx_ide_bank_*` calls. `sp_page_total` makes the IDE_BANK call itself, through the esxDOS hook M_P3DOS.

## When in doubt, bank it up

Main memory is the smallest memory of the machine, and the first to run out. If you are not sure where something goes, put it in a bank or a page of its own. A program that is short of main memory must move code later, when it is harder. A program with too many banks has lost nothing: a 2 MB Next has 224 pages of 8K, and mapping one takes one NextReg write.

Keep in main memory what the interrupt handler uses, what code in many banks reads, and the helpers that change banks. Everything else can be banked: code that runs now and then, tables, letters, pictures, maps, sounds and the state of the game.

## RAM in a NEX

A NEX owns all the RAM. It does not get memory from NextZXOS: it plans its own pages. Its code and data are in the 16K banks that the NEX loads: main memory (banks 5, 2 and 0) and the bank of every CODE bank, CODE page and data bank in its `banks.mk`. Every other page of the RAM fitted is the program's to use as it likes, and the program keeps those uses out of its own banks. Some of it holds NextZXOS data, which a NextZXOS call needs ([Memory that NextZXOS uses](#memory-that-nextzxos-uses)). `sp_page_alloc`, `sp_page_free` and `sp_page_run_reserve` are for dot commands only: in a NEX build they stop the build with `#error`.

The NEX header has a RAM required field that tells the loader how much RAM the NEX needs:

- 0 means 768K. The NEX can use 16K banks 0 to 47 (8K pages 0 to 95).
- 1 means 1792K, a 2 MB Next. The NEX can use 16K banks 0 to 111 (8K pages 0 to 223).

z88dk's `appmake` sets the field to 1 when the NEX holds any 16K bank of 48 or higher. A NEX that keeps its code and data in banks below 48 but uses higher pages for its own data needs the field set by hand. Add `--nex-2mb` to the `-Cz"..."` string on the link line of the `Makefile` (see [sp.py new](tools.md#sppy-new)):

```make
-Cz"--clean --fullsize --main-fence 0xC000 --nex-2mb"
```

## Memory that NextZXOS uses

A dot command is a guest. NextZXOS runs it, and it exits back to NextZXOS, so it puts back everything that it changes. A NEX takes over the machine, and in almost every case it never exits back to NextZXOS. It owns all the RAM, the tilemap memory, the Layer 2 banks and the rest of the hardware.

NextZXOS keeps its own data in memory. The NextZXOS documents, in `docs/nextzxos/` of the NextZXOS distribution, give this memory:

- `NextZXOS_and_esxDOS_APIs.pdf`, IDE_BANK: NextZXOS and NextBASIC reserve the first 18 8K pages of RAM for their own use, pages 0 to 17 (16K banks 0 to 8). They also reserve the first 6 8K pages of DivMMC memory.
- `NextBASIC_New_Commands_and_Features.pdf`, "Sprite engine data": 16K bank 8 holds NextZXOS system data.
- `NextZXOS_and_esxDOS_APIs.pdf`, IDE_SNAPLOAD: 16K bank 7 holds +3DOS data.
- `NextZXOS_and_esxDOS_APIs.pdf`, M_P3DOS: page 10, the lower half of 16K bank 5, holds the system variables. It must be in MMU2 for the call.
- `NextZXOS_and_esxDOS_APIs.pdf`, IDE_BANK: the Layer 2 banks of NextZXOS are 16K banks 9, 10 and 11 (pages 18 to 23) by default. The NextBASIC command `LAYER BANK` can move them, and NextReg 0x12 and 0x13 give the current ones.
- `NextZXOS_and_esxDOS_APIs.pdf`, IDE_BANK: BASIC programs, drivers and programs that stay in memory can reserve pages before the NEX starts. IDE_BANK gives out the highest free page first. The documents give no fixed numbers for these pages.

This memory matters to NextZXOS calls: the +3DOS and IDE calls, which a program makes through the esxDOS hook M_P3DOS. In the framework, `sp_page_total` and `sp_drive_map` make such calls. The esxDOS calls for files and streams are a separate API. For them, `NextZXOS_and_esxDOS_APIs.pdf` ("The esxDOS-compatible API") asks only for the 48K BASIC ROM at the bottom of memory, and names no RAM of NextZXOS.

A NextZXOS call needs this memory to hold the NextZXOS data at the moment of the call. A NEX that makes NextZXOS calls, itself or through a framework function, does one of two things:

- It leaves that memory alone.
- It uses that memory, for example for the tilemap in bank 7 or for Layer 2 in banks 8 and 9. It copies the NextZXOS data somewhere else first, and copies it back before each NextZXOS call.

The second way does not work for data that the NEX file loads. The loader writes it over the NextZXOS data before the program starts, so the program has no chance to copy the NextZXOS data first. A NEX that makes NextZXOS calls does not load its CODE banks, CODE pages or data banks over this memory. For example, `sp_page_total` returns 0 when the NEX loads its own banks over 16K banks 8 to 11.

## CODE banks and CODE pages

Code outside main memory runs at 0xC000, in one of two sizes:

- **CODE bank.** A 16K RAM bank, mapped at 0xC000 to 0xFFFF (MMU6 and MMU7) for the call. `sp_far16`, `sp_far16_ptr` and `sp_far16_u8` call it. Its code and data can use the whole 16K.
- **CODE page.** One 8K page, mapped at 0xC000 to 0xDFFF (MMU6) for the call. `sp_far8` and `sp_far8_ptr` call it. MMU7 (0xE000 to 0xFFFF) is left as it is, so the called code can map a data page there with `sp_data8` or `sp_mmu_slot_map` and work through it. Its code and data must fit in 8K.

Each 8K half of a 16K bank can be a CODE page of its own, so one 16K bank holds two CODE pages, both linked to run at 0xC000. A 16K bank is either one CODE bank or up to two CODE pages, never both. `sp.py bank add NAME PAGE --page` makes a CODE page; [tools.md](tools.md) shows how it is compiled and linked, and the link stops with an error when a page holds more than 8K.

## Data banks and data pages

A data bank or data page holds data only, such as tiles, maps, fonts or a tune, which the program reads and writes in place. `sp.py asset add` puts a data file in one, linked at 0xC000 ([tools.md](tools.md)). Main memory code reaches the data in three ways:

- `sp_data16`, `sp_data16_ptr` and `sp_data16_u8` map a 16K data bank at 0xC000 to 0xFFFF (MMU6 and MMU7), call a function in main memory, and put the old MMU6 and MMU7 back. During the call, data linked at 0xC000 to 0xFFFF in the bank is at its own address, so the function uses the asset names as they are. A function that draws a whole screen from tiles in one bank maps the bank once for the screen, not once for each tile.
- `sp_data8` and `sp_data8_ptr` map one 8K data page at 0xE000 to 0xFFFF (MMU7), call a function, and put the old MMU7 back. MMU6 is not touched, so code in a CODE page that `sp_far8` called can use them too, with the function in that CODE page. During the call, data linked at address `p` of the page is at `SP_DATA8_PTR(p)`.
- `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` read or write one byte or one 16-bit word at an offset from the start of a bank page. Each maps the byte's page in MMU7 for the one access and puts the old MMU7 back. `SP_DATA_OFS(p)` is the offset of data linked at address `p`.

They are the data forms of `sp_far16` and `sp_far8`: the same arguments in the same order, the same bank page numbers, translated under `dotn` in the same way, and the slots put back after the call.

Where each one can be linked and called:

- `sp_data16`, `sp_data16_ptr` and `sp_data16_u8` are linked in main memory, and `fn` is in main memory. The call can come from main memory, from a CODE bank or page, or from an `fn` of another data function: the slots are put back before the return.
- `sp_data8` and `sp_data8_ptr` are linked below 0xE000: in main memory, or in a CODE page. `fn` is in main memory or in the CODE page at 0xC000 to 0xDFFF. A call from a CODE bank unmaps the second half of that bank for the call.
- `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` are linked below 0xE000: in main memory, or in a CODE page. Linked in main memory, they can be called from anywhere, including a CODE bank and an `fn` of a data function.

Interrupts and NextZXOS calls:

- None of these functions disables interrupts. Each reads the slots it changes and writes the same values back, so an interrupt handler can call them while main code is inside another data function or its `fn`. The handler's window is closed again before main code goes on. The handler must keep the NextReg selection at port 0x243B, as `sp_irq_isr` does, because these functions select the MMU registers there.
- While a window is open, the stack must be outside it: below 0xC000 for `sp_data16`, `sp_data16_ptr` and `sp_data16_u8`, below 0xE000 for `sp_data8` and `sp_data8_ptr`. Main memory code has its stack below 0xC000 (`zpragma.inc`). `sp_peek` and `sp_poke` use no stack while their page is mapped, so the stack can be anywhere.
- An interrupt handler runs on the stack of the code it interrupted. During a NextZXOS file call that can be a NextZXOS stack at 0x2000 to 0x3FFF. It is outside MMU6 and MMU7, so in a NEX an interrupt handler can use these functions while main code is in a file call. A window in MMU0 or MMU1 is not outside it: a handler that maps MMU1 during such a call puts its own stack in the window.
- In a dot command, NextZXOS calls replace the memory at 0x2000 to 0x3FFF for part of the call. `_z_page_table` is there, with the rest of the dotn startup code. These functions read `_z_page_table`, so an interrupt handler in a dot command must not call them while main code is in a NextZXOS call.

## Banks 5 and 7: block RAM over SRAM

8K pages 10 and 11 (16K bank 5) and page 14 (the first half of bank 7) are in the FPGA's block RAM. The SRAM at the same addresses is a second, separate memory under it. Page 15, the second half of bank 7, is SRAM only.

| Access | Pages 10, 11, 14 |
|---|---|
| CPU, through the MMU | block RAM |
| zxnDMA with Z80 addresses (port 0x6B) | block RAM |
| zxnDDMA with physical addresses (mode flag bit 0) | SRAM |
| ULA display, tilemap | block RAM |
| Layer 2 display (NextReg 0x12 = 5 or 7) | SRAM |

A write changes only the memory that its path reaches. So when Layer 2 is in bank 5 or 7, a CPU write does not show on the screen; a physical zxnDDMA write does. The physical zxnDDMA and the Layer 2 display reach the 24K of SRAM under pages 10, 11 and 14.

## Page numbers and `dotn`

Every page number here is an 8K page number, of one of two kinds:

- **Bank page.** The program's own numbering: the 16K bank number shifted left by one (`SP_BANK16(n)`), the same number the program's Makefile and `--codesegBANK_NN` use. Page `p` is the first 8K half of the bank and `p + 1` the second. A CODE page is named by its own bank page: `SP_BANK16(n)` for the first half of bank n, `SP_BANK16(n) + 1` for the second.
- **Physical page.** The hardware page, as the MMU registers take it and as NextZXOS allocation returns it. It is never translated.

How a bank page becomes a physical page depends on how the program is built:

- **NEX** (no `dotn` define): a bank page is the physical page. The functions map it as it is.
- **Dot command** (`-subtype=dotn`, built with `-Ddotn` passed to zcc): NextZXOS gives the program whatever physical pages are free, so the bank pages are not the physical ones. The dotn startup code fills `_z_page_table[]`. `sp_far16`, `sp_far16_ptr` and `sp_far16_u8` map `_z_page_table[p]` and `_z_page_table[p + 1]`; `sp_far8` and `sp_far8_ptr` map `_z_page_table[p]` only. With `dotn` defined, `mem.h` declares `extern unsigned char _z_page_table[];`.

How the dotn build fills `_z_page_table[]`, and what it means for a bank of less than 8K:

- When the dot command is linked, every entry is first set to its own index, so bank page `p` maps to physical page `p`.
- Only an 8K page that holds some of the program's code or data is put in the dot command file. At start, the startup code allocates a free physical page from NextZXOS for each such page, loads it, and writes that page's number into `_z_page_table[]`.
- An 8K page that holds nothing is neither allocated nor loaded, and its entry keeps its own index. So when a bank's code and data fit in its first 8K, only bank page `p` is allocated and loaded, and `_z_page_table[p + 1]` is `p + 1`: a physical page that the program does not own. It can be free, used by NextZXOS or another program, or, above the RAM fitted, not exist.
- `sp_far16`, `sp_far16_ptr` and `sp_far16_u8` still map `_z_page_table[p + 1]` into MMU7 (0xE000 to 0xFFFF) for the call, and put the old MMU7 back after it. Mapping the page changes nothing in it. The called code reads or writes 0xE000 to 0xFFFF only through its own pointers, and none of the bank's code or data is there, so the call is safe while the code does not use 0xE000 to 0xFFFF. A write there in this case changes a page that belongs to something else.
- When the bank grows past 8K, its second page holds program data, so it is allocated and loaded, and its entry is the allocated page.
- `sp_far8` and `sp_far8_ptr` map only the one page they are given, so a CODE page never puts a page that the program does not own into MMU7. Each CODE page holds code, so each is allocated and loaded, and NextZXOS can give the two halves of one bank pages that are not next to each other.
- `sp_data16`, `sp_data16_ptr` and `sp_data16_u8` map `_z_page_table[p]` and `_z_page_table[p + 1]`, as `sp_far16` does, so for a data bank of 8K or less they map a page that the program does not own into MMU7 for the call. `fn` must not write 0xE000 to 0xFFFF then. `sp_data8` and `sp_data8_ptr` map `_z_page_table[p]` only.
- `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` add `offset / 8192` to the bank page first, then map `_z_page_table[p + offset / 8192]`. An offset past the data that the program put in the bank reaches a page that it does not own.

The library must be compiled with the same `dotn` setting as the program.

Only `sp_far16`, `sp_far16_ptr`, `sp_far16_u8`, `sp_far8`, `sp_far8_ptr`, the `sp_data` functions, `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` take bank pages. `sp_mmu_pair_map`, `sp_mmu_slot_map`, `sp_mmu_slot_get` and the page allocation functions work with physical pages.

Reading a NextReg through port 0x243B selects it, and so does writing one through the port, as `sp_mmu_pair_map` and `sp_mmu_slot_map` do. A function that does either changes the selection. Code that selects a register and then reads it in two steps must not be interrupted by such a call; `sp_irq_isr` saves and restores the selection for this reason.

MMU slots: `sp_far16`, `sp_far16_ptr` and `sp_far16_u8` change MMU6 and MMU7 for the length of the call and put them back. `sp_far8` and `sp_far8_ptr` change MMU6 for the length of the call and put it back; they do not touch MMU7. `sp_data16`, `sp_data16_ptr` and `sp_data16_u8` change MMU6 and MMU7 for the length of the call and put them back. `sp_data8`, `sp_data8_ptr`, `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` change MMU7 for the length of the call or the access and put it back; they do not touch MMU6. `sp_mmu_pair_map` changes the two slots it is given, and `sp_mmu_slot_map` the one slot it is given, and both leave them changed. `sp_page_total` changes MMU0, MMU1 (in a NEX), MMU2, MMU6 and MMU7 for the length of the call and puts them back. The page allocation functions change no slot.

Rules for the caller:

- Link `sp_far16.c`, `sp_far16_ptr.c`, `sp_far16_u8.c`, `sp_far8.c` and `sp_far8_ptr.c` in main memory, never in a bank or page at 0xC000. They replace whatever is at 0xC000, so a copy there would unmap itself.
- A function called with `sp_far16`, `sp_far16_ptr` or `sp_far16_u8` must not change MMU6 or MMU7 without putting them back. A function called with `sp_far8` or `sp_far8_ptr` must not change MMU6 without putting it back; it can change MMU7.
- Code in a CODE bank that maps MMU7 with `sp_mmu_slot_map` unmaps the second half of its own bank: until it puts MMU7 back, none of the bank's code or data at 0xE000 to 0xFFFF can be used. Put code that needs MMU7 as a data window in a CODE page.
- A dot command returns every page from `sp_page_alloc` or `sp_page_run_reserve` to NextZXOS before it exits.
- Link `sp_data16.c`, `sp_data16_ptr.c` and `sp_data16_u8.c` in main memory. Link `sp_data8.c`, `sp_data8_ptr.c`, `sp_peek.c` and `sp_poke.c` below 0xE000: in main memory, or in a CODE page.
- A function called with a data function must not change the slots that the data function maps without putting them back.
- Under zsdcc, a function pointer type written inside a cast is misread. Cast to `sp_far16_fn_t`, `sp_far16_ptr_fn_t`, `sp_far16_u8_fn_t`, `sp_far8_fn_t`, `sp_far8_ptr_fn_t`, `sp_data16_fn_t`, `sp_data16_ptr_fn_t`, `sp_data16_u8_fn_t`, `sp_data8_fn_t` or `sp_data8_ptr_fn_t` instead.

Code and data in a bank or page:

- A function called with `sp_far16` or `sp_far8` takes no argument. It shares state with main memory through globals in main memory, which it reads and writes as usual. To pass one pointer instead, use `sp_far16_ptr` or `sp_far8_ptr`; to pass one byte to code in a CODE bank, use `sp_far16_u8`.
- A bank can hold its own static and constant data: compile its files with `--datasegBANK_NN` and `--bsssegBANK_NN` as well as `--codesegBANK_NN`. The data lives in the bank's pages, so it keeps its values between calls; nothing changes the pages while they are not mapped. Main memory code can reach that data only while the bank is mapped, so pass it out through main memory globals or the return value.
- A CODE page holds its own data in the same way, in its own section: `BANK_NN_L` for the first half of bank NN, `BANK_NN_H` for the second. `sp.py` writes these flags.

Macros and types:

- `SP_BANK16(n)` is the bank page of 16K bank n, `((n) << 1)`: `sp_far16(fn, SP_BANK16(20))` maps bank pages 40 and 41.
- `SP_PTR(address)` is a `uint8_t *` to a CPU address that has no C name. See [Fixed addresses](#fixed-addresses).
- `SP_PAGE_NONE` (0xFF) is the failure value of `sp_page_run_reserve` and `sp_mmu_slot_get`. No RAM page has this number.
- `typedef void *(*sp_far16_fn_t)(void);`
- `typedef void *(*sp_far16_ptr_fn_t)(void *);`
- `typedef void *(*sp_far16_u8_fn_t)(uint8_t);`
- `typedef void *(*sp_far8_fn_t)(void);`
- `typedef void *(*sp_far8_ptr_fn_t)(void *);`
- `SP_DATA8_PTR(p)` is where data linked at address `p` (0xC000 to 0xFFFF) of a page is while `sp_data8` has the page at 0xE000 to 0xFFFF: `p | 0x2000`.
- `SP_DATA_OFS(p)` is the offset for `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` of data linked at address `p` (0xC000 to 0xFFFF) of a bank or page: `p & 0x3FFF`. With the bank page of the bank, or of the page, it reaches that data.
- `typedef void *(*sp_data16_fn_t)(void);`
- `typedef void *(*sp_data16_ptr_fn_t)(void *);`
- `typedef void *(*sp_data16_u8_fn_t)(uint8_t);`
- `typedef void *(*sp_data8_fn_t)(void);`
- `typedef void *(*sp_data8_ptr_fn_t)(void *);`

## Fixed addresses

```c
#define SP_PTR(address)     /* uint8_t * */
```

`SP_PTR` makes a pointer from a CPU address, for memory that has no C name: an MMU window, the ULA screen, a tilemap, or data at the start of a bank.

```c
sp_tmap_setup(SP_PTR(0x6000), 0x20, 0x34, 0, control);
SP_PTR(0x4000)[offset] = 0xFF;
```

On a Next it is the cast `(uint8_t *)(address)` and gives the same code. In a desktop build ([desktop.md](desktop.md)) a cast from a number points nowhere, and `SP_PTR` finds the byte in the page that the address's MMU slot has at that moment. So a program that is also built for the desktop keeps to these rules:

- Use `SP_PTR` again after the slot changes. A pointer from before the change still points into the old page.
- Stay inside the 8K slot of the address, or use slots with consecutive pages. The next slot's memory follows only when its page is the next page.
- Do not use it where C needs a constant, for example to give a global its value.

**Since** 0.3.0.

## Checks and the caller

The MMU functions check the slot number. `sp_mmu_pair_map` and `sp_mmu_slot_map` return -1 and change nothing for a slot they do not allow, and `sp_mmu_slot_get` returns `SP_PAGE_NONE` for a slot above 7. They do not check the page number: any value goes to the MMU register as it is.

`sp_far16`, `sp_far16_ptr`, `sp_far16_u8`, `sp_far8` and `sp_far8_ptr` check nothing. They map the page they are given, and under `dotn` they read `_z_page_table[page]` (and `page + 1`) without a bound check, then call `fn`. The caller gives a page that holds the code `fn` points to.

The `sp_data` functions, `sp_peek`, `sp_poke`, `sp_peekw` and `sp_pokew` check nothing either. Under `dotn` they read `_z_page_table` without a bound check.

The page allocation functions check only `n`. `sp_page_run_reserve` returns `SP_PAGE_NONE` for an `n` of 0. `sp_page_alloc` and `sp_page_free` with an `n` of 0 do nothing and return 0. The caller gives an `out` or `pages` array of `n` bytes; it is not checked.

## File lists

`sp_page_total` has a list of its own beside its source, `src/mem/sp_page_total.lst` ([tools.md](tools.md#file-lists)). Its `@` line brings `sp_irq_save` and `sp_irq_restore` and puts them in main memory with it. `sp.py lib add` writes that line.

## sp_far16

```c
void *sp_far16(sp_far16_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Reads MMU6 and MMU7, maps the 16K bank at bank page `page` into 0xC000 to 0xFFFF, calls `fn`, and puts the old MMU6 and MMU7 back. Under `dotn` the bank page is translated through `_z_page_table`; for a NEX it is mapped as it is.

To load or save a bank from a file, do not read or write 0xC000-0xFFFF in one call from `fn`: half of it is at 0xE000-0xFFFF, where file calls are slow in current NextZXOS versions. See "Buffers at 0xC000-0xFFFF" in [file.md](file.md).

**Arguments**

- `fn`: the function to call. It runs at 0xC000 to 0xFFFF.
- `page`: bank page of the bank's first half, 0 to 254, usually `SP_BANK16(n)`. `page` goes in MMU6 and `page + 1` in MMU7, after translation under `dotn`. It is not checked.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 and MMU7 are restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_far16.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_far16_ptr

```c
void *sp_far16_ptr(sp_far16_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

The same as `sp_far16`, and passes `data` to `fn`.

**Arguments**

- `fn`: the function to call, with `data` as its argument.
- `data`: passed unchanged. What it points to must be outside 0xC000 to 0xFFFF, or in the pages mapped there for the call.
- `page`: bank page, as for `sp_far16`.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 and MMU7 are restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_far16_ptr.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_far16_u8

```c
void *sp_far16_u8(sp_far16_u8_fn_t fn, uint8_t value, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

The same as `sp_far16`, and passes the byte `value` to `fn`.

**Arguments**

- `fn`: the function to call, with `value` as its argument. It takes one `uint8_t`.
- `value`: passed unchanged.
- `page`: bank page, as for `sp_far16`.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 and MMU7 are restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_far16_u8.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_far8

```c
void *sp_far8(sp_far8_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Reads MMU6, maps the CODE page at bank page `page` into 0xC000 to 0xDFFF, calls `fn`, and puts the old MMU6 back. MMU7 is not read or written. Under `dotn` the bank page is translated through `_z_page_table`; for a NEX it is mapped as it is.

**Arguments**

- `fn`: the function to call. It runs at 0xC000 to 0xDFFF.
- `page`: bank page of the CODE page, 0 to 254. It goes in MMU6, after translation under `dotn`. It is not checked.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 is restored. MMU7 is what `fn` leaves in it.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_far8.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_far8_ptr

```c
void *sp_far8_ptr(sp_far8_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

The same as `sp_far8`, and passes `data` to `fn`.

**Arguments**

- `fn`: the function to call, with `data` as its argument.
- `data`: passed unchanged. What it points to must be outside 0xC000 to 0xDFFF, or in the page mapped there for the call. Data at 0xE000 to 0xFFFF is in whatever page MMU7 holds while `fn` reads it.
- `page`: bank page, as for `sp_far8`.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 is restored. MMU7 is what `fn` leaves in it.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_far8_ptr.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_data16

```c
void *sp_data16(sp_data16_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Reads MMU6 and MMU7, maps the 16K data bank at bank page `page` into 0xC000 to 0xFFFF, calls `fn`, and puts the old MMU6 and MMU7 back. Under `dotn` the bank page is translated through `_z_page_table`; for a NEX it is mapped as it is. During the call, data linked at 0xC000 to 0xFFFF in the bank is at its own address.

**Arguments**

- `fn`: the function to call. It must be in main memory.
- `page`: bank page of the bank's first half, 0 to 254, usually `SP_BANK16(n)`. `page` goes in MMU6 and `page + 1` in MMU7, after translation under `dotn`. It is not checked.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 and MMU7 are restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_data16.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_data16_ptr

```c
void *sp_data16_ptr(sp_data16_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

The same as `sp_data16`, and passes `data` to `fn`.

**Arguments**

- `fn`: the function to call, with `data` as its argument. It must be in main memory.
- `data`: passed unchanged. What it points to must be outside 0xC000 to 0xFFFF, or in the bank mapped there for the call.
- `page`: bank page, as for `sp_data16`.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 and MMU7 are restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_data16_ptr.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_data16_u8

```c
void *sp_data16_u8(sp_data16_u8_fn_t fn, uint8_t value, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

The same as `sp_data16`, and passes the byte `value` to `fn`.

**Arguments**

- `fn`: the function to call, with `value` as its argument. It takes one `uint8_t` and must be in main memory.
- `value`: passed unchanged.
- `page`: bank page, as for `sp_data16`.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU6 and MMU7 are restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_data16_u8.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_data8

```c
void *sp_data8(sp_data8_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Reads MMU7, maps the 8K data page at bank page `page` into 0xE000 to 0xFFFF, calls `fn`, and puts the old MMU7 back. MMU6 is not read or written. Under `dotn` the bank page is translated through `_z_page_table`; for a NEX it is mapped as it is. During the call, data linked at address `p` of the page is at `SP_DATA8_PTR(p)`.

**Arguments**

- `fn`: the function to call. It must be in main memory, or in the CODE page that is at 0xC000 to 0xDFFF.
- `page`: bank page of the data page, 0 to 254. It goes in MMU7, after translation under `dotn`. It is not checked.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU7 is restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_data8.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_data8_ptr

```c
void *sp_data8_ptr(sp_data8_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

The same as `sp_data8`, and passes `data` to `fn`.

**Arguments**

- `fn`: the function to call, with `data` as its argument. It must be in main memory, or in the CODE page that is at 0xC000 to 0xDFFF.
- `data`: passed unchanged. What it points to must be outside 0xE000 to 0xFFFF, or in the page mapped there for the call.
- `page`: bank page, as for `sp_data8`.

**Returns** what `fn` returns.

**Changes** the NextReg selected at port 0x243B. MMU7 is restored.

**Keeps** IX and IY, if `fn` keeps them. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_data8_ptr.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_peek

```c
uint8_t sp_peek(uint16_t offset, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Reads one byte at `offset` from the start of bank page `page`. The byte is in bank page `page + offset / 8192`, at `offset % 8192`. The function reads MMU7, maps that page there, reads the byte, and puts the old MMU7 back. It uses no stack while the page is mapped. Under `dotn` the bank page is translated through `_z_page_table`; for a NEX it is mapped as it is.

**Arguments**

- `offset`: 0 to 0xFFFF. `SP_DATA_OFS(p)` gives it for data linked at address `p`.
- `page`: bank page, 0 to 254. `page + offset / 8192` is translated under `dotn`. It is not checked.

**Returns** the byte.

**Changes** the NextReg selected at port 0x243B. MMU7 is restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_peek.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_poke

```c
void sp_poke(uint16_t offset, uint8_t value, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;
```

Writes `value` to the byte at `offset` from the start of bank page `page`. It maps the page as `sp_peek` does, writes the byte, and puts the old MMU7 back. It uses no stack while the page is mapped.

**Arguments**

- `offset`: 0 to 0xFFFF, as for `sp_peek`.
- `value`: the byte to write.
- `page`: bank page, as for `sp_peek`.

**Returns** nothing.

**Changes** the byte, and the NextReg selected at port 0x243B. MMU7 is restored.

**Keeps** IX and IY. A, BC, DE, HL and the flags can change.

The function is assembly. `sp_poke.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_peekw

```c
uint16_t sp_peekw(uint16_t offset, uint8_t page);
```

Reads the 16-bit word at `offset` from the start of bank page `page`, low byte first, with two `sp_peek` calls. A word that crosses an 8K page boundary is read from both pages. The two bytes are read one after the other, so an interrupt handler that writes the same word between them can leave a mix of the old and new word.

**Arguments**

- `offset`: 0 to 0xFFFE, as for `sp_peek`.
- `page`: bank page, as for `sp_peek`.

**Returns** the word.

**Changes** the NextReg selected at port 0x243B. MMU7 is restored.

**Calls** `sp_peek`.

**Since** `0.1.0`

## sp_pokew

```c
void sp_pokew(uint16_t offset, uint16_t value, uint8_t page);
```

Writes the 16-bit word `value` at `offset` from the start of bank page `page`, low byte first, with two `sp_poke` calls. A word that crosses an 8K page boundary is written to both pages. The two bytes are written one after the other, so an interrupt handler that reads the word between them can see a mix of the old and new word.

**Arguments**

- `offset`: 0 to 0xFFFE, as for `sp_peek`.
- `value`: the word to write.
- `page`: bank page, as for `sp_peek`.

**Returns** nothing.

**Changes** the two bytes, and the NextReg selected at port 0x243B. MMU7 is restored.

**Calls** `sp_poke`.

**Since** `0.1.0`

## sp_mmu_pair_map

```c
int8_t sp_mmu_pair_map(uint8_t slot, uint8_t page_lo, uint8_t page_hi) __preserves_regs(d,e,iyl,iyh) __z88dk_callee;
```

Maps `page_lo` in MMU slot `slot` and `page_hi` in slot `slot + 1`. Slots 6 and 7 are not allowed, because banked code runs there; use `sp_far16` for them.

**Arguments**

- `slot`: 0 to 4. The pair is slots 0/1 up to 4/5.
- `page_lo`: physical page for slot `slot`. Never translated.
- `page_hi`: physical page for slot `slot + 1`. Never translated.

To map one of the program's own banks, pass the physical pages of its two halves. `p` is the bank page.

- NEX: `p` and `p + 1`.
- Dot command: `_z_page_table[p]` and `_z_page_table[p + 1]`. A page from `sp_page_alloc` is already a physical page, so a dot command passes it as it is.

**Returns** 0, or -1 when `slot` is above 4. Nothing is changed on -1.

**Changes** MMU slots `slot` and `slot + 1`, and the NextReg selected at port 0x243B. The slots are not restored.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_mmu_pair_map.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mmu_slot_map

```c
int8_t sp_mmu_slot_map(uint8_t slot, uint8_t page) __preserves_regs(d,e,iyl,iyh) __z88dk_callee;
```

Maps `page` in MMU slot `slot`. Slot 6 is not allowed, because `sp_far8` and `sp_far16` run the called code there; a write to MMU6 from code in a CODE page would unmap that code. Slot 7 is allowed, so that code in a CODE page can use 0xE000 to 0xFFFF as a data window.

**Arguments**

- `slot`: 0 to 5, or 7.
- `page`: physical page. Never translated, as for `sp_mmu_pair_map`.

**Returns** 0, or -1 when `slot` is 6 or above 7. Nothing is changed on -1.

**Changes** MMU slot `slot`, and the NextReg selected at port 0x243B. The slot is not restored: read it first with `sp_mmu_slot_get`, and map that page back when the window is no longer needed. NextZXOS calls, such as file access, need the slots as NextZXOS left them.

**Keeps** DE, IX and IY. A, BC, HL and the flags can change.

The function is assembly. `sp_mmu_slot_map.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_mmu_slot_get

```c
uint8_t sp_mmu_slot_get(uint8_t slot) __preserves_regs(d,e,h,iyl,iyh) __z88dk_fastcall;
```

Reads the physical page in MMU slot `slot`, from NextReg 0x50 + `slot`.

**Arguments**

- `slot`: 0 to 7.

**Returns** the physical page, or `SP_PAGE_NONE` when `slot` is above 7. MMU0 and MMU1 also hold 0xFF while they show the ROM.

**Changes** the NextReg selected at port 0x243B.

**Keeps** DE, H, IX and IY. A, BC, L and the flags can change.

The function is assembly. `sp_mmu_slot_get.c` also holds it in C, commented out, for reference.

**Calls** none.

**Since** `0.1.0`

## sp_page_alloc

```c
int8_t sp_page_alloc(uint8_t n, uint8_t *out);
```

Allocates `n` 8K RAM pages from NextZXOS, one at a time. When it cannot get all `n`, it frees every page it got. Dot command only: in a NEX build it stops the build with `#error` ([RAM in a NEX](#ram-in-a-nex)).

**Arguments**

- `n`: number of pages, 1 to 255. 0 allocates nothing and returns 0.
- `out`: receives the `n` physical page numbers, in the order NextZXOS gave them.

**Returns** 0 when all `n` pages were allocated. -1 when it could not get all of them; the contents of `out` are then not valid.

**Changes** nothing. No MMU slot is touched.

**Calls** none. It uses z88dk's `esx_ide_bank_alloc` and `esx_ide_bank_free`.

**Since** `0.1.0`

## sp_page_free

```c
int8_t sp_page_free(uint8_t n, const uint8_t *pages);
```

Returns `n` 8K RAM pages to NextZXOS. It tries every page, even after one fails. Dot command only: in a NEX build it stops the build with `#error`.

**Arguments**

- `n`: number of pages in `pages`.
- `pages`: physical page numbers, from `sp_page_alloc` or `sp_page_run_reserve`. Never translated.

**Returns** 0, or -1 when NextZXOS refused at least one page.

**Changes** nothing. No MMU slot is touched.

**Calls** none. It uses z88dk's `esx_ide_bank_free`.

**Since** `0.1.0`

## sp_page_run_reserve

```c
uint8_t sp_page_run_reserve(uint8_t n);
```

Reserves `n` consecutive 8K RAM pages from NextZXOS, starting on an even page, so the run is made of whole 16K banks (Layer 2 needs this, for example). It tries each even start page from the top of RAM down. When a try fails part way, it frees the pages it reserved for that try before the next one. Dot command only: in a NEX build it stops the build with `#error`.

**Arguments**

- `n`: number of pages, 1 to 254.

**Returns** the first physical page of the run, or `SP_PAGE_NONE` when `n` is 0, when `esx_ide_bank_total` returns 0xFF, when `n` is more than the number of RAM pages, or when no free run of `n` pages exists.

**Changes** nothing. No MMU slot is touched.

**Calls** none. It uses z88dk's `esx_ide_bank_total`, `esx_ide_bank_reserve` and `esx_ide_bank_free`. Free the run with `sp_page_free` or `esx_ide_bank_free`.

**Since** `0.1.0`

## sp_page_total

```c
uint8_t sp_page_total(void) __preserves_regs(iyl,iyh);
```

Asks NextZXOS how many 8K RAM pages the Next has: physical pages 0 to the result minus 1 exist. It makes the NextZXOS call `IDE_BANK` ($01BD) with the reason `rc_bank_total` for ZX memory, through the esxDOS hook `M_P3DOS` ($94) (the NextZXOS and esxDOS API document, `NextZXOS_and_esxDOS_APIs.pdf` in the NextZXOS distribution). In a NEX and in a dot command.

The call runs as `sp_dot_run` runs its dot command ([file.md](file.md#sp_dot_run)):

- Interrupts are off. When hardware IM2 is on (NextReg 0xC0 bit 0, as `sp_irq_im2_on` sets it), the call runs in IM 1 with that bit clear. Afterwards the function puts back IM 2, NextReg 0xC0 and the interrupt state. The program's interrupt handler does not run during the call.
- `M_P3DOS` needs the system variables page (page 10, the lower half of RAM bank 5) in MMU2. In a NEX it also needs the ROM (0xFF) in MMU0 and MMU1. The function maps them for the call. A dot command keeps MMU0 and MMU1 as they are, because its own startup code and z88dk's library are at 0x2000.
- `IDE_BANK` pages RAM bank 7 at 0xC000 to 0xFFFF and runs on the NextZXOS stack. The function puts the old MMU6 and MMU7 back afterwards.

Rules for the caller:

- `sp_page_total`, the functions it calls and its stack must be at 0x6000 to 0xBFFF: in main memory, with the stack below 0xC000 (`zpragma.inc`).
- Do not call it from an interrupt handler.
- This is a NextZXOS call: the NextZXOS memory must be in place when it runs ([Memory that NextZXOS uses](#memory-that-nextzxos-uses)). When it is not, the result can be 0.

**Returns** the number of 8K RAM pages, for example 224 on a 2 MB Next. 0xFF when the call reports an error. `M_P3DOS` works only in NextZXOS mode, not in esxDOS mode.

**Links in** main memory.

**Changes** the NextReg selected at port 0x243B, and the alternate registers. During the call: interrupts off; MMU0 and MMU1 (in a NEX), MMU2, MMU6 and MMU7; and with hardware IM2 on, IM 1 and NextReg 0xC0 bit 0 clear. Afterwards they are as they were.

**Keeps** IX and IY. A, BC, DE, HL and the flags change.

The function is assembly. `sp_page_total.c` also holds it in C, commented out, for reference.

The build prints `z80MightRead unknown asm inst line: im 1` and `im 2` for `sp_page_total.c`. They come from z88dk's peephole optimizer, which does not know the `im` instructions in the assembly.

**Calls** `sp_irq_save`, `sp_irq_restore`.

**Since** `0.2.0`
