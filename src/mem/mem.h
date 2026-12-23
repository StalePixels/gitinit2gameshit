#ifndef SP_MEM_H
#define SP_MEM_H

#include <stdint.h>

/*
 * Memory paging: call code in a 16K CODE bank at 0xC000-0xFFFF or an 8K CODE
 * page at 0xC000-0xDFFF, open a 16K data bank at 0xC000-0xFFFF or an 8K data
 * page at 0xE000-0xFFFF for a function in main memory, read and write single
 * bytes and words in a bank, map 8K pages into the MMU slots, and, in a dot
 * command, allocate 8K RAM pages from NextZXOS. A NEX owns all the RAM and
 * plans its own pages: the allocation functions stop a NEX build with
 * #error (docs/mem.md, "RAM in a NEX").
 *
 * Page numbers are 8K page numbers, of two kinds:
 *   bank page:     the program's own numbering, (16K bank << 1), the number
 *                  its Makefile and --codesegBANK_NN use. Built with -Ddotn
 *                  (a dot command, -subtype=dotn), NextZXOS gives the program
 *                  whatever physical pages are free, so a bank page is
 *                  looked up in _z_page_table; built without dotn (a NEX), a
 *                  bank page is the physical page.
 *   physical page: the hardware page, as the MMU registers (NextReg
 *                  0x50-0x57) take it and as NextZXOS allocation returns it.
 *                  Never translated. Page 255 in MMU0 or MMU1 shows the ROM.
 *
 * Checks: the MMU functions check the slot, never the page. The far
 * functions check nothing; under dotn they index _z_page_table with page
 * as it is. The page allocation functions check only n.
 */

#ifdef dotn
/* Bank page to physical page, filled in by the dotn startup code. */
extern unsigned char _z_page_table[];
#endif

/* The bank page of 16K bank n: the page of its first 8K half. */
#define SP_BANK16(n) ((uint8_t)((n) << 1))

/* The failure value of sp_page_run_reserve. It is never a RAM page. */
#define SP_PAGE_NONE 0xFF

/* Function pointer types for sp_far16, sp_far16_ptr and sp_far16_u8. zsdcc misreads a
 * function pointer type written inside a cast, so cast to these names. */
typedef void *(*sp_far16_fn_t)(void);
typedef void *(*sp_far16_ptr_fn_t)(void *);
typedef void *(*sp_far16_u8_fn_t)(uint8_t);

/* Function pointer types for sp_far8 and sp_far8_ptr, for the same reason. */
typedef void *(*sp_far8_fn_t)(void);
typedef void *(*sp_far8_ptr_fn_t)(void *);

/* Function pointer types for sp_data16, sp_data16_ptr, sp_data16_u8,
 * sp_data8 and sp_data8_ptr, for the same reason. */
typedef void *(*sp_data16_fn_t)(void);
typedef void *(*sp_data16_ptr_fn_t)(void *);
typedef void *(*sp_data16_u8_fn_t)(uint8_t);
typedef void *(*sp_data8_fn_t)(void);
typedef void *(*sp_data8_ptr_fn_t)(void *);

/* A pointer to the CPU address `address`, for memory that has no C name: an
 * MMU window, the ULA screen, a tilemap. On a Next it is the plain cast. In
 * a desktop build it finds the page that the slot has now, so use it again
 * after the slot changes (docs/mem.md, "Fixed addresses"). */
#ifdef SP_DESKTOP
uint8_t *sp_host_ptr(uint16_t address);
#define SP_PTR(address) sp_host_ptr((uint16_t)(address))
#else
#define SP_PTR(address) ((uint8_t *)(address))
#endif

/* Where data linked at address p (0xC000-0xFFFF) of a page is while
 * sp_data8 has that page at 0xE000-0xFFFF. In a desktop build, data with a C
 * name is always at its own address. */
#ifdef SP_DESKTOP
#define SP_DATA8_PTR(p) ((void *)(p))
#else
#define SP_DATA8_PTR(p) ((void *)((uint16_t)(p) | 0x2000u))
#endif

/* The offset for sp_peek, sp_poke, sp_peekw and sp_pokew of data linked at
 * address p (0xC000-0xFFFF) of a bank or page. */
