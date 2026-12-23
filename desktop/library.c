/* The library functions that the desktop build does not take from src/: they
 * give the zxnDMA a 16-bit address, or need the ROM or the Z80's interrupt
 * table. Each does what its doc says. sp.py desktop build leaves out the
 * src/ file of each function that is defined here.
 */
#include <string.h>

#include "arch/zxn.h"
#include "intrinsic.h"
#include "df/df.h"
#include "dma/dma.h"
#include "irq/irq.h"
#include "layer2/layer2.h"
#include "tilemap/tilemap.h"
#include "machine.h"

void (*sp_irq_handler)(void);

uint8_t sp_irq_im2_on(void *table, sp_irq_handler_t handler)
{
    if ((uintptr_t)table & 0x1F)
        return 1;
    sp_irq_handler = handler;
    intrinsic_ei();
    return 0;
}

uint8_t sp_dma_copy(const void *src, void *dst, uint16_t len)
{
    const uint8_t *s = src;
    uint8_t *d = dst;

    if (len == 0)
        return SP_DMA_EINVAL;
    do {                        /* up from the start, also when they overlap, as the zxnDMA does */
        *d++ = *s++;
    } while (--len);
    return SP_DMA_OK;
}

uint8_t sp_dma_fill(void *dst, uint16_t len, uint8_t value)
{
    if (len == 0)
        return SP_DMA_EINVAL;
    memset(dst, value, len);
    return SP_DMA_OK;
}

/* A buffer is a pointer of the computer, so its place cannot be wrong. */
uint8_t sp_df_buf_bad(const void *buf, uint16_t size)
{
    (void)buf;
    return size > 0x6000;
}

/* Loads into 16K bank page, page + 1. addr is a CPU address from 0xC000, as a
 * number or from SP_PTR, or data with a C name, which has its own place here. */
uint8_t sp_df_load_far(uint16_t id, uint8_t page, void *addr, uint16_t size)
{
    uintptr_t at = (uintptr_t)addr;
    const uint8_t *p = addr;

    if (p >= sp_host_ram && p < sp_host_ram + sizeof sp_host_ram) {
        at = 0xC000 + ((p - sp_host_ram) & 0x1FFF);
        if ((p - sp_host_ram) >> 13 == sp_host_nr[0x57])
            at += 0x2000;
    }
    if (!sp_df_req.ready || at < 0xC000 || (at < 0x10000 && size > 0x10000 - at))
        return 1;
    sp_df_req.id = id;
    sp_df_req.page = page;
    sp_df_req.buf = at < 0x10000 ? sp_host_ram + page * 8192 + (at - 0xC000) : addr;
    sp_df_req.size = size;
    return sp_df_call(SP_DF_OP_FAR) != 0;
}

uint8_t sp_df_load_bank(uint16_t id, uint8_t bank)
{
    return sp_df_load_far(id, (uint8_t)(bank << 1), (void *)0xC000, 0x4000);
}

/* The byte at (x, y) of the displayed Layer 2, in 320x256 and in 256x192 mode. */
static uint8_t *at_320(uint16_t x, uint8_t y)
{
    return sp_host_ram + (sp_host_nr[0x12] & 0x7F) * 16384 + x * 256 + y;
}

static uint8_t *at_256(uint8_t x, uint8_t y)
{
    return sp_host_ram + (sp_host_nr[0x12] & 0x7F) * 16384 + y * 256 + x;
}

void sp_l2_256_blit16_dma(uint8_t x, uint8_t y, const uint8_t *src)
{
    uint8_t row;

    for (row = 0; row < 16; ++row)
        memcpy(at_256(x, (uint8_t)(y + row)), src + row * 16, 16);
}

void sp_l2_256_blit16_dma_lg(uint8_t x, uint8_t y, const uint8_t *src)
{
    sp_l2_256_blit16_dma(x, y, src);
}

void sp_l2_320_blit16_dma(uint16_t x, uint8_t y, const uint8_t *src)
{
    uint8_t col;

    for (col = 0; col < 16; ++col)
        memcpy(at_320(x + col, y), src + col * 16, 16);
}

void sp_l2_320_rect_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t colour)
{
    for (; w; --w, ++x)
        memset(at_320(x, y), colour, h ? h : 256);
}

void sp_l2_320_col_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, const uint8_t *col)
{
    for (; w; --w, ++x)
        memcpy(at_320(x, y), col, h ? h : 256);
}

void sp_font_rom_copy(void *defs)
{
    extern const uint8_t sp_host_font[768];

    memcpy((uint8_t *)defs + 32 * 8, sp_host_font, 768);
}

void dzx7_standard(const void *src, void *dst)
{
    const uint8_t *s = src;
    uint8_t *d = dst;
    unsigned bits = 0, left = 0, length, zeros, offset, i;

#define BIT() (left ? 0 : (bits = *s++, left = 8), --left, (bits >> left) & 1)
    *d++ = *s++;
    for (;;) {
        if (!BIT()) {
            *d++ = *s++;
            continue;
        }
        for (zeros = 0; !BIT(); )
            if (++zeros > 15)
                return;         /* the end marker */
        for (length = 1; zeros; --zeros)
            length = (length << 1) | BIT();
        ++length;
        offset = *s++;
        if (offset & 0x80) {
            for (i = 0, zeros = 0; i < 4; ++i)
                zeros = (zeros << 1) | BIT();
            offset = ((offset & 0x7F) | (zeros << 7)) + 128;
        }
        ++offset;
        while (length--) {
            *d = *(d - offset);
            ++d;
        }
    }
#undef BIT
}
