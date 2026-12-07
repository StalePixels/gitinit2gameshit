#include <stdint.h>
#include <arch/zxn.h>
#include <z80.h>
#include "cache/cache.h"

/* zxnDDMA program bytes that are not in the first program's table. */
#define CACHE_WR0_LEN      0x65   /* WR0: A to B, block length follows */
#define CACHE_CONTINUE     0xD3   /* keep the working addresses, reset the byte counter */
#define CACHE_ENABLE       0x87
#define CACHE_READ_STATUS  0xBF
#define CACHE_NOT_END      0x20   /* status bit 5: 1 until the end of the block */
#define CACHE_RESET        0xC3   /* physical mode off, 0xD7/0xDB bytes 0 */

static void sp_cache_wait(void)
{
    do {
        z80_outp(__IO_DMA, CACHE_READ_STATUS);
    } while (z80_inp(__IO_DMA) & CACHE_NOT_END);
}

/* The first transfer is a whole program with full addresses. Each later one
 * carries on from the working addresses where the last one ended (0xD3), with
 * a new block length only for the last, shorter transfer. In physical mode an
 * address that counts up carries into bits 23:16. At the end, 0xC3 turns
 * physical mode off, so a zxnDMA program with Z80 addresses works next. */
uint8_t sp_cache_copy(uint32_t src, uint32_t dst, uint16_t len)
{
    uint8_t prog[22];
    uint8_t n;

    if (len == 0 || src + len > 0x400000UL || dst + len > 0x400000UL)
        return SP_CACHE_EINVAL;

    n = len > SP_CACHE_CHUNK ? SP_CACHE_CHUNK : (uint8_t)len;

    prog[0]  = CACHE_RESET;                       /* reset: flags, 2D values and the 0xD7/0xDB bytes to 0 */
    prog[1]  = 0xD7;                          /* port A address bits 23:16 */
    prog[2]  = (uint8_t)(src >> 16);
    prog[3]  = 0xDB;                          /* port B address bits 23:16 */
    prog[4]  = (uint8_t)(dst >> 16);
    prog[5]  = 0xDF;                          /* mode flags: */
    prog[6]  = 0x01;                          /* physical addresses */
    prog[7]  = 0x7D;                          /* WR0: A to B, port A address and length */
    prog[8]  = (uint8_t)src;
    prog[9]  = (uint8_t)(src >> 8);
    prog[10] = n;
    prog[11] = 0;
    prog[12] = 0x54;                          /* WR1: port A memory, counts up, timing follows */
    prog[13] = 0x02;                          /* cycle length 2 */
    prog[14] = 0x50;                          /* WR2: port B memory, counts up, timing follows */
    prog[15] = 0x02;                          /* cycle length 2 */
    prog[16] = 0xAD;                          /* WR4: continuous, port B address */
    prog[17] = (uint8_t)dst;
    prog[18] = (uint8_t)(dst >> 8);
    prog[19] = 0x82;                          /* WR5: stop at the end of the block */
    prog[20] = 0xCF;                          /* load */
    prog[21] = CACHE_ENABLE;

    z80_otir(prog, __IO_DMA, sizeof(prog));
    sp_cache_wait();
    len -= n;

    while (len) {
        if (len < SP_CACHE_CHUNK) {
            n = (uint8_t)len;
            z80_outp(__IO_DMA, CACHE_WR0_LEN);
            z80_outp(__IO_DMA, n);
            z80_outp(__IO_DMA, 0);
        }
        z80_outp(__IO_DMA, CACHE_CONTINUE);
        z80_outp(__IO_DMA, CACHE_ENABLE);
        sp_cache_wait();
        len -= n;
    }
    z80_outp(__IO_DMA, CACHE_RESET);
    return SP_CACHE_OK;
}
