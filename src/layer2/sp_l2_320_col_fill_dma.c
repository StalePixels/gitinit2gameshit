#define SP_L2_INTERNAL
#include <stdint.h>
#include <arch/zxn.h>
#include "layer2/layer2.h"
#include "dma/dma.h"

/* As sp_l2_320_rect_fill_dma, but port A is the column `col`, counting
 * up, so each column of the rectangle gets the same h bytes. The load
 * that starts each column sets port A back to the start of col. */

void sp_l2_320_col_fill_dma(uint16_t x, uint8_t y, uint16_t w, uint8_t h, const uint8_t *col)
{
    SP_L2_STATE;
    uint16_t c, end;
    uint8_t pg;

    end = x + w;                    /* exclusive */

    SP_L2_BEGIN(IL2C_ENABLE_LOWER_16K);
    IO_DMA = 0x83;                  /* disable DMA */
    IO_DMA = 0x7D;                  /* WR0: A to B, port A address and length follow */
    IO_DMA = (uint8_t)(uint16_t)col;
    IO_DMA = (uint8_t)((uint16_t)col >> 8);
    IO_DMA = h;                     /* length: h, 0 is 256 */
    IO_DMA = h ? 0 : 1;
    IO_DMA = 0x54;                  /* WR1: port A memory, counts up; timing follows */
    IO_DMA = 0x02;                  /* cycle length 2 */
    IO_DMA = 0x50;                  /* WR2: port B memory, counts up; timing follows */
    IO_DMA = 0x22;                  /* cycle length 2, prescaler follows */
    IO_DMA = 0x00;                  /* prescaler 0 */
    IO_DMA = 0x82;                  /* WR5: stop at end of block */
    IO_DMA = 0xA5;                  /* WR4: continuous, port B address low byte follows */
    IO_DMA = y;
    for (c = x; c != end; ++c) {
        pg = (uint8_t)(c >> 5);
        SP_L2_PAGE(pg);
        IO_DMA = 0xA9;              /* WR4: continuous, port B address high byte follows */
        IO_DMA = (uint8_t)((uint16_t)SP_L2_PTR(pg, (uint16_t)((uint8_t)c & 31) << 8) >> 8);
        IO_DMA = 0xCF;              /* load: port A back to col, port B to this column */
        IO_DMA = 0x87;              /* enable: the DMA copies the column */
    }
    do {
        IO_DMA = SP_DMA_READ_STATUS;
    } while (IO_DMA & SP_DMA_STATUS_NOT_END);
    SP_L2_END();
}