#define SP_DATA_OFS(p) ((uint16_t)(p) & 0x3FFFu)

/*
 * sp_far16 - call fn with the 16K bank at `page` mapped at 0xC000-0xFFFF.
 *   fn:   the function to call. It runs at 0xC000-0xFFFF.
 *   page: bank page (SP_BANK16(n)) of the bank's first half; page + 1 is
 *         the second half. Translated through _z_page_table under dotn.
 *         Not checked.
 *   Returns what fn returns.
 *   MMU: reads MMU6 and MMU7 first and restores both after fn returns.
 *   Changes the NextReg selected at port 0x243B (it reads MMU6 and MMU7).
 *   Calls: no library functions.
 *   Link sp_far16 in main memory, never in a bank at 0xC000: it unmaps itself
 *   otherwise. fn must not change MMU6/7 without putting them back.
 */
void *sp_far16(sp_far16_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_far16_ptr - as sp_far16, and passes data to fn.
 *   fn:   the function to call, with data as its argument.
 *   data: passed unchanged to fn. Pointed-to data must be outside
 *         0xC000-0xFFFF, or in the pages mapped there for the call.
 *   page: bank page, as for sp_far16.
 *   Returns what fn returns.
 *   MMU: restores MMU6 and MMU7. Changes the NextReg selected at port
 *   0x243B. Calls: none. Link in main memory.
 */
void *sp_far16_ptr(sp_far16_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_far16_u8 - as sp_far16, and passes one byte to fn.
 *   fn:    the function to call, with value as its argument.
 *   value: passed unchanged to fn.
 *   page:  bank page, as for sp_far16.
 *   Returns what fn returns.
 *   MMU: restores MMU6 and MMU7. Changes the NextReg selected at port
 *   0x243B. Calls: none. Link in main memory.
 */
void *sp_far16_u8(sp_far16_u8_fn_t fn, uint8_t value, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_far8 - call fn with the 8K CODE page `page` mapped at 0xC000-0xDFFF.
 *   fn:   the function to call. It runs at 0xC000-0xDFFF.
 *   page: bank page of the code page, 0 to 254. Translated through
 *         _z_page_table under dotn. Not checked.
 *   Returns what fn returns.
 *   MMU: reads MMU6 first and restores it after fn returns. MMU7 is not
 *   touched, so fn can use it as a data window (sp_mmu_slot_map).
 *   Changes the NextReg selected at port 0x243B (it reads MMU6).
 *   Calls: no library functions.
 *   Link sp_far8 in main memory, never in a bank or page at 0xC000: it
 *   unmaps itself otherwise. fn must not change MMU6 without putting it back.
 */
void *sp_far8(sp_far8_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_far8_ptr - as sp_far8, and passes data to fn.
 *   fn:   the function to call, with data as its argument.
 *   data: passed unchanged to fn. Pointed-to data must be outside
 *         0xC000-0xDFFF, or in the page mapped there for the call.
 *   page: bank page, as for sp_far8.
 *   Returns what fn returns.
 *   MMU: restores MMU6; MMU7 is not touched. Changes the NextReg selected
 *   at port 0x243B. Calls: none. Link in main memory.
 */
void *sp_far8_ptr(sp_far8_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_data16 - call fn with the 16K data bank at `page` mapped at
 * 0xC000-0xFFFF.
 *   fn:   the function to call. It must be in main memory. Data linked at
 *         0xC000-0xFFFF in the bank is at its own address during the call.
 *   page: bank page (SP_BANK16(n)) of the bank's first half; page + 1 is
 *         the second half. Translated through _z_page_table under dotn.
 *         Not checked.
 *   Returns what fn returns.
 *   MMU: reads MMU6 and MMU7 first and restores both after fn returns.
 *   Changes the NextReg selected at port 0x243B (it reads MMU6 and MMU7).
 *   Calls: no library functions.
 *   Link sp_data16 in main memory. The stack must be below 0xC000.
 */
void *sp_data16(sp_data16_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_data16_ptr - as sp_data16, and passes data to fn.
 *   Returns what fn returns. MMU: restores MMU6 and MMU7. Changes the NextReg
 *   selected at port 0x243B. Calls: none. Link in main memory.
 */
void *sp_data16_ptr(sp_data16_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_data16_u8 - as sp_data16, and passes one byte to fn.
 *   Returns what fn returns. MMU: restores MMU6 and MMU7. Changes the NextReg
 *   selected at port 0x243B. Calls: none. Link in main memory.
 */
void *sp_data16_u8(sp_data16_u8_fn_t fn, uint8_t value, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_data8 - call fn with the 8K data page `page` mapped at 0xE000-0xFFFF.
 *   fn:   the function to call. It must be in main memory, or in the CODE
 *         page that sp_far8 has at 0xC000-0xDFFF. Data linked at address p
 *         of the page is at SP_DATA8_PTR(p) during the call.
 *   page: bank page of the data page, 0 to 254. Translated through
 *         _z_page_table under dotn. Not checked.
 *   Returns what fn returns.
 *   MMU: reads MMU7 first and restores it after fn returns. MMU6 is not
 *   touched. Changes the NextReg selected at port 0x243B (it reads MMU7).
 *   Calls: no library functions.
 *   Link sp_data8 below 0xE000: in main memory, or in a CODE page. The stack
 *   must be below 0xE000.
 */
void *sp_data8(sp_data8_fn_t fn, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_data8_ptr - as sp_data8, and passes data to fn.
 *   Returns what fn returns. MMU: restores MMU7; MMU6 is not touched.
 *   Changes the NextReg selected at port 0x243B. Calls: none.
 */
void *sp_data8_ptr(sp_data8_ptr_fn_t fn, void *data, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_peek - read the byte at `offset` from the start of bank page `page`.
 *   offset: 0 to 0xFFFF. The byte is in bank page page + offset / 8192, at
 *           offset % 8192. SP_DATA_OFS(p) gives the offset of data linked
 *           at address p in a bank or page.
 *   page:   bank page, translated through _z_page_table under dotn (after
 *           offset / 8192 is added). Not checked.
 *   Returns the byte.
 *   MMU: maps the byte's page in MMU7 for the read and restores MMU7. It
 *   uses no stack while the page is mapped. Changes the NextReg selected at
 *   port 0x243B. Calls: none. Link below 0xE000.
 */
uint8_t sp_peek(uint16_t offset, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_poke - write `value` to the byte at `offset` from the start of bank
 * page `page`. offset and page as for sp_peek.
 *   MMU: as sp_peek. Calls: none. Link below 0xE000.
 */
void sp_poke(uint16_t offset, uint8_t value, uint8_t page) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_peekw - read the 16-bit word (low byte first) at `offset` from the
 * start of bank page `page`. offset 0 to 0xFFFE; page as for sp_peek.
 * A word that crosses an 8K page boundary is read from both pages. The two
 * bytes are read with two sp_peek calls.
 *   Calls: sp_peek.
 */
uint16_t sp_peekw(uint16_t offset, uint8_t page);

/*
 * sp_pokew - write the 16-bit word `value` (low byte first) at `offset`
 * from the start of bank page `page`, with two sp_poke calls.
 * offset 0 to 0xFFFE; page as for sp_peek.
 *   Calls: sp_poke.
 */
void sp_pokew(uint16_t offset, uint16_t value, uint8_t page);

/*
 * sp_mmu_pair_map - map page_lo in MMU slot `slot` and page_hi in slot+1.
 *   slot: 0 to 4 (the pair is 0/1 up to 4/5). Slots 6/7 are left to
 *         sp_far16, because banked code runs there.
 *   page_lo, page_hi: physical pages, never translated. For one of the
 *         program's own banks at bank page p:
 *           NEX: p and p + 1.
 *           Dot command: _z_page_table[p] and _z_page_table[p + 1]. A page
 *           from sp_page_alloc is already physical and is passed as it is.
 *   Returns 0, or -1 when slot is out of range (nothing is changed).
 *   MMU: changes slots `slot` and slot+1 and does not restore them.
 *   Calls: none.
 */
int8_t sp_mmu_pair_map(uint8_t slot, uint8_t page_lo, uint8_t page_hi) __preserves_regs(d,e,iyl,iyh) __z88dk_callee;

/*
 * sp_mmu_slot_map - map one 8K page in MMU slot `slot`.
 *   slot: 0 to 5, or 7. Slot 6 is left to sp_far8 and sp_far16, which run
 *         the called code there. Slot 7 is allowed for a data window at
 *         0xE000-0xFFFF while sp_far8 code runs.
 *   page: physical page, never translated, as for sp_mmu_pair_map.
 *   Returns 0, or -1 when slot is 6 or above 7 (nothing is changed).
 *   MMU: changes slot `slot` and does not restore it. Read it first with
 *   sp_mmu_slot_get to put it back.
 *   Calls: none.
 */
int8_t sp_mmu_slot_map(uint8_t slot, uint8_t page) __preserves_regs(d,e,iyl,iyh) __z88dk_callee;

/*
 * sp_mmu_slot_get - the physical page in MMU slot `slot`.
 *   slot: 0 to 7.
 *   Returns the page (NextReg 0x50 + slot), or SP_PAGE_NONE when slot is
 *   above 7. 0xFF is also what MMU0 and MMU1 hold while they show the ROM.
 *   Changes the NextReg selected at port 0x243B.
 *   Calls: none.
 */
uint8_t sp_mmu_slot_get(uint8_t slot) __preserves_regs(d,e,h,iyl,iyh) __z88dk_fastcall;

/*
 * sp_page_alloc - allocate n 8K RAM pages from NextZXOS (IDE_BANK). Dot
 * command only: a NEX build stops with #error.
 *   n:   number of pages, 1 to 255; 0 allocates nothing and returns 0.
 *   out: receives the n physical page numbers, in the order they were
 *        given.
 *   Returns 0 when all n were allocated. Returns -1 when it could not get
 *   all n: it then frees every page it got, and the contents of out are
 *   not valid.
 *   MMU: none. Calls: none (z88dk esx_ide_bank_alloc/free).
 *   Every page must be returned with sp_page_free before the program exits.
 */
int8_t sp_page_alloc(uint8_t n, uint8_t *out);

/*
 * sp_page_free - return n 8K RAM pages to NextZXOS (IDE_BANK). Dot command
 * only: a NEX build stops with #error.
 *   n:     number of pages in pages.
 *   pages: physical page numbers, from sp_page_alloc or
 *          sp_page_run_reserve. Never translated.
 *   Returns 0, or -1 when NextZXOS refused at least one page. It still tries
 *   every page.
 *   MMU: none. Calls: none (z88dk esx_ide_bank_free).
 */
int8_t sp_page_free(uint8_t n, const uint8_t *pages);

/*
 * sp_page_run_reserve - reserve n consecutive 8K RAM pages from NextZXOS,
 * starting on an even page, so the run is whole 16K banks (for Layer 2,
 * for example). It tries from the top of RAM down. Dot command only: a NEX
 * build stops with #error.
 *   n: number of pages, 1 to 254.
 *   Returns the first physical page of the run, or SP_PAGE_NONE when n is
 *   0 or more than the RAM pages, or no free run of n pages exists. A failed try at one place frees what it reserved there.
 *   MMU: none. Calls: none (z88dk esx_ide_bank_total/reserve/free).
 *   Free the run with esx_ide_bank_free for each page, or with sp_page_free.
 */
uint8_t sp_page_run_reserve(uint8_t n);

/*
 * sp_page_total - the number of 8K RAM pages that NextZXOS says the Next
 * has (IDE_BANK, rc_bank_total, through M_P3DOS). In a NEX and in a dot
 * command. Pages 0 to the result - 1 exist.
 *   Returns the number of pages, or 0xFF when the call fails.
 *   Runs with interrupts off and, with hardware IM2 on, in IM 1; maps the
 *   ROM in MMU0-1 (NEX only) and page 10 in MMU2 for the call. Puts back
 *   the slots (MMU6 and MMU7 too), NextReg 0xC0, IM 2 and the interrupt
 *   state. The code and its stack must be in 0x6000-0xBFFF.
 *   Links in main memory. Calls: sp_irq_save, sp_irq_restore.
 */
uint8_t sp_page_total(void) __preserves_regs(iyl,iyh);

#endif
