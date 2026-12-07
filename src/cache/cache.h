/*
 * cache.h - the top 2 MB of a 4 MB Next as a store for data, through the
 * zxnDDMA with full (physical) addresses.
 *
 * The Z80 MMU reaches pages 0 to 223, which end at physical 0x1FFFFF. The
 * top 2 MB, physical 0x200000 to 0x3FFFFF, is reached only by the zxnDDMA
 * with full addresses (commands 0xD7, 0xDB and 0xDF bit 0). A cache offset
 * is 0 to 0x1FFFFF from the start of the top 2 MB. A RAM page p is at
 * physical 0x40000 + p * 0x2000.
 *
 * Needs core 3.03.03 or newer: the project requires that core with
 * "sp.py core set 3.03.03", which defines SP_CORE_REQUIRED (docs/tools.md).
 *
 * Every function sends transfers of at most SP_CACHE_CHUNK bytes and leaves
 * the interrupt state as it is, so an interrupt waits for one transfer at
 * most when NextReg 0xCD is 0. No interrupt routine may program the zxnDMA
 * while a cache function runs.
 *
 * Checks: each function refuses a len of 0 and a range that runs past its
 * memory, and checks nothing else.
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_CACHE_H
#define SP_CACHE_H

#if !defined(SP_CORE_REQUIRED) || SP_CORE_REQUIRED < 0x030303
#error "the cache folder needs core 3.03.03 or newer: run sp.py core set 3.03.03 (docs/tools.md)"
#endif

#include <stdint.h>

#define SP_CACHE_BASE     0x200000UL  /* physical address of cache offset 0 */
#define SP_CACHE_SIZE     0x200000UL  /* bytes in the cache */
#define SP_CACHE_RAM_END  0x200000UL  /* physical end of RAM pages 0 to 223 */
#define SP_CACHE_CHUNK    255         /* the most bytes in one zxnDDMA transfer */

/* Physical address of byte ofs from the start of RAM page `page`. */
#define SP_CACHE_PAGE_ADDR(page, ofs) (0x40000UL + (uint32_t)(page) * 0x2000UL + (uint16_t)(ofs))

/* Return values. */
#define SP_CACHE_OK      0
#define SP_CACHE_EINVAL  1   /* an argument is out of range */
#define SP_CACHE_ENOMEM  2   /* the top 2 MB is not fitted */

/*
 * sp_cache_copy
 * Copies len bytes from physical address src to physical address dst, both
 * counting up, as transfers of at most SP_CACHE_CHUNK bytes.
 * src, dst: 0 to 0x3FFFFF. len: 1-65535; the range must end by 0x400000.
 * Returns SP_CACHE_OK, or SP_CACHE_EINVAL (no transfer).
 * MMU: none. Calls: none.
 */
uint8_t sp_cache_copy(uint32_t src, uint32_t dst, uint16_t len);

/*
 * sp_cache_get
 * Copies len bytes from cache offset off to byte ofs of RAM page `page`.
 * The RAM range runs on into the pages after `page`.
 * Returns SP_CACHE_OK, or SP_CACHE_EINVAL (no transfer).
 * MMU: none. Calls: sp_cache_copy.
 */
uint8_t sp_cache_get(uint32_t off, uint8_t page, uint16_t ofs, uint16_t len);

/*
 * sp_cache_put
 * Copies len bytes from byte ofs of RAM page `page` to cache offset off.
 * Returns SP_CACHE_OK, or SP_CACHE_EINVAL (no transfer).
 * MMU: none. Calls: sp_cache_copy.
 */
uint8_t sp_cache_put(uint8_t page, uint16_t ofs, uint32_t off, uint16_t len);

/*
 * sp_cache_get_l2_320
 * Copies a rectangle of w x h pixels from cache offset off to a 320x256
 * Layer 2 buffer that starts at RAM page `page`, at x, y. The source is
 * packed column by column: byte c * h + r is row r of column c.
 * x: 0-319, y: 0-255, w: 1-320, h: 1-255, or 0 for 256.
 * x + w must be 320 or less, y + h 256 or less, and page 214 or less.
 * Returns SP_CACHE_OK, or SP_CACHE_EINVAL (no transfer).
 * MMU: none. Calls: none.
 */
uint8_t sp_cache_get_l2_320(uint32_t off, uint8_t page, uint16_t x, uint8_t y, uint16_t w, uint8_t h);

/*
 * sp_cache_job
 * Runs a zxnDDMA job: rows of len bytes between two physical addresses,
 * count transfers of `rows` rows, then one of `last` rows. After each
 * transfer the source moves on by src_step and the destination by dst_step.
 * flags: SP_CACHE_JOB_TRANSPARENT, SP_CACHE_JOB_FILL, or 0. colour is the
 * transparent colour and the fill value. Checks nothing.
 * MMU: none. Calls: none. Keeps: IX, IY.
 */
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

#define SP_CACHE_JOB_TRANSPARENT  0x04   /* a source byte equal to colour is not written */
#define SP_CACHE_JOB_FILL         0x08   /* no reads: every byte written is colour */

void sp_cache_job(const sp_cache_job_t *job) __preserves_regs(iyl,iyh) __z88dk_fastcall;

/*
 * sp_cache_check
 * Finds out whether the top 2 MB is fitted, by a zxnDDMA write and read-back
 * through buf: 2 bytes of RAM in an MMU slot that holds an SRAM page. The
 * function overwrites both bytes and the cache byte whose 2 MB alias is buf.
 * Returns SP_CACHE_OK (fitted), SP_CACHE_ENOMEM (not fitted), or
 * SP_CACHE_EINVAL (buf is not in a page the check can use).
 * MMU: none. Calls: sp_cache_copy, sp_mmu_slot_get.
 */
uint8_t sp_cache_check(void *buf);

#endif
