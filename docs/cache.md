# cache

Functions that use the top 2 MB of a 4 MB Next as a cache: they copy data between it and RAM pages with the zxnDDMA, copy rectangles from it to Layer 2, and find out whether the top 2 MB is fitted.

```c
#include "cache/cache.h"
```

Compile with `-I` pointing at `public/src`.

## Core and board

The folder needs core 3.03.03 or newer, which has the zxnDDMA. `cache.h` stops the build with `#error` unless the project requires that core: run `sp.py core set 3.03.03` in the project ([tools.md](tools.md#sppy-core-set)). A build by hand passes `-DSP_CORE_REQUIRED=0x030303`.

The cache is there only on a board with 4 MB of SRAM. On a 2 MB board the SRAM drops address bit 21, so a cache address reaches the bottom 2 MB instead: ROM, DivMMC memory and RAM pages, whatever is there. Call `sp_cache_check` once at the start, before any other cache function, and use the cache only when it returns `SP_CACHE_OK`.

## Hardware

The Z80 MMU reaches RAM pages 0 to 223, which end at physical address 0x1FFFFF. The top 2 MB, physical 0x200000 to 0x3FFFFF, is reached only by the zxnDDMA with full addresses: bits 23:16 of each address by commands 0xD7 and 0xDB, and physical mode by bit 0 of command 0xDF (`zxnDDMA/zxnddma.gde`, "Full addresses"). In physical mode the zxnDDMA bypasses the MMU, so neither end of a transfer needs to be mapped.

Addresses in this folder:

- A cache offset is 0 to 0x1FFFFF from the start of the top 2 MB. Offset `off` is physical `SP_CACHE_BASE + off`.
- A RAM address is a physical page, as the MMU registers take it (`mem.md`, "Page numbers and `dotn`"), and an offset from the start of that page. Byte `ofs` of page `p` is physical `0x40000 + p * 0x2000 + ofs`, which `SP_CACHE_PAGE_ADDR(p, ofs)` gives. Pages are next to each other in physical memory, so an `ofs` of 0x2000 or more, or a range that runs past the end of page `p`, reaches the pages after it.

Every function but `sp_cache_job` sends each copy as zxnDDMA transfers of at most `SP_CACHE_CHUNK` (255) bytes; with `sp_cache_job` the caller sizes the transfers. In `sp_cache_copy`, `sp_cache_get` and `sp_cache_put` the first transfer of a copy is a whole program. Each later transfer sends command 0xD3, which keeps the addresses where the last transfer ended, and a new length only for the last, shorter transfer. Both ports are memory with a cycle length of 2, and both addresses count up. The transfer runs in continuous mode, which holds the CPU until it ends. The function then reads the DMA status byte until bit 5 is 0, the end of the block. `sp_cache_get_l2_320` and `sp_cache_job` send rectangle transfers instead; their sections describe them. After the last transfer it sends command 0xC3, which turns physical mode off and sets the 0xD7 and 0xDB bytes to 0 (`zxnddma.gde`, "What $C3 Reset clears"). The zxnDMA is then back in its normal mode with Z80 addresses, and `sp_dma_copy` and the framework's other zxnDMA functions work straight after a cache function.

## Checks and the caller

Each function checks that `len` is not 0 and that the range fits its memory: a cache range must end by `SP_CACHE_SIZE` (offset 0x200000), a RAM range by `SP_CACHE_RAM_END` (the end of page 223), and a physical range of `sp_cache_copy` by 0x400000. `sp_cache_get_l2_320` checks its rectangle the same way: on the screen, in the cache, and with the Layer 2 buffer below page 224. Otherwise a function returns `SP_CACHE_EINVAL` without a transfer. Nothing else is checked. `sp_cache_job` checks nothing.

## Rules for the caller

- The cache functions leave interrupts as they are. An interrupt can come between two transfers, and waits for at most one transfer of 255 bytes, when NextReg 0xCD is 0. With `sp_cache_job`, that holds when `len` times `rows` is at most 255. That NextReg chooses the interrupts that hold the zxnDMA back while they are pending (`zxnddma.gde`, "Important notes", note 10). Keep it 0 while sound plays from an interrupt.
- No interrupt routine may program the zxnDMA while a cache function runs, because each later transfer of a copy carries on from the addresses that the zxnDMA holds.
- Pages 10, 11 and 14 (16K bank 5 and the first half of bank 7) are block RAM over separate SRAM. The CPU sees the block RAM, and a physical transfer reads and writes the SRAM under it. A cache copy to or from those pages does not reach what the CPU sees there. Layer 2 shows the SRAM, so `sp_cache_get_l2_320` reaches the screen in every bank (`mem.md`, "Banks 5 and 7: block RAM over SRAM").

Return values: `SP_CACHE_OK` (0), `SP_CACHE_EINVAL` (1, an argument is out of range) and `SP_CACHE_ENOMEM` (2, the top 2 MB is not fitted).

## sp_cache_check

```c
uint8_t sp_cache_check(void *buf);
```

Finds out whether the top 2 MB is fitted. `buf` is 2 bytes of RAM that the check may overwrite.

The check works out `a`, the physical address of `buf`, and uses the cache byte at offset `a`. On a 2 MB board that cache byte is `buf[0]` itself. With the zxnDDMA, the check copies `buf[1]` to the cache byte. If `buf[0]` changes, the address wrapped and the top 2 MB is not there. If it does not change, the check copies the cache byte back into `buf[0]` and compares it with the value written. It does this with 0xA5 and with 0x5A. A write that wraps changes only `buf[0]`, so the check touches no memory outside `buf` and that cache byte.

**Arguments**

- `buf`: CPU address of 2 bytes in one MMU slot that holds an SRAM page: not ROM, and not page 10, 11 or 14. A local array, or a global at 0x8000 or above, works.

**Returns** `SP_CACHE_OK` when the top 2 MB is fitted, `SP_CACHE_ENOMEM` when it is not, and `SP_CACHE_EINVAL` when `buf` is in ROM, in page 10, 11 or 14, or in the last byte of its slot.

**Changes** both bytes of `buf`, the cache byte at the offset of the physical address of `buf`, the zxnDMA registers, and the NextReg selected at port 0x243B.

**Calls** `sp_cache_copy`, `sp_mmu_slot_get`.

**Since** `0.1.0`

## sp_cache_copy

```c
uint8_t sp_cache_copy(uint32_t src, uint32_t dst, uint16_t len);
```

Copies `len` bytes from physical address `src` to physical address `dst`, both counting up. `sp_cache_get` and `sp_cache_put` call it. Called directly, it copies within the cache, with `SP_CACHE_BASE` added to both offsets, or between RAM pages.

**Arguments**

- `src`: physical address of the first byte to read, 0 to 0x3FFFFF.
- `dst`: physical address of the first byte to write, 0 to 0x3FFFFF.
- `len`: number of bytes, 1-65535. Each range must end by 0x400000.

Physical 0 to 0x3FFFF holds the ROMs and other memory that is not RAM pages. A copy there changes that memory.

**Returns** `SP_CACHE_OK`, or `SP_CACHE_EINVAL` when `len` is 0 or a range runs past 0x3FFFFF. In that case there is no transfer.

**Changes** the zxnDMA registers. It ends with 0xC3, so physical mode is off when it returns.

**Calls** none.

**Since** `0.1.0`

## sp_cache_get_l2_320

```c
uint8_t sp_cache_get_l2_320(uint32_t off, uint8_t page, uint16_t x, uint8_t y, uint16_t w, uint8_t h);
```

Copies a rectangle of `w` by `h` pixels from cache offset `off` to a 320x256 Layer 2 buffer that starts at RAM page `page`, with its top left corner at `x`, `y`. Every source byte is written: there is no transparent colour.

In 320x256 mode Layer 2 is stored column by column: pixel `x`, `y` is byte `x * 256 + y` of the buffer (`layer2.md`). The source is stored the same way, packed: byte `c * h + r` is the pixel in row `r` of column `c` of the rectangle, with no gap between columns. A rectangle that is part of a larger picture in the cache cannot be copied straight out of it.

The function needs no Layer 2 mapping and does not read NextReg 0x12, 0x13 or 0x70. It works on any buffer, the one shown or the hidden one: pass the first 8K page of that buffer, which is 2 times the 16K bank that NextReg 0x12 or 0x13 holds.

The copy is a zxnDDMA rectangle with physical addresses (`zxnddma.gde`, "Rectangles"). A rectangle row is one screen column of `h` bytes, the source stride is `h` and the destination stride is 256. Each transfer copies as many whole columns as fit in 255 bytes, so a short rectangle takes few transfers: 8 pixels high is 31 columns a transfer, 128 to 255 high is one. A height of 256 is a run of bytes in a row at both ends, sent as transfers of 128 bytes. Each transfer loads its own start addresses and number of columns, waits for the end of the block, and the function ends with command 0xC3, as the other cache functions do.

**Arguments**

- `off`: cache offset of the first source byte. The source is `w * h` bytes and must end by `SP_CACHE_SIZE`.
- `page`: first 8K page of the Layer 2 buffer, 0 to 214. The buffer is 10 pages from `page`.
- `x`: left edge, 0-319.
- `y`: top edge, 0-255.
- `w`: width, 1-320. `x + w` is at most 320.
- `h`: height, 1-255, or 0 for 256. `y + h` is at most 256.

**Returns** `SP_CACHE_OK`, or `SP_CACHE_EINVAL` when `w` is 0, the rectangle runs off the screen, the source runs past the end of the cache, or `page` is above 214. In that case there is no transfer.

**Changes** the zxnDMA registers. It ends with 0xC3, so physical and rectangle mode are off when it returns. No MMU slot, no port 0x123B.

**Calls** none.

**Since** `0.1.0`

## sp_cache_job

```c
void sp_cache_job(const sp_cache_job_t *job) __preserves_regs(iyl,iyh) __z88dk_fastcall;
```

Runs a zxnDDMA job between two physical addresses: `count` transfers of `rows` rows each, then one transfer of `last` rows when `last` is not 0. A row is `len` bytes. The settings that stay the same go to the zxnDDMA once, and each transfer sends only its two start addresses, load and enable, so a job of many short transfers takes less CPU time than the same copies through the other functions.

```c
typedef struct sp_cache_job {
    uint32_t src;          /* +0  physical address of the first source byte */
    uint32_t dst;          /* +4  physical address of the first destination byte */
    uint16_t len;          /* +8  bytes in a row, 1-255 */
    uint16_t src_stride;   /* +10 from the start of one source row to the next */
    uint16_t dst_stride;   /* +12 the same at the destination */
    uint16_t rows;         /* +14 rows in each transfer */
    uint16_t count;        /* +16 transfers of `rows` rows */
    uint16_t last;         /* +18 rows in one more transfer, or 0 for none */
    uint16_t src_step;     /* +20 added to the source address after a transfer */
    uint16_t dst_step;     /* +22 added to the destination address after a transfer */
    uint8_t  flags;        /* +24 SP_CACHE_JOB_ flags */
    uint8_t  colour;       /* +25 transparent colour and fill value */
} sp_cache_job_t;
```

Every transfer is a rectangle in physical mode (`zxnddma.gde`, "Rectangles", "Full addresses"): `rows` rows of `len` bytes, the rows `src_stride` apart at the source and `dst_stride` apart at the destination. Both ports are memory with a cycle length of 2, and their addresses count up. Each transfer starts at the addresses the job gives it: the first at `src` and `dst`, each later one `src_step` and `dst_step` further on. The function reads the DMA status byte until bit 5 is 0 after each transfer, and sends command 0xC3 at the end, as the other functions do.

The flags are 0 or these, ORed:

- `SP_CACHE_JOB_TRANSPARENT` (0x04): a source byte equal to `colour` is not written; both addresses still move on.
- `SP_CACHE_JOB_FILL` (0x08): the source is not read, and every byte written is `colour`.

Some jobs:

- A copy of `n` bytes in a row: `len` 255, both strides and steps 255, `rows` 1, `count` `n / 255`; then a second job for the last `n % 255` bytes, with `len` set to that.
- A rectangle of `w` columns of `h` bytes to a 320x256 Layer 2 buffer, from a picture `H` bytes high stored column by column: `len` `h`, `src_stride` `H`, `dst_stride` 256, `rows` `255 / h`, `count` `w / rows`, `last` `w % rows`, `src_step` `rows * H`, `dst_step` `rows * 256`. With the transparent flag it draws a sprite. Unlike `sp_cache_get_l2_320`, the source can be part of a larger picture.

**Arguments**

- `job`: the job. The function only reads it.

**Returns** nothing.

**Changes** the zxnDMA registers. It ends with 0xC3, so physical mode, rectangle mode, the transparent colour and fill are off when it returns. No MMU slot.

**Keeps** IX and IY. A, BC, DE, HL, the alternate registers and the flags can change.

**Calls** none.

The function is assembly. `sp_cache_job.c` also holds it in C, commented out, for reference.

**Since** `0.1.0`

## sp_cache_get

```c
uint8_t sp_cache_get(uint32_t off, uint8_t page, uint16_t ofs, uint16_t len);
```

Copies `len` bytes from cache offset `off` to byte `ofs` of RAM page `page`.

**Arguments**

- `off`: cache offset of the first byte to read, 0 to 0x1FFFFF.
- `page`: physical RAM page, 0 to 223.
- `ofs`: offset of the first byte to write from the start of `page`. 0x2000 or more reaches the pages after `page`.
- `len`: number of bytes, 1-65535. The cache range must end by `SP_CACHE_SIZE`, the RAM range by the end of page 223.

**Returns** `SP_CACHE_OK`, or `SP_CACHE_EINVAL` when `len` is 0 or a range runs past its end. In that case there is no transfer.

**Changes** the zxnDMA registers. No MMU slot.

**Calls** `sp_cache_copy`.

**Since** `0.1.0`

## sp_cache_put

```c
uint8_t sp_cache_put(uint8_t page, uint16_t ofs, uint32_t off, uint16_t len);
```

Copies `len` bytes from byte `ofs` of RAM page `page` to cache offset `off`.

**Arguments**

- `page`: physical RAM page, 0 to 223.
- `ofs`: offset of the first byte to read from the start of `page`. 0x2000 or more reaches the pages after `page`.
- `off`: cache offset of the first byte to write, 0 to 0x1FFFFF.
- `len`: number of bytes, 1-65535. The RAM range must end by the end of page 223, the cache range by `SP_CACHE_SIZE`.

**Returns** `SP_CACHE_OK`, or `SP_CACHE_EINVAL` when `len` is 0 or a range runs past its end. In that case there is no transfer.

**Changes** the zxnDMA registers. No MMU slot.

**Calls** `sp_cache_copy`.

**Since** `0.1.0`
