/*
 * dma.h - memory to memory transfers with the zxnDMA (port 0x6B).
 *
 * Each function sends a zxnDMA program to the DMA port: the fixed bytes
 * with OTIR from a table, and the addresses and the length from its
 * arguments with OUT. The DMA runs in continuous mode, which holds the
 * CPU until the transfer is complete. The function then reads the DMA
 * status byte until it reports the end of the block, so the transfer is
 * finished when the function returns even where the DMA takes the bus
 * late.
 *
 * Interrupts are disabled while the program is sent, the transfer runs and
 * the function waits for the end of the block;
 * the saved interrupt state is then put back.
 *
 * Addresses are 16-bit CPU addresses. The DMA's memory accesses are decoded
 * in the same way as the CPU's, so the DMA sees memory as the MMU slots,
 * DivMMC and the port 0x123B Layer 2 mapping show it at the time of the
 * call. These functions change no MMU slot.
 *
 * Checks: each function refuses a len of 0 and checks nothing else. The
 * caller keeps the addresses and the len bytes after them where it means
 * to read and write. Both addresses count up, so in sp_dma_copy a dst
 * after src and inside the source block reads bytes already written.
 *
 * zsdcc, -clib=sdcc_iy.
 */

#ifndef SP_DMA_H
#define SP_DMA_H

#include <stdint.h>

/* zxnDMA command and status bit used to wait for the end of a transfer. */
#define SP_DMA_READ_STATUS     0xBF   /* the next read of the port gives the status byte */
#define SP_DMA_STATUS_NOT_END  0x20   /* status bit 5: 1 until the end of the block */

/* Return values. */
#define SP_DMA_OK      0
#define SP_DMA_EINVAL  1   /* an argument is out of range */

/*
 * sp_dma_copy
 * Copies len bytes from src to dst, both addresses counting up.
 * len: 1-65535. A length of 0 is refused.
 * Returns SP_DMA_OK, or SP_DMA_EINVAL (no transfer) if len is 0.
 * MMU: none. Calls: none.
 */
uint8_t sp_dma_copy(const void *src, void *dst, uint16_t len) __preserves_regs(iyl,iyh) __z88dk_callee;

/*
 * sp_dma_fill
 * Writes value to len bytes from dst upwards. The DMA reads the value from
 * a byte in this file's static memory, not from the stack.
 * len: 1-65535. A length of 0 is refused.
 * Returns SP_DMA_OK, or SP_DMA_EINVAL (no transfer) if len is 0.
 * MMU: none. Calls: none.
 */
uint8_t sp_dma_fill(void *dst, uint16_t len, uint8_t value) __preserves_regs(iyl,iyh) __z88dk_callee;

#endif
