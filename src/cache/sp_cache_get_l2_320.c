#include <stdint.h>
#include <arch/zxn.h>
#include "cache/cache.h"

/* The zxnDMA port, written with OUT (n),A and read with IN A,(n). */
__sfr __at __IO_DMA L2_DMA;

#define L2_READ_STATUS  0xBF
#define L2_NOT_END      0x20   /* status bit 5: 1 until the end of the block */
#define L2_RESET        0xC3   /* physical and 2D off, 0xD7/0xDB bytes and 2D values 0 */

/* In 320x256 mode a screen column is 256 bytes in a row, so the rectangle is
 * a 2D zxnDDMA copy: a 2D row is one screen column of h bytes, the rows are
 * the w columns, the source stride is h and the destination stride is 256.
 * Each transfer copies as many whole columns as fit in SP_CACHE_CHUNK bytes.
 * A height of 256 is a run of w * 256 bytes in a row at both ends, sent as
 * 2D rows of 128 bytes with both strides 128. Each transfer loads its own
 * start addresses: after a transfer the zxnDDMA holds the end of the last
 * row, not the start of the next column. */
uint8_t sp_cache_get_l2_320(uint32_t off, uint8_t page, uint16_t x, uint8_t y, uint16_t w, uint8_t h)
{
    uint32_t src, dst;
    uint16_t h16 = h ? h : 256;
    uint16_t rows, step_a, step_b, stride_a, stride_b;
    uint8_t row_len, k, kmax;

    /* The multiply runs only for a source in the last 80K of the cache. */
    if (w == 0 || x + w > 320 || y + h16 > 256 || page > 224 - 10 ||
        (off > SP_CACHE_SIZE - 320UL * 256 && off + (uint32_t)w * h16 > SP_CACHE_SIZE))
        return SP_CACHE_EINVAL;

    if (h == 0) {
        row_len = 128;
        rows = w * 2;
        stride_a = 128;
        stride_b = 128;
    } else {
        row_len = h;
        rows = w;
        stride_a = h;
        stride_b = 256;
    }
    kmax = SP_CACHE_CHUNK / row_len;
    step_a = kmax * stride_a;
    step_b = h ? (uint16_t)kmax << 8 : 128;

    src = SP_CACHE_BASE + off;
    /* SP_CACHE_PAGE_ADDR(page, x * 256 + y): page * 32 + x is at most 7167. */
    dst = 0x40000UL + ((uint32_t)((uint16_t)page * 32 + x) << 8) + y;

    L2_DMA = L2_RESET;
    L2_DMA = 0xDF;                            /* mode flags: */
    L2_DMA = 0x03;                            /* physical addresses, 2D */
    L2_DMA = 0xE3;                            /* row length */
    L2_DMA = row_len;
    L2_DMA = 0;
    L2_DMA = 0xEB;                            /* port A stride */
    L2_DMA = (uint8_t)stride_a;
    L2_DMA = 0;
    L2_DMA = 0xEF;                            /* port B stride */
    L2_DMA = (uint8_t)stride_b;
    L2_DMA = (uint8_t)(stride_b >> 8);
    L2_DMA = 0x54;                            /* WR1: port A memory, counts up, timing follows */
    L2_DMA = 0x02;                            /* cycle length 2 */
    L2_DMA = 0x50;                            /* WR2: port B memory, counts up, timing follows */
    L2_DMA = 0x02;                            /* cycle length 2 */
    L2_DMA = 0x82;                            /* WR5: stop at the end of the block */

    while (rows) {
        k = rows < kmax ? (uint8_t)rows : kmax;
        L2_DMA = 0xE7;                        /* number of rows */
        L2_DMA = k;
        L2_DMA = 0;
        L2_DMA = 0xD7;                        /* port A address bits 23:16 */
        L2_DMA = (uint8_t)(src >> 16);
        L2_DMA = 0x1D;                        /* WR0: A to B, port A address */
        L2_DMA = (uint8_t)src;
        L2_DMA = (uint8_t)(src >> 8);
        L2_DMA = 0xDB;                        /* port B address bits 23:16 */
        L2_DMA = (uint8_t)(dst >> 16);
        L2_DMA = 0xAD;                        /* WR4: continuous, port B address */
        L2_DMA = (uint8_t)dst;
        L2_DMA = (uint8_t)(dst >> 8);
        L2_DMA = 0xCF;                        /* load */
        L2_DMA = 0x87;                        /* enable */
        do {
            L2_DMA = L2_READ_STATUS;
        } while (L2_DMA & L2_NOT_END);
        rows -= k;
        src += step_a;
        dst += step_b;
    }
    L2_DMA = L2_RESET;
    return SP_CACHE_OK;
}
